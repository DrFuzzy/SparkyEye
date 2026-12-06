#include <rclcpp/rclcpp.hpp>

#include <sensor_msgs/msg/image.hpp>
#include <sensor_msgs/msg/camera_info.hpp>
#include <geometry_msgs/msg/point_stamped.hpp>
#include <std_msgs/msg/float32.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std::chrono_literals;

class AIEBGeometryNode : public rclcpp::Node
{
public:
    AIEBGeometryNode()
    : Node("aieb_geometry_node")
    {
        depth_topic_ = declare_parameter<std::string>(
            "depth_topic",
            "/camera/camera/depth/image_rect_raw");

        camera_info_topic_ = declare_parameter<std::string>(
            "camera_info_topic",
            "/camera/camera/depth/camera_info");

        depth_scale_ = declare_parameter<double>(
            "depth_scale", 0.001);

        sample_radius_ = declare_parameter<int>(
            "sample_radius", 2);

        min_valid_samples_ = declare_parameter<int>(
            "min_valid_samples", 13);

        min_depth_m_ = declare_parameter<double>(
            "min_depth_m", 0.10);

        max_depth_m_ = declare_parameter<double>(
            "max_depth_m", 5.0);

        max_depth_stddev_m_ = declare_parameter<double>(
            "max_depth_stddev_m", 0.015);

        const int window_size = 2 * sample_radius_ + 1;
        const int max_window_samples = window_size * window_size;

        if (depth_scale_ <= 0.0 ||
            sample_radius_ < 0 ||
            min_valid_samples_ < 1 ||
            min_valid_samples_ > max_window_samples ||
            min_depth_m_ <= 0.0 ||
            max_depth_m_ <= min_depth_m_ ||
            max_depth_stddev_m_ <= 0.0)
        {
            throw std::runtime_error(
                "Invalid AIEB geometry parameters.");
        }

        point_pub_ =
            create_publisher<geometry_msgs::msg::PointStamped>(
                "/aieb/geometry/center_point", 10);

        confidence_pub_ =
            create_publisher<std_msgs::msg::Float32>(
                "/aieb/geometry/measurement_confidence", 10);

        camera_info_sub_ =
            create_subscription<sensor_msgs::msg::CameraInfo>(
                camera_info_topic_,
                rclcpp::SensorDataQoS(),
                std::bind(
                    &AIEBGeometryNode::camera_info_callback,
                    this,
                    std::placeholders::_1));

        depth_sub_ =
            create_subscription<sensor_msgs::msg::Image>(
                depth_topic_,
                rclcpp::SensorDataQoS(),
                std::bind(
                    &AIEBGeometryNode::depth_callback,
                    this,
                    std::placeholders::_1));

        status_timer_ = create_wall_timer(
            5s,
            std::bind(
                &AIEBGeometryNode::print_status,
                this));

        RCLCPP_INFO(get_logger(),
            "AIEB Geometry v2 initialised.");

        RCLCPP_INFO(get_logger(),
            "Depth topic: %s", depth_topic_.c_str());

        RCLCPP_INFO(get_logger(),
            "Camera calibration: %s",
            camera_info_topic_.c_str());

        RCLCPP_INFO(get_logger(),
            "Depth scale: %.6f m/unit", depth_scale_);

        RCLCPP_INFO(get_logger(),
            "Sampling window: %d x %d",
            window_size, window_size);

        RCLCPP_INFO(get_logger(),
            "Minimum valid samples: %d",
            min_valid_samples_);

        RCLCPP_INFO(get_logger(),
            "Maximum depth standard deviation: %.4f m",
            max_depth_stddev_m_);
    }

private:

    void camera_info_callback(
        const sensor_msgs::msg::CameraInfo::SharedPtr msg)
    {
        camera_info_ = msg;
    }

    void depth_callback(
        const sensor_msgs::msg::Image::SharedPtr msg)
    {
        image_count_++;

        if (!camera_info_)
        {
            RCLCPP_WARN_THROTTLE(
                get_logger(), *get_clock(), 5000,
                "Waiting for depth camera calibration.");
            return;
        }

        if (camera_info_->width != msg->width ||
            camera_info_->height != msg->height)
        {
            invalid_count_++;
            return;
        }

        if (msg->encoding != "16UC1")
        {
            RCLCPP_ERROR_THROTTLE(
                get_logger(), *get_clock(), 5000,
                "Unsupported depth encoding: %s",
                msg->encoding.c_str());
            invalid_count_++;
            return;
        }

        const size_t width = msg->width;
        const size_t height = msg->height;

        if (width == 0 || height == 0 ||
            msg->step < width * 2 ||
            msg->data.size() < msg->step * height)
        {
            invalid_count_++;
            return;
        }

        const int u = static_cast<int>(width / 2);
        const int v = static_cast<int>(height / 2);

        std::vector<double> depths_m;
        depths_m.reserve(
            static_cast<size_t>(
                2 * sample_radius_ + 1) *
            static_cast<size_t>(
                2 * sample_radius_ + 1));

        int total_samples = 0;

        // Collect valid depth samples around image centre.
        for (int dy = -sample_radius_;
             dy <= sample_radius_; dy++)
        {
            for (int dx = -sample_radius_;
                 dx <= sample_radius_; dx++)
            {
                const int px = u + dx;
                const int py = v + dy;

                if (px < 0 || px >= static_cast<int>(width) ||
                    py < 0 || py >= static_cast<int>(height))
                {
                    continue;
                }

                total_samples++;

                const size_t offset =
                    static_cast<size_t>(py) * msg->step +
                    static_cast<size_t>(px) * 2;

                const uint8_t b0 = msg->data[offset];
                const uint8_t b1 = msg->data[offset + 1];

                uint16_t raw_depth;

                if (msg->is_bigendian)
                {
                    raw_depth =
                        (static_cast<uint16_t>(b0) << 8) |
                        static_cast<uint16_t>(b1);
                }
                else
                {
                    raw_depth =
                        static_cast<uint16_t>(b0) |
                        (static_cast<uint16_t>(b1) << 8);
                }

                if (raw_depth == 0)
                {
                    continue;
                }

                const double depth_m =
                    static_cast<double>(raw_depth) *
                    depth_scale_;

                if (depth_m < min_depth_m_ ||
                    depth_m > max_depth_m_)
                {
                    continue;
                }

                depths_m.push_back(depth_m);
            }
        }

        const int valid_samples =
            static_cast<int>(depths_m.size());

        last_valid_samples_ = valid_samples;

        last_valid_ratio_ =
            total_samples > 0
            ? static_cast<double>(valid_samples) /
              static_cast<double>(total_samples)
            : 0.0;

        // Reject insufficient depth samples.
        if (valid_samples < min_valid_samples_)
        {
            invalid_count_++;
            insufficient_count_++;
            return;
        }

        // Sort samples to calculate the median.
        std::sort(depths_m.begin(), depths_m.end());

        double median_depth;

        if (valid_samples % 2 == 0)
        {
            median_depth =
                (depths_m[valid_samples / 2 - 1] +
                 depths_m[valid_samples / 2]) / 2.0;
        }
        else
        {
            median_depth =
                depths_m[valid_samples / 2];
        }

        // Calculate mean and standard deviation.
        double sum = 0.0;

        for (double depth : depths_m)
        {
            sum += depth;
        }

        const double mean =
            sum / static_cast<double>(valid_samples);

        double squared_error_sum = 0.0;

        for (double depth : depths_m)
        {
            const double difference = depth - mean;
            squared_error_sum += difference * difference;
        }

        const double depth_stddev =
            std::sqrt(
                squared_error_sum /
                static_cast<double>(valid_samples));

        last_depth_stddev_ = depth_stddev;

        // Reject measurements with excessive variation.
        if (depth_stddev > max_depth_stddev_m_)
        {
            invalid_count_++;
            noisy_count_++;
            return;
        }

        // Camera intrinsic parameters.
        const double fx = camera_info_->k[0];
        const double fy = camera_info_->k[4];
        const double cx = camera_info_->k[2];
        const double cy = camera_info_->k[5];

        if (!std::isfinite(fx) ||
            !std::isfinite(fy) ||
            !std::isfinite(cx) ||
            !std::isfinite(cy) ||
            fx <= 0.0 || fy <= 0.0)
        {
            invalid_count_++;
            return;
        }

        // 3D back-projection.
        const double Z = median_depth;
        const double X = (u - cx) * Z / fx;
        const double Y = (v - cy) * Z / fy;

        // Heuristic confidence score, between 0 and 1.
        const double confidence =
            last_valid_ratio_ *
            std::exp(-depth_stddev /
                     max_depth_stddev_m_);

        // Publish 3D point.
        geometry_msgs::msg::PointStamped point;

        point.header = msg->header;
        point.point.x = X;
        point.point.y = Y;
        point.point.z = Z;

        point_pub_->publish(point);

        // Publish measurement confidence.
        std_msgs::msg::Float32 confidence_msg;
        confidence_msg.data =
            static_cast<float>(confidence);

        confidence_pub_->publish(confidence_msg);

        valid_count_++;

        last_x_ = X;
        last_y_ = Y;
        last_z_ = Z;
        last_confidence_ = confidence;
    }

    void print_status()
    {
        RCLCPP_INFO(
            get_logger(),
            "========== AIEB GEOMETRY V2 STATUS ==========");

        RCLCPP_INFO(
            get_logger(),
            "Depth images received: %lu", image_count_);

        RCLCPP_INFO(
            get_logger(),
            "Valid 3D measurements: %lu", valid_count_);

        RCLCPP_INFO(
            get_logger(),
            "Invalid measurements: %lu", invalid_count_);

        RCLCPP_INFO(
            get_logger(),
            "Insufficient samples: %lu", insufficient_count_);

        RCLCPP_INFO(
            get_logger(),
            "Excessive depth variation: %lu", noisy_count_);

        RCLCPP_INFO(
            get_logger(),
            "Latest valid depth samples: %d",
            last_valid_samples_);

        RCLCPP_INFO(
            get_logger(),
            "Latest valid sample ratio: %.2f%%",
            last_valid_ratio_ * 100.0);

        RCLCPP_INFO(
            get_logger(),
            "Latest depth standard deviation: %.5f m",
            last_depth_stddev_);

        if (valid_count_ > 0)
        {
            RCLCPP_INFO(
                get_logger(),
                "Latest 3D point: X=%.4f Y=%.4f Z=%.4f m",
                last_x_, last_y_, last_z_);

            RCLCPP_INFO(
                get_logger(),
                "Latest measurement confidence: %.3f",
                last_confidence_);
        }

        RCLCPP_INFO(
            get_logger(),
            "==============================================");
    }

    std::string depth_topic_;
    std::string camera_info_topic_;

    double depth_scale_;
    int sample_radius_;
    int min_valid_samples_;

    double min_depth_m_;
    double max_depth_m_;
    double max_depth_stddev_m_;

    uint64_t image_count_ = 0;
    uint64_t valid_count_ = 0;
    uint64_t invalid_count_ = 0;
    uint64_t insufficient_count_ = 0;
    uint64_t noisy_count_ = 0;

    int last_valid_samples_ = 0;

    double last_valid_ratio_ = 0.0;
    double last_depth_stddev_ = 0.0;
    double last_confidence_ = 0.0;

    double last_x_ = 0.0;
    double last_y_ = 0.0;
    double last_z_ = 0.0;

    sensor_msgs::msg::CameraInfo::SharedPtr camera_info_;

    rclcpp::Subscription<
        sensor_msgs::msg::CameraInfo>::SharedPtr camera_info_sub_;

    rclcpp::Subscription<
        sensor_msgs::msg::Image>::SharedPtr depth_sub_;

    rclcpp::Publisher<
        geometry_msgs::msg::PointStamped>::SharedPtr point_pub_;

    rclcpp::Publisher<
        std_msgs::msg::Float32>::SharedPtr confidence_pub_;

    rclcpp::TimerBase::SharedPtr status_timer_;
};


int main(int argc, char **argv)
{
    rclcpp::init(argc, argv);

    rclcpp::spin(
        std::make_shared<AIEBGeometryNode>());

    rclcpp::shutdown();

    return 0;
}
