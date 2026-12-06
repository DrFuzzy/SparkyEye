#!/usr/bin/env python3
"""Generate paper/figures/system_architecture.drawio (Figure 1, full width): the AIEB
inspection pipeline on the Kria KR260, partitioned between the programmable logic
(DPU) and the Arm processing system (ROS 2 nodes)."""
from drawio_common import DEV, GREY, KB, MEM, OUT, PL, PLD, PS, PSD, WHITE, Figure

f = Figure("system_architecture", 1000, 480, font=14)
B = "<b>{}</b><br>{}".format

# ---------------- containers ----------------
f.box("kr260", 150, 10, 840, 460, "", WHITE, extra="dashed=1;")
f.text("kr260_t", 160, 12, 700, 24, "<b>AMD Kria KR260</b> (Zynq UltraScale+ MPSoC, K26 SOM)", align="left")
f.box("pl", 165, 40, 470, 100, "Programmable logic (PL)", PLD, 13, True, align="left", valign="top",
      extra="spacingLeft=8;")
f.box("ddr", 655, 40, 320, 100, B("DDR4, 4 GB, shared by PS and PL",
                                  "compiled model (aieb.xmodel, INT8),<br>input image and output tensors"), MEM)
f.box("ps", 165, 155, 810, 300,
      "Processing system (PS): 4 × Arm Cortex-A53 · Ubuntu 22.04 · ROS 2 Humble", PSD, 13, True,
      align="left", valign="top", extra="spacingLeft=8;")

# ---------------- PL ----------------
f.box("dpu", 180, 68, 300, 60, B("DPUCZDX8G, B512", "YOLOv5s, INT8 · 300 MHz (DSP 600 MHz)"), PL)
f.text("pl_note", 488, 68, 140, 60, "Vitis AI 3.5 runtime<br>(VART, XRT)", 12)

# ---------------- PS, row 1: detection ----------------
Y1, Y2, H = 195, 295, 62
f.box("pre", 180, Y1, 135, H, B("Pre-processing", "letterbox to<br>640 × 640"), PS)
f.box("post", 345, Y1, 135, H, B("Post-processing", "anchor decoding,<br>NMS"), PS)
f.box("cls", 510, Y1, 135, H, B("Class manager", "validated<br>2D detections"), PS)
f.box("fus", 675, Y1, 135, H, B("Spatial fusion", "pixel + depth<br>→ 3D points"), PS)
f.box("qty", 840, Y1, 120, H, B("Quantity<br>validator", "1 socket, 3 screws"), PS)

# ---------------- PS, row 2: inspection and reasoning ----------------
f.box("out", 180, Y2, 135, H, B("Findings", "PASS / FAIL /<br>INCONCLUSIVE"), OUT)
f.box("rea", 345, Y2, 135, H, B("Reasoning<br>engine", "rule evaluation"), PS)
f.box("col", 510, Y2, 135, H, B("Cable-colour<br>inspector", "moving window, HSV"), PS)
f.box("geo", 840, Y2, 120, H, B("Geometry<br>validator", "terminal distances"), PS)
f.box("kb", 345, 380, 135, 44, B("Knowledge base", "terminal → colour"), KB)

# ---------------- camera ----------------
f.box("cam", 10, Y1, 120, 110, B("Intel RealSense<br>D435i", "RGB-D camera<br>(USB 3)"), DEV)

# ---------------- edges ----------------
data = "strokeColor=#333333;"
f.edge("e_cam_pre", "cam", "pre", "RGB", data, exit=(1, 0.28), entry=(0, 0.5))
f.edge("e_pre_dpu", "pre", "dpu", "", data, exit=(0.5, 0), entry=(round((247.5 - 180) / 300, 3), 1))
f.edge("e_dpu_post", "dpu", "post", "", data, exit=(round((412.5 - 180) / 300, 3), 1), entry=(0.5, 0))
f.edge("e_post_cls", "post", "cls", "", data)
f.edge("e_cls_fus", "cls", "fus", "", data)
f.edge("e_fus_qty", "fus", "qty", "", data)
f.edge("e_qty_geo", "qty", "geo", "", data, exit=(0.5, 1), entry=(0.5, 0))
f.edge("e_cam_fus", "cam", "fus", "depth", data, exit=(1, 0.66), entry=(0.5, 1), points=[(742.5, 268)])
f.edge("e_cam_col", "cam", "col", "RGB", data, exit=(1, 0.81), entry=(0.26, 0), points=[(545, 284)])
f.edge("e_cls_col", "cls", "col", "", data, exit=(0.67, 1), entry=(0.67, 0))
f.edge("e_col_rea", "col", "rea", "", data, exit=(0, 0.5), entry=(1, 0.5))
f.edge("e_kb_rea", "kb", "rea", "", "strokeColor=#d6b656;", exit=(0.5, 0), entry=(0.5, 1))
f.edge("e_rea_out", "rea", "out", "", data, exit=(0, 0.5), entry=(1, 0.5))
f.edge("e_geo_out", "geo", "out", "quantity and geometry status", "dashed=1;strokeColor=#666666;",
       exit=(0.5, 1), entry=(0.5, 1), points=[(900, 438), (247.5, 438)])
f.write()
