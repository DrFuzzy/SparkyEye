#ifndef AIEB_DECISION_ENGINE__DECISION_ENGINE_HPP_
#define AIEB_DECISION_ENGINE__DECISION_ENGINE_HPP_

#include <string>
#include <vector>

namespace aieb_decision_engine
{

struct Decision
{
  std::string code;
  std::string priority;
  std::string recommendation;
};

class DecisionEngine
{
public:
  std::vector<Decision> evaluate(const std::string & findings);
};

}  // namespace aieb_decision_engine

#endif  // AIEB_DECISION_ENGINE__DECISION_ENGINE_HPP_
