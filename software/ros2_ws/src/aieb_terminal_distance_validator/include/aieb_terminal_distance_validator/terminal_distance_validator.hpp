#ifndef AIEB_TERMINAL_DISTANCE_VALIDATOR__TERMINAL_DISTANCE_VALIDATOR_HPP_
#define AIEB_TERMINAL_DISTANCE_VALIDATOR__TERMINAL_DISTANCE_VALIDATOR_HPP_

#include <rclcpp/rclcpp.hpp>

#include <vision_msgs/msg/detection3_d_array.hpp>
#include <std_msgs/msg/string.hpp>

#include <string>

class TerminalDistanceValidator : public rclcpp::Node
{
public:
  TerminalDistanceValidator();

private:

  // Receive quantity-validated spatial detections
  void spatialObjectsCallback(
    const vision_msgs::msg::Detection3DArray::ConstSharedPtr message);

  // Calculate 3D Euclidean distance in millimetres
  double calculateDistance(
    const vision_msgs::msg::Detection3D & first,
    const vision_msgs::msg::Detection3D & second) const;

  // Publish distance validation results
  void publishResult(const std::string & result);

  // ROS subscription
  rclcpp::Subscription<
    vision_msgs::msg::Detection3DArray>::SharedPtr spatial_subscription_;

  // ROS publisher
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr status_publisher_;

  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr report_publisher_;
};

#endif  // AIEB_TERMINAL_DISTANCE_VALIDATOR__TERMINAL_DISTANCE_VALIDATOR_HPP_
