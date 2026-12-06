#include "aieb_inspection_reporter/inspection_reporter.hpp"

#include <sstream>

namespace aieb_inspection_reporter
{

std::string InspectionReporter::generateReport(
  const std::string & scene,
  const std::string & findings,
  const std::string & decisions)
{
  std::ostringstream report;

  std::string status = "REVIEW_REQUIRED";

  if (scene.empty() || findings.empty() || decisions.empty()) {
    status = "INCOMPLETE_DATA";
  } else if (
    findings.find("CODE=SCENE_EMPTY") != std::string::npos)
  {
    status = "INCONCLUSIVE";
  } else if (
    scene.find("object_count=0") != std::string::npos)
  {
    status = "INCONCLUSIVE";
  } else {
    status = "REVIEW_REQUIRED";
  }

  report
    << "AIEB_INSPECTION_REPORT"
    << "|VERSION=1.0"
    << "|STATUS=" << status
    << "|SCENE=" << scene
    << "|FINDINGS=" << findings
    << "|DECISIONS=" << decisions;

  return report.str();
}

}  // namespace aieb_inspection_reporter
