cmake_minimum_required(VERSION 3.8)
project(aieb_scene_manager)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(vision_msgs REQUIRED)
find_package(geometry_msgs REQUIRED)
find_package(std_msgs REQUIRED)

include_directories(include)

add_library(scene_registry
  src/scene_manager.cpp
)

target_include_directories(scene_registry PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>
)

add_executable(scene_manager_node
  src/scene_manager_node.cpp
)

target_link_libraries(scene_manager_node
  scene_registry
)

ament_target_dependencies(scene_manager_node
  rclcpp
  vision_msgs
  geometry_msgs
  std_msgs
)

install(
  TARGETS scene_registry scene_manager_node
  EXPORT export_scene_manager
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION lib/${PROJECT_NAME}
)

install(
  DIRECTORY include/
  DESTINATION include
)

ament_export_targets(export_scene_manager HAS_LIBRARY_TARGET)
ament_export_include_directories(include)

ament_package()
