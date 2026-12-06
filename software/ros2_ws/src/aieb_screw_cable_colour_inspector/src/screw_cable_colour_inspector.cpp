#include "aieb_screw_cable_colour_inspector/screw_cable_colour_inspector.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <sstream>
#include <utility>

#include <rclcpp/qos.hpp>

namespace aieb_screw_cable_colour_inspector
{

ScrewCableColourInspector::ScrewCableColourInspector()
: Node("screw_cable_colour_inspector")
{
  search_step_pixels_ =
    declare_parameter<int>("search_step_pixels", 5);

  maximum_search_distance_pixels_ =
    declare_parameter<int>("maximum_search_distance_pixels", 150);

  minimum_colour_pixels_ =
    declare_parameter<int>("minimum_colour_pixels", 100);

  minimum_colour_coverage_ =
    declare_parameter<double>("minimum_colour_coverage", 0.15);

  brown_min_hue_ = declare_parameter<double>("brown_min_hue", 5.0);
  brown_max_hue_ = declare_parameter<double>("brown_max_hue", 25.0);

  blue_min_hue_ = declare_parameter<double>("blue_min_hue", 90.0);
  blue_max_hue_ = declare_parameter<double>("blue_max_hue", 135.0);

  green_min_hue_ = declare_parameter<double>("green_min_hue", 35.0);
  green_max_hue_ = declare_parameter<double>("green_max_hue", 90.0);

  yellow_min_hue_ = declare_parameter<double>("yellow_min_hue", 20.0);
  yellow_max_hue_ = declare_parameter<double>("yellow_max_hue", 35.0);

  if (search_step_pixels_ <= 0) {
    RCLCPP_WARN(
      get_logger(),
      "Invalid search step. Using 5 pixels.");
    search_step_pixels_ = 5;
  }

  if (maximum_search_distance_pixels_ < 0) {
    maximum_search_distance_pixels_ = 150;
  }

  result_pub_ = create_publisher<std_msgs::msg::String>(
    "/aieb/cable/terminal_colour_observations", 10);

  image_sub_.subscribe(
    this,
    "/camera/camera/color/image_raw",
    rclcpp::SensorDataQoS().get_rmw_qos_profile());

  detection_sub_.subscribe(
    this,
    "/aieb/detections/validated",
    rclcpp::QoS(10).get_rmw_qos_profile());

  synchronizer_ = std::make_shared<Synchronizer>(
    SyncPolicy(10),
    image_sub_,
    detection_sub_);

  synchronizer_->registerCallback(
    std::bind(
      &ScrewCableColourInspector::synchronized_callback,
      this,
      std::placeholders::_1,
      std::placeholders::_2));

  RCLCPP_INFO(
    get_logger(),
    "AIEB Screw Cable Colour Inspector started.");

  RCLCPP_INFO(
    get_logger(),
    "Search step: %d pixels; provisional maximum distance: %d pixels.",
    search_step_pixels_,
    maximum_search_distance_pixels_);
}


void ScrewCableColourInspector::synchronized_callback(
  const Image::ConstSharedPtr & image_msg,
  const Detections::ConstSharedPtr & detection_msg)
{
  try {
    auto cv_image = cv_bridge::toCvShare(image_msg, "rgb8");

    cv::Mat hsv_image;
    cv::cvtColor(
      cv_image->image,
      hsv_image,
      cv::COLOR_RGB2HSV);

    inspect_image(hsv_image, detection_msg);
  }
  catch (const cv_bridge::Exception & error) {
    RCLCPP_ERROR(
      get_logger(),
      "Image conversion failed: %s",
      error.what());
  }
  catch (const cv::Exception & error) {
    RCLCPP_ERROR(
      get_logger(),
      "OpenCV error: %s",
      error.what());
  }
}


void ScrewCableColourInspector::inspect_image(
  const cv::Mat & hsv_image,
  const Detections::ConstSharedPtr & detections)
{
  cv::Rect socket_box;
  int socket_count = 0;

  std::vector<std::pair<double, cv::Rect>> screw_boxes;

  for (const auto & detection : detections->detections) {
    if (detection.results.empty()) {
      continue;
    }

    const auto & class_id =
      detection.results.front().hypothesis.class_id;

    const auto & bbox = detection.bbox;

    const int x = static_cast<int>(
      std::round(bbox.center.position.x - bbox.size_x / 2.0));

    const int y = static_cast<int>(
      std::round(bbox.center.position.y - bbox.size_y / 2.0));

    const int width = static_cast<int>(
      std::round(bbox.size_x));

    const int height = static_cast<int>(
      std::round(bbox.size_y));

    if (width <= 0 || height <= 0) {
      continue;
    }

    const cv::Rect box(x, y, width, height);

    if (class_id == "socket_rear") {
      socket_box = box;
      ++socket_count;
    }
    else if (class_id == "terminal_screw") {
      screw_boxes.emplace_back(
        bbox.center.position.x,
        box);
    }
  }

  auto publish_rejection =
    [this](const std::string & reason)
    {
      std_msgs::msg::String message;
      message.data = "INVALID;REASON=" + reason;
      result_pub_->publish(message);

      RCLCPP_WARN(
        get_logger(),
        "Inspection rejected: %s",
        reason.c_str());
    };

  if (socket_count != 1) {
    publish_rejection("EXPECTED_ONE_SOCKET_REAR");
    return;
  }

  std::vector<std::pair<double, cv::Rect>> socket_screws;

  for (const auto & screw : screw_boxes) {
    const cv::Point screw_center(
      screw.second.x + screw.second.width / 2,
      screw.second.y + screw.second.height / 2);

    if (socket_box.contains(screw_center)) {
      socket_screws.push_back(screw);
    }
  }

  if (socket_screws.size() != 3) {
    publish_rejection("EXPECTED_THREE_SCREWS_INSIDE_SOCKET");
    return;
  }

  std::sort(
    socket_screws.begin(),
    socket_screws.end(),
    [](const auto & first, const auto & second)
    {
      return first.first < second.first;
    });

  const std::vector<std::string> terminal_names = {
    "ST01", "ST02", "ST03"
  };

  std::ostringstream result;

  for (std::size_t i = 0; i < socket_screws.size(); ++i) {
    const cv::Rect & screw_box = socket_screws[i].second;

    std::string detected_colour = "UNKNOWN";
    int detected_distance = -1;

    for (
      int distance = 0;
      distance <= (i == 2 ? 250 : maximum_search_distance_pixels_);
      distance += search_step_pixels_)
    {
      const int upward_steps =
        distance / search_step_pixels_;

      const cv::Rect search_box =
        create_search_box(screw_box, upward_steps);

      const std::string colour =
        detect_colour(hsv_image, search_box);

      if (colour != "UNKNOWN") {
        detected_colour = colour;
        detected_distance = distance;
        break;
      }
    }

    if (i > 0) {
      result << ";";
    }

    result
      << terminal_names[i]
      << "="
      << detected_colour;

    RCLCPP_INFO(
      get_logger(),
      "%s: colour=%s, search distance=%d pixels",
      terminal_names[i].c_str(),
      detected_colour.c_str(),
      detected_distance);
  }

  std_msgs::msg::String message;
  message.data = result.str();

  result_pub_->publish(message);

  RCLCPP_INFO(
    get_logger(),
    "Colour observations: %s",
    message.data.c_str());
}


std::string ScrewCableColourInspector::detect_colour(
  const cv::Mat & hsv_image,
  const cv::Rect & search_box)
{
  const cv::Rect image_bounds(
    0,
    0,
    hsv_image.cols,
    hsv_image.rows);

  const cv::Rect roi =
    search_box & image_bounds;

  if (roi.width <= 0 || roi.height <= 0) {
    return "UNKNOWN";
  }

  const cv::Mat region = hsv_image(roi);

  cv::Mat brown_mask;
  cv::Mat blue_mask;
  cv::Mat green_mask;
  cv::Mat yellow_mask;
  cv::Mat earth_mask;

  cv::inRange(
    region,
    cv::Scalar(brown_min_hue_, 70, 20),
    cv::Scalar(brown_max_hue_, 255, 200),
    brown_mask);

  cv::inRange(
    region,
    cv::Scalar(blue_min_hue_, 70, 30),
    cv::Scalar(blue_max_hue_, 255, 255),
    blue_mask);

  cv::inRange(
    region,
    cv::Scalar(green_min_hue_, 45, 30),
    cv::Scalar(green_max_hue_, 255, 255),
    green_mask);

  cv::inRange(
    region,
    cv::Scalar(yellow_min_hue_, 70, 40),
    cv::Scalar(yellow_max_hue_, 255, 255),
    yellow_mask);

  cv::bitwise_or(
    green_mask,
    yellow_mask,
    earth_mask);

  const int brown_pixels =
    cv::countNonZero(brown_mask);

  const int blue_pixels =
    cv::countNonZero(blue_mask);

  const int earth_pixels =
    cv::countNonZero(earth_mask);

  const int total_pixels =
    roi.width * roi.height;

  const int largest_count =
    std::max({
      brown_pixels,
      blue_pixels,
      earth_pixels
    });

  if (largest_count < minimum_colour_pixels_) {
    return "UNKNOWN";
  }

  const double coverage =
    static_cast<double>(largest_count) /
    static_cast<double>(total_pixels);

  if (coverage < minimum_colour_coverage_) {
    return "UNKNOWN";
  }

  if (
    brown_pixels > blue_pixels &&
    brown_pixels > earth_pixels)
  {
    return "BROWN";
  }

  if (
    blue_pixels > brown_pixels &&
    blue_pixels > earth_pixels)
  {
    return "BLUE";
  }

  if (
    earth_pixels > brown_pixels &&
    earth_pixels > blue_pixels)
  {
    return "GREEN_YELLOW";
  }

  return "UNKNOWN";
}


cv::Rect ScrewCableColourInspector::create_search_box(
  const cv::Rect & screw_box,
  int upward_steps) const
{
  const int upward_offset =
    upward_steps * search_step_pixels_;

  return cv::Rect(
    screw_box.x,
    screw_box.y - screw_box.height - upward_offset,
    screw_box.width,
    screw_box.height);
}

}  // namespace aieb_screw_cable_colour_inspector
