#ifndef AIEB_INSPECTION_REPORTER__INSPECTION_REPORTER_HPP_
#define AIEB_INSPECTION_REPORTER__INSPECTION_REPORTER_HPP_

#include <string>

namespace aieb_inspection_reporter
{

struct InspectionReport
{
  std::string inspection_status;
  std::string scene_summary;
  std::string reasoning_findings;
  std::string decision_recommendations;
};

class InspectionReporter
{
public:
  std::string generateReport(
    const std::string & scene,
    const std::string & findings,
    const std::string & decisions);

};

}  // namespace aieb_inspection_reporter

#endif  // AIEB_INSPECTION_REPORTER__INSPECTION_REPORTER_HPP_
