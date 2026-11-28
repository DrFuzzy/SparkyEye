# SparkyEye

**AIEB object detection on the Kria KR260 DPU.** "Sparky" is British slang for
an electrician; this project gives the KR260 an eye for their kit.

A YOLOv5s detector for 15 classes of electrical-installation parts and tools
(cables, back box, double socket, screwdrivers and so on), running on the
DPUCZDX8G deep-learning processor of a Kria KR260 under PYNQ.

The repository holds a working model and overlay, the photographs for a new
training run, and scripts for every stage. Those stages are labelling,
training, quantisation and compilation, deployment and, optionally,
rebuilding the FPGA hardware.

---

## Status

Read this first. Some stages have been run end to end; others are written
but have **never been run**, so expect to debug them on first use.

| Stage | Script(s) | Status |
| --- | --- | --- |
| Existing model + overlay on the board | `models/aieb.xmodel`, `overlay/` | Working (used to produce the original guide) |
| Board detection script | `kr260/aieb_detect_images.py` | Pre/post-processing maths tested on a PC with synthetic data; **not yet run on the board** |
| Deploy to board | `kr260/deploy.sh` | **Not yet run** |
| Label import and dataset split | `training/import_labels.py`, `training/prepare_dataset.py` | Tested |
| Training | `training/setup_env.sh`, `training/train.sh` | **Not yet run** (standard YOLOv5 v7.0) |
| Quantisation and compilation | `training/run_vitis_ai.sh`, `training/quantise.py` | **Not yet run**; most likely to need debugging |
| Vivado platform | `hardware/vivado/create_platform.tcl` | Tested with Vivado 2025.2 (XSA builds and validates) |
| Overlay build | `hardware/vitis/build_overlay.sh` | **Not yet run** |

---

## Repository layout

| Path | Contents |
| --- | --- |
| `images/` | 237 photographs, 1280 × 720 (training data and board test images) |
| `labels/` | YOLO annotations, one `<image name>.txt` per image (**empty: labelling is the first job**) |
| `models/aieb.xmodel` | Compiled model: YOLOv5s, 640 × 640 input, `DPUCZDX8G_ISA1_B512`, Vitis AI 3.5 |
| `models/classes.txt` | The 15 class names, one per line, **in class-ID order** |
| `overlay/` | `dpu.bit`, `dpu.hwh`, `dpu.xclbin`: one B512 DPU + softmax, 300/600 MHz |
| `training/` | Label import, dataset split, YOLOv5 training, Vitis AI quantisation and compilation |
| `kr260/` | Detection script for the board and a deploy script |
| `hardware/vivado/` | Vivado script that creates the KR260 extensible platform (XSA) |
| `hardware/vitis/` | DPU configuration, v++ link configuration, overlay build script |
| `docs/` | The guide (proofread PDF + LaTeX source) and the original guide |

Generated output is not tracked by git. It goes to `dataset/`,
`training/runs/`, `training/quantize_result/`, `training/compiled/`,
`kr260/results/` and `hardware/build/`.

### Facts about the existing model and overlay

* `models/aieb.xmodel` is YOLOv5s (Ultralytics v7.0 `DetectionModel`) with
  LeakyReLU activations. It takes a 640 × 640 × 3 input and gives three
  outputs, 80 × 80, 40 × 40 and 20 × 20 × 60 (3 anchors × (5 + 15
  classes)). It was compiled with Vitis AI 3.5 (xcompiler 3.5.0) for
  `DPUCZDX8G_ISA1_B512_0101000016010200`.
* `overlay/` holds one B512 DPU (ICP 8, OCP 8, PP 4, no URAM) plus the
  softmax kernel. It was built with Vivado 2023.1 for board `kr260_som:1.1`.
* The model and the overlay match each other. The model will **not** run on
  the default DPU-PYNQ KR260 overlay, which is B4096.

---

## Requirements

| Stage | Machine | Software |
| --- | --- | --- |
| Labelling | Any PC | An annotation tool that exports YOLO format, e.g. Label Studio (`pip install label-studio`), CVAT or labelImg |
| Training | Linux PC with an NVIDIA GPU (CPU works but is very slow) | Python 3.9–3.12, git, an NVIDIA driver recent enough for the CUDA build of PyTorch 2.5 |
| Quantisation and compilation | Linux x86-64 PC, CPU only | **Either** an existing Vitis AI **3.5** installation (the `vitis-ai-pytorch` conda environment) **or** Docker with about 15 GB free disk space |
| Board | Kria KR260 | Ubuntu 22.04 + Kria-PYNQ 3.0.1 with the **Vitis AI 3.5** runtime (see [Reference board setup](#reference-board-setup)) |
| Hardware rebuild (optional) | Linux PC, 32 GB RAM or more | Vivado + Vitis **2023.1** (recommended) or 2025.2, and the DPU TRD for Vitis AI 3.5 |

**Vitis AI version matters.** The quantiser, the compiler and the board
runtime must all be Vitis AI 3.5. A 3.5 model may fail to load on an older
runtime.

### Reference board setup

This is the KR260 the original model was run on (recorded on 28 November
2026):

| Item | Version / value |
| --- | --- |
| OS | Ubuntu 22.04.5 LTS for Kria, kernel `5.15.0-1080-xilinx-zynqmp` |
| PYNQ | Kria-PYNQ: `pynq` 3.0.1, virtual environment `/usr/local/share/pynq-venv` (Python 3.10) |
| DPU-PYNQ | `pynq-dpu` 2.5 (Python package from PyPI) |
| Vitis AI runtime | Debian packages `libvart`, `libxir`, `libtarget-factory`, `libunilog`, `libvitis-ai-library` **3.5.0-1** (in `/usr/lib`) |
| XRT | 2.13.479 |
| CMA | about 1.6 GB (`CmaTotal: 1662976 kB`, boot script variant `cma1600`) |
| DPU firmware | `/etc/vart.conf` → `firmware: /usr/lib/dpu.xclbin`, which is the B512 `overlay/dpu.xclbin` from this repository (MD5 `048436ccc8ccbeddd44d99a8f50ceaf6`) |

The `pynq-dpu` 2.5 Python package runs here on top of the 3.5 runtime
libraries. Note that the `dpu.xclbin` bundled inside the `pynq_dpu` package
(MD5 `270aff550ad24574f5561f581380cd5d`) is a **different** overlay. A
script that calls `DpuOverlay("dpu.bit")` from a folder with no `dpu.bit`
falls back to that bundled one, and the B512 model will not load on it.
Always keep `dpu.bit`, `dpu.hwh` and `dpu.xclbin` from `overlay/` next to the
script, as `kr260/deploy.sh` does.

To compare another board with this one:

```bash
sudo su
source /etc/profile.d/pynq_venv.sh
cat /etc/os-release | head -2; uname -r
pip3 list 2>/dev/null | grep -iE 'pynq'
dpkg -l | grep -iE 'vart|xir|vitis|target-factory|unilog|xrt'
cat /etc/vart.conf; md5sum /usr/lib/dpu.xclbin
grep -i cma /proc/meminfo
```

---

## Getting started

```bash
git clone <repository URL>
cd SparkyEye
```

All commands below are run from the repository root.

### Step 0: check the board with the existing model

Do this before training anything. It proves that the board, overlay, runtime
and detection script work, and it gives a baseline to compare the new model
against.

1. Check the board against the [reference board setup](#reference-board-setup)
   using the commands at the end of that section. The essential points are
   the Vitis AI runtime packages at 3.5.0 and `pynq-dpu` installed in the
   PYNQ virtual environment. If they differ, sort that out first.

2. Deploy from the PC (needs SSH access as a user with `sudo`, `ubuntu` by
   default):

   ```bash
   kr260/deploy.sh <kr260-ip>          # or: kr260/deploy.sh <kr260-ip> <user>
   ```

   The script copies the overlay, model, class list, detection script and
   `images/` to `/root/jupyter_notebooks/aieb` on the board. That folder is
   separate from `pynq-dpu/`, so the default overlay there is untouched.

3. Run it (on the KR260):

   ```bash
   sudo su
   source /etc/profile.d/pynq_venv.sh
   cd /root/jupyter_notebooks/aieb
   python3 aieb_detect_images.py --images images --output results --save-labels
   ```

   Annotated images go to `results/`, and YOLO label files predicted by the
   current model go to `results/labels/`. Copy those back to the PC; they are
   a head start for labelling. The script letterboxes each image to
   640 × 640 itself, so images need no resizing beforehand.

### Step 1: label the images

The photographs have no annotations yet, and the detector cannot be trained
without them. Every object in every image needs a box and a class.

Rules:

* Use **exactly** the class names in `models/classes.txt` (snake_case).
* Export in **YOLO** format.
* Label every visible instance of every class, not just some of them.
* An image with nothing to detect is fine. Export it with an empty label file.

With Label Studio:

```bash
pip install label-studio
label-studio start
```

1. Create a project, choose *Object Detection with Bounding Boxes* and
   replace the example labels with the 15 names from `models/classes.txt`.
2. Import the files in `images/`. Optionally, import the predictions from
   step 0 and correct them instead of drawing every box.
3. Label, then choose **Export → YOLO** and unzip the download.

Import the export into `labels/`:

```bash
python3 training/import_labels.py --export ~/Downloads/<unzipped export folder>
```

Annotation tools number classes in their own order; Label Studio sorts them
alphabetically. `import_labels.py` renumbers every label by **name** so the
IDs match `models/classes.txt`. It prints the mapping it used, and it strips
the prefixes that Label Studio adds to file names. Labels it replaces are
backed up to `labels/replaced/`.

Then check the labels and split the data:

```bash
python3 training/prepare_dataset.py
```

This reports label errors, objects per class (look out for classes with
few or no examples) and writes `dataset/` (train 85 %, validation 15 %, plus
up to 200 calibration images). Images without a label file are left out.

### Step 2: train (GPU machine)

```bash
training/setup_env.sh                  # clones YOLOv5 v7.0, creates training/.venv
source training/.venv/bin/activate
python -c "import torch; print(torch.__version__, torch.cuda.is_available())"   # want True
training/train.sh
```

Settings are environment variables, for example
`EPOCHS=300 BATCH=8 DEVICE=0 training/train.sh`. The defaults are 150
epochs, batch 16 and GPU 0; use `DEVICE=cpu` without a GPU.

* The model is YOLOv5s with **LeakyReLU** (α = 0.1015625) instead of SiLU,
  because the DPU cannot run SiLU (`training/models/yolov5s_aieb.yaml`).
  Training starts from the COCO-pretrained `yolov5s.pt`, which is downloaded
  automatically.
* Results, plots and mAP are written to `training/runs/aieb/`.
* The script finishes by writing `training/runs/aieb/weights/best_state_dict.pt`
  (the input for step 3) and `models/aieb_meta.json`, which holds the
  trained anchors. The board script reads that file.

If training was run elsewhere, copy `training/runs/aieb/weights/best.pt`
here and run `python training/export_for_quantisation.py` in the training
environment.

### Step 3: quantise and compile

```bash
training/run_vitis_ai.sh
```

The script picks the environment automatically:

* **Existing Vitis AI 3.5 installation.** If `vai_c_xir` is on the `PATH`
  and `pytorch_nndct` imports, it runs there. Activate the environment first,
  e.g. `conda activate vitis-ai-pytorch`, or start your Vitis AI container
  with this repository mounted. YOLOv5 needs a few extra Python packages; the
  script lists any that are missing and prints a `pip install` command that
  will not upgrade numpy or torch.
* **Docker otherwise.** It builds a small image on top of
  `xilinx/vitis-ai-pytorch-cpu:ubuntu2004-3.5.0.306` (about 3.6 GB to
  download the first time) and runs inside it. Your user must be able to run
  `docker`, e.g. by being in the `docker` group.

To force one or the other, use `VAI_MODE=native` or `VAI_MODE=docker`.

Either way, it calibrates on the images in `dataset/calib.txt`, exports the
INT8 model, compiles it for B512 with `training/arch.json` and installs the
result as `models/aieb.xmodel`. The previous model is moved to
`models/archive/`.

### Step 4: deploy and compare

Repeat step 0, parts 2 and 3, with the new model. `deploy.sh` also copies
`models/aieb_meta.json`. Compare `results/` against the baseline from step 0.

---

## Rebuilding the hardware (optional)

The existing `overlay/` already matches the model. Rebuild it only to change
the DPU configuration, such as size, clock or URAM use.

1. **Tools.** Vivado + Vitis 2023.1 is recommended, because DPU IP v4.1
   (Vitis AI 3.5) is validated with that release. The platform script has
   been tested with 2025.2. If the KR260 board files are missing from
   Vivado, install them from the Tcl console:

   ```tcl
   xhub::refresh_catalog [xhub::get_xstores xilinx_board_store]
   xhub::install [xhub::get_xitems *kr260*]
   ```

2. **DPU TRD.** Download `DPUCZDX8G_VAI_v3.5.tar.gz` in a browser. The
   link is in the DPUCZDX8G row of the table under *Vitis AI DPU IP and
   Reference Designs* in the Vitis AI 3.5 documentation
   (`docsrc/source/docs/workflow-system-integration.rst` in the
   `Xilinx/Vitis-AI` repository, tag `v3.5`). The direct link is
   <https://www.xilinx.com/bin/public/openDownload?filename=DPUCZDX8G_VAI_v3.5.tar.gz>,
   but it may need an AMD account or may have moved to the AMD download
   centre. Extract it anywhere.

3. **Build:**

   ```bash
   source /opt/Xilinx/2023.1/Vitis/settings64.sh      # or your install path
   DPU_TRD_DIR=/path/to/DPUCZDX8G_VAI_v3.5 hardware/vitis/build_overlay.sh
   ```

   The build takes one to two hours. It creates the Vivado project
   `hardware/build/vivado/kr260_dpu_platform` and the extensible platform
   XSA (clocks: 100, 300 (default) and 600 MHz). It then packages the DPU and
   softmax kernels with `hardware/vitis/dpu_conf.vh` (B512, URAM off), links
   them with `hardware/vitis/prj_config`, and copies `dpu.bit`, `dpu.hwh`,
   `dpu.xclbin` and `arch.json` to `hardware/build/overlay/`. To build only
   the Vivado platform:

   ```bash
   vivado -mode batch -source hardware/vivado/create_platform.tcl
   ```

4. **Use the new overlay.** Copy the three `dpu.*` files into `overlay/`.
   If `dpu_conf.vh` was changed, recompile the model against the new
   overlay:

   ```bash
   ARCH_JSON=hardware/build/overlay/arch.json training/run_vitis_ai.sh
   ```

---

## Troubleshooting

| Symptom | Likely cause and fix |
| --- | --- |
| Board: `fingerprint` or `DPU target` mismatch when loading the model | The model and overlay were built for different DPU configurations. Usually the script loaded the `pynq_dpu` package's bundled overlay because there was no `dpu.bit` in its folder. Put the three `overlay/dpu.*` files next to the script, or recompile with that overlay's `arch.json`. |
| Board: `model has N output channels, which does not match 15 classes` | `classes.txt` on the board does not match the model. Redeploy. |
| Board: no detections at all | Try `--conf 0.1`. Check that `aieb_meta.json` was deployed with the new model (wrong anchors give poor boxes). |
| `prepare_dataset.py`: class with no examples | Label more images containing that class; a class the model never sees cannot be detected. |
| Training: `torch.cuda.is_available()` is `False` | The NVIDIA driver is missing or too old for the installed PyTorch. Install a CUDA build of torch < 2.6 from pytorch.org, then rerun `pip install -r training/requirements.txt`. |
| `torch.load` error about `weights_only` | PyTorch 2.6 or newer was installed; keep torch < 2.6 as pinned in `training/requirements.txt`. |
| `run_vitis_ai.sh`: `docker: permission denied` | Add your user to the `docker` group and log in again, or use `VAI_MODE=native`. |
| Quantiser errors in `quantise.py` | First run of this code: check that `--mode calib` completed before `--mode test`. Read the quantiser's message about unsupported operations; the model must contain only DPU-supported layers (LeakyReLU, not SiLU). |
| `vai_c_xir`: operations assigned to CPU, or several subgraphs | Some layer is not supported by the DPU. The original model compiled to a single DPU subgraph, which is the target. |
| `build_overlay.sh`: errors packaging the DPU kernel | Use Vivado/Vitis 2023.1, the release DPU IP v4.1 is validated with. |
| `build_overlay.sh`: v++ complains about `XILINX_XRT` | Install XRT for the same release and `source /opt/xilinx/xrt/setup.sh`. |

---

## Licence

The code and documentation in this repository are released under the MIT
licence; see [LICENSE.txt](LICENSE.txt).

Third-party material keeps its own licence:

* `hardware/vitis/dpu_conf.vh` is derived from Xilinx DPU-PYNQ and is under
  the Apache License 2.0 (see the header in the file).
* The DPU IP inside `overlay/dpu.bit` and `overlay/dpu.xclbin` is AMD/Xilinx
  IP under the AMD/Xilinx licence terms.
* YOLOv5, which `training/setup_env.sh` downloads, is under the AGPL-3.0
  licence. Models trained with it may be subject to that licence.
