#include <rclcpp/rclcpp.hpp>

#include <sensor_msgs/msg/image.hpp>
#include <vision_msgs/msg/detection2_d_array.hpp>

#include <memory>
#include <string>

#include "aieb_perception/detection_backend.hpp"

using std::placeholders::_1;

class AIEBPerceptionNode : public rclcpp::Node
{
public:

    AIEBPerceptionNode()
        : Node("aieb_perception_node")
    {
        // Parameters

        image_topic_ = declare_parameter<std::string>(
            "image_topic",
            "/camera/camera/color/image_raw");

        detection_topic_ = declare_parameter<std::string>(
            "detection_topic",
            "/aieb/detections");

        // Detection backend

        backend_ =
            std::make_unique<aieb_perception::PlaceholderBackend>();

        // Detection publisher

        detection_pub_ =
            create_publisher<
                vision_msgs::msg::Detection2DArray>(
                    detection_topic_, 10);

        // Camera subscriber

        image_sub_ =
            create_subscription<sensor_msgs::msg::Image>(
                image_topic_,
                rclcpp::SensorDataQoS(),
                std::bind(
                    &AIEBPerceptionNode::image_callback,
                    this,
                    _1));

        // Status timer

        status_timer_ = create_wall_timer(
            std::chrono::seconds(5),
            std::bind(
                &AIEBPerceptionNode::print_status,
                this));

        RCLCPP_INFO(
            get_logger(),
            "AIEB Perception Node initialised.");

        RCLCPP_INFO(
            get_logger(),
            "Image topic: %s",
            image_topic_.c_str());

        RCLCPP_INFO(
            get_logger(),
            "Detection topic: %s",
            detection_topic_.c_str());
    }

private:

    void image_callback(
        const sensor_msgs::msg::Image::SharedPtr msg)
    {
        image_count_++;

        if (msg->width == 0 || msg->height == 0)
        {
            invalid_images_++;
            return;
        }

        // Run the selected detection backend.

        auto detections = backend_->infer(msg);

        // Publish detection results.

        detection_pub_->publish(detections);

        processed_images_++;
    }

    void print_status()
    {
        RCLCPP_INFO(
            get_logger(),
            "========== AIEB PERCEPTION STATUS ==========");

        RCLCPP_INFO(
            get_logger(),
            "Images received: %lu",
            image_count_);

        RCLCPP_INFO(
            get_logger(),
            "Images processed: %lu",
            processed_images_);

        RCLCPP_INFO(
            get_logger(),
            "Invalid images: %lu",
            invalid_images_);

        RCLCPP_INFO(
            get_logger(),
            "============================================");
    }

    std::string image_topic_;
    std::string detection_topic_;

    uint64_t image_count_ = 0;
    uint64_t processed_images_ = 0;
    uint64_t invalid_images_ = 0;

    std::unique_ptr<aieb_perception::DetectionBackend>
        backend_;

    rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr
        image_sub_;

    rclcpp::Publisher<
        vision_msgs::msg::Detection2DArray>::SharedPtr
        detection_pub_;

    rclcpp::TimerBase::SharedPtr status_timer_;
};


int main(int argc, char **argv)
{
    rclcpp::init(argc, argv);

    rclcpp::spin(
        std::make_shared<AIEBPerceptionNode>());

    rclcpp::shutdown();

    return 0;
}
