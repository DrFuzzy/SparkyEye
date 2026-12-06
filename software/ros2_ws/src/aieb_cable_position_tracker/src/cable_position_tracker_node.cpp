#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/string.hpp>

#include <cmath>
#include <iomanip>
#include <map>
#include <sstream>
#include <string>

class CablePositionTracker : public rclcpp::Node
{
public:
  CablePositionTracker()
  : Node("aieb_cable_position_tracker_node")
  {
    max_displacement_mm_ =
      this->declare_parameter<double>("max_displacement_mm", 1.0);

    min_confidence_ =
      this->declare_parameter<double>("min_confidence", 0.70);

    observation_sub_ = this->create_subscription<std_msgs::msg::String>(
      "/aieb/good_practice/cable_tracking_observation",
      10,
      std::bind(
        &CablePositionTracker::observationCallback,
        this,
        std::placeholders::_1));

    validation_pub_ = this->create_publisher<std_msgs::msg::String>(
      "/aieb/good_practice/cable_tracking_validation", 10);

    RCLCPP_INFO(
      this->get_logger(),
      "AIEB Cable Position Tracker v1.0 started. "
      "Maximum displacement: %.2f mm",
      max_displacement_mm_);
  }

private:
  struct Observation
  {
    std::string track_id;
    double confidence{0.0};
    double x{0.0};
    double y{0.0};
    double z{0.0};
  };

  bool parseNumber(
    const std::map<std::string, std::string> & fields,
    const std::string & key,
    double & value)
  {
    auto it = fields.find(key);
    if (it == fields.end()) {
      return false;
    }

    try {
      size_t used = 0;
      value = std::stod(it->second, &used);

      return used == it->second.size() && std::isfinite(value);
    } catch (...) {
      return false;
    }
  }

  bool parseObservation(
    const std::string & input,
    std::string & stage,
    Observation & observation)
  {
    std::stringstream stream(input);
    std::string token;

    if (!std::getline(stream, token, ';') ||
        token != "CABLE_TRACK")
    {
      return false;
    }

    std::map<std::string, std::string> fields;

    while (std::getline(stream, token, ';')) {
      const auto separator = token.find('=');

      if (separator == std::string::npos || separator == 0) {
        return false;
      }

      const std::string key = token.substr(0, separator);
      const std::string value = token.substr(separator + 1);

      if (fields.count(key) != 0) {
        return false;
      }

      fields[key] = value;
    }

    auto stage_it = fields.find("stage");
    auto id_it = fields.find("track_id");

    if (stage_it == fields.end() || id_it == fields.end()) {
      return false;
    }

    stage = stage_it->second;
    observation.track_id = id_it->second;

    if (stage != "BEFORE" && stage != "AFTER") {
      return false;
    }

    if (observation.track_id.empty()) {
      return false;
    }

    if (!parseNumber(fields, "confidence", observation.confidence) ||
        !parseNumber(fields, "x_mm", observation.x) ||
        !parseNumber(fields, "y_mm", observation.y) ||
        !parseNumber(fields, "z_mm", observation.z))
    {
      return false;
    }

    if (observation.confidence < 0.0 ||
        observation.confidence > 1.0)
    {
      return false;
    }

    return true;
  }

  void publishResult(const std::string & report)
  {
    std_msgs::msg::String message;
    message.data = report;
    validation_pub_->publish(message);

    RCLCPP_INFO(this->get_logger(), "%s", report.c_str());
  }

  void observationCallback(
    const std_msgs::msg::String::SharedPtr message)
  {
    std::string stage;
    Observation current;

    if (!parseObservation(message->data, stage, current)) {
      publishResult(
        "AIEB_CABLE_TRACK|VERSION=1.0|STATUS=UNKNOWN"
        "|REASON=INVALID_OBSERVATION");
      return;
    }

    if (current.confidence < min_confidence_) {
      publishResult(
        "AIEB_CABLE_TRACK|VERSION=1.0|STATUS=UNKNOWN"
        "|REASON=LOW_CONFIDENCE");
      return;
    }

    if (stage == "BEFORE") {
      before_ = current;
      baseline_available_ = true;

      publishResult(
        "AIEB_CABLE_TRACK|VERSION=1.0|STATUS=BASELINE_RECORDED"
        "|TRACK_ID=" + current.track_id);
      return;
    }

    if (!baseline_available_) {
      publishResult(
        "AIEB_CABLE_TRACK|VERSION=1.0|STATUS=UNKNOWN"
        "|REASON=NO_BEFORE_OBSERVATION");
      return;
    }

    if (current.track_id != before_.track_id) {
      publishResult(
        "AIEB_CABLE_TRACK|VERSION=1.0|STATUS=UNKNOWN"
        "|REASON=TRACK_ID_MISMATCH");
      return;
    }

    const double dx = current.x - before_.x;
    const double dy = current.y - before_.y;
    const double dz = current.z - before_.z;

    const double displacement =
      std::sqrt(dx * dx + dy * dy + dz * dz);

    const std::string status =
      displacement <= max_displacement_mm_ ? "PASS" : "FAIL";

    std::ostringstream report;
    report << std::fixed << std::setprecision(3);

    report
      << "AIEB_CABLE_TRACK|VERSION=1.0"
      << "|STATUS=" << status
      << "|TRACK_ID=" << current.track_id
      << "|DISPLACEMENT_MM=" << displacement
      << "|LIMIT_MM=" << max_displacement_mm_
      << "|DX_MM=" << dx
      << "|DY_MM=" << dy
      << "|DZ_MM=" << dz;

    publishResult(report.str());

    baseline_available_ = false;
  }

  rclcpp::Subscription<std_msgs::msg::String>::SharedPtr observation_sub_;
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr validation_pub_;

  Observation before_;
  bool baseline_available_{false};

  double max_displacement_mm_{1.0};
  double min_confidence_{0.70};
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);

  rclcpp::spin(std::make_shared<CablePositionTracker>());

  rclcpp::shutdown();
  return 0;
}
