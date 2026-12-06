#!/usr/bin/env bash
# Quantise and compile the trained model for the KR260 B512 DPU, then place
# the result in models/aieb.xmodel (the previous model goes to models/archive/).
#
#   software/training/run_vitis_ai.sh              # auto: local Vitis AI if found, else Docker
#   VAI_MODE=native software/training/run_vitis_ai.sh
#   VAI_MODE=docker software/training/run_vitis_ai.sh
#
# Environment:
#   VAI_MODE             auto | native | docker   (default auto)
#   VITIS_AI_BASE_IMAGE  Docker base image (default xilinx/vitis-ai-pytorch-cpu:ubuntu2004-3.5.0.306)
#   ARCH_JSON            arch file for vai_c_xir (default software/training/arch.json; use
#                        hardware/build/overlay/arch.json for a rebuilt overlay)
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo="$(cd "$here/../.." && pwd)"
mode="${VAI_MODE:-auto}"
base="${VITIS_AI_BASE_IMAGE:-xilinx/vitis-ai-pytorch-cpu:ubuntu2004-3.5.0.306}"
image="aieb-vitis-ai:3.5"
export ARCH_JSON="${ARCH_JSON:-software/training/arch.json}"

[[ -f "$here/runs/aieb/weights/best_state_dict.pt" ]] || {
    echo "ERROR: run software/training/train.sh (or export_for_quantisation.py) first" >&2; exit 1; }
[[ -f "$repo/datasets/aieb/split/calib.txt" ]] || {
    echo "ERROR: run software/training/prepare_dataset.py first" >&2; exit 1; }

have_native() {
    command -v vai_c_xir >/dev/null 2>&1 && python -c "import pytorch_nndct" >/dev/null 2>&1
}

if [[ "$mode" == auto ]]; then
    if have_native; then mode=native; else mode=docker; fi
fi
echo ">> Vitis AI mode: $mode"
cd "$repo"

if [[ "$mode" == native ]]; then
    have_native || { echo "ERROR: vai_c_xir or pytorch_nndct not found; activate the vitis-ai-pytorch environment" >&2; exit 1; }
    ver="$(python -c "import pytorch_nndct; print(getattr(pytorch_nndct, '__version__', 'unknown'))")"
    echo ">> pytorch_nndct version: $ver"
    [[ "$ver" == 3.5* ]] || echo "WARNING: Vitis AI 3.5 is expected (the board runtime and arch.json are 3.5); found $ver" >&2
    missing="$(python - <<'PY'
import importlib.util
need = {"seaborn": "seaborn", "yaml": "pyyaml", "pandas": "pandas", "matplotlib": "matplotlib",
        "tqdm": "tqdm", "PIL": "pillow", "psutil": "psutil", "requests": "requests", "IPython": "ipython"}
print(" ".join(p for m, p in need.items() if importlib.util.find_spec(m) is None))
PY
)"
    if [[ -n "$missing" ]]; then
        echo "ERROR: YOLOv5 needs these packages in the Vitis AI environment: $missing" >&2
        echo "Install them without upgrading numpy or torch, for example:" >&2
        echo "  python -m pip install $missing \\" >&2
        echo "      \"numpy==\$(python -c 'import numpy; print(numpy.__version__)')\" \\" >&2
        echo "      \"torch==\$(python -c 'import torch; print(torch.__version__)')\"" >&2
        exit 1
    fi
    bash software/training/quantise_and_compile.sh
else
    command -v docker >/dev/null || { echo "ERROR: Docker not found (or set VAI_MODE=native)" >&2; exit 1; }
    docker build --build-arg BASE_IMAGE="$base" -t "$image" "$here/docker"
    docker run --rm -t \
        --user "$(id -u):$(id -g)" -e HOME=/tmp -e ARCH_JSON \
        -v "$repo":/workspace -w /workspace \
        "$image" bash -c "
            source /opt/vitis_ai/conda/etc/profile.d/conda.sh
            conda activate vitis-ai-pytorch
            bash software/training/quantise_and_compile.sh
        "
fi

if [[ -f "$repo/models/aieb.xmodel" ]]; then
    mkdir -p "$repo/models/archive"
    mv "$repo/models/aieb.xmodel" "$repo/models/archive/aieb_$(date +%Y%m%d_%H%M%S).xmodel"
fi
cp "$here/compiled/aieb.xmodel" "$repo/models/aieb.xmodel"
echo "New model: models/aieb.xmodel (previous one moved to models/archive/)"
