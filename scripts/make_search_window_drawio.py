#!/usr/bin/env python3
"""Generate paper/figures/search_window.drawio (Figure 3, one column): the
moving-window cable-colour search above each terminal screw of the socket rear.
Schematic: image distances are drawn at 0.6 canvas units per pixel."""
from drawio_common import GREY, Figure

f = Figure("search_window", 500, 380, font=14)
S = 0.6                 # canvas units per image pixel
BOX = 40                # screw bounding box (canvas units)
CY = 285                # screw centre
TOP = CY - BOX / 2      # top of the screw box
screws = [("ST-01", 120, "#8b4513", None, 150),
          ("ST-02", 235, "#1f5fbf", None, 150),
          ("ST-03", 370, "#2e8b3e", "#f2d600", 250)]

f.box("rear", 50, 240, 420, 120, "", GREY)
f.text("rear_t", 50, 336, 420, 22, "<b>Socket rear</b> (fixed rear view)")

for i, (name, cx, colour, stripe, limit_px) in enumerate(screws):
    # cable entering from above and ending at the terminal
    f.line(f"cab{i}", cx, 10, cx, CY, f"strokeWidth=9;strokeColor={colour};")
    if stripe:
        f.line(f"cab{i}s", cx, 10, cx, CY, f"strokeWidth=9;strokeColor={stripe};dashed=1;dashPattern=2 2;")
    # screw and its detection box
    f.shape(f"scr{i}", cx - 13, CY - 13, 26, 26,
            "ellipse;html=1;fillColor=#bfbfbf;strokeColor=#333333;strokeWidth=1.5;")
    f.line(f"slot{i}", cx - 8, CY, cx + 8, CY, "strokeColor=#333333;strokeWidth=2;")
    f.shape(f"bb{i}", cx - BOX / 2, TOP, BOX, BOX,
            "rounded=0;html=1;fillColor=none;strokeColor=#b85450;strokeWidth=1.5;")
    f.text(f"lab{i}", cx - 30, CY + 21, 60, 20, f"<b>{name}</b>", 13)
    # search windows, same size as the screw box, moved upwards
    for k, off in enumerate((32, 64)):
        st = ("rounded=0;html=1;fillColor=#ffffff;fillOpacity=35;strokeColor=#333333;"
              "dashed=1;strokeWidth=1.3;")
        f.shape(f"w{i}_{k}", cx - BOX / 2, TOP - off, BOX, BOX, st)
    # search limit and dimension arrow
    lim = TOP - limit_px * S
    f.line(f"lim{i}", cx - 28, lim, cx + 28, lim, "strokeColor=#333333;dashed=1;dashPattern=1 2;")
    f.line(f"dim{i}", cx + 34, TOP, cx + 34, lim,
           "strokeColor=#333333;strokeWidth=1;startArrow=block;startFill=1;endArrow=block;endFill=1;"
           "startSize=4;endSize=4;")
    f.text(f"dimt{i}", cx + 36, (TOP + lim) / 2 - 10, 60, 20, f"{limit_px} px", 13, align="left")

# legend
f.shape("lg_bb", 4, 12, 16, 16, "rounded=0;html=1;fillColor=none;strokeColor=#b85450;strokeWidth=1.5;")
f.text("lg_bbt", 24, 9, 80, 22, "screw box", 12, align="left")
f.shape("lg_w", 4, 38, 16, 16, "rounded=0;html=1;fillColor=none;strokeColor=#333333;dashed=1;strokeWidth=1.3;")
f.text("lg_wt", 24, 35, 80, 22, "search window", 12, align="left")

# annotation of the window motion (ST-01)
f.text("note", 0, 78, 92, 66, "window<br>moved up<br>5 px per step", 12, align="center")
f.line("note_a", 46, 190, 46, 150,
       "strokeColor=#333333;strokeWidth=1.3;endArrow=block;endFill=1;endSize=5;")
f.write()
