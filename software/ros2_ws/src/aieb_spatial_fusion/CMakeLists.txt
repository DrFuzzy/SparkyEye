cmake_minimum_required(VERSION 3.8)
project(aieb_spatial_fusion)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(builtin_interfaces REQUIRED)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(vision_msgs REQUIRED)
find_package(cv_bridge REQUIRED)
find_package(OpenCV REQUIRED)

add_executable(aieb_spatial_fusion_node
  src/spatial_fusion_node.cpp
)

ament_target_dependencies(aieb_spatial_fusion_node
  rclcpp
  sensor_msgs
  vision_msgs
  cv_bridge
  builtin_interfaces
)

target_include_directories(aieb_spatial_fusion_node PRIVATE
  ${OpenCV_INCLUDE_DIRS}
)

target_link_libraries(aieb_spatial_fusion_node
  ${OpenCV_LIBRARIES}
)

install(TARGETS
  aieb_spatial_fusion_node
  DESTINATION lib/${PROJECT_NAME}
)

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  set(ament_cmake_copyright_FOUND TRUE)
  set(ament_cmake_cpplint_FOUND TRUE)
  ament_lint_auto_find_test_dependencies()
endif()

ament_package()
