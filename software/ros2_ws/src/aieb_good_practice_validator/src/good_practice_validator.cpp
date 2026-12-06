#include "aieb_good_practice_validator/good_practice_validator.hpp"

#include <sstream>
#include <map>
#include <stdexcept>
#include <iomanip>

namespace aieb_good_practice_validator
{

bool GoodPracticeValidator::parseObservation(
  const std::string & input,
  InspectionObservation & observation) const
{
  observation = InspectionObservation{};

  std::stringstream stream(input);
  std::string token;

  if (!std::getline(stream, token, ';') || token != "INSPECTION") {
    return false;
  }

  std::map<std::string, std::string> fields;

  while (std::getline(stream, token, ';')) {
    const auto separator = token.find('=');

    if (separator == std::string::npos) {
      return false;
    }

    const std::string key = token.substr(0, separator);
    const std::string value = token.substr(separator + 1);

    if (key.empty() || value.empty() || fields.count(key) != 0) {
      return false;
    }

    fields[key] = value;
  }

  try {
    observation.screw_angle_deg =
      std::stod(fields.at("screw_angle_deg"));

    observation.screw_turns =
      std::stod(fields.at("screw_turns"));

    observation.hand_displacement_px =
      std::stod(fields.at("hand_displacement_px"));

    observation.grip_change_score =
      std::stod(fields.at("grip_change_score"));

    observation.pull_displacement_mm =
      std::stod(fields.at("pull_displacement_mm"));

    observation.retention_limit_mm =
      std::stod(fields.at("retention_limit_mm"));

    observation.confidence =
      std::stod(fields.at("confidence"));

    observation.cable_came_out =
      fields.at("cable_came_out") == "1";

    observation.pull_test_completed =
      fields.at("pull_test_completed") == "1";

    observation.pull_procedure_confirmed =
      fields.at("pull_procedure_confirmed") == "1";
  }
  catch (const std::exception &) {
    return false;
  }

  if (observation.screw_angle_deg < 0.0 ||
      observation.screw_turns < 0.0 ||
      observation.hand_displacement_px < 0.0 ||
      observation.grip_change_score < 0.0 ||
      observation.grip_change_score > 1.0 ||
      observation.pull_displacement_mm < 0.0 ||
      observation.retention_limit_mm < 0.0 ||
      observation.confidence < 0.0 ||
      observation.confidence > 1.0)
  {
    return false;
  }

  observation.valid = true;
  return true;
}


std::string GoodPracticeValidator::generateReport(
  const InspectionObservation & observation) const
{
  std::string retention_status = "UNKNOWN";
  std::string retention_reason;

  if (!observation.valid) {
    retention_reason = "INVALID_OBSERVATION";
  }
  else if (observation.confidence < 0.70) {
    retention_reason = "LOW_PERCEPTION_CONFIDENCE";
  }
  else if (!observation.pull_test_completed) {
    retention_reason = "PULL_TEST_NOT_COMPLETED";
  }
  else if (!observation.pull_procedure_confirmed) {
    retention_reason = "PULL_PROCEDURE_NOT_CONFIRMED";
  }
  else if (observation.cable_came_out) {
    retention_status = "FAIL";
    retention_reason = "CABLE_VISIBLY_CAME_OUT";
  }
  else if (
    observation.pull_displacement_mm >
    observation.retention_limit_mm)
  {
    retention_status = "FAIL";
    retention_reason = "CABLE_DISPLACEMENT_EXCEEDED_LIMIT";
  }
  else {
    retention_status = "PASS";
    retention_reason = "CABLE_RETAINED_DURING_DECLARED_PULL_TEST";
  }

  std::ostringstream report;

  report << std::fixed << std::setprecision(2);

  report
    << "AIEB_GOOD_PRACTICE"
    << "|VERSION=2.0"
    << "|SCREW_ANGLE_DEG=" << observation.screw_angle_deg
    << "|SCREW_TURNS=" << observation.screw_turns
    << "|HAND_DISPLACEMENT_PX=" << observation.hand_displacement_px
    << "|GRIP_CHANGE_SCORE=" << observation.grip_change_score
    << "|PULL_DISPLACEMENT_MM=" << observation.pull_displacement_mm
    << "|RETENTION_LIMIT_MM=" << observation.retention_limit_mm
    << "|PERCEPTION_CONFIDENCE=" << observation.confidence
    << "|CABLE_RETENTION=" << retention_status
    << "|RETENTION_REASON=" << retention_reason
    << "|TORQUE_VERIFICATION=NOT_VISUALLY_VERIFIABLE";

  return report.str();
}

}  // namespace aieb_good_practice_validator
