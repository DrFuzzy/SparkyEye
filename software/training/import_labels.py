#!/usr/bin/env python3
"""Import YOLO-format labels from an annotation tool export into datasets/aieb/labels/.

Annotation tools number the classes in their own order (Label Studio, for
example, sorts them alphabetically), which rarely matches models/classes.txt.
This script reads the export's own class list and renumbers every label by
class *name*, so the IDs always match models/classes.txt.

    python software/training/import_labels.py --export ~/Downloads/project-1-yolo

The export folder must contain the label .txt files (directly or in a
datasets/aieb/labels/ subfolder) and the tool's class list: classes.txt (Label Studio,
labelImg) or obj.names (CVAT "YOLO 1.1"). Use --names to point at it if it
has another name.
"""
import argparse
import shutil
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
CLASS_LIST_NAMES = ("classes.txt", "obj.names")


def read_names(path: Path) -> list:
    return [line.strip() for line in path.read_text().splitlines() if line.strip()]


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--export", type=Path, required=True, help="folder exported by the annotation tool")
    ap.add_argument("--names", type=Path, default=None, help="the export's class list (default: found automatically)")
    ap.add_argument("--classes", type=Path, default=REPO / "models/classes.txt")
    ap.add_argument("--labels", type=Path, default=REPO / "datasets/aieb/labels")
    ap.add_argument("--images", type=Path, default=REPO / "datasets/aieb/images")
    args = ap.parse_args()

    names_file = args.names
    if names_file is None:
        found = [p for n in CLASS_LIST_NAMES for p in args.export.rglob(n)]
        if not found:
            sys.exit(f"ERROR: no {' or '.join(CLASS_LIST_NAMES)} in {args.export}; pass --names")
        names_file = found[0]
    src_names = read_names(names_file)
    dst_names = read_names(args.classes)

    unknown = [n for n in src_names if n not in dst_names]
    if unknown:
        sys.exit(f"ERROR: export classes not in {args.classes}: {unknown}\n"
                 "Rename them in the annotation tool to match exactly (snake_case).")
    remap = {i: dst_names.index(n) for i, n in enumerate(src_names)}

    label_dir = args.export / "labels" if (args.export / "labels").is_dir() else args.export
    label_files = sorted(p for p in label_dir.glob("*.txt") if p.name not in CLASS_LIST_NAMES)
    if not label_files:
        sys.exit(f"ERROR: no label .txt files in {label_dir}")

    image_stems = {p.stem for p in args.images.iterdir()}
    args.labels.mkdir(parents=True, exist_ok=True)
    written, skipped = 0, []
    for src in label_files:
        # some tools prefix file names (e.g. Label Studio "1a2b3c4d-aieb_000001.txt")
        stem = src.stem if src.stem in image_stems else src.stem.split("-", 1)[-1]
        if stem not in image_stems:
            skipped.append(src.name)
            continue
        lines = []
        for line in src.read_text().splitlines():
            parts = line.split()
            if not parts:
                continue
            parts[0] = str(remap[int(parts[0])])
            lines.append(" ".join(parts))
        dst = args.labels / f"{stem}.txt"
        if dst.exists():
            backup = args.labels / "replaced"
            backup.mkdir(exist_ok=True)
            shutil.copy2(dst, backup / dst.name)
        dst.write_text("\n".join(lines) + ("\n" if lines else ""))
        written += 1

    print(f"class list: {names_file}")
    for i, n in enumerate(src_names):
        print(f"  {i:2d} -> {remap[i]:2d}  {n}")
    print(f"\nimported {written} label files into {args.labels}")
    if skipped:
        print(f"skipped {len(skipped)} files with no matching image, e.g. {skipped[:3]}")


if __name__ == "__main__":
    main()
