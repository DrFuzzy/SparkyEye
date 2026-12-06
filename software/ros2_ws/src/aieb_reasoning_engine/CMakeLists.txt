cmake_minimum_required(VERSION 3.8)
project(aieb_reasoning_engine)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(std_msgs REQUIRED)
find_package(vision_msgs REQUIRED)

include_directories(include)

add_library(reasoning_engine
  src/reasoning_engine.cpp
    src/electrical_knowledge_base.cpp
)

ament_target_dependencies(reasoning_engine
  vision_msgs
)

target_include_directories(reasoning_engine PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>
)

add_executable(reasoning_node
  src/reasoning_node.cpp
)

target_link_libraries(reasoning_node
  reasoning_engine
)

ament_target_dependencies(reasoning_node
  rclcpp
  std_msgs
  vision_msgs
)

install(
  TARGETS reasoning_engine reasoning_node
  EXPORT export_reasoning_engine
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION lib/${PROJECT_NAME}
)

install(
  DIRECTORY include/
  DESTINATION include
)

ament_export_targets(export_reasoning_engine HAS_LIBRARY_TARGET)
ament_export_include_directories(include)

ament_package()
