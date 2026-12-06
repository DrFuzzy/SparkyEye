cmake_minimum_required(VERSION 3.8)
project(aieb_geometry)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(geometry_msgs REQUIRED)
find_package(std_msgs REQUIRED)

add_executable(aieb_geometry_node
  src/geometry_node.cpp
)

ament_target_dependencies(aieb_geometry_node
  rclcpp
  sensor_msgs
  geometry_msgs
  std_msgs
)

install(TARGETS
  aieb_geometry_node
  DESTINATION lib/${PROJECT_NAME}
)

ament_package()
