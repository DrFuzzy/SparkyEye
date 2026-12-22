# INT8 on the KR260: every score 1.00, boxes all over the frame

20 December 2026. Report from the board: detection is correct in FP32, but
with the INT8 model compiled for the KR260 the output looks like
`kr260_int8_detection_reported.jpg`, with about 100 boxes, all of them
scoring 1.00, covering the photograph and the grey letterbox padding alike.

## Diagnosis: the DPU outputs are not dequantised

This is not an accuracy loss from quantisation. A poorly quantised network
gives weak or misplaced detections with varied scores. This picture shows
the head's logits arriving at the decoder far too large, so that every
sigmoid saturates at exactly 0 or 1:

* **Every score is 1.00.** The score is sigmoid(objectness) × sigmoid(class).
  It prints as 1.00 only if both logits are above about 5.3.
* **The box sizes are 0 or 4 × an anchor.** YOLOv5 decodes
  `wh = (2·sigmoid(t))² × anchor`. With the sigmoid stuck at 1, that gives
  4 × anchor; stuck at 0, it gives 0. The boxes in the image are, measured
  by eye, about 40 × 52 = 4 × (10, 13), 64 × 120 = 4 × (16, 30) and
  132 × 92 = 4 × (33, 23), and many are zero-width vertical lines
  (w = 0, h = 4 × anchor height).
* **Boxes sit in the padding.** Positions are `(2·sigmoid − 0.5 + cell) × stride`,
  that is cell − 0.5 or cell + 1.5, independent of the image content.

The DPU's input and output tensors are INT8 with a power-of-two scale
(`fix_point`): `logit = int8 × 2^-fix_point` and `int8 = round(x × 2^fix_point)`.
There are two conventions for feeding them from Python:

| Buffers | Who scales | Used by |
| --- | --- | --- |
| `np.int8` | the script, explicitly, with `fix_point` | Vitis AI 3.5 VART samples |
| `np.float32` | the runtime is expected to convert | DPU-PYNQ notebooks (and the earlier `aieb_offline_eval.py`, `ros2-drone-detect-objects.py`) |

If the runtime does not convert the float32 buffers (this depends on the
VART/`pynq-dpu` build), or a script uses int8 buffers but forgets the
`2^-fix_point`, or uses `2^+fix_point`, the decoder sees raw INT8 values
(±128) as logits. The mock-runner test of this case reproduces the
signature above: 25 % of the box logits saturated, scores 1.00.

## Fix

`software/board/aieb_detect_images.py` now:

* uses **int8 buffers and scales explicitly** by `fix_point` by default
  (`--io int8`), so it no longer depends on the runtime converting float
  buffers; `--io float` keeps the DPU-PYNQ behaviour for comparison;
* prints every tensor's shape, type and `fix_point` at start-up;
* warns if more than 10 % of the box logits are saturated;
* has `--diagnose`, which runs one image with both buffer types, prints the
  logit statistics, saves the raw logits to `results/diagnose_raw.npz` and,
  if `aieb_reference.npz` is present, compares the DPU outputs with the
  quantiser's simulated INT8 outputs for the same image.

`software/training/quantise.py --mode test` now writes that reference,
`models/aieb_reference.npz` (the first calibration image, NHWC logits,
stride 8, 16, 32), and `software/board/deploy.sh` copies it to the board.

Any other script on the board, for example `ros2-drone-detect-objects.py`,
needs the same change:

```python
inp_t = runner.get_input_tensors()[0]
out_ts = runner.get_output_tensors()
in_scale = 2.0 ** inp_t.get_attr("fix_point")
out_scales = [2.0 ** -t.get_attr("fix_point") for t in out_ts]

inp = [np.clip(np.round(rgb_0_to_1 * in_scale), -128, 127).astype(np.int8).reshape(tuple(inp_t.dims))]
out = [np.empty(tuple(t.dims), dtype=np.int8) for t in out_ts]
runner.wait(runner.execute_async(inp, out))
logits = [o.astype(np.float32) * s for o, s in zip(out, out_scales)]   # then sigmoid, decode, NMS
```

The input must be RGB in 0..1, letterboxed to 640 × 640 with padding 114,
as in calibration (`quantise.py`).

## On the board

```bash
git pull
software/board/deploy.sh <kr260-ip>          # from the PC: copies model, script, reference
# on the KR260
sudo su
source /etc/profile.d/pynq_venv.sh
cd /root/jupyter_notebooks/aieb
python3 aieb_detect_images.py --images images --output results --diagnose
python3 aieb_detect_images.py --images images --output results --save-labels
```

Healthy `--diagnose` output: under 10 % saturated box logits, logits mostly
within about ±15, and, with the reference, correlation close to 1 for the
int8 buffers. If the int8 and float rows differ widely, the runtime does
not convert float buffers, which explains the reported image. Send back the
complete `--diagnose` output and `results/diagnose_raw.npz` if anything
still looks wrong.

Also make sure the deployed model was trained with LeakyReLU
(`software/training/train.sh`). The SiLU-trained model with LeakyReLU
substituted fails independently of this
(`../silu_vs_leakyrelu_2026_12_06/`).

## Board result, 20 December 2026 (evening): the model, not the scaling

> **Update 22 December 2026:** the overlay is broken too. Its DPU DSP clock is
> 400 MHz instead of 600 MHz, so the DPU returns noise for any model. The
> int8/float differences below (510, 1020: the whole range) were the DPU
> giving different results for the same image. See
> `../dpu_clock_2026_12_22/`. The model analysis below still holds.

Michalis ran the updated script (`--diagnose`, output and `diagnose_raw.npz`
received by email, not committed). The scaling now works: int8 and float
buffers give the same picture. But the DPU outputs themselves are noise:

| | Board (`models/aieb.xmodel`) | Trained YOLOv5 head |
| --- | --- | --- |
| Output fix_point | −1, −2, −2 (logits ±256, ±512) | 2 or more (±32) |
| Values clipped at ±128 | 48–62 % | ≈ 0 |
| Cells with objectness > 0.25 | 8645 / 1810 / 386 | tens |
| Objectness logit > 0 | 36–44 % of cells, same distribution as x, w and class | a few cells |
| Input fix_point | 4 (±8) | 6 or 7 for RGB in 0..1 |

The tensor names and fix_points identify the model: it is the original
`models/aieb.xmodel` (MD5 `39d4b9c8db3dfd9f6e7f3631a689c28b`, 28 Nov 2026),
which `deploy.sh` copies. Its quantisation record
(`../aieb_quantisation/quant_info.json`) has exactly these fix_points: input
4, mid-network activations −1 and −2, head −1/−2/−2. It is the SiLU-trained
network run with LeakyReLU (`../silu_vs_leakyrelu_2026_12_06/`), and its input
was calibrated to ±8, not to the 0..1 images the board feeds it.

On the PC, in float (no quantisation), the same weights give:

| Model, 2 validation images | max logit | objectness > 0.25 cells |
| --- | --- | --- |
| SiLU, as trained | 21 | 52–55 |
| SiLU → LeakyReLU (the deployed network) | 139–230 | 815–1032 |

so the activations blow up before quantisation; INT8 with the wrong input
calibration then clips everything. **No host-side change can fix this model.**
It must be retrained with LeakyReLU and requantised:

```bash
software/training/setup_env.sh
python software/training/prepare_dataset.py
software/training/train.sh            # LeakyReLU model; GPU recommended
software/training/run_vitis_ai.sh     # quantise + compile; now checks INT8 against float
software/board/deploy.sh <kr260-ip>
```

Added after this result:

* `aieb_detect_images.py` prints the model's MD5 and warns for the known-bad
  model, for an input fix_point below 5 and for negative output fix_points.
  `deploy.sh` warns when deploying the known-bad model.
* `quantise.py` traces with a real calibration image instead of
  `torch.randn`, and `--mode test` compares the simulated INT8 model with
  the float model on 8 calibration images. It stops (so nothing is compiled)
  if the float logits are already huge (weights that do not match the
  activation) or INT8 does not follow float (correlation < 0.9). Checked on
  the PC in float: the SiLU model passes (max logit 21), and the swapped
  model fails.

The XRT lines `Check failed: r == 0 cannot set read range! cu_index ...`
appear on Kria-PYNQ when the DPU and softmax CUs are opened; the run
continues and the DPU produces output, so they are not the cause here.

## Tested (first fix)

On a PC only, with a mock `pynq_dpu` runner (xint8 tensors, `fix_point` 3/4,
outputs out of order) that either converts float buffers or returns raw INT8
values in them. The int8 path decodes the planted box correctly (blue_cable
0.99) in both cases; the float path reproduces the failure (score 1.00, 25 %
saturated) when the runtime does not convert, and the warning and
`--diagnose` report it. Not yet run on the KR260.
