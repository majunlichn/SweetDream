#include <SweetDream/Core/IO/Logging.h>
#include <SweetDream/Media/CameraSubsystem.h>

#include <SDL3/SDL.h>

#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace
{

TEST(CameraSubsystem, InitHoldsTheCameraSubsystemUntilShutdown)
{
    ASSERT_EQ(SDL_WasInit(SDL_INIT_CAMERA), 0u);

    // Neither a working backend nor a camera is required; whatever exists is logged.
    for (const std::string& driverName : sd::CameraSubsystem::GetAvailableDriverNames())
    {
        SD_LOG(info, "Available camera driver: {}", driverName);
    }

    {
        sd::CameraSubsystem cameras;
        if (cameras.Init())
        {
            EXPECT_TRUE(cameras.IsInitialized());
            EXPECT_NE(SDL_WasInit(SDL_INIT_CAMERA), 0u);
            SD_LOG(info, "Camera driver in use: {}", cameras.GetDriverName());

            const std::vector<sd::CameraDeviceInfo> devices = cameras.GetDevices();
            SD_LOG(info, "Connected cameras: {}", devices.size());
            for (const sd::CameraDeviceInfo& device : devices)
            {
                SD_LOG(info, "Camera {}: {}", device.id, device.name);
                for (const SDL_CameraSpec& format : device.formats)
                {
                    SD_LOG(
                        info, "  {}x{} {} at {}/{} fps", format.width, format.height,
                        SDL_GetPixelFormatName(format.format), format.framerate_numerator,
                        format.framerate_denominator);
                }
            }
        }
        else
        {
            // A failed Init must not leave a subsystem reference behind.
            EXPECT_FALSE(cameras.IsInitialized());
            EXPECT_EQ(SDL_WasInit(SDL_INIT_CAMERA), 0u);
        }
    }

    EXPECT_EQ(SDL_WasInit(SDL_INIT_CAMERA), 0u);
}

} // namespace
