#include <librealsense2/rs.hpp>
#include <iostream>
#include <iomanip>

int main()
{
    try
    {
        rs2::context ctx;
        auto devices = ctx.query_devices();

        if (devices.size() == 0)
        {
            std::cerr << "No RealSense device detected.\n";
            return 1;
        }

        auto device = devices.front();

        std::cout << "Device: "
                  << device.get_info(RS2_CAMERA_INFO_NAME)
                  << std::endl;

        for (auto sensor : device.query_sensors())
        {
            if (sensor.is<rs2::depth_sensor>())
            {
                auto depth_sensor = sensor.as<rs2::depth_sensor>();

                float scale = depth_sensor.get_depth_scale();

                std::cout << std::fixed << std::setprecision(9);
                std::cout << "Depth scale: " << scale
                          << " metres per unit\n";

                std::cout << "Example: 1000 depth units = "
                          << 1000.0f * scale
                          << " metres\n";
            }
        }
    }
    catch (const rs2::error &e)
    {
        std::cerr << "RealSense error: "
                  << e.what() << std::endl;
        return 1;
    }

    return 0;
}
