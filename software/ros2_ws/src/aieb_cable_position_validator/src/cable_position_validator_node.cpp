#include "aieb_cable_position_validator/cable_position_validator.hpp"

#include <memory>
#include <string>
#include <functional>

#include "rclcpp/rclcpp.hpp"
#include "std_msgs/msg/string.hpp"

class CablePositionValidatorNode : public rclcpp::Node
{
public:
  CablePositionValidatorNode()
  : Node("aieb_cable_position_validator_node")
  {
    publisher_ = this->create_publisher<std_msgs::msg::String>(
      "/aieb/good_practice/cable_position_validation", 10);

    subscription_ = this->create_subscription<std_msgs::msg::String>(
      "/aieb/good_practice/cable_position_observation",
      10,
      std::bind(
        &CablePositionValidatorNode::observationCallback,
        this,
        std::placeholders::_1));

    RCLCPP_INFO(
      this->get_logger(),
      "AIEB Cable Position Validator v2.0 started.");
  }

private:
  void observationCallback(
    const std_msgs::msg::String::SharedPtr message)
  {
    aieb_cable_position_validator::CablePositionObservation observation;

    std::string report;

    if (!validator_.parseObservation(message->data, observation)) {
      report =
        "AIEB_CABLE_POSITION|VERSION=2.0|OVERALL=UNKNOWN"
        "|REASON=INVALID_OR_INCOMPLETE_OBSERVATION";

      RCLCPP_WARN(
        this->get_logger(),
        "Received invalid cable position observation.");
    } else {
      report = validator_.generateReport(observation);

      RCLCPP_INFO(
        this->get_logger(),
        "Cable position observation evaluated.");
    }

    std_msgs::msg::String output;
    output.data = report;

    publisher_->publish(output);
  }

  aieb_cable_position_validator::CablePositionValidator validator_;

  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr publisher_;

  rclcpp::Subscription<std_msgs::msg::String>::SharedPtr subscription_;
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);

  rclcpp::spin(
    std::make_shared<CablePositionValidatorNode>());

  rclcpp::shutdown();

  return 0;
}
