#include "aieb_decision_engine/decision_engine.hpp"

namespace aieb_decision_engine
{

std::vector<Decision> DecisionEngine::evaluate(
  const std::string & findings)
{
  std::vector<Decision> decisions;

  if (findings.find("AIEB_FINDINGS") == std::string::npos) {
    return decisions;
  }

  if (findings.find("CODE=SCENE_EMPTY") != std::string::npos) {
    decisions.push_back({
      "SCENE_EMPTY",
      "LOW",
      "Inspection inconclusive. Check camera visibility and retry detection."
    });
    return decisions;
  }

  if (findings.find("CODE=BACK_BOX_NOT_OBSERVED") != std::string::npos) {
    decisions.push_back({
      "BACK_BOX_NOT_OBSERVED",
      "HIGH",
      "Check whether a back box is present and visible. Visual observation alone cannot confirm compliance."
    });
  }

  if (findings.find("CODE=SOCKET_COVER_NOT_OBSERVED") != std::string::npos) {
    decisions.push_back({
      "SOCKET_COVER_NOT_OBSERVED",
      "LOW",
      "Check socket cover presence and visibility."
    });
  }

  if (findings.find("CODE=BLUE_CABLE_NOT_OBSERVED") != std::string::npos) {
    decisions.push_back({
      "BLUE_CABLE_NOT_OBSERVED",
      "HIGH",
      "Check whether a blue cable is present and visible. Colour detection cannot verify wiring correctness."
    });
  }

  if (findings.find("CODE=BROWN_CABLE_NOT_OBSERVED") != std::string::npos) {
    decisions.push_back({
      "BROWN_CABLE_NOT_OBSERVED",
      "LOW",
      "Check whether a brown cable is present and visible."
    });
  }

  if (decisions.empty()) {
    decisions.push_back({
      "REVIEW_REQUIRED",
      "LOW",
      "Review the scene observations manually before taking action."
    });
  }

  return decisions;
}

}  // namespace aieb_decision_engine
