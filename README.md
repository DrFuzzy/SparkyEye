# SparkyEye

**AIEB object detection on the Kria KR260 DPU.** "Sparky" is British slang for
an electrician; this project gives the KR260 an eye for their kit.

A YOLOv5s detector for 15 classes of electrical-installation parts and tools
(cables, back box, double socket, screwdrivers and so on), running on the
DPUCZDX8G deep-learning processor of a Kria KR260 under PYNQ.

The repository holds a working model and overlay, the labelled dataset, and
scripts for every stage: labelling, training, quantisation and compilation,
deployment and, optionally, rebuilding the FPGA hardware. It also holds the
ROS 2 inspection pipeline that turns detections into wiring findings
(`software/ros2_ws/`), a PX4/Gazebo simulation set-up for a UAV carrying the
camera (`simulation/px4/`), recorded results (`experiments/results/`) and the
ISARC paper (`paper/`).

---

## Status

Read this first. Some stages have been run end to end; others are written
but have **never been run**, so expect to debug them on first use.

| Stage | Script(s) | Status |
| --- | --- | --- |
| Existing model + overlay on the board | `models/aieb.xmodel`, `hardware/overlay/` | **Broken, both of them** (checked on the KR260, 20–22 Dec 2026): the model has SiLU weights run with LeakyReLU, and the overlay's DPU DSP clock is 400 MHz instead of 600 MHz, so the DPU returns garbage for any model. See [the facts below](#facts-about-the-existing-model-and-overlay) |
| DPU-PYNQ KR260 overlay (B4096, installed with `pynq_dpu`) | `software/training/arch_b4096.json` | **Default target since 22 Dec 2026**; not yet run with an AIEB model |
| Board detection script | `software/board/aieb_detect_images.py` | Run on the KR260 (`--diagnose`, 20 and 22 Dec 2026): INT8 scaling correct; overlay clock check and determinism test added |
| Deploy to board | `software/board/deploy.sh` | Run on the KR260 |
| Dataset | `datasets/aieb/` | **Labelled**: 339 images, 15 classes, fixed split 237 / 68 / 34 (train / val / test) |
| Label import and dataset split | `software/training/import_labels.py`, `software/training/prepare_dataset.py` | Tested (all 339 labels validate) |
| FP32 training (SiLU, earlier run) | `models/aieb_fp32.pt` | Done: 100 epochs, val mAP@0.5 = 0.899, mAP@0.5:0.95 = 0.666 (`experiments/results/aieb_train_100ep/`) |
| Training with LeakyReLU | `software/training/setup_env.sh`, `software/training/train.sh` | Pipeline run once (2 epochs on a laptop CPU, mAP@0.5 0.05, 22 Dec 2026); **the full 150-epoch run is still to do** |
| Quantisation and compilation | `software/training/run_vitis_ai.sh`, `software/training/quantise.py` | Run (Vitis AI 3.5, 22 Dec 2026): calibration healthy (input fix_point 7, head 3/4/4); needed `arch.json` with a fingerprint and no `--target`, now the default |
| Vivado platform | `hardware/vivado/create_platform.tcl` | Tested with Vivado 2025.2 (XSA builds and validates) |
| Overlay build | `hardware/vitis/build_overlay.sh` | **Not yet run**; now checks that `ap_clk_2` = 2 × `aclk` |
| ROS 2 inspection pipeline | `software/ros2_ws/` | Builds with ROS 2 Humble (19 packages, `colcon build`, checked in the `ros:humble` container) |
| UAV simulation | `simulation/px4/setup_px4.sh` | Patch checked against PX4 v1.15.4; the Gazebo model and world it needs are **missing** (to be added; see `simulation/px4/README.md`) |

**Next step:** train with LeakyReLU for 150 epochs, quantise and compile for
the DPU-PYNQ B4096 overlay (`run_vitis_ai.sh` default), deploy with
`deploy.sh` (default `DPU=b4096`) and run `--diagnose` on the KR260.

---

## Repository layout

| Path | Contents |
| --- | --- |
| `datasets/aieb/images/` | 339 photographs, 1280 × 720 |
| `datasets/aieb/labels/` | YOLO annotations, one `<image name>.txt` per image |
| `datasets/aieb/splits/` | Fixed train / val / test lists (237 / 68 / 34 images) |
| `datasets/aieb_640/` | The same images and split letterboxed to 640 × 640, labels rescaled to match; the inputs of the 100-epoch run in `experiments/results/aieb_train_100ep/` (`data.yaml` for YOLOv5) |
| `models/aieb.xmodel` | Compiled model: YOLOv5s, 640 × 640 input, `DPUCZDX8G_ISA1_B512`, Vitis AI 3.5 (**broken**, see below; replaced by `run_vitis_ai.sh`) |
| `models/aieb_fp32.pt` | FP32 PyTorch checkpoint (YOLOv5s with SiLU, 100 epochs); used by the ROS 2 CPU inference node |
| `models/classes.txt` | The 15 class names, one per line, **in class-ID order** |
| `hardware/overlay/` | `dpu.bit`, `dpu.hwh`, `dpu.xclbin`: one B512 DPU + softmax; DPU clocks 300/**400** MHz, which is wrong (kept for reference, not used by default) |
| `software/training/` | Label import, dataset split, YOLOv5 training, Vitis AI quantisation and compilation |
| `software/board/` | Detection script for the board and a deploy script |
| `software/ros2_ws/src/` | ROS 2 packages of the inspection pipeline (`aieb_*`): camera, YOLO inference, class manager, spatial fusion, validators, cable-colour inspector, reasoning engine, reporting |
| `software/tools/` | `capture_dataset.py` (ROS 2 node that saves camera frames for the dataset), `depth_scale_check.cpp` (prints the RealSense depth scale) |
| `simulation/px4/` | PX4 v1.15.4 patch, x500 airframe with sensors, Gazebo feature-wall script, set-up script |
| `experiments/results/` | Training run, FP32 validation plots, CPU latency, quantisation records, PX4 motor log |
| `hardware/vivado/` | Vivado script that creates the KR260 extensible platform (XSA) |
| `hardware/vitis/` | DPU configuration, v++ link configuration, overlay build script |
| `docs/` | The guide (proofread PDF + LaTeX source) and the original guide |
| `paper/` | ISARC manuscript (LaTeX; build with `make paper`) |

Generated output is not tracked by git. It goes to `datasets/aieb/split/`,
`software/training/runs/`, `software/training/quantize_result/`, `software/training/compiled/`,
`software/board/results/`, `software/ros2_ws/{build,install,log}/`,
`simulation/px4/PX4-Autopilot/`, `hardware/build/` and `paper/build/`.

### Facts about the existing model and overlay

* `models/aieb.xmodel` is YOLOv5s (Ultralytics v7.0 `DetectionModel`) with
  LeakyReLU activations. It takes a 640 × 640 × 3 input and gives three
  outputs, 80 × 80, 40 × 40 and 20 × 20 × 60 (3 anchors × (5 + 15
  classes)). It was compiled with Vitis AI 3.5 (xcompiler 3.5.0) for
  `DPUCZDX8G_ISA1_B512_0101000016010200`.
* `hardware/overlay/` holds one B512 DPU (ICP 8, OCP 8, PP 4, no URAM) plus the
  softmax kernel. It was built with Vivado 2023.1 for board `kr260_som:1.1`.
* **Warning: `hardware/overlay/` cannot compute correctly.** Its `dpu.hwh`
  shows the DPU's `aclk` at 300 MHz but its DSP clock `ap_clk_2` at
  **400 MHz** (`clk_wiz_0/clk_out5`). The DPUCZDX8G runs its DSPs at double
  data rate and needs `ap_clk_2` = 2 × `aclk` (600 MHz). On the KR260 it gives
  noise for any model, and different results for the same image (22 Dec 2026,
  `experiments/results/dpu_clock_2026_12_22/`). By default the project now
  uses the DPU-PYNQ KR260 overlay installed with `pynq_dpu` (B4096,
  fingerprint `0x101000016010407`, `software/training/arch_b4096.json`).
  `hardware/vitis/build_overlay.sh` builds a correct B512 overlay and checks
  the clocks.
* The model and the overlay match each other (B512). Neither runs with the
  default B4096 overlay without recompiling the model.
* **Warning: `models/aieb.xmodel` does not work on the board** (checked on the
  KR260, 20 December 2026: its outputs are noise; see
  `experiments/results/int8_saturation_2026_12_20/`). Retrain and requantise
  before expecting detections.
* **Warning: the deployed model was not trained with LeakyReLU.** The only
  trained checkpoint (`models/aieb_fp32.pt`, 100 epochs) uses SiLU, but the
  quantised and compiled model uses LeakyReLU (α = 0.1015625). The activation
  was replaced at quantisation time without retraining. The FP32 metrics in
  `experiments/results/aieb_train_100ep/` therefore do **not** describe the
  model on the DPU, whose accuracy may be much lower. Retrain with
  `software/training/train.sh` (which uses the LeakyReLU model) before
  reporting DPU accuracy.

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
| DPU firmware | `/etc/vart.conf` → `firmware: /usr/lib/dpu.xclbin`, which is the B512 `hardware/overlay/dpu.xclbin` from this repository (MD5 `048436ccc8ccbeddd44d99a8f50ceaf6`) |

The `pynq-dpu` 2.5 Python package runs here on top of the 3.5 runtime
libraries. The `dpu.xclbin` bundled inside the `pynq_dpu` package
(MD5 `270aff550ad24574f5561f581380cd5d`) is the DPU-PYNQ KR260 overlay
(B4096, 300/600 MHz). It is the default target since 22 December 2026:
`aieb_detect_images.py` loads it when there is no `dpu.bit` next to the script
(or with `--overlay bundled`), and `deploy.sh` (default `DPU=b4096`) removes
any old `dpu.*` from the board folder. A B512 model will not load on it, and a
B4096 model will not load on the B512 overlay.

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

**Since 22 December 2026 the existing model and overlay are known to be broken**
(see [the facts above](#facts-about-the-existing-model-and-overlay)), so step 0
can no longer give a useful baseline. Check the board and runtime with DPU-PYNQ's
own example instead: open `pynq-dpu/dpu_resnet50.ipynb` in Jupyter on the KR260
and run it. It uses the same bundled B4096 overlay that the new model will use,
and it should classify its sample images correctly. Then go on to step 1.

1. Check the board against the [reference board setup](#reference-board-setup)
   using the commands at the end of that section. The essential points are
   the Vitis AI runtime packages at 3.5.0 and `pynq-dpu` installed in the
   PYNQ virtual environment. If they differ, sort that out first.

2. Deploy from the PC (needs SSH access as a user with `sudo`, `ubuntu` by
   default):

   ```bash
   software/board/deploy.sh <kr260-ip>          # or: software/board/deploy.sh <kr260-ip> <user>
   SPLIT=test software/board/deploy.sh <kr260-ip>   # only the 34 test images
   ```

   The script copies the model, class list, detection script and the images
   to `/root/jupyter_notebooks/aieb` on the board (with `DPU=b512`, also the
   B512 overlay). That folder is separate from `pynq-dpu/`. It refuses to
   deploy a model compiled for a different DPU than `DPU` (default `b4096`),
   so the existing B512 `models/aieb.xmodel` needs `DPU=b512`, and it is
   broken anyway: retrain first.
   `SPLIT` chooses the images: `all` (default, 339), `train`, `val` or `test`
   (`datasets/aieb/splits/`). The board's `images/` folder is replaced on
   every deploy, so it holds only the chosen split.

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

   If every detection has score 1.00 and the boxes cover the whole frame,
   the INT8 outputs are not being dequantised; see
   [`experiments/results/int8_saturation_2026_12_20/`](experiments/results/int8_saturation_2026_12_20/README.md).
   Check the scaling with

   ```bash
   python3 aieb_detect_images.py --images images --output results --diagnose
   ```

   which prints each tensor's `fix_point`, runs one image with int8 and with
   float32 buffers and, if `aieb_reference.npz` (written by
   `quantise.py --mode test` and copied by `deploy.sh`) is present, compares
   the DPU outputs with the quantiser's simulated INT8 outputs.

### Step 1: labels and dataset split

All 339 photographs are labelled (`datasets/aieb/labels/`), so this step is
needed only to add photographs or correct labels. New photographs can be
taken with `software/tools/capture_dataset.py` (a ROS 2 node; press ENTER to
save the current camera frame to `datasets/aieb/images/`).

Rules for labelling:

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
2. Import the new files from `datasets/aieb/images/`. Optionally, import the
   predictions from step 0 and correct them instead of drawing every box.
3. Label, then choose **Export → YOLO** and unzip the download.

Import the export into `datasets/aieb/labels/`:

```bash
python3 software/training/import_labels.py --export ~/Downloads/<unzipped export folder>
```

Annotation tools number classes in their own order; Label Studio sorts them
alphabetically. `import_labels.py` renumbers every label by **name** so the
IDs match `models/classes.txt`. It prints the mapping it used, and it strips
the prefixes that Label Studio adds to file names. Labels it replaces are
backed up to `datasets/aieb/labels/replaced/`.

Then check the labels and split the data:

```bash
python3 software/training/prepare_dataset.py
```

This reports label errors and objects per class, and writes
`datasets/aieb/split/` (the YOLOv5 data file and image lists, plus 200
calibration images drawn from the training set). The split is fixed by
`datasets/aieb/splits/{train,val,test}.txt`, so every model is trained and
evaluated on the same images; labelled images not in those lists (new
photographs) are added to the training set. `--random-split` draws a random
split instead. Images without a label file are left out.

### Step 2: train (GPU machine)

```bash
software/training/setup_env.sh                  # clones YOLOv5 v7.0, creates software/training/.venv
source software/training/.venv/bin/activate
python -c "import torch; print(torch.__version__, torch.cuda.is_available())"   # want True
software/training/train.sh
```

`setup_env.sh` applies `software/training/patches/yolov5_v7.0_compat.patch`
to the YOLOv5 clone (`torch.load(..., weights_only=False)` and Pillow 10's
`getbbox`), so YOLOv5 v7.0 also runs with newer PyTorch and Pillow.

To repeat the earlier run on its exact inputs, use the letterboxed copy:
`DATA=datasets/aieb_640/data.yaml EPOCHS=100 BATCH=4 software/training/train.sh`
(that run used the SiLU model; `train.sh` trains the LeakyReLU one).

Settings are environment variables, for example
`EPOCHS=300 BATCH=8 DEVICE=0 software/training/train.sh`. The defaults are 150
epochs, batch 16 and GPU 0; use `DEVICE=cpu` without a GPU.

* The model is YOLOv5s with **LeakyReLU** (α = 0.1015625) instead of SiLU,
  because the DPU cannot run SiLU (`software/training/models/yolov5s_aieb.yaml`).
  Training starts from the COCO-pretrained `yolov5s.pt`, which is downloaded
  automatically.
* Results, plots and mAP are written to `software/training/runs/aieb/`.
* The script finishes by writing `software/training/runs/aieb/weights/best_state_dict.pt`
  (the input for step 3) and `models/aieb_meta.json`, which holds the
  trained anchors. The board script reads that file.

If training was run elsewhere, copy `software/training/runs/aieb/weights/best.pt`
here and run `python software/training/export_for_quantisation.py` in the training
environment.

### Step 3: quantise and compile

```bash
software/training/run_vitis_ai.sh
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

Either way, it calibrates on the images in `datasets/aieb/split/calib.txt`, exports the
INT8 model, compiles it for the DPU-PYNQ B4096 overlay with
`software/training/arch_b4096.json` (`DPU=b512` for `arch_b512.json`) and installs the
result as `models/aieb.xmodel`. The previous model is moved to
`models/archive/`.

### Step 4: deploy and compare

Repeat step 0, parts 2 and 3, with the new model. `deploy.sh` also copies
`models/aieb_meta.json`. Compare `results/` against the baseline from step 0.

---

## ROS 2 inspection pipeline

`software/ros2_ws/src/` is a ROS 2 Humble workspace (Ubuntu 22.04, as on the
KR260). The packages are described in the paper (Section 3) and in each
`package.xml`. The main topics are `/aieb/detections`,
`/aieb/detections/validated`, `/aieb/spatial/objects[/validated]`,
`/aieb/cable/terminal_colour_observations`, `/aieb/reasoning/findings` and
`/aieb/wiring/validation_status`.

```bash
source /opt/ros/humble/setup.bash
cd software/ros2_ws
rosdep install --from-paths src --ignore-src -y
colcon build
source install/setup.bash
export SPARKYEYE_ROOT=/path/to/SparkyEye      # default ~/SparkyEye
ros2 run aieb_yolo_inference yolo_inference_node
```

The camera driver is the standard `realsense2_camera` package (colour on
`/camera/camera/color/image_raw`). `aieb_yolo_inference` runs the FP32 model
(`models/aieb_fp32.pt`) with PyTorch on the CPU, using the YOLOv5 clone made by
`software/training/setup_env.sh`; set the `checkpoint` and `yolov5_repo`
parameters to use other paths. On the KR260 the detector runs on the DPU
instead (`software/board/aieb_detect_images.py` shows the DPU pre- and
post-processing); a ROS 2 node that publishes DPU detections on
`/aieb/detections` is still to be written.

---

## UAV simulation (PX4 + Gazebo)

`simulation/px4/` holds the changes made to PX4-Autopilot v1.15.4 for a Gazebo
simulation of an x500 quadrotor carrying the sensors. `setup_px4.sh` clones
PX4, applies them and prints the build command. See
[simulation/px4/README.md](simulation/px4/README.md).

---

## Recorded results

| Folder | Contents |
| --- | --- |
| `experiments/results/aieb_train_100ep/` | YOLOv5s FP32 (SiLU) training run: 100 epochs, batch 4, 640 × 640; `results.csv`, options, hyperparameters, plots |
| `experiments/results/aieb_fp32_validation/` | Validation plots of the FP32 model (confusion matrix, PR, F1) |
| `experiments/results/aieb_cpu_latency/` | CPU latency of the FP32 model on 68 validation images: 172 ms per frame (5.8 fps), measured on a **laptop CPU**, not the KR260, with the letterboxed images of `datasets/aieb_640/` (`software/training/benchmark_cpu.py`, which uses the same images by default) |
| `experiments/results/aieb_quantisation/` | Vitis AI quantisation record (`quant_info.json`, bias correction), Vitis AI inspector report for fingerprint `0x101000016010200` (B512), compiled-model metadata and MD5 of `models/aieb.xmodel` |
| `experiments/results/silu_vs_leakyrelu_2026_12_06/` | Why the DPU model detects unrelated objects: replacing SiLU by LeakyReLU in the trained weights alone drops val mAP@0.5 from 0.905 to 0.014 |
| `experiments/results/px4_motor_rpm_2026_09_24/` | Motor speeds logged from a PX4 Gazebo simulation run |

---

## Rebuilding the hardware (optional)

The existing `hardware/overlay/` has a wrong DSP clock (400 MHz instead of
600 MHz) and does not work. The default is the DPU-PYNQ B4096 overlay, which
needs no rebuild. Rebuild only to use a B512 DPU, or to change the DPU
configuration such as size, clock or URAM use. The build checks that
`ap_clk_2` is 2 × `aclk`.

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

4. **Use the new overlay.** Copy the three `dpu.*` files into `hardware/overlay/`.
   If `dpu_conf.vh` was changed, recompile the model against the new
   overlay:

   ```bash
   DPU=b512 ARCH_JSON=hardware/build/overlay/arch.json software/training/run_vitis_ai.sh
   DPU=b512 OVERLAY_DIR=hardware/build/overlay software/board/deploy.sh <kr260-ip>
   ```

---

## Troubleshooting

| Symptom | Likely cause and fix |
| --- | --- |
| Board: `fingerprint` or `DPU target` mismatch when loading the model | The model and overlay were built for different DPU configurations. The default is the bundled B4096 overlay: compile with `DPU=b4096` (default) and deploy with `DPU=b4096` (default). For a B512 overlay use `DPU=b512` for both. |
| Board: outputs are noise, and `--diagnose` reports "NOT DETERMINISTIC" or an `ap_clk_2` warning | The overlay's DPU clocks are wrong (e.g. `hardware/overlay/`). Use the bundled overlay (`DPU=b4096`). |
| Board: `model has N output channels, which does not match 15 classes` | `classes.txt` on the board does not match the model. Redeploy. |
| Board: no detections at all | Try `--conf 0.1`. Check that `aieb_meta.json` was deployed with the new model (wrong anchors give poor boxes). |
| `prepare_dataset.py`: class with no examples | Label more images containing that class; a class the model never sees cannot be detected. |
| Training: `torch.cuda.is_available()` is `False` | The NVIDIA driver is missing or too old for the installed PyTorch. Install a CUDA build of torch < 2.6 from pytorch.org, then rerun `pip install -r software/training/requirements.txt`. |
| `torch.load` error about `weights_only` | PyTorch 2.6 or newer was installed; keep torch < 2.6 as pinned in `software/training/requirements.txt`. |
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
* The DPU IP inside `hardware/overlay/dpu.bit` and `hardware/overlay/dpu.xclbin` is AMD/Xilinx
  IP under the AMD/Xilinx licence terms.
* YOLOv5, which `software/training/setup_env.sh` downloads, is under the AGPL-3.0
  licence. Models trained with it may be subject to that licence;
  `software/training/patches/` holds changes to YOLOv5 and is under the same
  licence.
* PX4-Autopilot, which `simulation/px4/setup_px4.sh` downloads, is under the
  BSD 3-Clause licence; `simulation/px4/px4_v1.15.4.patch` and the airframe
  file are derived from it.
