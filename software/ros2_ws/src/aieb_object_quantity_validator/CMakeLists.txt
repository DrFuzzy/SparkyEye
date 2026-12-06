cmake_minimum_required(VERSION 3.8)
project(aieb_object_quantity_validator)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(std_msgs REQUIRED)
find_package(vision_msgs REQUIRED)

include_directories(include)

add_library(object_quantity_validator
  src/object_quantity_validator.cpp
)

ament_target_dependencies(object_quantity_validator
  vision_msgs
)

add_executable(object_quantity_validator_node
  src/object_quantity_validator_node.cpp
)

target_link_libraries(object_quantity_validator_node
  object_quantity_validator
)

ament_target_dependencies(object_quantity_validator_node
  rclcpp
  std_msgs
  vision_msgs
)

install(
  DIRECTORY include/
  DESTINATION include
)

install(
  TARGETS
    object_quantity_validator
    object_quantity_validator_node
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION lib/${PROJECT_NAME}
)

ament_package()
