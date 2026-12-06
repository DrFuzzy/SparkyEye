#include "aieb_correct_wiring_validator/correct_wiring_validator.hpp"

#include <sstream>
#include <map>
#include <vector>

CorrectWiringValidator::CorrectWiringValidator()
: Node("aieb_correct_wiring_validator")
{
  observation_subscription_ =
    this->create_subscription<std_msgs::msg::String>(
    "/aieb/cable/terminal_colour_observations",
    10,
    std::bind(
      &CorrectWiringValidator::observationCallback,
      this,
      std::placeholders::_1));

  status_publisher_ =
    this->create_publisher<std_msgs::msg::String>(
    "/aieb/wiring/validation_status",
    10);

  report_publisher_ =
    this->create_publisher<std_msgs::msg::String>(
    "/aieb/wiring/validation_report",
    10);

  RCLCPP_INFO(
    this->get_logger(),
    "AIEB Correct Wiring Validator started.");
}


// --------------------------------------------------
// OBSERVATION CALLBACK
// --------------------------------------------------

void CorrectWiringValidator::observationCallback(
  const std_msgs::msg::String::ConstSharedPtr message)
{
  const std::string result = validateWiring(message->data);

  publishResult(result);

  RCLCPP_INFO(
    this->get_logger(),
    "Correct wiring validation: %s",
    result.find("OVERALL=PASS") != std::string::npos
    ? "PASS" : "FAIL");
}


// --------------------------------------------------
// WIRING VALIDATION
// --------------------------------------------------

std::string CorrectWiringValidator::validateWiring(
  const std::string & observation)
{
  std::map<std::string, std::string> assignments;

  std::stringstream input(observation);
  std::string item;

  // Parse terminal-colour assignments.
  while (std::getline(input, item, ';')) {

    const std::size_t separator = item.find('=');

    if (separator == std::string::npos) {
      return "FAIL|REASON=INVALID_OBSERVATION_FORMAT";
    }

    const std::string terminal = item.substr(0, separator);
    const std::string colour = item.substr(separator + 1);

    if (terminal.empty() || colour.empty()) {
      return "FAIL|REASON=EMPTY_TERMINAL_OR_COLOUR";
    }

    if (terminal != "ST01" &&
        terminal != "ST02" &&
        terminal != "ST03")
    {
      return "FAIL|REASON=UNKNOWN_TERMINAL";
    }

    if (colour != "BROWN" &&
        colour != "BLUE" &&
        colour != "GREEN_YELLOW")
    {
      return "FAIL|REASON=UNKNOWN_CABLE_COLOUR";
    }

    if (assignments.count(terminal) > 0) {
      return "FAIL|REASON=DUPLICATE_TERMINAL";
    }

    assignments[terminal] = colour;
  }

  // Require exactly three terminal assignments.
  if (assignments.size() != 3) {
    return "FAIL|REASON=INCOMPLETE_TERMINAL_OBSERVATION";
  }

  // Expected wiring.
  const std::map<std::string, std::string> expected = {
    {"ST01", "BROWN"},
    {"ST02", "BLUE"},
    {"ST03", "GREEN_YELLOW"}
  };

  const bool st01_pass = assignments["ST01"] == expected.at("ST01");
  const bool st02_pass = assignments["ST02"] == expected.at("ST02");
  const bool st03_pass = assignments["ST03"] == expected.at("ST03");

  const bool overall_pass =
    st01_pass && st02_pass && st03_pass;

  std::ostringstream report;

  report
    << "ST01_LIVE=" << (st01_pass ? "PASS" : "FAIL")
    << "|OBSERVED=" << assignments["ST01"]

    << "|ST02_NEUTRAL=" << (st02_pass ? "PASS" : "FAIL")
    << "|OBSERVED=" << assignments["ST02"]

    << "|ST03_EARTH=" << (st03_pass ? "PASS" : "FAIL")
    << "|OBSERVED=" << assignments["ST03"]

    << "|OVERALL=" << (overall_pass ? "PASS" : "FAIL");

  return report.str();
}


// --------------------------------------------------
// PUBLISH VALIDATION RESULTS
// --------------------------------------------------

void CorrectWiringValidator::publishResult(
  const std::string & result)
{
  std_msgs::msg::String report_message;
  report_message.data = result;

  report_publisher_->publish(report_message);

  std_msgs::msg::String status_message;

  status_message.data =
    (result.find("OVERALL=PASS") != std::string::npos)
    ? "PASS" : "FAIL";

  status_publisher_->publish(status_message);
}
