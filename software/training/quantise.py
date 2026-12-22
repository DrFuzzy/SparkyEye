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
DEFAULT_TARGET = "DPUCZDX8G_ISA1_B512_0101000016010200"  # from the original aieb.xmodel (optional, --target)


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
    ap.add_argument("--target", default=None,
                    help=f"DPU target name for target-aware quantisation, e.g. {DEFAULT_TARGET}. "
                         "Off by default: some Vitis AI 3.5 installations reject this custom B512 name. "
                         "The DPU itself is selected at compilation, by the fingerprint in the arch file (arch_b4096.json or arch_b512.json).")
    ap.add_argument("--reference", type=Path, default=REPO / "models/aieb_reference.npz",
                    help="where --mode test saves the simulated INT8 outputs for the board check")
    ap.add_argument("--check-images", type=int, default=8,
                    help="--mode test: calibration images used to compare INT8 with float (default 8)")
    ap.add_argument("--allow-bad", action="store_true",
                    help="--mode test: export even if the INT8 model fails the comparison with float")
    args = ap.parse_args()

    from pytorch_nndct.apis import torch_quantizer

    # calib.txt holds paths relative to the repository root
    images = [p if p.is_absolute() else REPO / p for p in map(Path, args.calib_list.read_text().split())]
    if not images:
        sys.exit(f"ERROR: {args.calib_list} is empty; run prepare_dataset.py first")

    model = build_model(args.weights, args.yolov5)
    # Trace with a real, preprocessed image (RGB in 0..1), not random noise, so
    # nothing in the quantiser can pick up a +-5 input range from the dummy.
    dummy = preprocess(images[0])
    kwargs = {"target": args.target} if args.target else {}
    quantizer = torch_quantizer(args.mode, model, (dummy,), output_dir=str(args.output),
                                device=torch.device("cpu"), **kwargs)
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
            ok = check_against_float(qmodel, build_model(args.weights, args.yolov5), images[:args.check_images])
            if not ok and not args.allow_bad:
                sys.exit("ERROR: the quantised model does not match the float model (see above). "
                         "Do not deploy it (compilation stops here). Use --allow-bad to continue anyway.")


def head_stats(outs) -> dict:
    """Objectness and box-logit statistics of the three raw head outputs (NCHW, 3 x (5 + nc) channels)."""
    obj_cells, sat, total, peak = 0, 0, 0, 0.0
    for o in outs:
        b, c, h, w = o.shape
        p = o.detach().float().view(b, 3, c // 3, h, w)
        obj_cells += int((torch.sigmoid(p[:, :, 4]) > 0.25).sum())
        sat += int((p[:, :, :4].abs() > 8).sum())
        total += p[:, :, :4].numel()
        peak = max(peak, float(o.abs().max()))
    return {"obj": obj_cells, "sat": sat / max(total, 1), "peak": peak}


def check_against_float(qmodel: nn.Module, fmodel: nn.Module, images: list) -> bool:
    """Compare the quantised (simulated INT8) model with the float model on a few real images.

    Catches a broken model before it reaches the board: float logits that are
    already huge (weights that do not match the activation, e.g. SiLU-trained
    weights run with LeakyReLU) or INT8 outputs that do not follow the float
    ones (calibration or quantisation failure).
    """
    print(f"\n=== float vs simulated INT8, {len(images)} calibration images ===")
    ok = True
    for path in images:
        x = preprocess(path)
        f_out, q_out = fmodel(x), qmodel(x)
        fs, qs = head_stats(f_out), head_stats(q_out)
        corr = [float(np.corrcoef(f.flatten().numpy(), q.detach().flatten().numpy())[0, 1])
                for f, q in zip(f_out, q_out)]
        print(f"{path.name}: float  |logit| max {fs['peak']:7.1f}, saturated box logits {100 * fs['sat']:5.1f} %, "
              f"objectness>0.25 cells {fs['obj']}")
        print(f"{'':{len(path.name)}}  int8   |logit| max {qs['peak']:7.1f}, saturated box logits {100 * qs['sat']:5.1f} %, "
              f"objectness>0.25 cells {qs['obj']}, correlation with float {', '.join(f'{c:.3f}' for c in corr)}")
        if fs["sat"] > 0.10 or fs["peak"] > 100:
            print("  FLOAT MODEL BROKEN: logits far too large; the weights do not match the network "
                  "(train with software/training/train.sh, LeakyReLU)")
            ok = False
        if min(corr) < 0.9:
            print("  INT8 MODEL BROKEN: quantised outputs do not follow the float model")
            ok = False
    print("float vs INT8 check:", "PASSED" if ok else "FAILED")
    return ok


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
