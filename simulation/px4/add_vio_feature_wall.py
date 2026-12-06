#!/usr/bin/env python3

from pathlib import Path
import shutil

world = Path("Tools/simulation/gz/worlds/walls_drone.sdf")
backup = world.with_suffix(".sdf.before_vio_feature_wall")

if not world.exists():
    raise SystemExit(f"ERROR: {world} not found")

text = world.read_text()

if "vio_feature_wall" in text:
    print("Feature wall already exists. Nothing changed.")
    raise SystemExit(0)

# Backup original world
shutil.copy2(world, backup)
print(f"Backup created: {backup}")

feature_wall = r'''
    <!-- ========================================================= -->
    <!-- Stereo VIO feature wall                                  -->
    <!-- ========================================================= -->

    <model name="vio_feature_wall">
      <static>true</static>

      <!-- Wall is 3 m in front of the drone -->
      <pose>3.0 0 1.5 0 0 0</pose>

      <link name="wall_link">

        <collision name="collision">
          <geometry>
            <box>
              <size>0.10 8.0 3.0</size>
            </box>
          </geometry>
        </collision>

        <visual name="visual">
          <geometry>
            <box>
              <size>0.10 8.0 3.0</size>
            </box>
          </geometry>

          <material>
            <ambient>0.20 0.20 0.20 1</ambient>
            <diffuse>0.30 0.30 0.30 1</diffuse>
            <specular>0.10 0.10 0.10 1</specular>
          </material>
        </visual>

        <!-- High-contrast vertical features -->

        <visual name="feature_1">
          <pose>-0.06 -3.0 0.0 0 0 0</pose>
          <geometry>
            <box>
              <size>0.015 0.08 2.5</size>
            </box>
          </geometry>
          <material>
            <ambient>0.90 0.90 0.90 1</ambient>
            <diffuse>0.90 0.90 0.90 1</diffuse>
          </material>
        </visual>

        <visual name="feature_2">
          <pose>-0.06 -2.0 0.8 0 0 0</pose>
          <geometry>
            <box>
              <size>0.015 0.08 0.8</size>
            </box>
          </geometry>
          <material>
            <ambient>0.90 0.90 0.90 1</ambient>
            <diffuse>0.90 0.90 0.90 1</diffuse>
          </material>
        </visual>

        <visual name="feature_3">
          <pose>-0.06 -1.0 -0.5 0 0 0</pose>
          <geometry>
            <box>
              <size>0.015 0.08 1.8</size>
            </box>
          </geometry>
          <material>
            <ambient>0.90 0.90 0.90 1</ambient>
            <diffuse>0.90 0.90 0.90 1</diffuse>
          </material>
        </visual>

        <visual name="feature_4">
          <pose>-0.06 0.0 0.5 0 0 0</pose>
          <geometry>
            <box>
              <size>0.015 0.08 1.0</size>
            </box>
          </geometry>
          <material>
            <ambient>0.90 0.90 0.90 1</ambient>
            <diffuse>0.90 0.90 0.90 1</diffuse>
          </material>
        </visual>

        <visual name="feature_5">
          <pose>-0.06 1.0 -0.6 0 0 0</pose>
          <geometry>
            <box>
              <size>0.015 0.08 1.5</size>
            </box>
          </geometry>
          <material>
            <ambient>0.90 0.90 0.90 1</ambient>
            <diffuse>0.90 0.90 0.90 1</diffuse>
          </material>
        </visual>

        <visual name="feature_6">
          <pose>-0.06 2.0 0.7 0 0 0</pose>
          <geometry>
            <box>
              <size>0.015 0.08 0.9</size>
            </box>
          </geometry>
          <material>
            <ambient>0.90 0.90 0.90 1</ambient>
            <diffuse>0.90 0.90 0.90 1</diffuse>
          </material>
        </visual>

        <visual name="feature_7">
          <pose>-0.06 3.0 -0.3 0 0 0</pose>
          <geometry>
            <box>
              <size>0.015 0.08 1.2</size>
            </box>
          </geometry>
          <material>
            <ambient>0.90 0.90 0.90 1</ambient>
            <diffuse>0.90 0.90 0.90 1</diffuse>
          </material>
        </visual>

      </link>
    </model>

'''

marker = "    <!-- Ground -->"

if marker not in text:
    raise SystemExit("ERROR: Could not find Ground marker in world file")

text = text.replace(marker, feature_wall + marker, 1)

world.write_text(text)

print()
print("SUCCESS: Stereo VIO feature wall added.")
print(f"World:  {world}")
print(f"Backup: {backup}")
print()
print("Restart Gazebo for the change to take effect.")
