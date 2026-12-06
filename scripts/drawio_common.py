"""Shared helpers for the paper's draw.io figures: boxes, text, edges and output.

Each make_*_drawio.py script writes paper/figures/<name>.drawio. The .drawio files
open in draw.io and can be edited there directly, or the scripts can be edited and
re-run. Export a figure for the paper with

    drawio -x -f pdf --crop -o paper/figures/<name>.pdf paper/figures/<name>.drawio

(`make figures` in paper/ does this for every .drawio file.)

Canvas sizes are chosen so that the fonts print at about 7-8 pt: about 1000 px wide
for a full-width (figure*) figure and about 500 px for a single-column figure.
"""
from pathlib import Path
from xml.sax.saxutils import escape

# Colour roles, used consistently across all figures.
PS = "fillColor=#dae8fc;strokeColor=#6c8ebf;"       # Arm processing system / software
PSD = "fillColor=#ffffff;strokeColor=#6c8ebf;"      # PS container
PL = "fillColor=#d5e8d4;strokeColor=#82b366;"       # programmable logic / DPU
PLD = "fillColor=#ffffff;strokeColor=#82b366;"      # PL container
MEM = "fillColor=#ffe6cc;strokeColor=#d79b00;"      # memory, model files
KB = "fillColor=#fff2cc;strokeColor=#d6b656;"       # knowledge, configuration
OUT = "fillColor=#f8cecc;strokeColor=#b85450;"      # decisions, outputs
DEV = "fillColor=#e1d5e7;strokeColor=#9673a6;"      # sensors, host-PC tools
GREY = "fillColor=#f5f5f5;strokeColor=#999999;fontColor=#333333;"
WHITE = "fillColor=#ffffff;strokeColor=#666666;"
NONE = "fillColor=none;strokeColor=none;"
BASE = "rounded=1;whiteSpace=wrap;html=1;arcSize=8;fontFamily=Helvetica;"


def q(text):
    return escape(text, {'"': "&quot;"})


class Figure:
    def __init__(self, name, width, height, font=14):
        self.name, self.width, self.height, self.font = name, width, height, font
        self.cells = []

    def box(self, cid, x, y, w, h, text, style, size=None, bold=False, align="center", valign="middle",
            extra=""):
        size = size or self.font
        st = (BASE + style + f"fontSize={size};align={align};verticalAlign={valign};" +
              ("fontStyle=1;" if bold else "") + extra)
        self.cells.append(f'<mxCell id="{cid}" value="{q(text)}" style="{st}" vertex="1" parent="1">'
                          f'<mxGeometry x="{x}" y="{y}" width="{w}" height="{h}" as="geometry"/></mxCell>')

    def text(self, cid, x, y, w, h, text, size=None, align="center", extra=""):
        self.box(cid, x, y, w, h, text, NONE, size, align=align, extra=extra)

    def shape(self, cid, x, y, w, h, style, text=""):
        """A raw draw.io shape with its own complete style (lines, ellipses...)."""
        self.cells.append(f'<mxCell id="{cid}" value="{q(text)}" style="{style}" vertex="1" parent="1">'
                          f'<mxGeometry x="{x}" y="{y}" width="{w}" height="{h}" as="geometry"/></mxCell>')

    def edge(self, cid, src, dst, text="", style="", exit=None, entry=None, points=(), size=None):
        size = size or self.font - 2
        st = (f"edgeStyle=orthogonalEdgeStyle;rounded=0;html=1;fontSize={size};fontFamily=Helvetica;"
              "endArrow=block;endFill=1;endSize=5;strokeWidth=1.3;labelBackgroundColor=#ffffff;"
              "jumpStyle=arc;jumpSize=8;" + style)
        if exit:
            st += f"exitX={exit[0]};exitY={exit[1]};exitDx=0;exitDy=0;"
        if entry:
            st += f"entryX={entry[0]};entryY={entry[1]};entryDx=0;entryDy=0;"
        pts = "".join(f'<mxPoint x="{x}" y="{y}"/>' for x, y in points)
        geo = ('<mxGeometry relative="1" as="geometry">' +
               (f'<Array as="points">{pts}</Array>' if pts else "") + "</mxGeometry>")
        self.cells.append(f'<mxCell id="{cid}" value="{q(text)}" style="{st}" edge="1" parent="1" '
                          f'source="{src}" target="{dst}">{geo}</mxCell>')

    def line(self, cid, x1, y1, x2, y2, style=""):
        """A free line (not attached to boxes), e.g. a cable or a dimension arrow."""
        st = "html=1;endArrow=none;strokeWidth=1.3;" + style
        self.cells.append(f'<mxCell id="{cid}" value="" style="{st}" edge="1" parent="1">'
                          f'<mxGeometry relative="1" as="geometry">'
                          f'<mxPoint x="{x1}" y="{y1}" as="sourcePoint"/>'
                          f'<mxPoint x="{x2}" y="{y2}" as="targetPoint"/></mxGeometry></mxCell>')

    def write(self):
        xml = (f'<mxfile host="generated"><diagram name="{self.name}" id="{self.name}">'
               f'<mxGraphModel dx="{self.width}" dy="{self.height}" grid="1" gridSize="10" guides="1" '
               f'page="1" pageScale="1" pageWidth="{self.width}" pageHeight="{self.height}" math="0" '
               f'shadow="0"><root><mxCell id="0"/><mxCell id="1" parent="0"/>' + "".join(self.cells) +
               "</root></mxGraphModel></diagram></mxfile>\n")
        out = Path(__file__).resolve().parents[1] / "paper" / "figures" / f"{self.name}.drawio"
        out.write_text(xml)
        print(out)
        return out
