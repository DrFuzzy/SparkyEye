#ifndef AIEB_SCENE_MANAGER__SCENE_MANAGER_HPP_
#define AIEB_SCENE_MANAGER__SCENE_MANAGER_HPP_

#include <string>
#include <vector>
#include <cstdint>

namespace aieb_scene_manager
{

struct SceneObject
{
    uint64_t id;
    std::string class_name;

    double confidence;

    double x;
    double y;
    double z;

    int64_t last_seen_ns;
};

class SceneRegistry
{
public:

    SceneRegistry() = default;

    uint64_t updateObject(
        const std::string &class_name,
        double confidence,
        double x,
        double y,
        double z,
        int64_t timestamp_ns);

    const std::vector<SceneObject> &getObjects() const;

    void removeExpiredObjects(
        int64_t current_time_ns,
        int64_t timeout_ns);

    void clear();

private:

    std::vector<SceneObject> objects_;

    uint64_t next_id_ = 1;

    double association_distance_ = 0.10;
};

}  // namespace aieb_scene_manager

#endif
