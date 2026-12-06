#!/usr/bin/env python3
"""Run the AIEB YOLOv5 model on the KR260 DPU over a folder of images.

Run on the KR260 as root inside the PYNQ virtual environment:

    sudo su
    source /etc/profile.d/pynq_venv.sh
    cd /root/jupyter_notebooks/aieb
    python3 aieb_detect_images.py --images images --output results

Each image is letterboxed to the model input size (640 x 640), so the
1280 x 720 photographs can be used as they are. Annotated copies are written
to --output; --save-labels also writes YOLO-format label files, which are a
useful starting point when annotating new training images.
"""
import argparse
import json
import time
from pathlib import Path

import cv2
import numpy as np

DEFAULT_ANCHORS = [[10, 13, 16, 30, 33, 23], [30, 61, 62, 45, 59, 119], [116, 90, 156, 198, 373, 326]]
DEFAULT_STRIDES = [8, 16, 32]
IMAGE_SUFFIXES = {".jpg", ".jpeg", ".png", ".bmp"}


# ------------------------------------------------------------------ helpers --
def letterbox(img, size, colour=114):
    """Resize keeping the aspect ratio and pad to size x size (as in training)."""
    h, w = img.shape[:2]
    r = min(size / h, size / w)
    nw, nh = round(w * r), round(h * r)
    img = cv2.resize(img, (nw, nh), interpolation=cv2.INTER_LINEAR)
    dw, dh = (size - nw) / 2, (size - nh) / 2
    top, bottom = round(dh - 0.1), round(dh + 0.1)
    left, right = round(dw - 0.1), round(dw + 0.1)
    img = cv2.copyMakeBorder(img, top, bottom, left, right, cv2.BORDER_CONSTANT, value=(colour,) * 3)
    return img, r, (left, top)


def sigmoid(x):
    return 1.0 / (1.0 + np.exp(-x))


def decode(outputs, anchors, strides, nc, conf_thres):
    """Decode raw YOLOv5 head outputs (NHWC, float) into boxes on the 640 grid."""
    all_boxes, all_scores, all_classes = [], [], []
    for out, anc, stride in zip(outputs, anchors, strides):
        _, h, w, _ = out.shape
        na = len(anc) // 2
        p = sigmoid(out.reshape(h, w, na, 5 + nc).astype(np.float32))
        gy, gx = np.meshgrid(np.arange(h), np.arange(w), indexing="ij")
        grid = np.stack((gx, gy), axis=-1)[:, :, None, :]
        xy = (p[..., 0:2] * 2.0 - 0.5 + grid) * stride
        wh = (p[..., 2:4] * 2.0) ** 2 * np.asarray(anc, np.float32).reshape(1, 1, na, 2)
        conf = p[..., 4:5] * p[..., 5:]
        cls = conf.argmax(-1)
        score = conf.max(-1)
        keep = score > conf_thres
        xy, wh = xy[keep], wh[keep]
        all_boxes.append(np.concatenate((xy - wh / 2, xy + wh / 2), axis=-1))
        all_scores.append(score[keep])
        all_classes.append(cls[keep])
    return np.concatenate(all_boxes), np.concatenate(all_scores), np.concatenate(all_classes)


def nms(boxes, scores, classes, iou_thres, max_det=300):
    """Class-aware non-maximum suppression (boxes are x1, y1, x2, y2)."""
    if len(boxes) == 0:
        return np.empty(0, dtype=int)
    b = boxes + classes[:, None] * 4096.0  # separate classes so they never suppress each other
    x1, y1, x2, y2 = b.T
    areas = (x2 - x1) * (y2 - y1)
    order = scores.argsort()[::-1]
    keep = []
    while order.size and len(keep) < max_det:
        i = order[0]
        keep.append(i)
        xx1 = np.maximum(x1[i], x1[order[1:]])
        yy1 = np.maximum(y1[i], y1[order[1:]])
        xx2 = np.minimum(x2[i], x2[order[1:]])
        yy2 = np.minimum(y2[i], y2[order[1:]])
        inter = np.clip(xx2 - xx1, 0, None) * np.clip(yy2 - yy1, 0, None)
        iou = inter / (areas[i] + areas[order[1:]] - inter + 1e-9)
        order = order[1:][iou <= iou_thres]
    return np.asarray(keep, dtype=int)


def colour_for(cls):
    rng = np.random.default_rng(cls * 7919)
    return tuple(int(c) for c in rng.integers(64, 256, 3))


# --------------------------------------------------------------------- DPU --
class AiebDpu:
    def __init__(self, overlay_path, model_path):
        from pynq_dpu import DpuOverlay  # only available on the board

        self.overlay = DpuOverlay(str(overlay_path))
        self.overlay.load_model(str(model_path))
        self.runner = self.overlay.runner

        in_t = self.runner.get_input_tensors()[0]
        out_ts = self.runner.get_output_tensors()
        self.in_shape = tuple(in_t.dims)               # (1, 640, 640, 3)
        self.in_scale = 2.0 ** in_t.get_attr("fix_point")
        self.in_dtype = np.int8 if "int" in str(in_t.dtype) else np.float32
        self.out_shapes = [tuple(t.dims) for t in out_ts]
        self.out_scales = [2.0 ** -t.get_attr("fix_point") for t in out_ts]
        self.out_dtypes = [np.int8 if "int" in str(t.dtype) else np.float32 for t in out_ts]
        # largest feature map first -> stride 8, 16, 32
        self.order = sorted(range(len(out_ts)), key=lambda i: -self.out_shapes[i][1])

    @property
    def input_size(self):
        return self.in_shape[1]

    def run(self, rgb):
        x = rgb.astype(np.float32) / 255.0
        if self.in_dtype == np.int8:
            x = np.clip(np.round(x * self.in_scale), -128, 127)
        inputs = [np.ascontiguousarray(x.reshape(self.in_shape), dtype=self.in_dtype)]
        outputs = [np.empty(s, dtype=d, order="C") for s, d in zip(self.out_shapes, self.out_dtypes)]
        job = self.runner.execute_async(inputs, outputs)
        self.runner.wait(job)
        return [outputs[i].astype(np.float32) * (self.out_scales[i] if self.out_dtypes[i] == np.int8 else 1.0)
                for i in self.order]


# -------------------------------------------------------------------- main --
def main():
    here = Path(__file__).resolve().parent
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--images", type=Path, default=here / "images")
    ap.add_argument("--output", type=Path, default=here / "results")
    ap.add_argument("--overlay", type=Path, default=here / "dpu.bit")
    ap.add_argument("--model", type=Path, default=here / "aieb.xmodel")
    ap.add_argument("--classes", type=Path, default=here / "classes.txt")
    ap.add_argument("--meta", type=Path, default=here / "aieb_meta.json",
                    help="anchors written by software/training/export_for_quantisation.py (optional)")
    ap.add_argument("--conf", type=float, default=0.25)
    ap.add_argument("--iou", type=float, default=0.45)
    ap.add_argument("--save-labels", action="store_true", help="also write YOLO-format .txt labels")
    args = ap.parse_args()

    names = [n.strip() for n in args.classes.read_text().splitlines() if n.strip()]
    anchors, strides = DEFAULT_ANCHORS, DEFAULT_STRIDES
    if args.meta.exists():
        meta = json.loads(args.meta.read_text())
        anchors, strides = meta["anchors"], meta["strides"]
        print(f"anchors from {args.meta}")

    images = sorted(p for p in args.images.iterdir() if p.suffix.lower() in IMAGE_SUFFIXES)
    if not images:
        raise SystemExit(f"no images found in {args.images}")

    dpu = AiebDpu(args.overlay, args.model)
    size = dpu.input_size
    channels = dpu.out_shapes[dpu.order[0]][-1]
    if channels != len(anchors[0]) // 2 * (5 + len(names)):
        raise SystemExit(f"model has {channels} output channels, which does not match "
                         f"{len(names)} classes in {args.classes}")

    args.output.mkdir(parents=True, exist_ok=True)
    if args.save_labels:
        (args.output / "labels").mkdir(exist_ok=True)

    total_dpu = 0.0
    for path in images:
        bgr = cv2.imread(str(path))
        if bgr is None:
            print(f"skipping unreadable {path.name}")
            continue
        h0, w0 = bgr.shape[:2]
        padded, r, (pad_x, pad_y) = letterbox(bgr, size)
        rgb = cv2.cvtColor(padded, cv2.COLOR_BGR2RGB)

        t0 = time.perf_counter()
        outputs = dpu.run(rgb)
        total_dpu += time.perf_counter() - t0

        boxes, scores, classes = decode(outputs, anchors, strides, len(names), args.conf)
        keep = nms(boxes, scores, classes, args.iou)
        boxes, scores, classes = boxes[keep], scores[keep], classes[keep]

        # undo the letterbox: back to original image pixels
        boxes[:, [0, 2]] = np.clip((boxes[:, [0, 2]] - pad_x) / r, 0, w0)
        boxes[:, [1, 3]] = np.clip((boxes[:, [1, 3]] - pad_y) / r, 0, h0)

        label_lines = []
        for (x1, y1, x2, y2), s, c in zip(boxes, scores, classes):
            col = colour_for(int(c))
            cv2.rectangle(bgr, (int(x1), int(y1)), (int(x2), int(y2)), col, 2)
            cv2.putText(bgr, f"{names[c]} {s:.2f}", (int(x1), max(int(y1) - 6, 12)),
                        cv2.FONT_HERSHEY_SIMPLEX, 0.6, col, 2)
            label_lines.append(f"{c} {(x1 + x2) / 2 / w0:.6f} {(y1 + y2) / 2 / h0:.6f} "
                               f"{(x2 - x1) / w0:.6f} {(y2 - y1) / h0:.6f}")
        cv2.imwrite(str(args.output / path.name), bgr)
        if args.save_labels:
            (args.output / "labels" / f"{path.stem}.txt").write_text("\n".join(label_lines) + ("\n" if label_lines else ""))

        found = ", ".join(f"{names[c]} {s:.2f}" for s, c in zip(scores, classes)) or "nothing"
        print(f"{path.name}: {found}")

    n = len(images)
    print(f"\n{n} images, mean DPU time {1000 * total_dpu / n:.1f} ms, results in {args.output}")


if __name__ == "__main__":
    main()
