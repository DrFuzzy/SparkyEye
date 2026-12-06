#include "aieb_terminal_distance_validator/terminal_distance_validator.hpp"

#include <memory>
#include <rclcpp/rclcpp.hpp>

int main(int argc, char * argv[])
{
  rclcpp::init(argc, argv);

  auto node = std::make_shared<TerminalDistanceValidator>();

  rclcpp::spin(node);

  rclcpp::shutdown();

  return 0;
}
