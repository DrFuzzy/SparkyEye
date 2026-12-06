cmake_minimum_required(VERSION 3.8)

project(aieb_class_manager)

if(CMAKE_COMPILER_IS_GNUCXX OR
   CMAKE_CXX_COMPILER_ID MATCHES "Clang")

    add_compile_options(-Wall -Wextra -Wpedantic)

endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(vision_msgs REQUIRED)

add_executable(aieb_class_manager_node
    src/class_manager_node.cpp
)

target_include_directories(aieb_class_manager_node PUBLIC
    include
)

ament_target_dependencies(
    aieb_class_manager_node
    rclcpp
    vision_msgs
)

install(
    TARGETS aieb_class_manager_node
    DESTINATION lib/${PROJECT_NAME}
)

install(
    DIRECTORY include/
    DESTINATION include
)

ament_package()
