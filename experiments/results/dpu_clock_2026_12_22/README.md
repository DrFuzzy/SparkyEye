# The B512 overlay's DPU DSP clock is 400 MHz, not 600 MHz

22 December 2026. Board run of the first model trained with LeakyReLU and
quantised by `run_vitis_ai.sh` (a 2-epoch test run on a laptop CPU), with the
B512 overlay in `hardware/overlay/`.

## What the board showed

`aieb_detect_images.py --diagnose` on the KR260, model MD5
`7d5a9145abff90415cfacc22bfe61f53` (compiled for
`DPUCZDX8G_ISA1_B512_0101000016010200`):

| | Board | Quantiser's simulation of the same model and image (`aieb_reference.npz`) |
| --- | --- | --- |
| Input / output fix_point | 7 / 3, 4, 4 | 7 / 3, 4, 4 |
| Logit range | the whole INT8 range (±16, ±8, ±8) | max abs 9.9, 7.1, 6.5 |
| Box logits with abs > 8 | 34 % | 0 % at stride 16/32, a few at stride 8 |
| Correlation with the simulation | 0.14–0.17 (all three outputs) | 1 |
| Same image run twice (int8 and float buffers) | max difference = the whole INT8 range (31.9, 15.9, 15.9) | — |

The quantisation is healthy now (input calibrated to 0..1, head within
±10), but the DPU's results are unrelated to the model's and change from run
to run for the same input. The 20 December run with the old model had the
same signature (int8 and float buffers differing by the whole range, 510 and
1020, with near-identical statistics). It was taken then for float-conversion
behaviour, but it is the DPU being non-deterministic.

## Cause: wrong DSP clock in the overlay

`hardware/overlay/dpu.hwh`:

| DPU port | Clock net | Frequency |
| --- | --- | --- |
| `aclk` | `clk_wiz_0/clk_out4` | 300 MHz |
| `ap_clk_2` | `clk_wiz_0/clk_out5` | **400 MHz** |

The clock wizard has six outputs (100, 150, 200, 300, 400, 600 MHz); the
600 MHz one (`clk_out6`) is not connected to the DPU. The DPUCZDX8G runs its
DSP slices at double data rate on `ap_clk_2`, which must be exactly twice
`aclk` and derived from the same source (DPU product guide, PG338). At 4:3
the multiply-accumulate results are corrupted, which matches every symptom:
noise whatever the model, different outputs for the same input, and similar
statistics every time.

The repository's description of this overlay as "300/600 MHz" was wrong;
`hardware/vitis/prj_config` asks for 600 MHz, but this binary was not built
from it. `hardware/vivado/create_platform.tcl` offers only 100/300/600 MHz,
so a rebuild from this repository would wire the DPU correctly.

## Fix

* **Default to the DPU-PYNQ KR260 overlay**, installed with `pynq_dpu` on the
  board (B4096, 300/600 MHz, used by the DPU-PYNQ example notebooks). Its
  architecture is the standard `DPUCZDX8G_ISA1_B4096_0101000016010407`.
  * `software/training/arch_b4096.json` (fingerprint `0x101000016010407`) is
    the new default of `run_vitis_ai.sh` (`DPU=b4096`); the old file is now
    `arch_b512.json` (`DPU=b512`), with a fingerprint instead of a target
    name, the change that made it compile on 22 December.
  * `deploy.sh` (default `DPU=b4096`) no longer copies `hardware/overlay/`,
    removes old `dpu.*` from the board folder and refuses a model compiled
    for another DPU.
  * `aieb_detect_images.py` uses the bundled overlay when there is no
    `dpu.bit` next to it (or `--overlay bundled`), prints the overlay's MD5
    and DPU clocks, warns if `ap_clk_2` ≠ 2 × `aclk` or for this known-bad
    overlay, and `--diagnose` runs the same image twice and reports
    non-determinism.
* `hardware/vitis/build_overlay.sh` fails if a rebuilt overlay's clocks are
  not 2:1.
* `quantise.py` passes no `--target` by default (the run on 22 December only
  went through after removing it locally, as with the target name in
  `arch.json`); the DPU is selected at compilation by the arch file.

## The model still needs training

The model on the board had been trained for **2 epochs** (CPU, batch 4, val
mAP@0.5 0.053; the SiLU model reached 0.90 after 100). Even on a working
DPU it would detect nothing useful. Now `train.sh` picks the GPU if there is
one (else the CPU, batch 8) and warns about short or CPU runs, and
`run_vitis_ai.sh` refuses to quantise a model with val mAP@0.5 below 0.5
(`FORCE=1` for pipeline tests).

## Next run on the board

```bash
git pull
software/training/train.sh                     # 150 epochs; CPU: overnight (about 3-4 min/epoch)
software/training/run_vitis_ai.sh              # DPU=b4096 by default
software/board/deploy.sh <kr260-ip>            # DPU=b4096 by default
# on the KR260
python3 aieb_detect_images.py --images images --output results --diagnose
```

Expected from `--diagnose`: overlay = the `pynq_dpu` one, DPU clocks 300/600
MHz, determinism max |diff| 0, correlation with the reference close to 1.
To check the DPU on its own before that, run DPU-PYNQ's
`pynq-dpu/dpu_resnet50.ipynb` on the board.

## Tested

On a PC: the overlay check (flags `hardware/overlay/` by MD5 and by its 1.33
clock ratio), the build-time clock check (fails on the same `dpu.hwh`), the
determinism test with a mock runner, `deploy.sh` with stub ssh/scp (refuses
the B512 model for `DPU=b4096`, removes old `dpu.*`), and the mAP gate on
the 2-epoch run (0.053: refused) and the 100-epoch SiLU run (0.906:
accepted). Not yet run on the KR260 or with Vitis AI.
