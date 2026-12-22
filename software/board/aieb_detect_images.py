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
# Models known not to work, by MD5 of the .xmodel file.
KNOWN_BAD_MODELS = {
    "39d4b9c8db3dfd9f6e7f3631a689c28b":
        "the original models/aieb.xmodel (28 Nov 2026): SiLU-trained weights run with LeakyReLU, "
        "input calibrated to +-8 instead of 0..1. Its outputs are noise "
        "(experiments/results/silu_vs_leakyrelu_2026_12_06, int8_saturation_2026_12_20). "
        "Retrain with software/training/train.sh and requantise with run_vitis_ai.sh.",
}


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
    return 1.0 / (1.0 + np.exp(-np.clip(x, -80.0, 80.0)))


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


# ----------------------------------------------------------------- overlay --
# Overlays known not to work, by MD5 of the .bit file.
KNOWN_BAD_OVERLAYS = {
    "316132b7a6132d97d4cdc8c7dca2e327":
        "the B512 overlay in hardware/overlay (Nov 2026): its DPU DSP clock ap_clk_2 is 400 MHz "
        "instead of 2 x 300 = 600 MHz, so the DPU computes garbage "
        "(experiments/results/dpu_clock_2026_12_22). Use the DPU-PYNQ overlay (--overlay bundled) "
        "with a model compiled for B4096, or rebuild the overlay (hardware/vitis/build_overlay.sh).",
}


def resolve_overlay(arg, here):
    """'bundled' (or no dpu.bit next to the script) -> the overlay shipped with pynq_dpu for this board."""
    if arg == "bundled" or (arg == "auto" and not (here / "dpu.bit").exists()):
        import pynq_dpu
        return Path(pynq_dpu.__file__).resolve().parent / "dpu.bit"
    return here / "dpu.bit" if arg == "auto" else Path(arg)


def check_overlay(bit):
    """Print the overlay's MD5 and DPU clocks; warn if ap_clk_2 is not 2 x aclk (from the .hwh next to it)."""
    import hashlib
    import re
    digest = hashlib.md5(bit.read_bytes()).hexdigest()
    print(f"overlay {bit} (MD5 {digest})")
    if digest in KNOWN_BAD_OVERLAYS:
        print(f"WARNING: this overlay cannot compute correctly: {KNOWN_BAD_OVERLAYS[digest]}")
    hwh = bit.with_suffix(".hwh")
    if not hwh.exists():
        return
    text = hwh.read_text(errors="ignore")
    for mod in re.finditer(r'<MODULE [^>]*MODTYPE="DPUCZDX8G"[^>]*>(.*?)</MODULE>', text, re.S):
        clocks = {}
        for port in re.finditer(r"<PORT ([^>]*)>", mod.group(1)):
            attrs = dict(re.findall(r'(\w+)="([^"]*)"', port.group(1)))
            if attrs.get("NAME") in ("aclk", "ap_clk_2") and attrs.get("CLKFREQUENCY"):
                clocks[attrs["NAME"]] = float(attrs["CLKFREQUENCY"]) / 1e6
        if len(clocks) == 2:
            ratio = clocks["ap_clk_2"] / clocks["aclk"]
            print(f"DPU clocks: aclk {clocks['aclk']:.0f} MHz, ap_clk_2 {clocks['ap_clk_2']:.0f} MHz")
            if abs(ratio - 2.0) > 0.01:
                print(f"WARNING: ap_clk_2 must be exactly 2 x aclk (DSP double data rate); here it is "
                      f"{ratio:.2f} x.\n         The DPU will return garbage. Use another overlay.")


# --------------------------------------------------------------------- DPU --
SATURATION_LOGIT = 8.0   # sigmoid(8) = 0.9997: a logit beyond this prints as a score of 1.00


def saturation(outputs):
    """Fraction of box logits (x, y, w, h: channels 0-3 of each anchor) beyond +-SATURATION_LOGIT.

    A trained YOLOv5 head gives moderate box logits (sigmoid well inside 0..1).
    If most of them are saturated, the DPU outputs were not dequantised
    correctly (raw INT8 values used as logits, or scaled by 2^+fix_point
    instead of 2^-fix_point): every score becomes 1.00 and every box is
    0 or 4 x anchor in size. Objectness is left out: for background cells
    it is legitimately very negative.
    """
    sat = total = 0
    for out in outputs:
        h, w, c = out.shape[1:]
        p = out.reshape(h, w, 3, c // 3)[..., :4]
        sat += int(np.count_nonzero(np.abs(p) > SATURATION_LOGIT))
        total += p.size
    return sat / max(total, 1)


def describe(outputs, names=("stride 8", "stride 16", "stride 32")):
    for name, out in zip(names, outputs):
        h, w, c = out.shape[1:]
        p = out.reshape(h, w, 3, c // 3)
        obj = 1.0 / (1.0 + np.exp(-np.clip(p[..., 4], -80, 80)))
        print(f"  {name:9s} {tuple(out.shape)}  logits min {out.min():8.3f} max {out.max():8.3f} "
              f"mean {out.mean():7.3f} std {out.std():6.3f} | objectness > 0.25: {int((obj > 0.25).sum())}")
    print(f"  saturated box logits (|x| > {SATURATION_LOGIT:g}): {100 * saturation(outputs):.1f} %")


class AiebDpu:
    """DPU runner wrapper.

    io="int8" (default): int8 buffers, the input is scaled by 2^fix_point and
    the outputs by 2^-fix_point here, explicitly, as in the Vitis AI 3.5 VART
    samples. This does not depend on whether the Python VART binding converts
    float buffers, which differs between runtime builds.
    io="float": float32 buffers, as in the DPU-PYNQ notebooks; the runtime is
    trusted to convert. Only for comparison (see --diagnose).
    """

    def __init__(self, overlay_path, model_path, io="int8"):
        from pynq_dpu import DpuOverlay  # only available on the board

        self.overlay = DpuOverlay(str(overlay_path))
        self.overlay.load_model(str(model_path))
        self.runner = self.overlay.runner
        self.io = io

        in_t = self.runner.get_input_tensors()[0]
        out_ts = self.runner.get_output_tensors()
        self.in_name, self.out_names = in_t.name, [t.name for t in out_ts]
        self.in_tensor_dtype = str(in_t.dtype)
        self.out_tensor_dtypes = [str(t.dtype) for t in out_ts]
        self.in_shape = tuple(in_t.dims)               # (1, 640, 640, 3)
        self.in_fix = in_t.get_attr("fix_point")
        self.out_fix = [t.get_attr("fix_point") for t in out_ts]
        self.out_shapes = [tuple(t.dims) for t in out_ts]
        # largest feature map first -> stride 8, 16, 32
        self.order = sorted(range(len(out_ts)), key=lambda i: -self.out_shapes[i][1])

    @property
    def input_size(self):
        return self.in_shape[1]

    def print_tensors(self):
        print(f"input  {self.in_name}: {self.in_shape} {self.in_tensor_dtype} fix_point={self.in_fix} "
              f"(value = int8 * {2.0 ** -self.in_fix:g})")
        for i in self.order:
            print(f"output {self.out_names[i]}: {self.out_shapes[i]} {self.out_tensor_dtypes[i]} "
                  f"fix_point={self.out_fix[i]} (logit = int8 * {2.0 ** -self.out_fix[i]:g})")
        print(f"buffers: {self.io}")
        if self.in_fix < 5:
            print(f"WARNING: input fix_point {self.in_fix} means the quantiser calibrated the input to "
                  f"+-{128 * 2.0 ** -self.in_fix:g},\n         but this script feeds RGB in 0..1 (fix_point 6 or 7 "
                  f"expected). The model was not calibrated\n         with real images preprocessed like this; "
                  f"requantise with software/training/quantise.py.")
        if min(self.out_fix) < 0:
            print(f"WARNING: output fix_point {min(self.out_fix)} means head logits calibrated to "
                  f"+-{128 * 2.0 ** -min(self.out_fix):g};\n         a trained YOLOv5 head stays within about "
                  f"+-20 (fix_point 2 or more). The model or its calibration is broken.")

    def run(self, rgb, io=None):
        """rgb: HxWx3 uint8 image already letterboxed. Returns float logits, stride 8, 16, 32."""
        io = io or self.io
        x = rgb.astype(np.float32) / 255.0
        if io == "int8":
            inputs = [np.ascontiguousarray(
                np.clip(np.round(x * 2.0 ** self.in_fix), -128, 127).reshape(self.in_shape), dtype=np.int8)]
            outputs = [np.empty(s, dtype=np.int8, order="C") for s in self.out_shapes]
        else:
            inputs = [np.ascontiguousarray(x.reshape(self.in_shape), dtype=np.float32)]
            outputs = [np.empty(s, dtype=np.float32, order="C") for s in self.out_shapes]
        job = self.runner.execute_async(inputs, outputs)
        self.runner.wait(job)
        if io == "int8":
            return [outputs[i].astype(np.float32) * 2.0 ** -self.out_fix[i] for i in self.order]
        return [outputs[i] for i in self.order]


def diagnose(dpu, rgb, out_dir, reference=None):
    """Run one image with both buffer types, print statistics and save the raw logits."""
    print("\n=== INT8 diagnosis ===")
    results = {}
    for io in ("int8", "float"):
        print(f"\n[{io} buffers]")
        try:
            results[io] = dpu.run(rgb, io=io)
            describe(results[io])
        except Exception as exc:  # a runtime may reject one buffer type
            print(f"  failed: {exc}")
    if "int8" in results:
        again = dpu.run(rgb, io="int8")
        diff = max(float(np.abs(a - b).max()) for a, b in zip(results["int8"], again))
        print(f"\n[determinism] same image twice with int8 buffers: max |diff| {diff:.4f}")
        if diff > 0:
            print("  NOT DETERMINISTIC: the DPU gives different results for the same input. This is a hardware\n"
                  "  problem (overlay clocks, timing or memory), not the model. Check the DPU clocks above.")
    if "int8" in results and "float" in results:
        for k, (a, b) in enumerate(zip(results["int8"], results["float"])):
            print(f"  int8 vs float buffers, output {k}: max |diff| {np.abs(a - b).max():.4f}")
    if reference is not None:
        ref = np.load(reference)
        print(f"\n[compared with the quantiser's simulated INT8 outputs, {reference}]")
        print(f"  reference image: {ref['image']}")
        for io, outs in results.items():
            for k, out in enumerate(outs):
                r = ref[f"out{k}"]
                if r.shape != out.shape:
                    print(f"  {io} output {k}: shape {out.shape} != reference {r.shape}")
                    continue
                corr = np.corrcoef(r.ravel(), out.ravel())[0, 1]
                print(f"  {io} output {k}: max |diff| {np.abs(r - out).max():.4f}, correlation {corr:.4f}")
    out_dir.mkdir(parents=True, exist_ok=True)
    raw = out_dir / "diagnose_raw.npz"
    np.savez_compressed(raw, **{f"{io}_out{k}": o for io, outs in results.items() for k, o in enumerate(outs)},
                        in_fix=dpu.in_fix, out_fix=np.asarray([dpu.out_fix[i] for i in dpu.order]))
    print(f"\nraw logits saved to {raw}")
    print("Healthy: saturated logits well below 10 %, a few hundred cells with objectness > 0.25 at most,\n"
          "and (with --reference) correlation close to 1. Send this output and the .npz back if not.")


# -------------------------------------------------------------------- main --
def main():
    here = Path(__file__).resolve().parent
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--images", type=Path, default=here / "images")
    ap.add_argument("--output", type=Path, default=here / "results")
    ap.add_argument("--overlay", default="auto",
                    help="dpu.bit to load; 'bundled' = the DPU-PYNQ overlay of the pynq_dpu package "
                         "(B4096); default: dpu.bit next to this script if present, else bundled")
    ap.add_argument("--model", type=Path, default=here / "aieb.xmodel")
    ap.add_argument("--classes", type=Path, default=here / "classes.txt")
    ap.add_argument("--meta", type=Path, default=here / "aieb_meta.json",
                    help="anchors written by software/training/export_for_quantisation.py (optional)")
    ap.add_argument("--conf", type=float, default=0.25)
    ap.add_argument("--iou", type=float, default=0.45)
    ap.add_argument("--save-labels", action="store_true", help="also write YOLO-format .txt labels")
    ap.add_argument("--io", choices=("int8", "float"), default="int8",
                    help="DPU buffer type: int8 with explicit fix_point scaling (default) or float32")
    ap.add_argument("--diagnose", action="store_true",
                    help="check the INT8 input/output scaling on the first image (or --reference's image) and exit")
    ap.add_argument("--reference", type=Path, default=here / "aieb_reference.npz",
                    help="simulated INT8 outputs written by software/training/quantise.py --mode test (optional)")
    args = ap.parse_args()

    names = [n.strip() for n in args.classes.read_text().splitlines() if n.strip()]
    anchors, strides = DEFAULT_ANCHORS, DEFAULT_STRIDES
    if args.meta.exists():
        meta = json.loads(args.meta.read_text())
        anchors, strides = meta["anchors"], meta["strides"]
        print(f"anchors from {args.meta}")

    import hashlib
    digest = hashlib.md5(args.model.read_bytes()).hexdigest()
    print(f"model {args.model} (MD5 {digest})")
    if digest in KNOWN_BAD_MODELS:
        print(f"WARNING: this model cannot detect correctly: {KNOWN_BAD_MODELS[digest]}")

    images = sorted(p for p in args.images.iterdir() if p.suffix.lower() in IMAGE_SUFFIXES)
    if not images:
        raise SystemExit(f"no images found in {args.images}")

    overlay = resolve_overlay(args.overlay, here)
    check_overlay(overlay)
    dpu = AiebDpu(overlay, args.model, io=args.io)
    dpu.print_tensors()
    size = dpu.input_size
    channels = dpu.out_shapes[dpu.order[0]][-1]
    if channels != len(anchors[0]) // 2 * (5 + len(names)):
        raise SystemExit(f"model has {channels} output channels, which does not match "
                         f"{len(names)} classes in {args.classes}")

    if args.diagnose:
        reference = args.reference if args.reference.exists() else None
        path = images[0]
        if reference is not None:
            ref_name = str(np.load(reference)["image"])
            match = [p for p in images if p.name == Path(ref_name).name]
            if match:
                path = match[0]
            else:
                print(f"reference image {ref_name} is not in {args.images}; not comparing with the reference")
                reference = None
        print(f"diagnosis image: {path}")
        padded, _, _ = letterbox(cv2.imread(str(path)), size)
        diagnose(dpu, cv2.cvtColor(padded, cv2.COLOR_BGR2RGB), args.output, reference)
        return

    args.output.mkdir(parents=True, exist_ok=True)
    if args.save_labels:
        (args.output / "labels").mkdir(exist_ok=True)

    total_dpu = 0.0
    warned = False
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
        sat = saturation(outputs)
        if sat > 0.10 and not warned:
            warned = True
            print(f"WARNING: {100 * sat:.0f} % of the box logits are saturated. The DPU outputs\n"
                  f"         are not being dequantised correctly; run with --diagnose and send the output.")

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
