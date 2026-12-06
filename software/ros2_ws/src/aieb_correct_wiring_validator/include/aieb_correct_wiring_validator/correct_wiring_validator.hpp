#ifndef AIEB_CORRECT_WIRING_VALIDATOR__CORRECT_WIRING_VALIDATOR_HPP_
#define AIEB_CORRECT_WIRING_VALIDATOR__CORRECT_WIRING_VALIDATOR_HPP_

#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/string.hpp>

#include <string>
#include <map>

class CorrectWiringValidator : public rclcpp::Node
{
public:
  CorrectWiringValidator();

private:

  // Receive terminal-specific cable colour observations
  void observationCallback(
    const std_msgs::msg::String::ConstSharedPtr message);

  // Validate cable-to-terminal assignments
  std::string validateWiring(const std::string & observation);

  // Publish validation results
  void publishResult(const std::string & result);

  // ROS subscription
  rclcpp::Subscription<std_msgs::msg::String>::SharedPtr
    observation_subscription_;

  // ROS publishers
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr
    status_publisher_;

  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr
    report_publisher_;
};

#endif  // AIEB_CORRECT_WIRING_VALIDATOR__CORRECT_WIRING_VALIDATOR_HPP_
