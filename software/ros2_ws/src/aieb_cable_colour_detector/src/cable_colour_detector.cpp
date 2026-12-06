#include "aieb_cable_colour_detector/cable_colour_detector.hpp"

#include <cv_bridge/cv_bridge.h>
#include <sensor_msgs/image_encodings.hpp>

#include <sstream>
#include <string>

CableColourDetector::CableColourDetector()
: Node("aieb_cable_colour_detector")
{
  color_subscription_ =
    this->create_subscription<sensor_msgs::msg::Image>(
    "/camera/camera/color/image_raw",
    rclcpp::SensorDataQoS(),
    std::bind(
      &CableColourDetector::colorImageCallback,
      this,
      std::placeholders::_1));

  detection_publisher_ =
    this->create_publisher<std_msgs::msg::String>(
    "/aieb/cable/colour_detections",
    10);

  RCLCPP_INFO(
    this->get_logger(),
    "AIEB Cable Colour Detector started.");
}


// --------------------------------------------------
// RGB IMAGE CALLBACK
// --------------------------------------------------

void CableColourDetector::colorImageCallback(
  const sensor_msgs::msg::Image::ConstSharedPtr message)
{
  try {
    cv_bridge::CvImageConstPtr cv_image =
      cv_bridge::toCvShare(
      message,
      sensor_msgs::image_encodings::RGB8);

    processColorImage(cv_image->image);
  }
  catch (const cv_bridge::Exception & error) {
    RCLCPP_ERROR(
      this->get_logger(),
      "RGB image conversion failed: %s",
      error.what());
  }
}


// --------------------------------------------------
// BROWN CABLE DETECTION
// --------------------------------------------------

cv::Mat CableColourDetector::detectBrownCable(
  const cv::Mat & hsv)
{
  cv::Mat mask;

  cv::inRange(
    hsv,
    cv::Scalar(5, 70, 20),
    cv::Scalar(25, 255, 200),
    mask);

  return mask;
}


// --------------------------------------------------
// BLUE CABLE DETECTION
// --------------------------------------------------

cv::Mat CableColourDetector::detectBlueCable(
  const cv::Mat & hsv)
{
  cv::Mat mask;

  cv::inRange(
    hsv,
    cv::Scalar(90, 70, 30),
    cv::Scalar(135, 255, 255),
    mask);

  return mask;
}


// --------------------------------------------------
// GREEN/YELLOW EARTH CABLE DETECTION
// --------------------------------------------------

cv::Mat CableColourDetector::detectEarthCable(
  const cv::Mat & hsv)
{
  cv::Mat green_mask;
  cv::Mat yellow_mask;
  cv::Mat earth_mask;

  cv::inRange(
    hsv,
    cv::Scalar(35, 45, 30),
    cv::Scalar(90, 255, 255),
    green_mask);

  cv::inRange(
    hsv,
    cv::Scalar(20, 70, 40),
    cv::Scalar(35, 255, 255),
    yellow_mask);

  cv::bitwise_or(
    green_mask,
    yellow_mask,
    earth_mask);

  return earth_mask;
}


// --------------------------------------------------
// PROCESS RGB IMAGE
// --------------------------------------------------

void CableColourDetector::processColorImage(
  const cv::Mat & image)
{
  if (image.empty()) {
    return;
  }

  cv::Mat hsv;

  cv::cvtColor(
    image,
    hsv,
    cv::COLOR_RGB2HSV);

  cv::Mat brown_mask = detectBrownCable(hsv);
  cv::Mat blue_mask = detectBlueCable(hsv);
  cv::Mat earth_mask = detectEarthCable(hsv);

  // Remove small isolated noise.
  cv::Mat kernel = cv::getStructuringElement(
    cv::MORPH_ELLIPSE,
    cv::Size(5, 5));

  cv::morphologyEx(
    brown_mask,
    brown_mask,
    cv::MORPH_OPEN,
    kernel);

  cv::morphologyEx(
    blue_mask,
    blue_mask,
    cv::MORPH_OPEN,
    kernel);

  cv::morphologyEx(
    earth_mask,
    earth_mask,
    cv::MORPH_OPEN,
    kernel);

  // Count detected colour pixels.
  int brown_pixels = cv::countNonZero(brown_mask);
  int blue_pixels = cv::countNonZero(blue_mask);
  int earth_pixels = cv::countNonZero(earth_mask);

  // Require a minimum number of pixels.
  const int minimum_pixels = 100;

  bool brown_detected = brown_pixels >= minimum_pixels;
  bool blue_detected = blue_pixels >= minimum_pixels;
  bool earth_detected = earth_pixels >= minimum_pixels;

  std::ostringstream result;

  result
    << "BROWN_LIVE_ST01="
    << (brown_detected ? "DETECTED" : "NOT_DETECTED")
    << ";BROWN_PIXELS=" << brown_pixels

    << ";BLUE_NEUTRAL_ST02="
    << (blue_detected ? "DETECTED" : "NOT_DETECTED")
    << ";BLUE_PIXELS=" << blue_pixels

    << ";GREEN_YELLOW_EARTH_ST03="
    << (earth_detected ? "COLOUR_PRESENT" : "NOT_DETECTED")
    << ";EARTH_PIXELS=" << earth_pixels;

  publishDetections(result.str());
}


// --------------------------------------------------
// PUBLISH DETECTIONS
// --------------------------------------------------

void CableColourDetector::publishDetections(
  const std::string & result)
{
  std_msgs::msg::String message;

  message.data = result;

  detection_publisher_->publish(message);
}
