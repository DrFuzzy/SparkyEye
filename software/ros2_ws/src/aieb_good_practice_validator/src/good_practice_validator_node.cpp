#include "aieb_good_practice_validator/good_practice_validator.hpp"

#include <memory>
#include <string>

#include "rclcpp/rclcpp.hpp"
#include "std_msgs/msg/string.hpp"

using aieb_good_practice_validator::GoodPracticeValidator;
using aieb_good_practice_validator::InspectionObservation;

class GoodPracticeValidatorNode : public rclcpp::Node
{
public:
  GoodPracticeValidatorNode()
  : Node("good_practice_validator_node")
  {
    publisher_ = this->create_publisher<std_msgs::msg::String>(
      "/aieb/good_practice/validation", 10);

    subscription_ = this->create_subscription<std_msgs::msg::String>(
      "/aieb/good_practice/visual_evidence",
      10,
      std::bind(
        &GoodPracticeValidatorNode::observationCallback,
        this,
        std::placeholders::_1));

    RCLCPP_INFO(
      this->get_logger(),
      "AIEB Good Practice Validator v2.0 started.");
  }

private:
  void observationCallback(
    const std_msgs::msg::String::SharedPtr message)
  {
    InspectionObservation observation;

    std_msgs::msg::String output;

    if (!validator_.parseObservation(message->data, observation)) {
      output.data =
        "AIEB_GOOD_PRACTICE|STATUS=UNKNOWN|REASON=INVALID_INPUT";

      publisher_->publish(output);

      RCLCPP_WARN(
        this->get_logger(),
        "Received invalid visual evidence.");
      return;
    }

    output.data = validator_.generateReport(observation);

    publisher_->publish(output);

    RCLCPP_INFO(
      this->get_logger(),
      "Published good-practice validation.");
  }

  GoodPracticeValidator validator_;

  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr publisher_;

  rclcpp::Subscription<std_msgs::msg::String>::SharedPtr subscription_;
};


int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);

  rclcpp::spin(
    std::make_shared<GoodPracticeValidatorNode>());

  rclcpp::shutdown();

  return 0;
}
