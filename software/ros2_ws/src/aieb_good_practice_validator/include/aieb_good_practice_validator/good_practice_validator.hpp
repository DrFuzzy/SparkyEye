#ifndef AIEB_GOOD_PRACTICE_VALIDATOR__GOOD_PRACTICE_VALIDATOR_HPP_
#define AIEB_GOOD_PRACTICE_VALIDATOR__GOOD_PRACTICE_VALIDATOR_HPP_

#include <string>

namespace aieb_good_practice_validator
{

struct InspectionObservation
{
  double screw_angle_deg{0.0};
  double screw_turns{0.0};

  double hand_displacement_px{0.0};
  double grip_change_score{0.0};

  double pull_displacement_mm{0.0};
  double retention_limit_mm{0.0};

  double confidence{0.0};

  bool cable_came_out{false};
  bool pull_test_completed{false};
  bool pull_procedure_confirmed{false};

  bool valid{false};
};

class GoodPracticeValidator
{
public:
  bool parseObservation(
    const std::string & input,
    InspectionObservation & observation) const;

  std::string generateReport(
    const InspectionObservation & observation) const;
};

}  // namespace aieb_good_practice_validator

#endif
