#ifndef AIEB_REASONING_ENGINE__REASONING_ENGINE_HPP_
#define AIEB_REASONING_ENGINE__REASONING_ENGINE_HPP_

#include <string>
#include <vector>
#include "vision_msgs/msg/detection3_d_array.hpp"
#include "aieb_reasoning_engine/electrical_knowledge_base.hpp"


namespace aieb_reasoning_engine
{

struct Finding
{
    std::string code;
    std::string severity;
    std::string message;
};

class ReasoningEngine
{
public:

    std::vector<Finding> analyzeScene(
        const std::string &scene_data);
        
    std::vector<Finding> analyzeSpatialObjects(
        const vision_msgs::msg::Detection3DArray &spatial_data);
        
        std::vector<Finding> analyzeWiring(
        const std::string &wiring_observations);

private:

    std::vector<std::string> extractClasses(
        const std::string &scene_data);

    bool containsClass(
        const std::vector<std::string> &classes,
        const std::string &class_name);
        
    int countClass(
        const std::vector<std::string> &classes,
        const std::string &class_name);
        
    ElectricalKnowledgeBase knowledge_base_;
        
};

}

#endif
