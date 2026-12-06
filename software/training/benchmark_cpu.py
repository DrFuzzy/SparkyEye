"""CPU latency benchmark of the FP32 YOLOv5 model (pre-processing, inference, NMS).

Run in the training environment (software/training/setup_env.sh), from any folder:

    python software/training/benchmark_cpu.py            # validation split, 4 threads
    python software/training/benchmark_cpu.py --images datasets/aieb/splits/val.txt   # 1280 x 720 originals

By default the 68 validation images of datasets/aieb_640 (already letterboxed to
640 x 640, as in the recorded result) are used; with the 1280 x 720 originals the
pre-processing time includes the resize.

Results are written to experiments/results/aieb_cpu_latency_<host>/ by default.
The recorded results in experiments/results/aieb_cpu_latency/ were measured on a
laptop CPU, not on the KR260.
"""
import argparse
import csv
import socket
import statistics
import sys
import time
from pathlib import Path

import cv2
import numpy as np
import torch

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "software/training/yolov5"))  # YOLOv5 v7.0 from setup_env.sh

from models.experimental import attempt_load  # noqa: E402
from utils.augmentations import letterbox  # noqa: E402
from utils.general import non_max_suppression, scale_boxes  # noqa: E402


def timed_preprocess(frame, image_size, stride, device):
    start = time.perf_counter()

    image = letterbox(
        frame, new_shape=image_size, auto=False, stride=stride
    )[0]
    image = cv2.cvtColor(image, cv2.COLOR_BGR2RGB)
    image = image.transpose((2, 0, 1))
    image = np.ascontiguousarray(image)

    tensor = torch.from_numpy(image).to(device)
    tensor = tensor.float() / 255.0
    tensor = tensor.unsqueeze(0)

    elapsed_ms = (time.perf_counter() - start) * 1000
    return tensor, elapsed_ms


def timed_inference(model, tensor):
    start = time.perf_counter()

    with torch.inference_mode():
        prediction = model(tensor)[0]

    elapsed_ms = (time.perf_counter() - start) * 1000
    return prediction, elapsed_ms


def timed_postprocess(prediction, frame_shape, conf, iou):
    start = time.perf_counter()

    detections = non_max_suppression(
        prediction,
        conf_thres=conf,
        iou_thres=iou,
        classes=None,
        agnostic=False
    )

    for det in detections:
        if len(det):
            scale_boxes(
                (640, 640), det[:, :4], frame_shape
            )

    elapsed_ms = (time.perf_counter() - start) * 1000
    return detections, elapsed_ms


def report(name, values):
    values = np.asarray(values, dtype=float)
    print(
        f"{name:<25} "
        f"mean={np.mean(values):8.2f} ms  "
        f"median={np.median(values):8.2f} ms  "
        f"p95={np.percentile(values, 95):8.2f} ms"
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--weights", default=str(REPO / "models/aieb_fp32.pt"))
    parser.add_argument(
        "--images",
        default=str(REPO / "datasets/aieb_640/images/val"),
        help="folder of images, or a split list of repository-relative paths"
    )
    parser.add_argument(
        "--output",
        default=str(REPO / f"experiments/results/aieb_cpu_latency_{socket.gethostname()}")
    )
    parser.add_argument("--threads", type=int, default=4)
    parser.add_argument("--imgsz", type=int, default=640)
    parser.add_argument("--conf", type=float, default=0.25)
    parser.add_argument("--iou", type=float, default=0.45)
    parser.add_argument("--warmup", type=int, default=10)
    args = parser.parse_args()

    torch.set_num_threads(args.threads)
    device = torch.device("cpu")

    weights = Path(args.weights)
    image_dir = Path(args.images)
    if not image_dir.is_absolute() and not image_dir.exists():
        image_dir = REPO / image_dir
    output_dir = Path(args.output)
    output_dir.mkdir(parents=True, exist_ok=True)

    if image_dir.is_file():
        image_paths = [REPO / line.strip() for line in image_dir.read_text().splitlines() if line.strip()]
    else:
        image_paths = sorted(
            p for p in image_dir.iterdir()
            if p.suffix.lower() in (".jpg", ".jpeg", ".png", ".bmp")
        )

    if not image_paths:
        raise RuntimeError(f"No images found in {image_dir}")

    print("Loading model on CPU...")
    model = attempt_load(str(weights), device=device)
    model.eval()
    stride = int(model.stride.max())

    print(f"Model: {weights}")
    print(f"Images: {len(image_paths)}")
    print(f"Image size: {args.imgsz}")
    print(f"CPU threads: {torch.get_num_threads()}")
    print(f"Warm-up passes: {args.warmup}")

    first_frame = cv2.imread(str(image_paths[0]))
    if first_frame is None:
        raise RuntimeError(f"Cannot read image: {image_paths[0]}")

    # Warm-up: excluded from all reported measurements.
    warm_tensor, _ = timed_preprocess(
        first_frame, args.imgsz, stride, device
    )
    for _ in range(args.warmup):
        warm_prediction, _ = timed_inference(model, warm_tensor)
        timed_postprocess(
            warm_prediction, first_frame.shape[:2], args.conf, args.iou
        )

    records = []

    print("\nBenchmarking validation images...")
    for index, path in enumerate(image_paths, start=1):
        frame = cv2.imread(str(path))
        if frame is None:
            print(f"Skipping unreadable image: {path}")
            continue

        tensor, preprocess_ms = timed_preprocess(
            frame, args.imgsz, stride, device
        )

        prediction, inference_ms = timed_inference(model, tensor)

        _, postprocess_ms = timed_postprocess(
            prediction, frame.shape[:2], args.conf, args.iou
        )

        total_ms = preprocess_ms + inference_ms + postprocess_ms

        records.append({
            "image": path.name,
            "preprocess_ms": preprocess_ms,
            "inference_ms": inference_ms,
            "postprocess_nms_ms": postprocess_ms,
            "pipeline_total_ms": total_ms,
        })

        print(f"Processed {index}/{len(image_paths)}: {path.name}")

    if not records:
        raise RuntimeError("No images were successfully benchmarked.")

    csv_path = output_dir / "cpu_latency_per_image.csv"
    with csv_path.open("w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=records[0].keys())
        writer.writeheader()
        writer.writerows(records)

    preprocess = [r["preprocess_ms"] for r in records]
    inference = [r["inference_ms"] for r in records]
    postprocess = [r["postprocess_nms_ms"] for r in records]
    totals = [r["pipeline_total_ms"] for r in records]

    summary_path = output_dir / "cpu_latency_summary.txt"
    with summary_path.open("w") as f:
        f.write("CPU YOLOv5 latency benchmark\n")
        f.write(f"Model: {weights}\n")
        f.write(f"Images: {len(records)} from {image_dir}\n")
        f.write(f"Input image size: {first_frame.shape[1]} x {first_frame.shape[0]}\n")
        f.write(f"Host: {socket.gethostname()}\n")
        f.write(f"Image size: {args.imgsz}\n")
        f.write("Device: CPU\n")
        f.write(f"CPU threads: {torch.get_num_threads()}\n")
        f.write(f"Confidence threshold: {args.conf}\n")
        f.write(f"IoU threshold: {args.iou}\n\n")

        for name, values in [
            ("Pre-processing", preprocess),
            ("YOLOv5 inference", inference),
            ("Post-processing / NMS", postprocess),
            ("Pipeline total", totals),
        ]:
            f.write(
                f"{name}: mean={np.mean(values):.2f} ms, "
                f"median={np.median(values):.2f} ms, "
                f"p95={np.percentile(values, 95):.2f} ms\n"
            )

        f.write(
            f"\nMean pipeline throughput: "
            f"{1000 / np.mean(totals):.2f} FPS\n"
        )

        f.write(
            "\nNote: Offline image benchmark. Excludes ROS transport, "
            "cv_bridge conversion, RGB-D fusion, and the inspection and "
            "reasoning nodes. "
            + ("Input images are already letterboxed to the model size.\n"
               if first_frame.shape[:2] == (args.imgsz, args.imgsz) else
               "Pre-processing includes letterboxing the input images to the model size.\n")
        )

    print("\n===== CPU LATENCY RESULTS =====")
    report("Pre-processing", preprocess)
    report("YOLOv5 inference", inference)
    report("Post-processing / NMS", postprocess)
    report("Pipeline total", totals)
    print(f"\nMean pipeline throughput: {1000 / np.mean(totals):.2f} FPS")
    print(f"\nResults saved in: {output_dir}")
    print(f"CSV: {csv_path}")
    print(f"Summary: {summary_path}")


if __name__ == "__main__":
    main()
