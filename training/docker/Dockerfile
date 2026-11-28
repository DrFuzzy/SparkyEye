# Vitis AI 3.5 PyTorch (CPU) image plus the extra packages YOLOv5 v7.0 imports.
# numpy and torch are pinned to the versions already in the image so the
# Vitis AI quantiser keeps working.
ARG BASE_IMAGE=xilinx/vitis-ai-pytorch-cpu:ubuntu2004-3.5.0.306
FROM ${BASE_IMAGE}
USER root
SHELL ["/bin/bash", "-c"]
RUN source /opt/vitis_ai/conda/etc/profile.d/conda.sh \
 && conda activate vitis-ai-pytorch \
 && python -c "import numpy, torch; print(f'numpy=={numpy.__version__}\ntorch=={torch.__version__}')" > /tmp/pins.txt \
 && python -m pip install --no-cache-dir -c /tmp/pins.txt \
        seaborn pandas pyyaml requests matplotlib tqdm pillow psutil ipython thop
