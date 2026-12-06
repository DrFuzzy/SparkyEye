cmake_minimum_required(VERSION 3.8)
project(aieb_good_practice_validator)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(std_msgs REQUIRED)

include_directories(include)

add_library(good_practice_validator
  src/good_practice_validator.cpp
)

ament_target_dependencies(good_practice_validator
  rclcpp
  std_msgs
)

add_executable(good_practice_validator_node
  src/good_practice_validator_node.cpp
)

target_link_libraries(good_practice_validator_node
  good_practice_validator
)

ament_target_dependencies(good_practice_validator_node
  rclcpp
  std_msgs
)

install(
  DIRECTORY include/
  DESTINATION include
)

install(
  TARGETS
    good_practice_validator
    good_practice_validator_node
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION lib/${PROJECT_NAME}
)

ament_package()
