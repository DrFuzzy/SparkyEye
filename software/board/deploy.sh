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
#
# DPU selects the overlay:
#   b4096 (default)  the DPU-PYNQ KR260 overlay installed with pynq_dpu on the board;
#                    no overlay is copied, and any old dpu.bit/.hwh/.xclbin in the
#                    target folder is removed so the script falls back to it.
#                    The model must be compiled with DPU=b4096 (run_vitis_ai.sh default).
#   b512             hardware/overlay (its DSP clock is wrong, see
#                    experiments/results/dpu_clock_2026_12_22), or OVERLAY_DIR=<rebuilt overlay>
set -euo pipefail

host="${1:?usage: software/board/deploy.sh <kr260-ip> [user]}"
user="${2:-ubuntu}"
repo="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
dest="/root/jupyter_notebooks/aieb"
stage="aieb_deploy"
split="${SPLIT:-all}"
dpu="${DPU:-b4096}"
overlay_dir="${OVERLAY_DIR:-$repo/hardware/overlay}"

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

# The model must be compiled for the DPU it will run on.
model_target="$(grep -a -o -m1 'DPUCZDX8G_ISA[0-9]_B[0-9]*_[0-9]*' "$repo/models/aieb.xmodel" | head -n1 || true)"
echo ">> DPU: $dpu, model compiled for: ${model_target:-unknown}"
case "$dpu" in
    b4096) want=B4096 ;;
    b512)  want=B512 ;;
    *) echo "ERROR: DPU must be b4096 or b512 (got '$dpu')" >&2; exit 1 ;;
esac
if [[ -n "$model_target" && "$model_target" != *"_${want}_"* ]]; then
    echo "ERROR: models/aieb.xmodel is compiled for $model_target, not $want. Recompile with" >&2
    echo "       DPU=$dpu software/training/run_vitis_ai.sh, or deploy with the matching DPU=." >&2
    [[ "${FORCE:-0}" == 1 ]] || exit 1
fi

files=(
    "$repo/models/aieb.xmodel" "$repo/models/classes.txt"
    "$repo/software/board/aieb_detect_images.py"
)
if [[ "$dpu" == b512 ]]; then
    files+=("$overlay_dir/dpu.bit" "$overlay_dir/dpu.hwh" "$overlay_dir/dpu.xclbin")
    if [[ "$(md5sum < "$overlay_dir/dpu.bit" | cut -d' ' -f1)" == 316132b7a6132d97d4cdc8c7dca2e327 ]]; then
        echo "WARNING: $overlay_dir/dpu.bit is the B512 overlay whose DPU DSP clock is 400 MHz instead of" >&2
        echo "         600 MHz; the DPU returns garbage with it. Use DPU=b4096 or a rebuilt overlay." >&2
    fi
fi
[[ -f "$repo/models/aieb_meta.json" ]] && files+=("$repo/models/aieb_meta.json")
[[ -f "$repo/models/aieb_reference.npz" ]] && files+=("$repo/models/aieb_reference.npz")

ssh "$user@$host" "rm -rf ~/$stage && mkdir -p ~/$stage/images"
scp "${files[@]}" "$user@$host:~/$stage/"
scp "${images[@]}" "$user@$host:~/$stage/images/"
clean="$dest/images"
[[ "$dpu" == b4096 ]] && clean="$clean $dest/dpu.bit $dest/dpu.hwh $dest/dpu.xclbin"
ssh -t "$user@$host" "sudo mkdir -p $dest && sudo rm -rf $clean && sudo cp -r ~/$stage/. $dest/ && rm -rf ~/$stage"

echo "Deployed to $host:$dest (${#images[@]} images, split: $split, DPU: $dpu)"
