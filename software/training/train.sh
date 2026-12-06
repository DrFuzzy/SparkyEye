#!/usr/bin/env bash
# Train YOLOv5s (LeakyReLU, DPU-compatible) on the AIEB images.
#
#   source software/training/.venv/bin/activate
#   python software/training/prepare_dataset.py
#   software/training/train.sh                 # EPOCHS=150 BATCH=16 DEVICE=0 by default
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo="$(cd "$here/../.." && pwd)"

EPOCHS="${EPOCHS:-150}"
BATCH="${BATCH:-16}"
DEVICE="${DEVICE:-0}"        # GPU index, or "cpu"
WEIGHTS="${WEIGHTS:-yolov5s.pt}"   # COCO-pretrained start point (downloaded automatically)
# YOLOv5 data file: by default the one written by prepare_dataset.py; use
# DATA=datasets/aieb_640/data.yaml for the letterboxed copy (the earlier run's inputs).
DATA="${DATA:-datasets/aieb/split/aieb.yaml}"
[[ "$DATA" = /* ]] || DATA="$repo/$DATA"

[[ -f "$DATA" ]] || { echo "ERROR: $DATA not found; run software/training/prepare_dataset.py first" >&2; exit 1; }

cd "$here/yolov5"
python train.py \
    --img 640 \
    --batch-size "$BATCH" \
    --epochs "$EPOCHS" \
    --data "$DATA" \
    --cfg "$here/models/yolov5s_aieb.yaml" \
    --weights "$WEIGHTS" \
    --hyp data/hyps/hyp.scratch-low.yaml \
    --device "$DEVICE" \
    --project "$here/runs" \
    --name aieb \
    --exist-ok

python "$here/export_for_quantisation.py" --weights "$here/runs/aieb/weights/best.pt"
