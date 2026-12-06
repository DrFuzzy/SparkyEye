#!/usr/bin/env python3
"""Convert a YOLOv5 checkpoint into a portable state_dict plus metadata.

YOLOv5 checkpoints pickle whole Python objects, which do not load reliably
in the older PyTorch inside the Vitis AI 3.5 container. This script saves
only the model YAML and tensors, which quantise.py rebuilds there.

It also writes models/aieb_meta.json with the trained anchors (AutoAnchor
may change them during training), which the KR260 detection script reads.
"""
import argparse
import json
import sys
from pathlib import Path

import torch

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--weights", type=Path, default=HERE / "runs/aieb/weights/best.pt")
    ap.add_argument("--yolov5", type=Path, default=HERE / "yolov5")
    ap.add_argument("--out", type=Path, default=None, help="default: <weights dir>/best_state_dict.pt")
    ap.add_argument("--meta", type=Path, default=REPO / "models/aieb_meta.json")
    args = ap.parse_args()

    sys.path.insert(0, str(args.yolov5))
    ckpt = torch.load(args.weights, map_location="cpu", weights_only=False)
    model = (ckpt.get("ema") or ckpt["model"]).float().eval()

    out = args.out or args.weights.with_name("best_state_dict.pt")
    torch.save({"yaml": model.yaml, "state_dict": model.state_dict()}, out)

    detect = model.model[-1]
    strides = detect.stride.tolist()
    anchors_px = (detect.anchors * detect.stride.view(-1, 1, 1)).reshape(detect.nl, -1).tolist()
    names = model.names if isinstance(model.names, list) else [model.names[i] for i in sorted(model.names)]
    meta = {
        "input_size": 640,
        "strides": [int(s) for s in strides],
        "anchors": [[round(v, 3) for v in row] for row in anchors_px],
        "names": names,
    }
    args.meta.write_text(json.dumps(meta, indent=2) + "\n")
    print(f"state_dict -> {out}\nmetadata   -> {args.meta}")


if __name__ == "__main__":
    main()
