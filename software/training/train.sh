#!/usr/bin/env bash
# Train YOLOv5s (LeakyReLU, DPU-compatible) on the AIEB images.
#
#   source software/training/.venv/bin/activate
#   python software/training/prepare_dataset.py
#   software/training/train.sh                 # EPOCHS=150; GPU 0 if present (BATCH=16), else CPU (BATCH=8)
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo="$(cd "$here/../.." && pwd)"

EPOCHS="${EPOCHS:-150}"
if [[ -z "${DEVICE:-}" ]]; then
    if command -v nvidia-smi >/dev/null 2>&1 && nvidia-smi -L >/dev/null 2>&1; then DEVICE=0; else DEVICE=cpu; fi
fi                           # GPU index, or "cpu"
if [[ "$DEVICE" == cpu ]]; then BATCH="${BATCH:-8}"; else BATCH="${BATCH:-16}"; fi
WEIGHTS="${WEIGHTS:-yolov5s.pt}"   # COCO-pretrained start point (downloaded automatically)
# YOLOv5 data file: by default the one written by prepare_dataset.py; use
# DATA=datasets/aieb_640/data.yaml for the letterboxed copy (the earlier run's inputs).
DATA="${DATA:-datasets/aieb/split/aieb.yaml}"
[[ "$DATA" = /* ]] || DATA="$repo/$DATA"

[[ -f "$DATA" ]] || { echo "ERROR: $DATA not found; run software/training/prepare_dataset.py first" >&2; exit 1; }

if (( EPOCHS < 100 )); then
    echo "WARNING: EPOCHS=$EPOCHS. A usable model needs about 100-150 epochs (the SiLU run reached" >&2
    echo "         mAP@0.5 0.90 after 100); a run this short is only a pipeline test and will not detect." >&2
fi
if [[ "$DEVICE" == cpu ]]; then
    echo "NOTE: training on the CPU. On a laptop expect about 3-4 min per epoch (8-10 h for 150 epochs):" >&2
    echo "      run it overnight, e.g. nohup software/training/train.sh > train.log 2>&1 &" >&2
fi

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

best="$(python - "$here/runs/aieb/results.csv" <<'PY'
import csv, sys
rows = [{k.strip(): v for k, v in r.items()} for r in csv.DictReader(open(sys.argv[1]), skipinitialspace=True)]
print(max(float(r["metrics/mAP_0.5"]) for r in rows))
PY
)"
echo ">> best val mAP@0.5 = $best (the SiLU model reached 0.90)"
python "$here/export_for_quantisation.py" --weights "$here/runs/aieb/weights/best.pt"
if ! python -c "import sys; sys.exit(0 if $best >= 0.5 else 1)"; then
    echo "WARNING: mAP@0.5 $best is too low to deploy; run_vitis_ai.sh will refuse it (FORCE=1 overrides)." >&2
fi
