#!/usr/bin/env bash
# Create the training environment: YOLOv5 v7.0 + a Python virtual environment.
# Run on the training machine (a CUDA GPU is strongly recommended).
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
YOLOV5_TAG="v7.0"   # same YOLOv5 release as the original aieb.xmodel (DetectionModel)

if [[ ! -d "$here/yolov5" ]]; then
    git clone --depth 1 --branch "$YOLOV5_TAG" https://github.com/ultralytics/yolov5.git "$here/yolov5"
fi

# Compatibility with newer PyTorch (torch.load weights_only) and Pillow 10
# (ImageFont.getsize removed); applied once, skipped if already applied.
patch="$here/patches/yolov5_v7.0_compat.patch"
if git -C "$here/yolov5" apply --check "$patch" 2>/dev/null; then
    git -C "$here/yolov5" apply "$patch"
    echo "Applied $(basename "$patch")"
fi

python3 -m venv "$here/.venv"
# shellcheck disable=SC1091
source "$here/.venv/bin/activate"
python -m pip install --upgrade pip
python -m pip install -r "$here/requirements.txt"

echo "Environment ready. Activate it with: source software/training/.venv/bin/activate"
