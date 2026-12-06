"""Inspect a YOLOv5 checkpoint (activations, anchors) and write a copy with SiLU replaced by LeakyReLU(26/256), the substitution made in the compiled DPU model.

Usage: python scripts/swap_activation.py <yolov5 v7.0 dir> <best.pt> <out.pt>
See experiments/results/silu_vs_leakyrelu_2026_12_06/README.md."""
import sys
from collections import Counter

y5, src, dst = sys.argv[1:4]
sys.path.insert(0, y5)
import torch  # noqa: E402
import torch.nn as nn  # noqa: E402

ckpt = torch.load(src, map_location="cpu", weights_only=False)
model = (ckpt.get("ema") or ckpt["model"]).float()
print("activation modules:", Counter(type(m).__name__ for m in model.modules()
                                      if isinstance(m, (nn.SiLU, nn.LeakyReLU, nn.ReLU, nn.Hardswish))))
det = model.model[-1]
anchors_px = (det.anchors * det.stride.view(-1, 1, 1)).round().int().tolist()
print("strides:", det.stride.int().tolist())
print("anchors (pixels) stored in the model:", anchors_px)
print("default YOLOv5s anchors:            ", [[[10, 13], [16, 30], [33, 23]], [[30, 61], [62, 45], [59, 119]],
                                                [[116, 90], [156, 198], [373, 326]]])

n = 0
for parent in model.modules():
    for name, child in parent.named_children():
        if isinstance(child, nn.SiLU):
            setattr(parent, name, nn.LeakyReLU(0.1015625, inplace=True))
            n += 1
print(f"replaced {n} SiLU modules with LeakyReLU(0.1015625)")
torch.save({"model": model.half(), "ema": None}, dst)
print("wrote", dst)
