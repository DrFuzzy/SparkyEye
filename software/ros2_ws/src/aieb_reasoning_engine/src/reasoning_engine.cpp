#include "aieb_reasoning_engine/reasoning_engine.hpp"
#include <cmath>
#include <sstream>
#include <algorithm>
#include <map>

namespace aieb_reasoning_engine
{

std::vector<std::string> ReasoningEngine::extractClasses(
    const std::string &scene_data)
{
    std::vector<std::string> classes;

    std::stringstream stream(scene_data);
    std::string token;

    while (std::getline(stream, token, '|'))
    {
        const std::string key = "CLASS=";

        auto position = token.find(key);

        if (position != std::string::npos)
        {
            std::string class_name =
                token.substr(position + key.size());

            auto comma = class_name.find(',');

            if (comma != std::string::npos)
            {
                class_name = class_name.substr(0, comma);
            }

            if (!class_name.empty())
            {
                classes.push_back(class_name);
            }
        }
    }

    return classes;
}

bool ReasoningEngine::containsClass(
    const std::vector<std::string> &classes,
    const std::string &class_name)
{
    return std::find(
        classes.begin(),
        classes.end(),
        class_name) != classes.end();
}


int ReasoningEngine::countClass(
    const std::vector<std::string> &classes,
    const std::string &class_name)
{
    return static_cast<int>(
        std::count(
            classes.begin(),
            classes.end(),
            class_name));
}

std::vector<Finding> ReasoningEngine::analyzeScene(
    const std::string &scene_data)
{
    std::vector<Finding> findings;

    if (scene_data.find("AIEB_SCENE") == std::string::npos)
    {
        findings.push_back({
            "INVALID_SCENE",
            "ERROR",
            "Input does not contain a valid AIEB scene."
        });

        return findings;
    }

    const std::string count_key = "object_count=";

    auto count_position = scene_data.find(count_key);

    if (count_position == std::string::npos)
    {
        findings.push_back({
            "MISSING_OBJECT_COUNT",
            "ERROR",
            "Scene does not contain an object count."
        });

        return findings;
    }

    int object_count = 0;

    try
    {
        object_count = std::stoi(
            scene_data.substr(
                count_position + count_key.size()));
    }
    catch (...)
    {
        findings.push_back({
            "INVALID_OBJECT_COUNT",
            "ERROR",
            "Scene object count is invalid."
        });

        return findings;
    }

    if (object_count <= 0)
    {
        findings.push_back({
            "SCENE_EMPTY",
            "INFO",
            "No electrical objects detected. Inspection is inconclusive."
        });

        return findings;
    }

    const auto classes = extractClasses(scene_data);

    if (classes.empty())
    {
        findings.push_back({
            "NO_CLASS_INFORMATION",
            "WARNING",
            "Objects exist but no recognized class information was found."
        });

        return findings;
    }

    // Component presence checks.
    
        // Knowledge-base quantity validation.
    auto validateRequirements =
        [this, &classes, &findings](
            const std::vector<Requirement> &requirements)
    {
        for (const auto &requirement : requirements)
        {
            // These requirements need dedicated relationship checks.
            if (requirement.class_name == "terminal_screw" ||
                requirement.class_name == "back_box")
            {
                continue;
            }

            const int detected_quantity =
                countClass(classes, requirement.class_name);

            if (requirement.rule == QuantityRule::MINIMUM &&
                detected_quantity < requirement.quantity)
            {
                findings.push_back({
                    "REQUIREMENT_NOT_MET_" + requirement.class_name,
                    "WARNING",
                    requirement.class_name +
                    ": required at least " +
                    std::to_string(requirement.quantity) +
                    ", detected " +
                    std::to_string(detected_quantity) + "."
                });
            }
            else if (requirement.rule == QuantityRule::EXACT &&
                     detected_quantity != requirement.quantity)
            {
                findings.push_back({
                    "QUANTITY_MISMATCH_" + requirement.class_name,
                    "WARNING",
                    requirement.class_name +
                    ": required exactly " +
                    std::to_string(requirement.quantity) +
                    ", detected " +
                    std::to_string(detected_quantity) + "."
                });
            }
        }
    };

    validateRequirements(knowledge_base_.getToolRequirements());
    validateRequirements(knowledge_base_.getMaterialRequirements());
    validateRequirements(knowledge_base_.getCableRequirements());

    // Back-box quantity must equal double-socket quantity.
    const int socket_quantity = countClass(classes, "double_socket");
    const int back_box_quantity = countClass(classes, "back_box");

    if (socket_quantity > 0 && socket_quantity != back_box_quantity)
    {
        findings.push_back({
            "BACK_BOX_QUANTITY_MISMATCH",
            "WARNING",
            "The number of back boxes does not match the number of double sockets."
        });
    }
    
    const std::vector<std::string> components = {
    "brown_cable",
    "blue_cable",
    "earth_cable",
    "stripped_brown_cable",
    "stripped_blue_cable",
    "stripped_earth_cable",
    "back_box",
    "double_socket",
    "socket_cover",
    "socket_rear",
    "mounting_screw",
    "terminal_screw"
};

    for (const auto &component : components)
    {
        if (containsClass(classes, component))
        {
            findings.push_back({
                "COMPONENT_PRESENT_" + component,
                "INFO",
                component + " detected in the scene."
            });
        }
    }

    // Tool identification.
    
    // Stripped cable identification.
if (containsClass(classes, "stripped_brown_cable"))
{
    findings.push_back({
        "STRIPPED_BROWN_CABLE_PRESENT",
        "INFO",
        "Stripped brown cable detected. Inspect exposed conductor condition."
    });
}

if (containsClass(classes, "stripped_blue_cable"))
{
    findings.push_back({
        "STRIPPED_BLUE_CABLE_PRESENT",
        "INFO",
        "Stripped blue cable detected. Inspect exposed conductor condition."
    });
}

if (containsClass(classes, "stripped_earth_cable"))
{
    findings.push_back({
        "STRIPPED_EARTH_CABLE_PRESENT",
        "INFO",
        "Stripped earth cable detected. Inspect exposed conductor condition."
    });
}

// Socket rear identification.
if (containsClass(classes, "socket_rear"))
{
    findings.push_back({
        "SOCKET_REAR_PRESENT",
        "INFO",
        "Rear of socket assembly detected."
    });
}
    
    
    const std::vector<std::string> tools = {
        "flat_screwdriver",
        "phillips_screwdriver",
        "wire_stripper"
    };

    for (const auto &tool : tools)
    {
        if (containsClass(classes, tool))
        {
            findings.push_back({
                "TOOL_PRESENT_" + tool,
                "INFO",
                tool + " detected in the scene."
            });
        }
    }

    // Basic scene interpretation.
    if (containsClass(classes, "double_socket") &&
        !containsClass(classes, "back_box"))
    {
        findings.push_back({
            "BACK_BOX_NOT_OBSERVED",
            "WARNING",
            "A double socket is detected but a back box was not observed."
        });
    }

    if (containsClass(classes, "double_socket") &&
        !containsClass(classes, "socket_cover"))
    {
        findings.push_back({
            "SOCKET_COVER_NOT_OBSERVED",
            "INFO",
            "A socket cover was not observed alongside the double socket."
        });
    }

    if (containsClass(classes, "brown_cable") &&
        !containsClass(classes, "blue_cable"))
    {
        findings.push_back({
            "BLUE_CABLE_NOT_OBSERVED",
            "WARNING",
            "A blue cable was not observed. This is not proof of an installation defect."
        });
    }

    if (containsClass(classes, "earth_cable") &&
        !containsClass(classes, "brown_cable"))
    {
        findings.push_back({
            "BROWN_CABLE_NOT_OBSERVED",
            "INFO",
            "A brown cable was not observed in the current scene."
        });
    }

    if (findings.empty())
    {
        findings.push_back({
            "NO_RULE_MATCH",
            "INFO",
            "Objects detected, but no current reasoning rule produced a finding."
        });
    }

    return findings;
}

std::vector<Finding> ReasoningEngine::analyzeSpatialObjects(
    const vision_msgs::msg::Detection3DArray &spatial_data)
{
    std::vector<Finding> findings;
    
    struct TerminalPoint
{
    double x;
    double y;
    double z;
    double horizontal_position;
    double confidence;
};

std::vector<TerminalPoint> terminal_points;

    if (spatial_data.detections.empty())
    {
        findings.push_back({
            "NO_SPATIAL_OBJECTS",
            "INFO",
            "No objects were available in the spatial detection message."
        });

        return findings;
    }

    for (const auto &detection : spatial_data.detections)
    {
        if (detection.results.empty())
        {
            findings.push_back({
                "MISSING_SPATIAL_CLASS",
                "WARNING",
                "A spatial detection has no classification result."
            });

            continue;
        }

        const auto &hypothesis = detection.results.front().hypothesis;

        const double x = detection.bbox.center.position.x;
        const double y = detection.bbox.center.position.y;
        const double z = detection.bbox.center.position.z;

        if (!std::isfinite(x) ||
            !std::isfinite(y) ||
            !std::isfinite(z) ||
            z <= 0.0)
        {
            findings.push_back({
                "INVALID_SPATIAL_POSITION",
                "WARNING",
                hypothesis.class_id +
                ": spatial position is invalid or unavailable."
            });

            continue;
        }
        
        if (hypothesis.class_id == "terminal_screw")
{
    terminal_points.push_back({
        x,
        y,
        z,
        x / z,
        hypothesis.score
    });
}

        std::ostringstream message;

        message << hypothesis.class_id
                << " detected with confidence "
                << hypothesis.score
                << " at position X="
                << x << " m, Y="
                << y << " m, Z="
                << z << " m in frame "
                << spatial_data.header.frame_id << ".";

        findings.push_back({
            "SPATIAL_OBJECT_" + hypothesis.class_id,
            "INFO",
            message.str()
        });
    }
    
    // Sort terminal screws from left to right.
std::sort(
    terminal_points.begin(),
    terminal_points.end(),
    [](const TerminalPoint &a, const TerminalPoint &b)
    {
        return a.horizontal_position < b.horizontal_position;
    });
    
    if (terminal_points.size() != 3)
{
    findings.push_back({
        "INSUFFICIENT_TERMINAL_DATA",
        "WARNING",
        "Expected 3 valid terminal screw detections, but found " +
        std::to_string(terminal_points.size()) +
        ". Terminal geometry validation cannot be completed."
    });

    return findings;
}

// Validate terminal screw distances against the Knowledge Base.
const auto &expected_distances =
    knowledge_base_.getSocketTerminalDistances();

auto getTerminalIndex = [](const std::string &terminal_id) -> std::size_t
{
    if (terminal_id == "ST-01") return 0;
    if (terminal_id == "ST-02") return 1;
    return 2;
};

for (const auto &reference : expected_distances)
{
    const std::size_t first_index =
        getTerminalIndex(reference.terminal_1);

    const std::size_t second_index =
        getTerminalIndex(reference.terminal_2);

    const auto &first = terminal_points[first_index];
    const auto &second = terminal_points[second_index];

    const double dx = first.x - second.x;
    const double dy = first.y - second.y;
    const double dz = first.z - second.z;

    const double measured_distance_mm =
        1000.0 * std::sqrt(dx * dx + dy * dy + dz * dz);

    const double difference =
        std::abs(measured_distance_mm - reference.distance_mm);

    const bool within_tolerance =
        difference <= reference.tolerance_mm;

    std::ostringstream message;

    message << reference.terminal_1
            << " to " << reference.terminal_2
            << ": measured " << measured_distance_mm
            << " mm; expected " << reference.distance_mm
            << " mm +/- " << reference.tolerance_mm
            << " mm. ";

    if (within_tolerance)
    {
        message << "Within reference tolerance.";

        findings.push_back({
            "TERMINAL_DISTANCE_OK",
            "INFO",
            message.str()
        });
    }
    else
    {
        message << "Outside reference tolerance. "
                << "Measurement requires further inspection.";

        findings.push_back({
            "TERMINAL_DISTANCE_OUT_OF_TOLERANCE",
            "WARNING",
            message.str()
        });
    }
    
}

return findings;

}

std::vector<Finding> ReasoningEngine::analyzeWiring(
    const std::string &wiring_observations)
{
    std::vector<Finding> findings;

    std::map<std::string, std::string> observed_colours;

    std::stringstream input(wiring_observations);
    std::string observation;

    while (std::getline(input, observation, ';'))
    {
        const auto separator = observation.find('=');

        if (separator == std::string::npos)
        {
            findings.push_back({
                "WIRING_OBSERVATION_INCONCLUSIVE",
                "WARNING",
                "Malformed wiring observation: " + observation
            });

            return findings;
        }

        const std::string terminal =
            observation.substr(0, separator);

        const std::string colour =
            observation.substr(separator + 1);

        if (terminal.empty() || colour.empty())
        {
            findings.push_back({
                "WIRING_OBSERVATION_INCONCLUSIVE",
                "WARNING",
                "A terminal identifier or cable colour is missing."
            });

            return findings;
        }

        if (observed_colours.count(terminal) > 0)
        {
            findings.push_back({
                "WIRING_OBSERVATION_INCONCLUSIVE",
                "WARNING",
                "Duplicate observation received for " + terminal + "."
            });

            return findings;
        }

        observed_colours[terminal] = colour;
    }

    const auto &wiring_rules =
        knowledge_base_.getTerminalWiringRules();
        
    for (const auto &observed : observed_colours)
{
    bool known_terminal = false;

    for (const auto &rule : wiring_rules)
    {
        const std::string expected_id =
            rule.terminal_id.substr(0, 2) +
            rule.terminal_id.substr(3);

        if (observed.first == expected_id)
        {
            known_terminal = true;
            break;
        }
    }

    if (!known_terminal)
    {
        findings.push_back({
            "WIRING_OBSERVATION_INCONCLUSIVE",
            "WARNING",
            "Unexpected terminal identifier received: " +
            observed.first + "."
        });

        return findings;
    }
}

    bool has_incorrect = false;
    bool has_inconclusive = false;

    for (const auto &rule : wiring_rules)
    {
        const std::string terminal_id =
            rule.terminal_id;

        const std::string observation_id =
            terminal_id.substr(0, 2) + terminal_id.substr(3);

        if (observed_colours.count(observation_id) == 0)
        {
            findings.push_back({
                "WIRING_OBSERVATION_INCONCLUSIVE",
                "WARNING",
                terminal_id + ": no cable colour observation available."
            });

            has_inconclusive = true;
            continue;
        }

        const std::string observed_colour =
            observed_colours[observation_id];

        if (observed_colour == "UNKNOWN")
        {
            findings.push_back({
                "WIRING_OBSERVATION_INCONCLUSIVE",
                "WARNING",
                terminal_id + ": cable colour could not be identified reliably."
            });

            has_inconclusive = true;
            continue;
        }

        if (observed_colour == rule.expected_colour)
        {
            findings.push_back({
                "WIRING_ASSIGNMENT_CORRECT",
                "INFO",
                terminal_id + ": " + observed_colour +
                " correctly assigned to " +
                rule.electrical_function + "."
            });
        }
        else
        {
            findings.push_back({
                "WIRING_ASSIGNMENT_INCORRECT",
                "ERROR",
                terminal_id + ": expected " +
                rule.expected_colour + " for " +
                rule.electrical_function +
                ", but observed " + observed_colour +
                ". A qualified electrician must verify the conductor identity "
                "and correct the assignment if confirmed."
            });

            has_incorrect = true;
        }
    }

    if (has_incorrect)
{
    findings.push_back({
        "WIRING_VALIDATION_FAIL",
        "WARNING",
        "One or more cable colours do not match the expected terminal assignments. "
        "A qualified electrician must verify conductor identity before correction."
    });
}
else if (has_inconclusive)
{
    findings.push_back({
        "WIRING_VALIDATION_INCONCLUSIVE",
        "WARNING",
        "One or more terminal cable colours could not be reliably identified. "
        "A wiring pass or failure cannot be confirmed."
    });
}
else
{
    findings.push_back({
        "WIRING_VALIDATION_PASS",
        "INFO",
        "All three observed terminal colour assignments match the "
        "Electrical Knowledge Base. This is a visual assessment only."
    });
}

    return findings;
}

}
