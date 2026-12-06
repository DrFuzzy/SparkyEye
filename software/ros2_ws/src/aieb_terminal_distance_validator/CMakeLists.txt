cmake_minimum_required(VERSION 3.8)
project(aieb_terminal_distance_validator)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(vision_msgs REQUIRED)
find_package(std_msgs REQUIRED)

include_directories(include)

add_executable(terminal_distance_validator_node
  src/terminal_distance_validator.cpp
  src/terminal_distance_validator_node.cpp
)

ament_target_dependencies(terminal_distance_validator_node
  rclcpp
  vision_msgs
  std_msgs
)

install(
  DIRECTORY include/
  DESTINATION include
)

install(
  TARGETS terminal_distance_validator_node
  DESTINATION lib/${PROJECT_NAME}
)

ament_package()
