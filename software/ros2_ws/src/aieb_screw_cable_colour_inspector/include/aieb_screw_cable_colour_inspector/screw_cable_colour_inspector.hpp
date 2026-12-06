#ifndef AIEB_SCREW_CABLE_COLOUR_INSPECTOR__SCREW_CABLE_COLOUR_INSPECTOR_HPP_
#define AIEB_SCREW_CABLE_COLOUR_INSPECTOR__SCREW_CABLE_COLOUR_INSPECTOR_HPP_

#include <memory>
#include <string>
#include <vector>

#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/image.hpp>
#include <vision_msgs/msg/detection2_d_array.hpp>
#include <std_msgs/msg/string.hpp>

#include <message_filters/subscriber.h>
#include <message_filters/synchronizer.h>
#include <message_filters/sync_policies/approximate_time.h>

#include <cv_bridge/cv_bridge.h>
#include <opencv2/opencv.hpp>

namespace aieb_screw_cable_colour_inspector
{

class ScrewCableColourInspector : public rclcpp::Node
{
public:
  ScrewCableColourInspector();

private:
  using Image = sensor_msgs::msg::Image;
  using Detections = vision_msgs::msg::Detection2DArray;

  using SyncPolicy =
    message_filters::sync_policies::ApproximateTime<Image, Detections>;

  using Synchronizer = message_filters::Synchronizer<SyncPolicy>;

  void synchronized_callback(
    const Image::ConstSharedPtr & image_msg,
    const Detections::ConstSharedPtr & detection_msg);

  void inspect_image(
    const cv::Mat & image,
    const Detections::ConstSharedPtr & detections);

  std::string detect_colour(
    const cv::Mat & hsv_image,
    const cv::Rect & search_box);

  cv::Rect create_search_box(
    const cv::Rect & screw_box,
    int upward_steps) const;

  message_filters::Subscriber<Image> image_sub_;
  message_filters::Subscriber<Detections> detection_sub_;

  std::shared_ptr<Synchronizer> synchronizer_;

  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr result_pub_;

  int search_step_pixels_;
  int maximum_search_distance_pixels_;
  int minimum_colour_pixels_;
  double minimum_colour_coverage_;

  double brown_min_hue_;
  double brown_max_hue_;
  double blue_min_hue_;
  double blue_max_hue_;
  double green_min_hue_;
  double green_max_hue_;
  double yellow_min_hue_;
  double yellow_max_hue_;
};

}  // namespace aieb_screw_cable_colour_inspector

#endif
