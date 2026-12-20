#!/usr/bin/env bash
# Copy the overlay, model, classes, detection script and test images to the
# KR260, into /root/jupyter_notebooks/aieb (kept separate from pynq-dpu so the
# default DPU-PYNQ overlay there is not overwritten).
#
#   software/board/deploy.sh <kr260-ip> [user]       # user defaults to ubuntu
#   SPLIT=test software/board/deploy.sh <kr260-ip>   # only the test-split images
#
# SPLIT selects the images copied to images/ on the board: all (default, the 339
# photographs of datasets/aieb), or train, val or test (datasets/aieb/splits/).
# The board's images/ folder is replaced, so it holds only the selected images.
set -euo pipefail

host="${1:?usage: software/board/deploy.sh <kr260-ip> [user]}"
user="${2:-ubuntu}"
repo="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
dest="/root/jupyter_notebooks/aieb"
stage="aieb_deploy"
split="${SPLIT:-all}"

case "$split" in
    all) images=("$repo"/datasets/aieb/images/*.jpg) ;;
    train|val|test)
        list="$repo/datasets/aieb/splits/$split.txt"
        mapfile -t images < <(sed "s|^|$repo/|" "$list") ;;
    *) echo "ERROR: SPLIT must be all, train, val or test (got '$split')" >&2; exit 1 ;;
esac
for img in "${images[@]}"; do [[ -f "$img" ]] || { echo "ERROR: missing $img" >&2; exit 1; }; done
echo ">> ${#images[@]} images ($split)"

# MD5 of models known not to work (see KNOWN_BAD_MODELS in aieb_detect_images.py)
if [[ "$(md5sum < "$repo/models/aieb.xmodel" | cut -d' ' -f1)" == 39d4b9c8db3dfd9f6e7f3631a689c28b ]]; then
    echo "WARNING: models/aieb.xmodel is still the original model (SiLU weights run with LeakyReLU);" >&2
    echo "         it cannot detect correctly. Retrain (software/training/train.sh) and requantise" >&2
    echo "         (software/training/run_vitis_ai.sh) first; deploying it anyway." >&2
fi

files=(
    "$repo/hardware/overlay/dpu.bit" "$repo/hardware/overlay/dpu.hwh" "$repo/hardware/overlay/dpu.xclbin"
    "$repo/models/aieb.xmodel" "$repo/models/classes.txt"
    "$repo/software/board/aieb_detect_images.py"
)
[[ -f "$repo/models/aieb_meta.json" ]] && files+=("$repo/models/aieb_meta.json")
[[ -f "$repo/models/aieb_reference.npz" ]] && files+=("$repo/models/aieb_reference.npz")

ssh "$user@$host" "rm -rf ~/$stage && mkdir -p ~/$stage/images"
scp "${files[@]}" "$user@$host:~/$stage/"
scp "${images[@]}" "$user@$host:~/$stage/images/"
ssh -t "$user@$host" "sudo mkdir -p $dest && sudo rm -rf $dest/images && sudo cp -r ~/$stage/. $dest/ && rm -rf ~/$stage"

echo "Deployed to $host:$dest (${#images[@]} images, split: $split)"
