#!/usr/bin/env python3
"""Quantise the trained YOLOv5s with the Vitis AI 3.5 PyTorch quantiser.

Runs inside the Vitis AI container (see run_vitis_ai.sh), in two passes:

    python software/training/quantise.py --mode calib   # collect activation statistics
    python software/training/quantise.py --mode test    # export DetectionModel_int.xmodel

The YOLOv5 Detect layer is replaced by RawDetect, which returns the three raw
convolution outputs. The box decoding (sigmoid, grid, anchors) and NMS are not
DPU operations, so they run on the Arm CPU in software/board/aieb_detect_images.py.
"""
import argparse
import sys
from pathlib import Path

import cv2
import numpy as np
import torch
import torch.nn as nn

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]
INPUT_SIZE = 640
DEFAULT_TARGET = "DPUCZDX8G_ISA1_B512_0101000016010200"  # from the original aieb.xmodel


class RawDetect(nn.Module):
    """YOLOv5 Detect head without the decoding step (DPU-friendly)."""

    def __init__(self, detect: nn.Module):
        super().__init__()
        self.m = detect.m
        # attributes used by YOLOv5's Model._forward_once
        self.f, self.i, self.np, self.type = detect.f, detect.i, detect.np, "RawDetect"

    def forward(self, x):
        return [conv(x[i]) for i, conv in enumerate(self.m)]


def letterbox(img: np.ndarray, size: int = INPUT_SIZE, colour: int = 114) -> np.ndarray:
    """Resize keeping the aspect ratio and pad to size x size (YOLOv5 style)."""
    h, w = img.shape[:2]
    r = min(size / h, size / w)
    nw, nh = round(w * r), round(h * r)
    img = cv2.resize(img, (nw, nh), interpolation=cv2.INTER_LINEAR)
    dw, dh = (size - nw) / 2, (size - nh) / 2
    top, bottom = round(dh - 0.1), round(dh + 0.1)
    left, right = round(dw - 0.1), round(dw + 0.1)
    return cv2.copyMakeBorder(img, top, bottom, left, right, cv2.BORDER_CONSTANT, value=(colour,) * 3)


def preprocess(path: Path) -> torch.Tensor:
    img = cv2.imread(str(path))
    if img is None:
        raise FileNotFoundError(path)
    img = cv2.cvtColor(letterbox(img), cv2.COLOR_BGR2RGB)
    return torch.from_numpy(img).permute(2, 0, 1).float().div(255.0).unsqueeze(0)


def build_model(weights: Path, yolov5: Path) -> nn.Module:
    sys.path.insert(0, str(yolov5))
    from models.yolo import Model  # YOLOv5 v7.0 (DetectionModel)

    ckpt = torch.load(weights, map_location="cpu")
    model = Model(ckpt["yaml"], ch=3, nc=ckpt["yaml"]["nc"])
    model.load_state_dict(ckpt["state_dict"])
    model.model[-1] = RawDetect(model.model[-1])
    return model.float().eval()


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--mode", choices=("calib", "test"), required=True)
    ap.add_argument("--weights", type=Path, default=HERE / "runs/aieb/weights/best_state_dict.pt")
    ap.add_argument("--yolov5", type=Path, default=HERE / "yolov5")
    ap.add_argument("--calib-list", type=Path, default=REPO / "datasets/aieb/split/calib.txt")
    ap.add_argument("--output", type=Path, default=HERE / "quantize_result")
    ap.add_argument("--target", default=DEFAULT_TARGET)
    ap.add_argument("--reference", type=Path, default=REPO / "models/aieb_reference.npz",
                    help="where --mode test saves the simulated INT8 outputs for the board check")
    args = ap.parse_args()

    from pytorch_nndct.apis import torch_quantizer

    # calib.txt holds paths relative to the repository root
    images = [p if p.is_absolute() else REPO / p for p in map(Path, args.calib_list.read_text().split())]
    if not images:
        sys.exit(f"ERROR: {args.calib_list} is empty; run prepare_dataset.py first")

    model = build_model(args.weights, args.yolov5)
    dummy = torch.randn(1, 3, INPUT_SIZE, INPUT_SIZE)
    quantizer = torch_quantizer(args.mode, model, (dummy,), output_dir=str(args.output),
                                device=torch.device("cpu"), target=args.target)
    qmodel = quantizer.quant_model

    with torch.no_grad():
        if args.mode == "calib":
            for n, path in enumerate(images, 1):
                qmodel(preprocess(path))
                if n % 20 == 0 or n == len(images):
                    print(f"calibrated {n}/{len(images)}")
            quantizer.export_quant_config()
        else:
            outs = qmodel(preprocess(images[0]))  # test mode needs one forward pass, batch size 1
            quantizer.export_xmodel(output_dir=str(args.output), deploy_check=False)
            save_reference(outs, images[0], args.reference)


def save_reference(outs, image: Path, path: Path) -> None:
    """Save the simulated INT8 head outputs for one image (NHWC, stride 8, 16, 32).

    software/board/aieb_detect_images.py --diagnose runs the same image on the
    DPU and compares: the two should agree closely. A large difference points
    at the board side (buffer type, fix_point scaling, preprocessing), not at
    the model.
    """
    arrays = sorted((o.detach().cpu().permute(0, 2, 3, 1).contiguous().numpy() for o in outs),
                    key=lambda a: -a.shape[1])
    path.parent.mkdir(parents=True, exist_ok=True)
    np.savez_compressed(path, image=image.name, **{f"out{k}": a for k, a in enumerate(arrays)})
    print(f"simulated INT8 outputs for {image.name} -> {path}")


if __name__ == "__main__":
    main()
