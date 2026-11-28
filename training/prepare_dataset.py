#!/usr/bin/env python3
"""Validate YOLO labels and build the train/val/calibration split.

Expects the YOLO layout used by this repository:

    images/aieb_000001.jpg
    labels/aieb_000001.txt   <- one "class cx cy w h" line per object,
                                coordinates normalised to 0..1

An image with an *empty* label file is kept as a background image. An image
with *no* label file is treated as not yet annotated and is left out.

Writes dataset/train.txt, dataset/val.txt, dataset/calib.txt and
dataset/aieb.yaml (the YOLOv5 data file).
"""
import argparse
import random
import sys
from collections import Counter
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
IMAGE_SUFFIXES = {".jpg", ".jpeg", ".png", ".bmp"}


def rel_to_repo(path: Path) -> str:
    try:
        return str(path.resolve().relative_to(REPO))
    except ValueError:
        return str(path.resolve())


def read_classes(path: Path) -> list[str]:
    names = [line.strip() for line in path.read_text().splitlines() if line.strip()]
    if not names:
        sys.exit(f"ERROR: no class names in {path}")
    return names


def check_label(path: Path, nc: int) -> tuple[list[int], list[str]]:
    """Return (class ids, problems) for one YOLO label file."""
    ids, problems = [], []
    for n, line in enumerate(path.read_text().splitlines(), 1):
        if not line.strip():
            continue
        parts = line.split()
        if len(parts) != 5:
            problems.append(f"{path.name}:{n}: expected 5 values, got {len(parts)}")
            continue
        try:
            cls = int(parts[0])
            box = [float(v) for v in parts[1:]]
        except ValueError:
            problems.append(f"{path.name}:{n}: non-numeric value")
            continue
        if not 0 <= cls < nc:
            problems.append(f"{path.name}:{n}: class {cls} outside 0..{nc - 1}")
        if not all(0.0 <= v <= 1.0 for v in box):
            problems.append(f"{path.name}:{n}: coordinates not normalised to 0..1")
        ids.append(cls)
    return ids, problems


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--images", type=Path, default=REPO / "images")
    ap.add_argument("--labels", type=Path, default=REPO / "labels")
    ap.add_argument("--classes", type=Path, default=REPO / "models" / "classes.txt")
    ap.add_argument("--out", type=Path, default=REPO / "dataset")
    ap.add_argument("--val-fraction", type=float, default=0.15)
    ap.add_argument("--calib-count", type=int, default=200,
                    help="images used for quantisation calibration (taken from the training set)")
    ap.add_argument("--seed", type=int, default=0)
    args = ap.parse_args()

    names = read_classes(args.classes)
    images = sorted(p for p in args.images.iterdir() if p.suffix.lower() in IMAGE_SUFFIXES)
    if not images:
        sys.exit(f"ERROR: no images in {args.images}")

    labelled, unlabelled, problems = [], [], []
    counts: Counter[int] = Counter()
    for img in images:
        lbl = args.labels / (img.stem + ".txt")
        if not lbl.exists():
            unlabelled.append(img)
            continue
        ids, issues = check_label(lbl, len(names))
        problems += issues
        counts.update(ids)
        labelled.append(img)

    print(f"images: {len(images)}  labelled: {len(labelled)}  unlabelled (skipped): {len(unlabelled)}")
    if problems:
        print("\nLabel problems:")
        print("\n".join(f"  {p}" for p in problems[:50]))
        if len(problems) > 50:
            print(f"  ... and {len(problems) - 50} more")
        sys.exit("ERROR: fix the label problems above and run again")
    if not labelled:
        sys.exit(
            "ERROR: no label files found in labels/.\n"
            "Annotate the images first (e.g. Label Studio, CVAT or labelImg) and export\n"
            "in YOLO format, one labels/<image name>.txt per image, using the class\n"
            f"order in {args.classes}."
        )

    print("\nObjects per class:")
    for i, name in enumerate(names):
        flag = "  <- no examples" if counts[i] == 0 else ""
        print(f"  {i:2d} {name:<22} {counts[i]:5d}{flag}")

    if len(labelled) < 10:
        sys.exit(f"ERROR: only {len(labelled)} labelled images; label more before training")

    rng = random.Random(args.seed)
    shuffled = labelled[:]
    rng.shuffle(shuffled)
    n_val = max(1, round(len(shuffled) * args.val_fraction))
    val, train = sorted(shuffled[:n_val]), sorted(shuffled[n_val:])
    calib = sorted(rng.sample(train, min(args.calib_count, len(train))))

    args.out.mkdir(parents=True, exist_ok=True)
    # train/val: absolute paths (read by YOLOv5 on this machine)
    for name, items in (("train", train), ("val", val)):
        (args.out / f"{name}.txt").write_text("".join(f"{p.resolve()}\n" for p in items))
    # calib: paths relative to the repository, so they also resolve inside the
    # Vitis AI container, where the repository is mounted at /workspace
    (args.out / "calib.txt").write_text("".join(f"{rel_to_repo(p)}\n" for p in calib))

    yaml_lines = [
        "# Generated by training/prepare_dataset.py",
        f"path: {args.out.resolve()}",
        "train: train.txt",
        "val: val.txt",
        f"nc: {len(names)}",
        "names:",
        *[f"  {i}: {n}" for i, n in enumerate(names)],
    ]
    (args.out / "aieb.yaml").write_text("\n".join(yaml_lines) + "\n")
    print(f"\ntrain: {len(train)}  val: {len(val)}  calib: {len(calib)}  -> {args.out}")


if __name__ == "__main__":
    main()
