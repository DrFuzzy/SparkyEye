cmake_minimum_required(VERSION 3.8)
project(aieb_camera)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(std_msgs REQUIRED)
find_package(message_filters REQUIRED)

add_executable(aieb_camera_node
  src/camera_node.cpp
)

ament_target_dependencies(aieb_camera_node
  rclcpp
  sensor_msgs
  std_msgs
  message_filters
)

install(TARGETS
  aieb_camera_node
  DESTINATION lib/${PROJECT_NAME}
)

ament_package()
