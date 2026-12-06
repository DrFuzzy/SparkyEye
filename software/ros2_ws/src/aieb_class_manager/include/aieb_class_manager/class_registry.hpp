#ifndef AIEB_CLASS_REGISTRY_HPP
#define AIEB_CLASS_REGISTRY_HPP

#include <array>
#include <cstddef>
#include <string>

namespace aieb_class_manager
{

struct ObjectClass
{
    int id;
    std::string name;
    float confidence_threshold;
};

class ClassRegistry
{
public:

    static constexpr std::size_t CLASS_COUNT = 15;

    static const std::array<ObjectClass, CLASS_COUNT>& get_classes()
    {
        static const std::array<ObjectClass, CLASS_COUNT> classes = {{
            {0,  "brown_cable",             0.60f},
            {1,  "blue_cable",              0.60f},
            {2,  "earth_cable",             0.60f},
            {3,  "back_box",                0.65f},
            {4,  "double_socket",           0.65f},
            {5,  "socket_cover",            0.65f},
            {6,  "flat_screwdriver",        0.60f},
            {7,  "phillips_screwdriver",    0.60f},
            {8,  "wire_stripper",           0.60f},
            {9,  "mounting_screw",          0.60f},
            {10, "terminal_screw",          0.60f},
            {11, "stripped_brown_cable",    0.60f},
            {12, "stripped_blue_cable",     0.60f},
            {13, "stripped_earth_cable",    0.60f},
            {14, "socket_rear",             0.65f}
        }};

        return classes;
    }

    static const ObjectClass* find_by_id(int id)
    {
        for (const auto& object : get_classes())
        {
            if (object.id == id)
                return &object;
        }

        return nullptr;
    }

    static const ObjectClass* find_by_name(const std::string& name)
    {
        for (const auto& object : get_classes())
        {
            if (object.name == name)
                return &object;
        }

        return nullptr;
    }

};

}

#endif
