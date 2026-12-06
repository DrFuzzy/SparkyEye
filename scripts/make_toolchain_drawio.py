#!/usr/bin/env python3
"""Generate paper/figures/toolchain.drawio (Figure 2, one column): from photographs
to a detector running on the KR260 DPU. The steps are the repository's scripts
(software/training/, hardware/vivado/, hardware/vitis/, software/board/)."""
from drawio_common import DEV, MEM, PL, PS, Figure

f = Figure("toolchain", 520, 520, font=15)
B = "<b>{}</b><br>{}".format
X, W, H, STEP = 10, 320, 56, 74

steps = [
    ("img", MEM, "Photographs", "339 images, 1280 × 720"),
    ("lab", DEV, "Annotation", "YOLO format, 15 classes"),
    ("spl", DEV, "Dataset preparation", "train 237 / val 68 / test 34, 200 calibration"),
    ("trn", DEV, "Training: YOLOv5s v7.0", "LeakyReLU, COCO-pretrained, 640 × 640"),
    ("ptq", DEV, "Post-training quantisation", "INT8, Vitis AI 3.5"),
    ("cmp", DEV, "Compilation (vai_c_xir)", "aieb.xmodel for the B512 DPU"),
    ("dep", PS, "Deployment on the KR260", "PYNQ-DPU / VART, ROS 2 nodes"),
]
for i, (cid, style, title, sub) in enumerate(steps):
    f.box(cid, X, 10 + i * STEP, W, H, B(title, sub), style)
for (a, _, _, _), (b, _, _, _) in zip(steps, steps[1:]):
    f.edge(f"e_{a}_{b}", a, b, "", "strokeColor=#333333;", exit=(0.5, 1), entry=(0.5, 0))

# hardware branch (Vivado / Vitis), right column
HX, HW = 360, 150
f.box("xsa", HX, 10 + 3 * STEP, HW, H, B("Platform (XSA)", "Vivado"), PL)
f.box("ovl", HX, 10 + 4 * STEP + 18, HW, H + 20, B("DPU overlay", "v++ link:<br>dpu.bit/.hwh/.xclbin"), PL)
f.edge("e_xsa_ovl", "xsa", "ovl", "", "strokeColor=#82b366;", exit=(0.5, 1), entry=(0.5, 0))
f.edge("e_ovl_cmp", "ovl", "cmp", "arch.json", "strokeColor=#82b366;", exit=(0.25, 1), entry=(1, 0.5),
       points=[(HX + HW * 0.25, 10 + 5 * STEP + H / 2)])
f.edge("e_ovl_dep", "ovl", "dep", "bitstream", "strokeColor=#82b366;", exit=(0.75, 1), entry=(1, 0.5),
       points=[(HX + HW * 0.75, 10 + 6 * STEP + H / 2)])
f.write()
