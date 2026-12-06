cmake_minimum_required(VERSION 3.8)
project(aieb_correct_wiring_validator)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(std_msgs REQUIRED)

include_directories(include)

add_executable(correct_wiring_validator_node
  src/correct_wiring_validator.cpp
  src/correct_wiring_validator_node.cpp
)

ament_target_dependencies(correct_wiring_validator_node
  rclcpp
  std_msgs
)

install(
  DIRECTORY include/
  DESTINATION include
)

install(
  TARGETS correct_wiring_validator_node
  DESTINATION lib/${PROJECT_NAME}
)

ament_package()
