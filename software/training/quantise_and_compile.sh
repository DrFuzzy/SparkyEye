#!/usr/bin/env bash
# Quantise and compile inside a Vitis AI 3.5 PyTorch environment (the
# vitis-ai-pytorch conda env, natively or in the Docker image). Normally
# called by run_vitis_ai.sh; run from the repository root.
set -euo pipefail
arch="${ARCH_JSON:-software/training/arch_b4096.json}"

python software/training/quantise.py --mode calib
python software/training/quantise.py --mode test
vai_c_xir -x software/training/quantize_result/DetectionModel_int.xmodel \
          -a "$arch" -o software/training/compiled -n aieb
