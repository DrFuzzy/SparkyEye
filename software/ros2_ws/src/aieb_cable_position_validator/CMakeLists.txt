cmake_minimum_required(VERSION 3.8)
project(aieb_cable_position_validator)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(std_msgs REQUIRED)

include_directories(include)

add_library(cable_position_validator
  src/cable_position_validator.cpp
)

ament_target_dependencies(cable_position_validator
  rclcpp
  std_msgs
)

add_executable(cable_position_validator_node
  src/cable_position_validator_node.cpp
)

target_link_libraries(cable_position_validator_node
  cable_position_validator
)

ament_target_dependencies(cable_position_validator_node
  rclcpp
  std_msgs
)

install(
  DIRECTORY include/
  DESTINATION include
)

install(
  TARGETS
    cable_position_validator
    cable_position_validator_node
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION lib/${PROJECT_NAME}
)

ament_package()
