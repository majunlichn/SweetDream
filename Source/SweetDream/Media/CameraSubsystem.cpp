#include <SweetDream/Media/CameraSubsystem.h>

#include <SweetDream/Core/IO/Logging.h>

#include <SDL3/SDL.h>

#include <cassert>
#include <optional>
#include <string_view>
#include <utility>

namespace sd
{

CameraSubsystem::~CameraSubsystem()
{
    Shutdown();
}

bool CameraSubsystem::Init(const char* driverName)
{
    if (m_initialized)
    {
        SD_LOG(err, "CameraSubsystem::Init called for an initialized subsystem");
        return false;
    }

    if (driverName == nullptr)
    {
        // SDL reference-counts subsystems, so this composes with devices and other instances.
        if (!SDL_InitSubSystem(SDL_INIT_CAMERA))
        {
            SD_LOG(err, "SDL_InitSubSystem(SDL_INIT_CAMERA) failed: {}", SDL_GetError());
            return false;
        }

        m_initialized = true;
        return true;
    }

    // Keep the previous hint, so a rejected backend does not break later initializations.
    const char* previousHint = SDL_GetHint(SDL_HINT_CAMERA_DRIVER);
    const std::optional<std::string> previousDriverName =
        previousHint != nullptr ? std::optional<std::string>(previousHint) : std::nullopt;
    const auto restoreHint = [&previousDriverName]()
    {
        if (previousDriverName)
        {
            SDL_SetHint(SDL_HINT_CAMERA_DRIVER, previousDriverName->c_str());
        }
        else
        {
            SDL_ResetHint(SDL_HINT_CAMERA_DRIVER);
        }
    };

    if (!SDL_SetHint(SDL_HINT_CAMERA_DRIVER, driverName))
    {
        SD_LOG(err, "Cannot select camera driver '{}': {}", driverName, SDL_GetError());
        return false;
    }

    if (!SDL_InitSubSystem(SDL_INIT_CAMERA))
    {
        SD_LOG(err, "Camera driver '{}' failed to initialize: {}", driverName, SDL_GetError());
        restoreHint();
        return false;
    }

    // The hint is ignored when cameras are already running.
    const char* currentDriverName = SDL_GetCurrentCameraDriver();
    if (currentDriverName == nullptr || std::string_view(currentDriverName) != driverName)
    {
        SD_LOG(
            err, "Cannot switch to camera driver '{}' while cameras are running on '{}'",
            driverName, currentDriverName != nullptr ? currentDriverName : "unknown");
        SDL_QuitSubSystem(SDL_INIT_CAMERA);
        restoreHint();
        return false;
    }

    m_initialized = true;
    return true;
}

void CameraSubsystem::Shutdown()
{
    if (m_initialized)
    {
        SDL_QuitSubSystem(SDL_INIT_CAMERA);
        m_initialized = false;
    }
}

std::vector<std::string> CameraSubsystem::GetAvailableDriverNames()
{
    const int driverCount = SDL_GetNumCameraDrivers();
    std::vector<std::string> driverNames;
    driverNames.reserve(static_cast<size_t>(driverCount));
    for (int index = 0; index < driverCount; ++index)
    {
        driverNames.emplace_back(SDL_GetCameraDriver(index));
    }

    return driverNames;
}

const char* CameraSubsystem::GetDriverName() const
{
    assert(m_initialized);
    return SDL_GetCurrentCameraDriver();
}

std::vector<CameraDeviceInfo> CameraSubsystem::GetDevices() const
{
    assert(m_initialized);
    int deviceCount = 0;
    SDL_CameraID* deviceIds = SDL_GetCameras(&deviceCount);
    if (deviceIds == nullptr)
    {
        SD_LOG(err, "SDL_GetCameras failed: {}", SDL_GetError());
        return {};
    }

    std::vector<CameraDeviceInfo> devices;
    devices.reserve(static_cast<size_t>(deviceCount));
    for (int index = 0; index < deviceCount; ++index)
    {
        CameraDeviceInfo device;
        device.id = deviceIds[index];
        const char* name = SDL_GetCameraName(device.id);
        int formatCount = 0;
        SDL_CameraSpec** formats = SDL_GetCameraSupportedFormats(device.id, &formatCount);
        // A device can be unplugged between being listed and being queried.
        if (name == nullptr || formats == nullptr)
        {
            SD_LOG(warn, "Skipping camera {}: {}", device.id, SDL_GetError());
            SDL_free(formats);
            continue;
        }

        device.name = name;
        device.position = SDL_GetCameraPosition(device.id);
        device.formats.reserve(static_cast<size_t>(formatCount));
        for (int formatIndex = 0; formatIndex < formatCount; ++formatIndex)
        {
            device.formats.push_back(*formats[formatIndex]);
        }

        SDL_free(formats);
        devices.push_back(std::move(device));
    }

    SDL_free(deviceIds);
    return devices;
}

} // namespace sd
