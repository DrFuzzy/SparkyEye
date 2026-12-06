#!/usr/bin/env bash
# Set up PX4-Autopilot v1.15.4 with the SparkyEye changes for Gazebo (gz) SITL.
#
#   simulation/px4/setup_px4.sh            # clones into simulation/px4/PX4-Autopilot
#   PX4_DIR=/path/to/PX4-Autopilot simulation/px4/setup_px4.sh   # use an existing clone
#
# Changes applied to upstream v1.15.4 (see README.md):
#   - airframe 4012_gz_x500_sensors (x500 quadrotor with simulated sensors)
#   - the airframe registered in the posix airframes CMakeLists.txt
#   - simulated PWM output enabled in the fmu-v6x board configuration
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
px4="${PX4_DIR:-$here/PX4-Autopilot}"
PX4_TAG="v1.15.4"

if [[ ! -d "$px4" ]]; then
    git clone --branch "$PX4_TAG" --recursive https://github.com/PX4/PX4-Autopilot.git "$px4"
fi

if git -C "$px4" apply --check "$here/px4_v1.15.4.patch" 2>/dev/null; then
    git -C "$px4" apply "$here/px4_v1.15.4.patch"
    echo "Applied px4_v1.15.4.patch"
elif git -C "$px4" apply --check -R "$here/px4_v1.15.4.patch" 2>/dev/null; then
    echo "px4_v1.15.4.patch already applied"
else
    echo "ERROR: px4_v1.15.4.patch does not apply to $px4 (expected PX4 $PX4_TAG)" >&2
    exit 1
fi

cp "$here/airframes/4012_gz_x500_sensors" "$px4/ROMFS/px4fmu_common/init.d-posix/airframes/"
echo "Installed airframe 4012_gz_x500_sensors"

cat <<EOF

PX4 is ready in $px4. Install the PX4 toolchain once with
  bash $px4/Tools/setup/ubuntu.sh
then build and start the simulation with
  cd $px4 && make px4_sitl gz_x500_sensors

Note: the Gazebo model 'x500_sensors' and the world 'walls_drone' are not part
of PX4 or of this repository yet; see simulation/px4/README.md.
EOF
