#ifndef AIEB_CABLE_POSITION_VALIDATOR__CABLE_POSITION_VALIDATOR_HPP_
#define AIEB_CABLE_POSITION_VALIDATOR__CABLE_POSITION_VALIDATOR_HPP_

#include <string>

namespace aieb_cable_position_validator
{

struct CablePositionObservation
{
  std::string stage;

  double confidence{0.0};

  // Terminal assignment
  bool terminal_assignment_observable{false};
  bool terminal_assignment_match{false};

  // Cable position
  bool position_observable{false};
  double position_offset_mm{0.0};
  double max_position_offset_mm{0.0};
  bool position_reference_valid{false};

  // Cable alignment
  bool alignment_observable{false};
  double alignment_angle_deg{0.0};
  double max_alignment_angle_deg{0.0};
  bool alignment_reference_valid{false};

  // Exposed copper
  bool copper_observable{false};
  double exposed_copper_mm{0.0};
  double min_exposed_copper_mm{0.0};
  double max_exposed_copper_mm{0.0};
  bool copper_reference_valid{false};

  // Stray copper strands
  bool stray_strands_observable{false};
  bool stray_strands_visible{false};

  // Cable damage
  bool damage_observable{false};
  bool cable_damage_visible{false};

  // Cable pinching
  bool pinching_observable{false};
  bool cable_pinched_visible{false};

  // Cable position after tightening
  bool stability_observable{false};
  double cable_displacement_mm{0.0};
  double max_cable_displacement_mm{0.0};
  bool retention_reference_valid{false};

  bool valid{false};
};

class CablePositionValidator
{
public:
  bool parseObservation(
    const std::string & input,
    CablePositionObservation & observation) const;

  std::string generateReport(
    const CablePositionObservation & observation) const;
};

}  // namespace aieb_cable_position_validator

#endif
