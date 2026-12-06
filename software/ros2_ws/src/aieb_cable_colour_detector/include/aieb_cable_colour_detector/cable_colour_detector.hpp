#ifndef AIEB_CABLE_COLOUR_DETECTOR__CABLE_COLOUR_DETECTOR_HPP_
#define AIEB_CABLE_COLOUR_DETECTOR__CABLE_COLOUR_DETECTOR_HPP_

#include <rclcpp/rclcpp.hpp>

#include <sensor_msgs/msg/image.hpp>
#include <std_msgs/msg/string.hpp>

#include <opencv2/opencv.hpp>

#include <string>

class CableColourDetector : public rclcpp::Node
{
public:
  CableColourDetector();

private:

  // RGB camera callback
  void colorImageCallback(
    const sensor_msgs::msg::Image::ConstSharedPtr message);

  // Image processing
  void processColorImage(const cv::Mat & image);

  // Cable colour detection
  cv::Mat detectBrownCable(const cv::Mat & hsv);
  cv::Mat detectBlueCable(const cv::Mat & hsv);
  cv::Mat detectEarthCable(const cv::Mat & hsv);

  // Result publishing
  void publishDetections(const std::string & result);

  // ROS subscription
  rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr
    color_subscription_;

  // ROS publisher
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr
    detection_publisher_;
};

#endif  // AIEB_CABLE_COLOUR_DETECTOR__CABLE_COLOUR_DETECTOR_HPP_
