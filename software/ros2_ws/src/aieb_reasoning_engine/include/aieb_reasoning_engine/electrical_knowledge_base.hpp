#ifndef AIEB_REASONING_ENGINE__ELECTRICAL_KNOWLEDGE_BASE_HPP_
#define AIEB_REASONING_ENGINE__ELECTRICAL_KNOWLEDGE_BASE_HPP_

#include <string>
#include <vector>

namespace aieb_reasoning_engine
{

enum class QuantityRule
{
    MINIMUM,
    EXACT
};

struct Requirement
{
    std::string class_name;
    int quantity;
    QuantityRule rule;
};

struct TerminalReference
{
    std::string terminal_id;
    std::string position;
    std::string electrical_function;
};

struct TerminalWiringRule
{
    std::string terminal_id;
    std::string expected_colour;
    std::string electrical_function;
};

struct TerminalDistance
{
    std::string terminal_1;
    std::string terminal_2;
    double distance_mm;
    double tolerance_mm;
};

class ElectricalKnowledgeBase
{
public:

    ElectricalKnowledgeBase();

    const std::vector<Requirement> & getToolRequirements() const;

    const std::vector<Requirement> & getMaterialRequirements() const;

    const std::vector<Requirement> & getCableRequirements() const;
    
    const std::vector<TerminalReference> & getSocketTerminals() const;
    
    const std::vector<TerminalWiringRule> & getTerminalWiringRules() const;

    const std::vector<TerminalDistance> & getSocketTerminalDistances() const;

private:

    std::vector<Requirement> tool_requirements_;

    std::vector<Requirement> material_requirements_;

    std::vector<Requirement> cable_requirements_;
    
    std::vector<TerminalReference> socket_terminals_;
    
    std::vector<TerminalWiringRule> terminal_wiring_rules_;

    std::vector<TerminalDistance> socket_terminal_distances_;
};

}  // namespace aieb_reasoning_engine

#endif  // AIEB_REASONING_ENGINE__ELECTRICAL_KNOWLEDGE_BASE_HPP_
