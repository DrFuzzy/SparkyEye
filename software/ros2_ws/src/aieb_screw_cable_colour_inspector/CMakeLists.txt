cmake_minimum_required(VERSION 3.8)
project(aieb_screw_cable_colour_inspector)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(vision_msgs REQUIRED)
find_package(std_msgs REQUIRED)
find_package(cv_bridge REQUIRED)
find_package(message_filters REQUIRED)
find_package(OpenCV REQUIRED)

include_directories(
  include
  ${OpenCV_INCLUDE_DIRS}
)

add_executable(screw_cable_colour_inspector_node
  src/screw_cable_colour_inspector.cpp
  src/screw_cable_colour_inspector_node.cpp
)

ament_target_dependencies(screw_cable_colour_inspector_node
  rclcpp
  sensor_msgs
  vision_msgs
  std_msgs
  cv_bridge
  message_filters
)

target_link_libraries(screw_cable_colour_inspector_node
  ${OpenCV_LIBRARIES}
)

install(
  DIRECTORY include/
  DESTINATION include
)

install(
  TARGETS screw_cable_colour_inspector_node
  DESTINATION lib/${PROJECT_NAME}
)

ament_package()
