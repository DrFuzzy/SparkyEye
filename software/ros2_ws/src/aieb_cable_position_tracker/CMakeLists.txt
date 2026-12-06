cmake_minimum_required(VERSION 3.8)
project(aieb_cable_position_tracker)

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(std_msgs REQUIRED)

add_executable(cable_position_tracker_node
  src/cable_position_tracker_node.cpp
)

ament_target_dependencies(cable_position_tracker_node
  rclcpp
  std_msgs
)

install(
  TARGETS cable_position_tracker_node
  DESTINATION lib/${PROJECT_NAME}
)

ament_package()
