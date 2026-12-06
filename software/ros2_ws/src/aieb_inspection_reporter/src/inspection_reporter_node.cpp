#include "aieb_inspection_reporter/inspection_reporter.hpp"

#include <memory>
#include <string>

#include "rclcpp/rclcpp.hpp"
#include "std_msgs/msg/string.hpp"

class InspectionReporterNode : public rclcpp::Node
{
public:
  InspectionReporterNode()
  : Node("aieb_inspection_reporter_node")
  {
    report_publisher_ =
      this->create_publisher<std_msgs::msg::String>(
      "/aieb/inspection/report", 10);

    scene_subscription_ =
      this->create_subscription<std_msgs::msg::String>(
      "/aieb/scene/summary", 10,
      [this](const std_msgs::msg::String::SharedPtr msg) {
        scene_ = msg->data;
        publishReport();
      });

    findings_subscription_ =
      this->create_subscription<std_msgs::msg::String>(
      "/aieb/reasoning/findings", 10,
      [this](const std_msgs::msg::String::SharedPtr msg) {
        findings_ = msg->data;
        publishReport();
      });

    decisions_subscription_ =
      this->create_subscription<std_msgs::msg::String>(
      "/aieb/decision/recommendations", 10,
      [this](const std_msgs::msg::String::SharedPtr msg) {
        decisions_ = msg->data;
        publishReport();
      });

    RCLCPP_INFO(
      this->get_logger(),
      "AIEB Inspection Reporter started.");
  }

private:
  void publishReport()
  {
    if (scene_.empty() || findings_.empty() || decisions_.empty()) {
      return;
    }

    aieb_inspection_reporter::InspectionReporter reporter;

    auto message = std_msgs::msg::String();

    message.data = reporter.generateReport(
      scene_, findings_, decisions_);

    report_publisher_->publish(message);

    RCLCPP_INFO(
      this->get_logger(),
      "Inspection report published.");
  }

  std::string scene_;
  std::string findings_;
  std::string decisions_;

  aieb_inspection_reporter::InspectionReporter reporter_;

  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr
    report_publisher_;

  rclcpp::Subscription<std_msgs::msg::String>::SharedPtr
    scene_subscription_;

  rclcpp::Subscription<std_msgs::msg::String>::SharedPtr
    findings_subscription_;

  rclcpp::Subscription<std_msgs::msg::String>::SharedPtr
    decisions_subscription_;
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);

  rclcpp::spin(
    std::make_shared<InspectionReporterNode>());

  rclcpp::shutdown();

  return 0;
}
