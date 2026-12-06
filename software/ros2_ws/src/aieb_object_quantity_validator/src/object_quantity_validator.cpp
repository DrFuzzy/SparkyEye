#include "aieb_object_quantity_validator/object_quantity_validator.hpp"

#include <cmath>
#include <map>
#include <sstream>
#include <string>

namespace aieb_object_quantity_validator
{

bool ObjectQuantityValidator::validate(
  const vision_msgs::msg::Detection3DArray & message,
  std::string & status) const
{
  std::map<std::string, int> counts;

  for (const auto & detection : message.detections) {

    if (detection.results.empty()) {
      status = "FAIL|REASON=DETECTION_WITHOUT_CLASS_HYPOTHESIS";
      return false;
    }

    const auto * best_hypothesis = &detection.results.front();

    for (const auto & hypothesis : detection.results) {

      if (!std::isfinite(hypothesis.hypothesis.score)) {
        status = "FAIL|REASON=INVALID_DETECTION_SCORE";
        return false;
      }

      if (hypothesis.hypothesis.score >
          best_hypothesis->hypothesis.score)
      {
        best_hypothesis = &hypothesis;
      }
    }

    const std::string & class_id =
      best_hypothesis->hypothesis.class_id;

    if (class_id.empty()) {
      status = "FAIL|REASON=EMPTY_CLASS_ID";
      return false;
    }

    counts[class_id]++;
  }

  const int socket_count = counts["socket_rear"];
  const int screw_count = counts["terminal_screw"];

  std::ostringstream report;

  report
    << "AIEB_OBJECT_QUANTITY"
    << "|SOCKET_REAR=" << socket_count
    << "|TERMINAL_SCREW=" << screw_count
    << "|TOTAL=" << message.detections.size();

  for (const auto & entry : counts) {

    if (entry.first != "socket_rear" &&
        entry.first != "terminal_screw")
    {
      report
        << "|UNEXPECTED_CLASS="
        << entry.first
        << ":" << entry.second;
    }
  }

  if (socket_count != 1 || screw_count != 3 ||
      message.detections.size() != 4 ||
      counts.size() != 2)
  {
    status = report.str() + "|STATUS=FAIL|REASON=QUANTITY_MISMATCH";
    return false;
  }

  status = report.str() + "|STATUS=PASS|REASON=EXPECTED_QUANTITIES_CONFIRMED";

  return true;
}

}  // namespace aieb_object_quantity_validator
