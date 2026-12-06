#include "aieb_reasoning_engine/electrical_knowledge_base.hpp"

namespace aieb_reasoning_engine
{

ElectricalKnowledgeBase::ElectricalKnowledgeBase()
{
    // Required tools
        tool_requirements_ = {
        {"flat_screwdriver", 1, QuantityRule::MINIMUM},
        {"phillips_screwdriver", 1, QuantityRule::MINIMUM},
        {"wire_stripper", 1, QuantityRule::MINIMUM}
    };

    // Required materials and components
        material_requirements_ = {
        {"double_socket", 1, QuantityRule::MINIMUM},
        {"socket_cover", 1, QuantityRule::MINIMUM},
        {"terminal_screw", 3, QuantityRule::EXACT},
        {"mounting_screw", 2, QuantityRule::EXACT},
        {"back_box", 1, QuantityRule::MINIMUM}
    };

    // Required cables
        cable_requirements_ = {
        {"brown_cable", 1, QuantityRule::MINIMUM},
        {"blue_cable", 1, QuantityRule::MINIMUM},
        {"earth_cable", 1, QuantityRule::MINIMUM}
    };
    
        // Double socket rear terminal reference
    socket_terminals_ = {
        {"ST-01", "left", "live"},
        {"ST-02", "middle", "neutral"},
        {"ST-03", "right", "earth"}
    };
    
        // Expected cable colour assignments for double socket terminals
    terminal_wiring_rules_ = {
        {"ST-01", "BROWN", "live"},
        {"ST-02", "BLUE", "neutral"},
        {"ST-03", "GREEN_YELLOW", "earth"}
    };

    // Expected physical distances between terminal centres (mm)
    socket_terminal_distances_ = {
        {"ST-01", "ST-02", 15.0, 4.0},
        {"ST-01", "ST-03", 40.0, 3.0},
        {"ST-02", "ST-03", 30.0, 3.0}
    };
}

const std::vector<Requirement> &
ElectricalKnowledgeBase::getToolRequirements() const
{
    return tool_requirements_;
}

const std::vector<Requirement> &
ElectricalKnowledgeBase::getMaterialRequirements() const
{
    return material_requirements_;
}

const std::vector<Requirement> &
ElectricalKnowledgeBase::getCableRequirements() const
{
    return cable_requirements_;
}

const std::vector<TerminalReference> &
ElectricalKnowledgeBase::getSocketTerminals() const
{
    return socket_terminals_;
}

const std::vector<TerminalWiringRule> &
ElectricalKnowledgeBase::getTerminalWiringRules() const
{
    return terminal_wiring_rules_;
}

const std::vector<TerminalDistance> &
ElectricalKnowledgeBase::getSocketTerminalDistances() const
{
    return socket_terminal_distances_;
}

}  // namespace aieb_reasoning_engine
