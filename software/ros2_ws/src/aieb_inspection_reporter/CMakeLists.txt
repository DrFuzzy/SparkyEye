cmake_minimum_required(VERSION 3.8)
project(aieb_inspection_reporter)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(std_msgs REQUIRED)

include_directories(include)

add_library(inspection_reporter
  src/inspection_reporter.cpp
)

target_compile_features(inspection_reporter PUBLIC cxx_std_17)

add_executable(inspection_reporter_node
  src/inspection_reporter_node.cpp
)

target_compile_features(inspection_reporter_node PUBLIC cxx_std_17)

ament_target_dependencies(inspection_reporter_node
  rclcpp
  std_msgs
)

target_link_libraries(inspection_reporter_node
  inspection_reporter
)

install(TARGETS
  inspection_reporter
  inspection_reporter_node
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION lib/${PROJECT_NAME}
)

install(DIRECTORY include/
  DESTINATION include
)

ament_package()
