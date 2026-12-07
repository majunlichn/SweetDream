#pragma once

#include <rad/Core/RefCounted.h>

#include <SDL3/SDL_camera.h>

#include <string>
#include <vector>

namespace sd
{

// A snapshot of a connected camera, taken when the devices were listed.
struct CameraDeviceInfo
{
    // Pass to CameraDevice::Open. Valid until the device is removed or cameras shut down.
    SDL_CameraID id = 0;
    std::string name;
    // Front or back facing on mobile devices; unknown on most other platforms.
    SDL_CameraPosition position = SDL_CAMERA_POSITION_UNKNOWN;
    // The formats the device provides without conversion. Some platforms report none.
    std::vector<SDL_CameraSpec> formats;
}; // struct CameraDeviceInfo

// Keeps SDL camera support initialized, so listed devices stay valid and hot-plug events
// arrive. Shut down every CameraSubsystem before the Application shuts SDL down.
class CameraSubsystem final : public rad::RefCounted<CameraSubsystem>
{
public:
    CameraSubsystem() = default;
    ~CameraSubsystem();

    CameraSubsystem(const CameraSubsystem&) = delete;
    CameraSubsystem& operator=(const CameraSubsystem&) = delete;

    // Pass a name from GetAvailableDriverNames to require that backend instead of letting SDL
    // choose; the choice then also applies to later initializations. SDL only selects a
    // backend when cameras start, so this fails while open devices or other instances keep
    // cameras running on a different one: destroy them first to switch.
    [[nodiscard]] bool Init(const char* driverName = nullptr);
    void Shutdown();
    [[nodiscard]] bool IsInitialized() const noexcept { return m_initialized; }

    // The camera backends built into SDL, in the order SDL tries them. Does not require Init.
    [[nodiscard]] static std::vector<std::string> GetAvailableDriverNames();
    // The camera backend in use, such as "mediafoundation" or "v4l2".
    [[nodiscard]] const char* GetDriverName() const;

    // Cameras currently connected. Returns an empty list on failure.
    [[nodiscard]] std::vector<CameraDeviceInfo> GetDevices() const;

private:
    bool m_initialized = false;
}; // class CameraSubsystem

} // namespace sd
