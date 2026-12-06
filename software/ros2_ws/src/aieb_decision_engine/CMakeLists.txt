cmake_minimum_required(VERSION 3.8)
project(aieb_decision_engine)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(std_msgs REQUIRED)

include_directories(include)

add_library(decision_engine
  src/decision_engine.cpp
)

target_compile_features(decision_engine PUBLIC cxx_std_17)

add_executable(decision_node
  src/decision_node.cpp
)

target_compile_features(decision_node PUBLIC cxx_std_17)

ament_target_dependencies(decision_node
  rclcpp
  std_msgs
)

target_link_libraries(decision_node
  decision_engine
)

install(TARGETS
  decision_engine
  decision_node
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION lib/${PROJECT_NAME}
)

install(DIRECTORY include/
  DESTINATION include
)

ament_package()
