#include "aieb_correct_wiring_validator/correct_wiring_validator.hpp"

#include <memory>
#include <rclcpp/rclcpp.hpp>

int main(int argc, char * argv[])
{
  rclcpp::init(argc, argv);

  auto node = std::make_shared<CorrectWiringValidator>();

  rclcpp::spin(node);

  rclcpp::shutdown();

  return 0;
}
