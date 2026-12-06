# Why the KR260 detects unrelated objects: SiLU weights run with LeakyReLU

6 December 2026. Investigation of the report that the PC-trained YOLOv5 works but
the KR260 DPU "detects unrelated items" (files from
`wetransfer_pynq-original-dpu-model_new_2026-12-06_1631.zip`).

## Finding

The deployed `models/aieb.xmodel` was compiled from weights trained with **SiLU**
activations (`models/aieb_fp32.pt`, the 100-epoch run), with every SiLU replaced by
**LeakyReLU(0.1015625)** at quantisation time and no retraining. The network was
never trained with the activation it runs on the DPU.

Replacing the activations alone, in FP32 on the PC, with no quantisation and no
hardware involved, reproduces the failure:

| Model (FP32, PC, YOLOv5 `val.py`, 68 validation images of `datasets/aieb_640`) | P | R | mAP@0.5 | mAP@0.5:0.95 |
| --- | --- | --- | --- | --- |
| `aieb_fp32.pt` as trained (SiLU) | 0.854 | 0.890 | **0.905** | 0.669 |
| Same weights, SiLU → LeakyReLU(0.1015625), as in the DPU model | 0.083 | 0.198 | **0.014** | 0.003 |

Per class (mAP@0.5, SiLU → LeakyReLU): socket_rear 0.995 → 0.029, terminal_screw
0.984 → 0.0004, brown_cable 0.696 → 0, blue_cable 0.744 → 0, earth_cable 0.985 → 0.056.

On `aieb_000012.jpg` (validation set, `aieb_000012_silu_vs_leakyrelu.jpg`), the SiLU
model finds the back box, double socket and socket cover; the LeakyReLU model
reports 3 back boxes, 1 double socket, 106 socket covers and 77 terminal screws
at confidence 0.25, the "unrelated items" seen on the board. Confusion matrices
of both runs are in this folder.

## Ruled out

* **Files:** the zip's `aieb.xmodel`, `best.pt`, `dpu.bit/.hwh/.xclbin` and
  `classes.txt` are identical (MD5) to `models/` and `hardware/overlay/`.
* **Anchors:** the anchors stored in `best.pt` are the YOLOv5s defaults, the
  values hard-coded in the board evaluation script (`aieb_offline_eval.py`).
* **Output decoding** in `aieb_offline_eval.py` (sigmoid, NHWC reshape to
  3 anchors × 20 channels, grid and anchor decoding, letterbox inverse, NMS)
  matches YOLOv5. Minor differences only: the letterbox is padded with 128 instead
  of YOLOv5's 114, and `int()` instead of `round()` for the resized size; the
  unused `OUTPUT_FIXPOINTS` list can be removed (the DPU-PYNQ runner returns float
  outputs, as the script assumes).

## Fix

Retrain with LeakyReLU from the start, then quantise and compile that model:

```bash
software/training/setup_env.sh
python software/training/prepare_dataset.py
software/training/train.sh            # uses software/training/models/yolov5s_aieb.yaml (LeakyReLU 26/256)
software/training/run_vitis_ai.sh     # INT8 quantisation + vai_c_xir for the B512 DPU
```

Check the FP32 LeakyReLU model's mAP on the PC before quantising: it should be
close to the SiLU model's. After deploying, compare INT8 on the DPU with it; the
gap is then due to quantisation alone.

## Reproduce

```bash
python scripts/swap_activation.py <yolov5 v7.0 dir> models/aieb_fp32.pt /tmp/aieb_leaky.pt
cd <yolov5 v7.0 dir>
python val.py --data <data.yaml for datasets/aieb_640> --weights <weights> --imgsz 640 --batch-size 4 --device cpu
```

(YOLOv5 v7.0 with `software/training/patches/yolov5_v7.0_compat.patch`, PyTorch
2.5.1 CPU.)
