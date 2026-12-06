cmake_minimum_required(VERSION 3.8)

project(aieb_perception)

if(CMAKE_COMPILER_IS_GNUCXX OR
   CMAKE_CXX_COMPILER_ID MATCHES "Clang")

    add_compile_options(-Wall -Wextra -Wpedantic)

endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(vision_msgs REQUIRED)

add_executable(aieb_perception_node
    src/perception_node.cpp
)

target_include_directories(aieb_perception_node PUBLIC
    include
)

ament_target_dependencies(
    aieb_perception_node
    rclcpp
    sensor_msgs
    vision_msgs
)

install(
    TARGETS aieb_perception_node
    DESTINATION lib/${PROJECT_NAME}
)

install(
    DIRECTORY include/
    DESTINATION include
)

ament_package()
