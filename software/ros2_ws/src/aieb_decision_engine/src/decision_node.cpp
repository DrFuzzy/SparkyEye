#include "aieb_decision_engine/decision_engine.hpp"

#include <memory>
#include <sstream>
#include <string>

#include "rclcpp/rclcpp.hpp"
#include "std_msgs/msg/string.hpp"

class DecisionNode : public rclcpp::Node
{
public:
  DecisionNode()
  : Node("aieb_decision_engine_node")
  {
    subscription_ = create_subscription<std_msgs::msg::String>(
      "/aieb/reasoning/findings",
      10,
      std::bind(
        &DecisionNode::findingsCallback,
        this,
        std::placeholders::_1));

    publisher_ = create_publisher<std_msgs::msg::String>(
      "/aieb/decision/recommendations",
      10);

    RCLCPP_INFO(get_logger(), "AIEB Decision Engine started");
  }

private:
  void findingsCallback(
    const std_msgs::msg::String::SharedPtr message)
  {
    const auto decisions = engine_.evaluate(message->data);

    std::ostringstream output;
    output << "AIEB_DECISIONS|decision_count="
           << decisions.size();

    for (const auto & decision : decisions) {
      output << "|CODE=" << decision.code
             << ",PRIORITY=" << decision.priority
             << ",RECOMMENDATION=" << decision.recommendation;
    }

    std_msgs::msg::String result;
    result.data = output.str();

    publisher_->publish(result);

    RCLCPP_INFO(
      get_logger(),
      "Published %zu recommendations",
      decisions.size());
  }

  aieb_decision_engine::DecisionEngine engine_;

  rclcpp::Subscription<std_msgs::msg::String>::SharedPtr subscription_;
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr publisher_;
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<DecisionNode>());
  rclcpp::shutdown();
  return 0;
}
