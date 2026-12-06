#include "aieb_object_quantity_validator/object_quantity_validator.hpp"

#include <functional>
#include <memory>
#include <string>

#include "rclcpp/rclcpp.hpp"
#include "std_msgs/msg/string.hpp"
#include "vision_msgs/msg/detection3_d_array.hpp"

using aieb_object_quantity_validator::ObjectQuantityValidator;

class ObjectQuantityValidatorNode : public rclcpp::Node
{
public:
  ObjectQuantityValidatorNode()
  : Node("aieb_object_quantity_validator_node")
  {
    validated_publisher_ =
      this->create_publisher<vision_msgs::msg::Detection3DArray>(
      "/aieb/spatial/objects/validated", 10);

    status_publisher_ =
      this->create_publisher<std_msgs::msg::String>(
      "/aieb/spatial/validation_status", 10);

    subscription_ =
      this->create_subscription<vision_msgs::msg::Detection3DArray>(
      "/aieb/spatial/objects",
      10,
      std::bind(
        &ObjectQuantityValidatorNode::spatialCallback,
        this,
        std::placeholders::_1));

    RCLCPP_INFO(
      this->get_logger(),
      "AIEB Object Quantity Validator started.");
  }

private:
  void spatialCallback(
    const vision_msgs::msg::Detection3DArray::SharedPtr message)
  {
    std::string status;

    const bool valid = validator_.validate(*message, status);

    std_msgs::msg::String status_message;
    status_message.data = status;

    status_publisher_->publish(status_message);

    if (!valid) {
      RCLCPP_WARN(
        this->get_logger(),
        "Spatial objects rejected: %s",
        status.c_str());
      return;
    }

    validated_publisher_->publish(*message);

    RCLCPP_INFO(
      this->get_logger(),
      "Spatial objects validated and forwarded.");
  }

  ObjectQuantityValidator validator_;

  rclcpp::Subscription<
    vision_msgs::msg::Detection3DArray>::SharedPtr subscription_;

  rclcpp::Publisher<
    vision_msgs::msg::Detection3DArray>::SharedPtr validated_publisher_;

  rclcpp::Publisher<
    std_msgs::msg::String>::SharedPtr status_publisher_;
};


int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);

  rclcpp::spin(
    std::make_shared<ObjectQuantityValidatorNode>());

  rclcpp::shutdown();

  return 0;
}
