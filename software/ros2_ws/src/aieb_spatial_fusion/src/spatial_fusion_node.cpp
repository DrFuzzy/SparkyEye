#include <rclcpp/rclcpp.hpp>

#include <builtin_interfaces/msg/time.hpp>
#include <functional>
#include <cstdlib>

#include <sensor_msgs/msg/image.hpp>
#include <sensor_msgs/msg/camera_info.hpp>
#include <sensor_msgs/image_encodings.hpp>

#include <vision_msgs/msg/detection2_d_array.hpp>
#include <vision_msgs/msg/detection3_d_array.hpp>
#include <vision_msgs/msg/detection3_d.hpp>

#include <cv_bridge/cv_bridge.h>
#include <opencv2/core.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <limits>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

class SpatialFusionNode : public rclcpp::Node
{
public:
  SpatialFusionNode()
  : Node("aieb_spatial_fusion_node"),
    timestamp_tolerance_ns_(50000000LL),
    max_depth_frames_(30)
  {
    depth_topic_ = "/camera/camera/aligned_depth_to_color/image_raw";
    camera_info_topic_ = "/camera/camera/aligned_depth_to_color/camera_info";
    detections_topic_ = "/aieb/detections/validated";
    output_topic_ = "/aieb/spatial/objects";

    depth_scale_ = 0.001;
    

    depth_sub_ = create_subscription<sensor_msgs::msg::Image>(
      depth_topic_,
      rclcpp::SensorDataQoS(),
      std::bind(
        &SpatialFusionNode::depthCallback,
        this,
        std::placeholders::_1));

    camera_info_sub_ = create_subscription<sensor_msgs::msg::CameraInfo>(
      camera_info_topic_,
      rclcpp::SensorDataQoS(),
      std::bind(
        &SpatialFusionNode::cameraInfoCallback,
        this,
        std::placeholders::_1));

    detections_sub_ = create_subscription<vision_msgs::msg::Detection2DArray>(
      detections_topic_,
      10,
      std::bind(
        &SpatialFusionNode::detectionsCallback,
        this,
        std::placeholders::_1));

    spatial_pub_ =
      create_publisher<vision_msgs::msg::Detection3DArray>(
      output_topic_, 10);

    RCLCPP_INFO(get_logger(), "AIEB Spatial Fusion initialised.");
    RCLCPP_INFO(get_logger(), "Depth topic: %s", depth_topic_.c_str());
    RCLCPP_INFO(get_logger(), "Camera info topic: %s", camera_info_topic_.c_str());
    RCLCPP_INFO(get_logger(), "Detections topic: %s", detections_topic_.c_str());
    RCLCPP_INFO(get_logger(), "Output topic: %s", output_topic_.c_str());
    RCLCPP_INFO(get_logger(), "Timestamp tolerance: 50 ms");
    RCLCPP_INFO(get_logger(), "Depth buffer capacity: %zu frames", max_depth_frames_);
  }

private:
  struct DepthFrame
  {
    sensor_msgs::msg::Image::ConstSharedPtr image;
    int64_t timestamp_ns;
  };

  static int64_t timestampToNs(
    const builtin_interfaces::msg::Time &stamp)
  {
    return static_cast<int64_t>(stamp.sec) * 1000000000LL +
           static_cast<int64_t>(stamp.nanosec);
  }

  void depthCallback(
    const sensor_msgs::msg::Image::ConstSharedPtr msg)
  {
    const int64_t timestamp_ns = timestampToNs(msg->header.stamp);

    {
      std::lock_guard<std::mutex> lock(mutex_);

      depth_buffer_.push_back({msg, timestamp_ns});

      while (depth_buffer_.size() > max_depth_frames_) {
        depth_buffer_.pop_front();
      }
    }

    RCLCPP_DEBUG(
      get_logger(),
      "Depth frame buffered. Timestamp: %ld, buffer size: %zu",
      static_cast<long>(timestamp_ns),
      depth_buffer_.size());
  }

  void cameraInfoCallback(
    const sensor_msgs::msg::CameraInfo::ConstSharedPtr msg)
  {
    std::lock_guard<std::mutex> lock(mutex_);

    fx_ = msg->k[0];
    fy_ = msg->k[4];
    cx_ = msg->k[2];
    cy_ = msg->k[5];

    camera_info_received_ = fx_ > 0.0 && fy_ > 0.0;

    if (camera_info_received_ && !camera_info_logged_) {
      RCLCPP_INFO(
        get_logger(),
        "Camera calibration received: fx=%.3f fy=%.3f cx=%.3f cy=%.3f",
        fx_, fy_, cx_, cy_);

      camera_info_logged_ = true;
    }
  }

  DepthFrame findClosestDepthFrame(int64_t detection_timestamp_ns)
  {
    std::lock_guard<std::mutex> lock(mutex_);

    DepthFrame best_match;
    int64_t smallest_difference = std::numeric_limits<int64_t>::max();

    for (const auto &frame : depth_buffer_) {
      const int64_t difference =
        std::llabs(frame.timestamp_ns - detection_timestamp_ns);

      if (difference < smallest_difference) {
        smallest_difference = difference;
        best_match = frame;
      }
    }

    if (smallest_difference > timestamp_tolerance_ns_) {
  RCLCPP_WARN(
    get_logger(),
    "No timestamp match: detection=%ld closest_depth=%ld "
    "difference=%.2f ms buffer_frames=%zu tolerance=50 ms",
    static_cast<long>(detection_timestamp_ns),
    static_cast<long>(best_match.timestamp_ns),
    static_cast<double>(smallest_difference) / 1e6,
    depth_buffer_.size());

  return {};
}
    RCLCPP_INFO(
      get_logger(),
      "Timestamp match: detection=%ld depth=%ld difference=%.2f ms",
      static_cast<long>(detection_timestamp_ns),
      static_cast<long>(best_match.timestamp_ns),
      static_cast<double>(smallest_difference) / 1e6);

    return best_match;
  }

  double calculateMedianDepth(
    const cv::Mat &depth_image,
    const vision_msgs::msg::BoundingBox2D &bbox)
  {
    const double center_x = bbox.center.position.x;
    const double center_y = bbox.center.position.y;

    const double width = bbox.size_x * 0.30;
    const double height = bbox.size_y * 0.30;

    const int x1 = std::max(
      0, static_cast<int>(center_x - width / 2.0));

    const int y1 = std::max(
      0, static_cast<int>(center_y - height / 2.0));

    const int x2 = std::min(
      depth_image.cols,
      static_cast<int>(center_x + width / 2.0));

    const int y2 = std::min(
      depth_image.rows,
      static_cast<int>(center_y + height / 2.0));

    if (x1 >= x2 || y1 >= y2) {
      return 0.0;
    }

    std::vector<uint16_t> valid_depths;
    valid_depths.reserve(
      static_cast<size_t>((x2 - x1) * (y2 - y1)));

    for (int y = y1; y < y2; ++y) {
      for (int x = x1; x < x2; ++x) {
        const uint16_t depth =
          depth_image.at<uint16_t>(y, x);

        if (depth > 0) {
          valid_depths.push_back(depth);
        }
      }
    }

    if (valid_depths.empty()) {
      return 0.0;
    }

    const size_t middle = valid_depths.size() / 2;

    std::nth_element(
      valid_depths.begin(),
      valid_depths.begin() + middle,
      valid_depths.end());

    return static_cast<double>(valid_depths[middle]) * depth_scale_;
  }

  void detectionsCallback(
    const vision_msgs::msg::Detection2DArray::ConstSharedPtr msg)
  {
    const int64_t detection_timestamp_ns =
      timestampToNs(msg->header.stamp);

    RCLCPP_INFO(
      get_logger(),
      "Received detection message with %zu detections.",
      msg->detections.size());

    const DepthFrame depth_frame =
      findClosestDepthFrame(detection_timestamp_ns);

    if (!depth_frame.image) {
      RCLCPP_WARN(
        get_logger(),
        "No depth frame within 50 ms of detection timestamp.");

      return;
    }

    double fx, fy, cx, cy;
    bool calibration_available;

    {
      std::lock_guard<std::mutex> lock(mutex_);

      fx = fx_;
      fy = fy_;
      cx = cx_;
      cy = cy_;
      calibration_available = camera_info_received_;
    }

    if (!calibration_available) {
      RCLCPP_WARN(
        get_logger(),
        "Camera calibration not received. Cannot calculate 3D positions.");

      return;
    }

    cv_bridge::CvImageConstPtr cv_ptr;

    try {
      cv_ptr = cv_bridge::toCvShare(
        depth_frame.image,
        sensor_msgs::image_encodings::TYPE_16UC1);
    } catch (const cv_bridge::Exception &e) {
      RCLCPP_ERROR(
        get_logger(),
        "Depth conversion failed: %s",
        e.what());

      return;
    }

    const cv::Mat &depth_image = cv_ptr->image;

    vision_msgs::msg::Detection3DArray output;
    output.header = msg->header;

    size_t valid_objects = 0;

    for (const auto &detection : msg->detections) {
      const double u = detection.bbox.center.position.x;
      const double v = detection.bbox.center.position.y;

      const double z = calculateMedianDepth(
        depth_image,
        detection.bbox);

      if (z <= 0.0) {
        RCLCPP_WARN(
          get_logger(),
          "No valid depth found for detection at (%.1f, %.1f).",
          u, v);

        continue;
      }

      const double x = (u - cx) * z / fx;
      const double y = (v - cy) * z / fy;

      vision_msgs::msg::Detection3D spatial_detection;

      spatial_detection.header = msg->header;
      spatial_detection.results = detection.results;
      spatial_detection.id = detection.id;

      spatial_detection.bbox.center.position.x = x;
      spatial_detection.bbox.center.position.y = y;
      spatial_detection.bbox.center.position.z = z;

      spatial_detection.bbox.center.orientation.x = 0.0;
      spatial_detection.bbox.center.orientation.y = 0.0;
      spatial_detection.bbox.center.orientation.z = 0.0;
      spatial_detection.bbox.center.orientation.w = 1.0;

      spatial_detection.bbox.size.x = 0.0;
      spatial_detection.bbox.size.y = 0.0;
      spatial_detection.bbox.size.z = 0.0;

      output.detections.push_back(spatial_detection);
      ++valid_objects;

      RCLCPP_INFO(
        get_logger(),
        "3D object: pixel=(%.1f, %.1f), position=(%.3f, %.3f, %.3f) m",
        u, v, x, y, z);
    }

    spatial_pub_->publish(output);

    RCLCPP_INFO(
      get_logger(),
      "Published %zu spatial objects.",
      valid_objects);
  }

  std::string depth_topic_;
  std::string camera_info_topic_;
  std::string detections_topic_;
  std::string output_topic_;

  double depth_scale_;
  double fx_{0.0};
  double fy_{0.0};
  double cx_{0.0};
  double cy_{0.0};

  bool camera_info_received_{false};
  bool camera_info_logged_{false};

  const int64_t timestamp_tolerance_ns_;
  const size_t max_depth_frames_;

  std::deque<DepthFrame> depth_buffer_;
  std::mutex mutex_;

  rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr depth_sub_;
  rclcpp::Subscription<sensor_msgs::msg::CameraInfo>::SharedPtr camera_info_sub_;
  rclcpp::Subscription<vision_msgs::msg::Detection2DArray>::SharedPtr detections_sub_;

  rclcpp::Publisher<vision_msgs::msg::Detection3DArray>::SharedPtr spatial_pub_;
};

int main(int argc, char **argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<SpatialFusionNode>());
  rclcpp::shutdown();
  return 0;
}
