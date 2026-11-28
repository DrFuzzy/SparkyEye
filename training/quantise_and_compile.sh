#!/usr/bin/env bash
# Quantise and compile inside a Vitis AI 3.5 PyTorch environment (the
# vitis-ai-pytorch conda env, natively or in the Docker image). Normally
# called by run_vitis_ai.sh; run from the repository root.
set -euo pipefail
arch="${ARCH_JSON:-training/arch.json}"

python training/quantise.py --mode calib
python training/quantise.py --mode test
vai_c_xir -x training/quantize_result/DetectionModel_int.xmodel \
          -a "$arch" -o training/compiled -n aieb
