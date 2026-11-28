#!/usr/bin/env bash
# Copy the overlay, model, classes, detection script and test images to the
# KR260, into /root/jupyter_notebooks/aieb (kept separate from pynq-dpu so the
# default DPU-PYNQ overlay there is not overwritten).
#
#   kr260/deploy.sh <kr260-ip> [user]       # user defaults to ubuntu
set -euo pipefail

host="${1:?usage: kr260/deploy.sh <kr260-ip> [user]}"
user="${2:-ubuntu}"
repo="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
dest="/root/jupyter_notebooks/aieb"
stage="aieb_deploy"

files=(
    "$repo/overlay/dpu.bit" "$repo/overlay/dpu.hwh" "$repo/overlay/dpu.xclbin"
    "$repo/models/aieb.xmodel" "$repo/models/classes.txt"
    "$repo/kr260/aieb_detect_images.py"
)
[[ -f "$repo/models/aieb_meta.json" ]] && files+=("$repo/models/aieb_meta.json")

ssh "$user@$host" "rm -rf ~/$stage && mkdir -p ~/$stage"
scp "${files[@]}" "$user@$host:~/$stage/"
scp -r "$repo/images" "$user@$host:~/$stage/"
ssh -t "$user@$host" "sudo mkdir -p $dest && sudo cp -r ~/$stage/. $dest/ && rm -rf ~/$stage"

echo "Deployed to $host:$dest"
