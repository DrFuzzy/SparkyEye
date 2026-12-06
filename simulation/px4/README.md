# PX4 + Gazebo simulation

Changes to [PX4-Autopilot](https://github.com/PX4/PX4-Autopilot) **v1.15.4**
(branch `release/1.15`) for simulating an x500 quadrotor that carries the
SparkyEye sensors in Gazebo (gz). Only the changes are kept here, not the PX4
source tree.

| File | Purpose |
| --- | --- |
| `setup_px4.sh` | Clones PX4 v1.15.4 into `simulation/px4/PX4-Autopilot/` (ignored by git), applies the patch and installs the airframe |
| `px4_v1.15.4.patch` | Registers airframe 4012 in `ROMFS/px4fmu_common/init.d-posix/airframes/CMakeLists.txt`; enables `CONFIG_MODULES_SIMULATION_PWM_OUT_SIM` for `fmu-v6x` |
| `airframes/4012_gz_x500_sensors` | x500 airframe (`PX4_SIM_MODEL=x500_sensors`): GPS and magnetometer simulated, barometer off, rotor geometry and ESC limits, hover thrust 0.60 |
| `add_vio_feature_wall.py` | Adds a textured "feature wall" 3 m in front of the drone to the world `Tools/simulation/gz/worlds/walls_drone.sdf`, for stereo visual-inertial odometry; run from the PX4 root, keeps a backup of the world |

## Usage

```bash
simulation/px4/setup_px4.sh                       # or PX4_DIR=<existing clone> simulation/px4/setup_px4.sh
bash simulation/px4/PX4-Autopilot/Tools/setup/ubuntu.sh   # PX4 toolchain, once
cd simulation/px4/PX4-Autopilot
python3 ../add_vio_feature_wall.py                # needs walls_drone.sdf, see below
make px4_sitl gz_x500_sensors
```

## Missing files

The airframe uses the Gazebo model **`x500_sensors`**, and the feature-wall
script edits the world **`walls_drone.sdf`**. Neither is part of PX4 v1.15.4
(its Gazebo models include `x500`, `x500_depth`, `x500_mono_cam` and
`x500_vision`), and neither was in the folders this set-up was taken from. Add
them under `Tools/simulation/gz/models/x500_sensors/` and
`Tools/simulation/gz/worlds/walls_drone.sdf` of the PX4 clone (and to this
folder, so they are kept), or the simulation will not start.

Recorded output: `experiments/results/px4_motor_rpm_2026_09_24/` (motor
speeds of one simulation run).
