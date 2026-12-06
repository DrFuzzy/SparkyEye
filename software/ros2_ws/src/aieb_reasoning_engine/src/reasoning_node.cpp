#include <memory>
#include <sstream>
#include <string>

#include "rclcpp/rclcpp.hpp"
#include "std_msgs/msg/string.hpp"

#include "aieb_reasoning_engine/reasoning_engine.hpp"

class ReasoningNode : public rclcpp::Node
{
public:

    ReasoningNode()
        : Node("aieb_reasoning_engine_node")
    {
        engine_ =
            std::make_shared<
                aieb_reasoning_engine::ReasoningEngine>();

        scene_sub_ =
            create_subscription<std_msgs::msg::String>(
                "/aieb/scene/summary",
                10,
                std::bind(
                    &ReasoningNode::sceneCallback,
                    this,
                    std::placeholders::_1));
                    
        spatial_sub_ =
            create_subscription<
                vision_msgs::msg::Detection3DArray>(
                "/aieb/spatial/objects/validated",
                10,
                std::bind(
                    &ReasoningNode::spatialCallback,
                    this,
                    std::placeholders::_1));
                    
                wiring_sub_ =
            create_subscription<std_msgs::msg::String>(
                "/aieb/cable/terminal_colour_observations",
                10,
                std::bind(
                    &ReasoningNode::wiringCallback,
                    this,
                    std::placeholders::_1));

        findings_pub_ =
            create_publisher<std_msgs::msg::String>(
                "/aieb/reasoning/findings",
                10);

        RCLCPP_INFO(
            get_logger(),
            "AIEB Reasoning Engine started.");
    }

private:

        void spatialCallback(
        const vision_msgs::msg::Detection3DArray::SharedPtr msg)
    {
        const auto findings =
            engine_->analyzeSpatialObjects(*msg);

        std::ostringstream output;

        output << "AIEB_SPATIAL_FINDINGS";
        output << "|finding_count=" << findings.size();

        for (const auto &finding : findings)
        {
            output
                << "|CODE=" << finding.code
                << ",SEVERITY=" << finding.severity
                << ",MESSAGE=" << finding.message;
        }

        std_msgs::msg::String result;

        result.data = output.str();

        findings_pub_->publish(result);

        RCLCPP_INFO_THROTTLE(
            get_logger(),
            *get_clock(),
            5000,
            "Spatial reasoning produced %zu findings.",
            findings.size());
    }
    
    
        void wiringCallback(
        const std_msgs::msg::String::SharedPtr msg)
    {
        const auto findings =
            engine_->analyzeWiring(msg->data);

        std::ostringstream output;

        output << "AIEB_WIRING_FINDINGS";
        output << "|finding_count=" << findings.size();

        for (const auto &finding : findings)
        {
            output
                << "|CODE=" << finding.code
                << ",SEVERITY=" << finding.severity
                << ",MESSAGE=" << finding.message;
        }

        std_msgs::msg::String result;

        result.data = output.str();

        findings_pub_->publish(result);

        RCLCPP_INFO_THROTTLE(
            get_logger(),
            *get_clock(),
            5000,
            "Wiring reasoning produced %zu findings.",
            findings.size());
    }

    void sceneCallback(
        const std_msgs::msg::String::SharedPtr msg)
    {
        const auto findings =
            engine_->analyzeScene(msg->data);

        std::ostringstream output;

        output << "AIEB_FINDINGS";
        output << "|finding_count=" << findings.size();

        for (const auto &finding : findings)
        {
            output
                << "|CODE=" << finding.code
                << ",SEVERITY=" << finding.severity
                << ",MESSAGE=" << finding.message;
        }

        std_msgs::msg::String result;

        result.data = output.str();

        findings_pub_->publish(result);

        RCLCPP_INFO_THROTTLE(
            get_logger(),
            *get_clock(),
            5000,
            "Reasoning produced %zu findings.",
            findings.size());
    }

    std::shared_ptr<
        aieb_reasoning_engine::ReasoningEngine> engine_;

    rclcpp::Subscription<
        std_msgs::msg::String>::SharedPtr scene_sub_;
        
    rclcpp::Subscription<
        vision_msgs::msg::Detection3DArray>::SharedPtr spatial_sub_;
        
        rclcpp::Subscription<
        std_msgs::msg::String>::SharedPtr wiring_sub_;

    rclcpp::Publisher<
        std_msgs::msg::String>::SharedPtr findings_pub_;
};

int main(int argc, char **argv)
{
    rclcpp::init(argc, argv);

    rclcpp::spin(
        std::make_shared<ReasoningNode>());

    rclcpp::shutdown();

    return 0;
}
