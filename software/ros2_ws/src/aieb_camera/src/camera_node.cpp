#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/msg/image.hpp"
#include "sensor_msgs/msg/camera_info.hpp"

#include "message_filters/subscriber.h"
#include "message_filters/synchronizer.h"
#include "message_filters/sync_policies/approximate_time.h"

#include "rmw/qos_profiles.h"

using namespace std::chrono_literals;

class AIEBCameraNode : public rclcpp::Node
{
public:

    using Image = sensor_msgs::msg::Image;
    using SyncPolicy =
        message_filters::sync_policies::ApproximateTime<Image, Image>;

    AIEBCameraNode()
    : Node("aieb_camera_node")
    {
        // Configurable camera topics
        const auto rgb_topic =
            declare_parameter<std::string>(
                "rgb_topic",
                "/camera/camera/color/image_raw"
            );

        const auto depth_topic =
            declare_parameter<std::string>(
                "depth_topic",
                "/camera/camera/depth/image_rect_raw"
            );

        const auto rgb_info_topic =
            declare_parameter<std::string>(
                "rgb_info_topic",
                "/camera/camera/color/camera_info"
            );

        const auto depth_info_topic =
            declare_parameter<std::string>(
                "depth_info_topic",
                "/camera/camera/depth/camera_info"
            );

        // RGB and depth subscribers using sensor-data QoS
        rgb_sub_.subscribe(
            this,
            rgb_topic,
            rmw_qos_profile_sensor_data
        );

        depth_sub_.subscribe(
            this,
            depth_topic,
            rmw_qos_profile_sensor_data
        );

        // Approximate timestamp synchronisation
        synchronizer_ =
            std::make_shared<message_filters::Synchronizer<SyncPolicy>>(
                SyncPolicy(10),
                rgb_sub_,
                depth_sub_
            );

        synchronizer_->registerCallback(
            std::bind(
                &AIEBCameraNode::synchronized_callback,
                this,
                std::placeholders::_1,
                std::placeholders::_2
            )
        );

        // Camera calibration subscriptions
        rgb_info_sub_ =
            create_subscription<sensor_msgs::msg::CameraInfo>(
                rgb_info_topic,
                rclcpp::SensorDataQoS(),
                std::bind(
                    &AIEBCameraNode::rgb_info_callback,
                    this,
                    std::placeholders::_1
                )
            );

        depth_info_sub_ =
            create_subscription<sensor_msgs::msg::CameraInfo>(
                depth_info_topic,
                rclcpp::SensorDataQoS(),
                std::bind(
                    &AIEBCameraNode::depth_info_callback,
                    this,
                    std::placeholders::_1
                )
            );

        // Status timer
        status_timer_ = create_wall_timer(
            5s,
            std::bind(
                &AIEBCameraNode::status_callback,
                this
            )
        );

        RCLCPP_INFO(
            get_logger(),
            "AIEB RGB-D synchronisation initialised."
        );

        RCLCPP_INFO(
            get_logger(),
            "RGB topic: %s",
            rgb_topic.c_str()
        );

        RCLCPP_INFO(
            get_logger(),
            "Depth topic: %s",
            depth_topic.c_str()
        );
    }

private:

    uint64_t synchronized_pairs_ = 0;
    uint64_t rgb_info_count_ = 0;
    uint64_t depth_info_count_ = 0;

    int64_t timestamp_difference_sum_ns_ = 0;
    int64_t maximum_timestamp_difference_ns_ = 0;

    static int64_t timestamp_ns(
        const builtin_interfaces::msg::Time & stamp)
    {
        return static_cast<int64_t>(stamp.sec) * 1000000000LL
             + static_cast<int64_t>(stamp.nanosec);
    }

    // Called only when RGB and depth messages are matched
    void synchronized_callback(
        const Image::ConstSharedPtr & rgb,
        const Image::ConstSharedPtr & depth)
    {
        ++synchronized_pairs_;

        const int64_t rgb_time =
            timestamp_ns(rgb->header.stamp);

        const int64_t depth_time =
            timestamp_ns(depth->header.stamp);

        const int64_t difference =
            std::llabs(rgb_time - depth_time);

        timestamp_difference_sum_ns_ += difference;

        if (difference > maximum_timestamp_difference_ns_)
        {
            maximum_timestamp_difference_ns_ = difference;
        }
    }

    void rgb_info_callback(
        const sensor_msgs::msg::CameraInfo::ConstSharedPtr)
    {
        ++rgb_info_count_;
    }

    void depth_info_callback(
        const sensor_msgs::msg::CameraInfo::ConstSharedPtr)
    {
        ++depth_info_count_;
    }

    void status_callback()
    {
        const double average_difference_ms =
            synchronized_pairs_ > 0
            ? static_cast<double>(
                timestamp_difference_sum_ns_
              ) / synchronized_pairs_ / 1e6
            : 0.0;

        const double maximum_difference_ms =
            static_cast<double>(
                maximum_timestamp_difference_ns_
            ) / 1e6;

        RCLCPP_INFO(
            get_logger(),
            "========== AIEB RGB-D STATUS =========="
        );

        RCLCPP_INFO(
            get_logger(),
            "Synchronised RGB-D pairs: %lu",
            static_cast<unsigned long>(synchronized_pairs_)
        );

        RCLCPP_INFO(
            get_logger(),
            "Average timestamp difference: %.3f ms",
            average_difference_ms
        );

        RCLCPP_INFO(
            get_logger(),
            "Maximum timestamp difference: %.3f ms",
            maximum_difference_ms
        );

        RCLCPP_INFO(
            get_logger(),
            "RGB calibration messages: %lu",
            static_cast<unsigned long>(rgb_info_count_)
        );

        RCLCPP_INFO(
            get_logger(),
            "Depth calibration messages: %lu",
            static_cast<unsigned long>(depth_info_count_)
        );

        RCLCPP_INFO(
            get_logger(),
            "========================================"
        );

        synchronized_pairs_ = 0;
        rgb_info_count_ = 0;
        depth_info_count_ = 0;

        timestamp_difference_sum_ns_ = 0;
        maximum_timestamp_difference_ns_ = 0;
    }

    // Message-filter subscribers
    message_filters::Subscriber<Image> rgb_sub_;
    message_filters::Subscriber<Image> depth_sub_;

    // Synchronizer
    std::shared_ptr<
        message_filters::Synchronizer<SyncPolicy>
    > synchronizer_;

    // Calibration subscribers
    rclcpp::Subscription<
        sensor_msgs::msg::CameraInfo
    >::SharedPtr rgb_info_sub_;

    rclcpp::Subscription<
        sensor_msgs::msg::CameraInfo
    >::SharedPtr depth_info_sub_;

    // Status timer
    rclcpp::TimerBase::SharedPtr status_timer_;
};


int main(int argc, char * argv[])
{
    rclcpp::init(argc, argv);

    auto node = std::make_shared<AIEBCameraNode>();

    rclcpp::spin(node);

    rclcpp::shutdown();

    return 0;
}
