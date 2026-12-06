#include <memory>
#include <string>
#include <sstream>
#include <chrono>

#include "rclcpp/rclcpp.hpp"
#include "vision_msgs/msg/detection3_d_array.hpp"
#include "std_msgs/msg/string.hpp"

#include "aieb_scene_manager/scene_manager.hpp"

using namespace std::chrono_literals;

class SceneManagerNode : public rclcpp::Node
{
public:

    SceneManagerNode()
        : Node("aieb_scene_manager_node")
    {
        registry_ = std::make_shared<
            aieb_scene_manager::SceneRegistry>();

        detection_sub_ =
            create_subscription<
                vision_msgs::msg::Detection3DArray>(
                "/aieb/spatial/objects",
                10,
                std::bind(
                    &SceneManagerNode::detectionCallback,
                    this,
                    std::placeholders::_1));

        scene_pub_ =
            create_publisher<std_msgs::msg::String>(
                "/aieb/scene/summary",
                10);

        timer_ = create_wall_timer(
            1s,
            std::bind(
                &SceneManagerNode::publishScene,
                this));

        RCLCPP_INFO(
            get_logger(),
            "AIEB Scene Manager started.");
    }

private:

    void detectionCallback(
        const vision_msgs::msg::Detection3DArray::SharedPtr msg)
    {
        const int64_t timestamp_ns =
            rclcpp::Time(msg->header.stamp).nanoseconds();

        for (const auto &detection : msg->detections)
        {
            if (detection.results.empty())
            {
                continue;
            }

            const auto &result = detection.results.front();

            const std::string class_name =
                result.hypothesis.class_id;

            const double confidence =
                result.hypothesis.score;

            const auto &position =
                detection.bbox.center.position;

            registry_->updateObject(
                class_name,
                confidence,
                position.x,
                position.y,
                position.z,
                timestamp_ns);
        }

        registry_->removeExpiredObjects(
            this->now().nanoseconds(),
            3'000'000'000LL);
    }

    void publishScene()
    {
        std_msgs::msg::String output;

        std::ostringstream stream;

        const auto &objects = registry_->getObjects();

        stream << "AIEB_SCENE";
        stream << "|object_count=" << objects.size();

        for (const auto &object : objects)
        {
            stream
                << "|ID=" << object.id
                << ",CLASS=" << object.class_name
                << ",CONF=" << object.confidence
                << ",X=" << object.x
                << ",Y=" << object.y
                << ",Z=" << object.z;
        }

        output.data = stream.str();

        scene_pub_->publish(output);

        RCLCPP_INFO_THROTTLE(
            get_logger(),
            *get_clock(),
            5000,
            "Scene contains %zu objects.",
            objects.size());
    }

    std::shared_ptr<aieb_scene_manager::SceneRegistry>
        registry_;

    rclcpp::Subscription<
        vision_msgs::msg::Detection3DArray>::SharedPtr
        detection_sub_;

    rclcpp::Publisher<
        std_msgs::msg::String>::SharedPtr
        scene_pub_;

    rclcpp::TimerBase::SharedPtr timer_;
};

int main(int argc, char **argv)
{
    rclcpp::init(argc, argv);

    rclcpp::spin(
        std::make_shared<SceneManagerNode>());

    rclcpp::shutdown();

    return 0;
}
