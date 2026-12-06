#include "aieb_cable_colour_detector/cable_colour_detector.hpp"

#include <memory>
#include <rclcpp/rclcpp.hpp>

int main(int argc, char * argv[])
{
  rclcpp::init(argc, argv);

  auto node = std::make_shared<CableColourDetector>();

  rclcpp::spin(node);

  rclcpp::shutdown();

  return 0;
}
