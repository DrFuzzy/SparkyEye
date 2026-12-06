#include <memory>

#include <rclcpp/rclcpp.hpp>

#include "aieb_screw_cable_colour_inspector/screw_cable_colour_inspector.hpp"

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);

  auto node =
    std::make_shared<
      aieb_screw_cable_colour_inspector::ScrewCableColourInspector>();

  rclcpp::spin(node);

  rclcpp::shutdown();
  return 0;
}
