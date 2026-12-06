#include "aieb_scene_manager/scene_manager.hpp"

#include <cmath>
#include <algorithm>

namespace aieb_scene_manager
{

uint64_t SceneRegistry::updateObject(
    const std::string &class_name,
    double confidence,
    double x,
    double y,
    double z,
    int64_t timestamp_ns)
{
    // Find an existing object of the same class nearby.
    SceneObject *best_match = nullptr;
    double best_distance = association_distance_;

    for (auto &object : objects_)
    {
        if (object.class_name != class_name)
        {
            continue;
        }

        const double dx = object.x - x;
        const double dy = object.y - y;
        const double dz = object.z - z;

        const double distance =
            std::sqrt(dx * dx + dy * dy + dz * dz);

        if (distance < best_distance)
        {
            best_distance = distance;
            best_match = &object;
        }
    }

    if (best_match != nullptr)
    {
        best_match->confidence = confidence;
        best_match->x = x;
        best_match->y = y;
        best_match->z = z;
        best_match->last_seen_ns = timestamp_ns;

        return best_match->id;
    }

    SceneObject new_object;

    new_object.id = next_id_++;
    new_object.class_name = class_name;
    new_object.confidence = confidence;
    new_object.x = x;
    new_object.y = y;
    new_object.z = z;
    new_object.last_seen_ns = timestamp_ns;

    objects_.push_back(new_object);

    return new_object.id;
}

const std::vector<SceneObject> &SceneRegistry::getObjects() const
{
    return objects_;
}

void SceneRegistry::removeExpiredObjects(
    int64_t current_time_ns,
    int64_t timeout_ns)
{
    objects_.erase(
        std::remove_if(
            objects_.begin(),
            objects_.end(),
            [&](const SceneObject &object)
            {
                return current_time_ns - object.last_seen_ns > timeout_ns;
            }),
        objects_.end());
}

void SceneRegistry::clear()
{
    objects_.clear();
}

}  // namespace aieb_scene_manager
