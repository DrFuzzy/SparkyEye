#ifndef AIEB_DETECTION_BACKEND_HPP
#define AIEB_DETECTION_BACKEND_HPP

#include <sensor_msgs/msg/image.hpp>
#include <vision_msgs/msg/detection2_d_array.hpp>

namespace aieb_perception
{

class DetectionBackend
{
public:

    virtual ~DetectionBackend() = default;

    virtual vision_msgs::msg::Detection2DArray infer(
        const sensor_msgs::msg::Image::SharedPtr image) = 0;
};

class PlaceholderBackend : public DetectionBackend
{
public:

    vision_msgs::msg::Detection2DArray infer(
        const sensor_msgs::msg::Image::SharedPtr image) override
    {
        vision_msgs::msg::Detection2DArray result;

        result.header = image->header;

        // Actual YOLO inference will be implemented here.

        return result;
    }
};

}

#endif
