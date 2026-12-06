#include "aieb_terminal_distance_validator/terminal_distance_validator.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <vector>

TerminalDistanceValidator::TerminalDistanceValidator()
: Node("aieb_terminal_distance_validator")
{
  spatial_subscription_ =
    this->create_subscription<vision_msgs::msg::Detection3DArray>(
    "/aieb/spatial/objects/validated",
    10,
    std::bind(
      &TerminalDistanceValidator::spatialObjectsCallback,
      this,
      std::placeholders::_1));

  status_publisher_ =
    this->create_publisher<std_msgs::msg::String>(
    "/aieb/geometry/terminal_distance_status",
    10);

  report_publisher_ =
    this->create_publisher<std_msgs::msg::String>(
    "/aieb/geometry/terminal_distance_report",
    10);

  RCLCPP_INFO(
    this->get_logger(),
    "AIEB Terminal Distance Validator started.");
}


// --------------------------------------------------
// SPATIAL OBJECT CALLBACK
// --------------------------------------------------

void TerminalDistanceValidator::spatialObjectsCallback(
  const vision_msgs::msg::Detection3DArray::ConstSharedPtr message)
{
  std::vector<vision_msgs::msg::Detection3D> screws;

  int socket_count = 0;

  // Verify object quantity and class composition.
  for (const auto & detection : message->detections) {

    if (detection.results.empty()) {
      publishResult(
        "FAIL|REASON=DETECTION_WITHOUT_CLASS_HYPOTHESIS");
      return;
    }

    const auto * best_hypothesis = &detection.results.front();

    for (const auto & hypothesis : detection.results) {

      if (!std::isfinite(hypothesis.hypothesis.score)) {
        publishResult("FAIL|REASON=INVALID_DETECTION_SCORE");
        return;
      }

      if (hypothesis.hypothesis.score >
          best_hypothesis->hypothesis.score)
      {
        best_hypothesis = &hypothesis;
      }
    }

    const std::string & class_id =
      best_hypothesis->hypothesis.class_id;

    if (class_id == "socket_rear") {
      socket_count++;
    }
    else if (class_id == "terminal_screw") {
      screws.push_back(detection);
    }
    else {
      publishResult(
        "FAIL|REASON=UNEXPECTED_CLASS|CLASS=" + class_id);
      return;
    }
  }

  if (message->detections.size() != 4 ||
      socket_count != 1 ||
      screws.size() != 3)
  {
    publishResult(
      "FAIL|REASON=QUANTITY_MISMATCH"
      "|TOTAL=" + std::to_string(message->detections.size()) +
      "|SOCKET_REAR=" + std::to_string(socket_count) +
      "|TERMINAL_SCREW=" + std::to_string(screws.size()));
    return;
  }

  // Order screws by X coordinate:
  // ST-01 = left, ST-02 = middle, ST-03 = right.
  std::sort(
    screws.begin(),
    screws.end(),
    [](const auto & first, const auto & second) {
      return first.bbox.center.position.x <
             second.bbox.center.position.x;
    });

  // Calculate all three distances.
  const double distance_01_02 =
    calculateDistance(screws[0], screws[1]);

  const double distance_02_03 =
    calculateDistance(screws[1], screws[2]);

  const double distance_01_03 =
    calculateDistance(screws[0], screws[2]);

  // Reference tolerances in millimetres.
  const bool pair_01_02_pass =
    distance_01_02 >= 11.0 && distance_01_02 <= 19.0;

  const bool pair_02_03_pass =
    distance_02_03 >= 27.0 && distance_02_03 <= 33.0;

  const bool pair_01_03_pass =
    distance_01_03 >= 37.0 && distance_01_03 <= 43.0;

  const bool overall_pass =
    pair_01_02_pass &&
    pair_02_03_pass &&
    pair_01_03_pass;

  std::ostringstream report;

  report << std::fixed << std::setprecision(2);

  report
    << "ST01_ST02=" << distance_01_02 << "mm"
    << "|STATUS=" << (pair_01_02_pass ? "PASS" : "FAIL")

    << "|ST02_ST03=" << distance_02_03 << "mm"
    << "|STATUS=" << (pair_02_03_pass ? "PASS" : "FAIL")

    << "|ST01_ST03=" << distance_01_03 << "mm"
    << "|STATUS=" << (pair_01_03_pass ? "PASS" : "FAIL")

    << "|OVERALL=" << (overall_pass ? "PASS" : "FAIL");

  publishResult(report.str());

  RCLCPP_INFO(
    this->get_logger(),
    "Terminal distance validation: %s",
    overall_pass ? "PASS" : "FAIL");
}


// --------------------------------------------------
// 3D EUCLIDEAN DISTANCE
// --------------------------------------------------

double TerminalDistanceValidator::calculateDistance(
  const vision_msgs::msg::Detection3D & first,
  const vision_msgs::msg::Detection3D & second) const
{
  const auto & p1 = first.bbox.center.position;
  const auto & p2 = second.bbox.center.position;

  const double dx = p1.x - p2.x;
  const double dy = p1.y - p2.y;
  const double dz = p1.z - p2.z;

  const double distance_metres =
    std::sqrt(dx * dx + dy * dy + dz * dz);

  return distance_metres * 1000.0;
}


// --------------------------------------------------
// PUBLISH RESULTS
// --------------------------------------------------

void TerminalDistanceValidator::publishResult(
  const std::string & result)
{
  std_msgs::msg::String report_message;
  report_message.data = result;

  report_publisher_->publish(report_message);

  std_msgs::msg::String status_message;

  status_message.data =
    (result.find("OVERALL=PASS") != std::string::npos)
    ? "PASS"
    : "FAIL";

  status_publisher_->publish(status_message);
}
