#include "aieb_cable_position_validator/cable_position_validator.hpp"

#include <cmath>
#include <iomanip>
#include <sstream>
#include <string>
#include <unordered_map>

namespace aieb_cable_position_validator
{

namespace
{

constexpr double MIN_CONFIDENCE = 0.70;  // Provisional; requires calibration.

bool parseFields(
  const std::string & input,
  std::unordered_map<std::string, std::string> & fields)
{
  std::stringstream stream(input);
  std::string token;

  if (!std::getline(stream, token, ';') || token != "CABLE_POSITION") {
    return false;
  }

  while (std::getline(stream, token, ';')) {
    const auto separator = token.find('=');

    if (separator == std::string::npos ||
      separator == 0 || separator == token.size() - 1)
    {
      return false;
    }

    const std::string key = token.substr(0, separator);
    const std::string value = token.substr(separator + 1);

    if (!fields.emplace(key, value).second) {
      return false;
    }
  }

  return true;
}

bool getString(
  const std::unordered_map<std::string, std::string> & fields,
  const std::string & key,
  std::string & value)
{
  const auto it = fields.find(key);

  if (it == fields.end()) {
    return false;
  }

  value = it->second;
  return true;
}

bool getDouble(
  const std::unordered_map<std::string, std::string> & fields,
  const std::string & key,
  double & value)
{
  const auto it = fields.find(key);

  if (it == fields.end()) {
    return false;
  }

  try {
    size_t consumed = 0;
    value = std::stod(it->second, &consumed);

    return consumed == it->second.size() && std::isfinite(value);
  } catch (...) {
    return false;
  }
}

bool getBool(
  const std::unordered_map<std::string, std::string> & fields,
  const std::string & key,
  bool & value)
{
  const auto it = fields.find(key);

  if (it == fields.end()) {
    return false;
  }

  if (it->second == "1") {
    value = true;
    return true;
  }

  if (it->second == "0") {
    value = false;
    return true;
  }

  return false;
}

std::string makeResult(
  const std::string & status,
  const std::string & reason)
{
  return status + ":" + reason;
}

std::string evaluateBoolean(
  bool observable,
  bool condition,
  bool condition_is_good,
  double confidence)
{
  if (!observable) {
    return makeResult("UNKNOWN", "VISUAL_EVIDENCE_UNAVAILABLE");
  }

  if (confidence < MIN_CONFIDENCE) {
    return makeResult("UNKNOWN", "LOW_PERCEPTION_CONFIDENCE");
  }

  if (condition == condition_is_good) {
    return makeResult("PASS", "VISUAL_CRITERION_SATISFIED");
  }

  return makeResult("FAIL", "VISIBLE_DEVIATION_DETECTED");
}

std::string evaluateRange(
  bool observable,
  double value,
  double minimum,
  double maximum,
  bool reference_valid,
  double confidence,
  const std::string & label)
{
  if (!observable) {
    return makeResult("UNKNOWN", label + "_NOT_VISIBLE");
  }

  if (confidence < MIN_CONFIDENCE) {
    return makeResult("UNKNOWN", "LOW_PERCEPTION_CONFIDENCE");
  }

  if (!reference_valid) {
    return makeResult("UNKNOWN", "VALID_REFERENCE_NOT_AVAILABLE");
  }

  if (value >= minimum && value <= maximum) {
    return makeResult("PASS", "MEASUREMENT_WITHIN_REFERENCE_RANGE");
  }

  return makeResult("FAIL", "MEASUREMENT_OUTSIDE_REFERENCE_RANGE");
}

std::string evaluateMaximum(
  bool observable,
  double value,
  double maximum,
  bool reference_valid,
  double confidence,
  const std::string & label)
{
  return evaluateRange(
    observable, value, 0.0, maximum,
    reference_valid, confidence, label);
}

std::string evaluateOverall(
  const std::string checks[],
  size_t count)
{
  bool unknown = false;

  for (size_t i = 0; i < count; ++i) {
    if (checks[i].rfind("FAIL:", 0) == 0) {
      return "FAIL";
    }

    if (checks[i].rfind("UNKNOWN:", 0) == 0) {
      unknown = true;
    }
  }

  return unknown ? "UNKNOWN" : "PASS";
}

}  // namespace

bool CablePositionValidator::parseObservation(
  const std::string & input,
  CablePositionObservation & o) const
{
  o = CablePositionObservation{};

  std::unordered_map<std::string, std::string> fields;

  if (!parseFields(input, fields)) {
    return false;
  }

  if (!getString(fields, "stage", o.stage) ||
    !getDouble(fields, "confidence", o.confidence) ||

    !getBool(fields, "terminal_assignment_observable",
      o.terminal_assignment_observable) ||
    !getBool(fields, "terminal_assignment_match",
      o.terminal_assignment_match) ||

    !getBool(fields, "position_observable", o.position_observable) ||
    !getDouble(fields, "position_offset_mm", o.position_offset_mm) ||
    !getDouble(fields, "max_position_offset_mm",
      o.max_position_offset_mm) ||
    !getBool(fields, "position_reference_valid",
      o.position_reference_valid) ||

    !getBool(fields, "alignment_observable", o.alignment_observable) ||
    !getDouble(fields, "alignment_angle_deg", o.alignment_angle_deg) ||
    !getDouble(fields, "max_alignment_angle_deg",
      o.max_alignment_angle_deg) ||
    !getBool(fields, "alignment_reference_valid",
      o.alignment_reference_valid) ||

    !getBool(fields, "copper_observable", o.copper_observable) ||
    !getDouble(fields, "exposed_copper_mm", o.exposed_copper_mm) ||
    !getDouble(fields, "min_exposed_copper_mm",
      o.min_exposed_copper_mm) ||
    !getDouble(fields, "max_exposed_copper_mm",
      o.max_exposed_copper_mm) ||
    !getBool(fields, "copper_reference_valid",
      o.copper_reference_valid) ||

    !getBool(fields, "stray_strands_observable",
      o.stray_strands_observable) ||
    !getBool(fields, "stray_strands_visible",
      o.stray_strands_visible) ||

    !getBool(fields, "damage_observable", o.damage_observable) ||
    !getBool(fields, "cable_damage_visible", o.cable_damage_visible) ||

    !getBool(fields, "pinching_observable", o.pinching_observable) ||
    !getBool(fields, "cable_pinched_visible", o.cable_pinched_visible) ||

    !getBool(fields, "stability_observable", o.stability_observable) ||
    !getDouble(fields, "cable_displacement_mm",
      o.cable_displacement_mm) ||
    !getDouble(fields, "max_cable_displacement_mm",
      o.max_cable_displacement_mm) ||
    !getBool(fields, "retention_reference_valid",
      o.retention_reference_valid))
  {
    return false;
  }

  if (o.stage != "BEFORE_TIGHTENING" &&
    o.stage != "AFTER_TIGHTENING")
  {
    return false;
  }

  if (o.confidence < 0.0 || o.confidence > 1.0 ||
    o.position_offset_mm < 0.0 ||
    o.max_position_offset_mm < 0.0 ||
    o.alignment_angle_deg < 0.0 ||
    o.alignment_angle_deg > 180.0 ||
    o.max_alignment_angle_deg < 0.0 ||
    o.max_alignment_angle_deg > 180.0 ||
    o.exposed_copper_mm < 0.0 ||
    o.min_exposed_copper_mm < 0.0 ||
    o.max_exposed_copper_mm < o.min_exposed_copper_mm ||
    o.cable_displacement_mm < 0.0 ||
    o.max_cable_displacement_mm < 0.0)
  {
    return false;
  }

  o.valid = true;
  return true;
}

std::string CablePositionValidator::generateReport(
  const CablePositionObservation & o) const
{
  if (!o.valid) {
    return
      "AIEB_CABLE_POSITION|VERSION=2.0|OVERALL=UNKNOWN"
      "|REASON=INVALID_OBSERVATION";
  }

  const std::string assignment = evaluateBoolean(
    o.terminal_assignment_observable,
    o.terminal_assignment_match,
    true,
    o.confidence);

  const std::string position = evaluateMaximum(
    o.position_observable,
    o.position_offset_mm,
    o.max_position_offset_mm,
    o.position_reference_valid,
    o.confidence,
    "POSITION");

  const std::string alignment = evaluateMaximum(
    o.alignment_observable,
    o.alignment_angle_deg,
    o.max_alignment_angle_deg,
    o.alignment_reference_valid,
    o.confidence,
    "ALIGNMENT");

  const std::string copper = evaluateRange(
    o.copper_observable,
    o.exposed_copper_mm,
    o.min_exposed_copper_mm,
    o.max_exposed_copper_mm,
    o.copper_reference_valid,
    o.confidence,
    "COPPER");

  const std::string stray = evaluateBoolean(
    o.stray_strands_observable,
    o.stray_strands_visible,
    false,
    o.confidence);

  const std::string damage = evaluateBoolean(
    o.damage_observable,
    o.cable_damage_visible,
    false,
    o.confidence);

  const std::string pinching = evaluateBoolean(
    o.pinching_observable,
    o.cable_pinched_visible,
    false,
    o.confidence);

  std::string stability = "NOT_APPLICABLE";

  if (o.stage == "AFTER_TIGHTENING") {
    stability = evaluateMaximum(
      o.stability_observable,
      o.cable_displacement_mm,
      o.max_cable_displacement_mm,
      o.retention_reference_valid,
      o.confidence,
      "CABLE_DISPLACEMENT");
  }

  const std::string checks[] = {
    assignment, position, alignment, copper,
    stray, damage, pinching, stability
  };

  const std::string overall = evaluateOverall(checks, 8);

  std::ostringstream report;
  report << std::fixed << std::setprecision(2);

  report
    << "AIEB_CABLE_POSITION"
    << "|VERSION=2.0"
    << "|STAGE=" << o.stage
    << "|OVERALL=" << overall
    << "|CONFIDENCE=" << o.confidence
    << "|POSITION_OFFSET_MM=" << o.position_offset_mm
    << "|ALIGNMENT_ANGLE_DEG=" << o.alignment_angle_deg
    << "|EXPOSED_COPPER_MM=" << o.exposed_copper_mm
    << "|CABLE_DISPLACEMENT_MM=" << o.cable_displacement_mm
    << "|TERMINAL_ASSIGNMENT=" << assignment
    << "|POSITION=" << position
    << "|ALIGNMENT=" << alignment
    << "|EXPOSED_COPPER=" << copper
    << "|STRAY_STRANDS=" << stray
    << "|CABLE_DAMAGE=" << damage
    << "|CABLE_PINCHING=" << pinching
    << "|POST_TIGHTENING_STABILITY=" << stability;

  return report.str();
}

}  // namespace aieb_cable_position_validator
