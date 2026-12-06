#include <rclcpp/rclcpp.hpp>

#include <vision_msgs/msg/detection2_d_array.hpp>

#include <memory>
#include <string>

#include "aieb_class_manager/class_registry.hpp"

using std::placeholders::_1;

class AIEBClassManagerNode : public rclcpp::Node
{
public:

    AIEBClassManagerNode()
        : Node("aieb_class_manager_node")
    {
        input_topic_ = declare_parameter<std::string>(
            "input_topic",
            "/aieb/detections");

        output_topic_ = declare_parameter<std::string>(
            "output_topic",
            "/aieb/detections/validated");

        detection_sub_ =
            create_subscription<
                vision_msgs::msg::Detection2DArray>(
                    input_topic_,
                    10,
                    std::bind(
                        &AIEBClassManagerNode::detection_callback,
                        this,
                        _1));

        detection_pub_ =
            create_publisher<
                vision_msgs::msg::Detection2DArray>(
                    output_topic_,
                    10);

        RCLCPP_INFO(
            get_logger(),
            "AIEB Class Manager initialised.");

        RCLCPP_INFO(
            get_logger(),
            "Registered electrical classes: %zu",
            aieb_class_manager::ClassRegistry::CLASS_COUNT);
    }

private:

    void detection_callback(
        const vision_msgs::msg::Detection2DArray::SharedPtr msg)
    {
        vision_msgs::msg::Detection2DArray validated;

        validated.header = msg->header;
        
        RCLCPP_INFO(
    get_logger(),
    "INPUT FRAME: sec=%d nanosec=%u | detections=%zu",
    msg->header.stamp.sec,
    msg->header.stamp.nanosec,
    msg->detections.size());

        for (auto detection : msg->detections)
        {
        
        for (const auto& result : detection.results)
{
    RCLCPP_INFO(
        get_logger(),
        "INPUT DETECTION: class_id='%s' confidence=%.3f",
        result.hypothesis.class_id.c_str(),
        result.hypothesis.score);
}
        
            bool accepted = false;

            for (auto& hypothesis : detection.results)
            {
                const auto* object =
                    aieb_class_manager::ClassRegistry::find_by_name(
                        hypothesis.hypothesis.class_id);

                if (object == nullptr)
                {
                    try
                    {
                        const int id = std::stoi(
                            hypothesis.hypothesis.class_id);

                        object =
                            aieb_class_manager::ClassRegistry::find_by_id(id);
                    }
                    catch (...)
                    {
                        continue;
                    }
                }

                if (object == nullptr)
                    continue;
                    
                RCLCPP_INFO(
    get_logger(),
    "REGISTRY MATCH: class='%s' confidence=%.3f threshold=%.3f",
    object->name.c_str(),
    hypothesis.hypothesis.score,
    object->confidence_threshold);
                

                if (hypothesis.hypothesis.score <
                    object->confidence_threshold)
                {
                
                 RCLCPP_WARN(
        get_logger(),
        "REJECTED: class='%s' confidence=%.3f threshold=%.3f",
        object->name.c_str(),
        hypothesis.hypothesis.score,
        object->confidence_threshold);
                
                    continue;
                }

                // Store the canonical class name for downstream modules.
                hypothesis.hypothesis.class_id = object->name;

                accepted = true;
                RCLCPP_INFO(
    get_logger(),
    "ACCEPTED: class='%s' confidence=%.3f",
    object->name.c_str(),
    hypothesis.hypothesis.score);
                break;
            }

            if (accepted)
            {
                validated.detections.push_back(detection);
            }
        }
        
        RCLCPP_INFO(
    get_logger(),
    "OUTPUT FRAME: accepted detections=%zu",
    validated.detections.size());
        
        detection_pub_->publish(validated);
    }

    std::string input_topic_;
    std::string output_topic_;

    rclcpp::Subscription<
        vision_msgs::msg::Detection2DArray>::SharedPtr
        detection_sub_;

    rclcpp::Publisher<
        vision_msgs::msg::Detection2DArray>::SharedPtr
        detection_pub_;
};


int main(int argc, char **argv)
{
    rclcpp::init(argc, argv);

    rclcpp::spin(
        std::make_shared<AIEBClassManagerNode>());

    rclcpp::shutdown();

    return 0;
}
