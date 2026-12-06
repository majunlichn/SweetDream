#include <SweetDream/Media/AudioSubsystem.h>

#include <SweetDream/Core/IO/Logging.h>

#include <SDL3/SDL.h>

#include <cassert>
#include <optional>
#include <string_view>
#include <utility>

namespace sd
{

namespace
{

// Takes ownership of the device list returned by SDL.
[[nodiscard]] std::vector<AudioDeviceInfo> DescribeDevices(
    SDL_AudioDeviceID* deviceIds, int deviceCount, const char* listFunctionName)
{
    if (deviceIds == nullptr)
    {
        SD_LOG(err, "{} failed: {}", listFunctionName, SDL_GetError());
        return {};
    }

    std::vector<AudioDeviceInfo> devices;
    devices.reserve(static_cast<size_t>(deviceCount));
    for (int index = 0; index < deviceCount; ++index)
    {
        AudioDeviceInfo device;
        device.id = deviceIds[index];
        const char* name = SDL_GetAudioDeviceName(device.id);
        // A device can be unplugged between being listed and being queried.
        if (name == nullptr || !SDL_GetAudioDeviceFormat(device.id, &device.format, nullptr))
        {
            SD_LOG(warn, "Skipping audio device {}: {}", device.id, SDL_GetError());
            continue;
        }

        device.name = name;
        devices.push_back(std::move(device));
    }

    SDL_free(deviceIds);
    return devices;
}

} // namespace

AudioSubsystem::~AudioSubsystem()
{
    Shutdown();
}

bool AudioSubsystem::Init(const char* driverName)
{
    if (m_initialized)
    {
        SD_LOG(err, "AudioSubsystem::Init called for an initialized subsystem");
        return false;
    }

    if (driverName == nullptr)
    {
        // SDL reference-counts subsystems, so this composes with streams and other instances.
        if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
        {
            SD_LOG(err, "SDL_InitSubSystem(SDL_INIT_AUDIO) failed: {}", SDL_GetError());
            return false;
        }

        m_initialized = true;
        return true;
    }

    // Keep the previous hint, so a rejected backend does not break later initializations.
    const char* previousHint = SDL_GetHint(SDL_HINT_AUDIO_DRIVER);
    const std::optional<std::string> previousDriverName =
        previousHint != nullptr ? std::optional<std::string>(previousHint) : std::nullopt;
    const auto restoreHint = [&previousDriverName]()
    {
        if (previousDriverName)
        {
            SDL_SetHint(SDL_HINT_AUDIO_DRIVER, previousDriverName->c_str());
        }
        else
        {
            SDL_ResetHint(SDL_HINT_AUDIO_DRIVER);
        }
    };

    if (!SDL_SetHint(SDL_HINT_AUDIO_DRIVER, driverName))
    {
        SD_LOG(err, "Cannot select audio driver '{}': {}", driverName, SDL_GetError());
        return false;
    }

    if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
    {
        SD_LOG(err, "Audio driver '{}' failed to initialize: {}", driverName, SDL_GetError());
        restoreHint();
        return false;
    }

    // The hint is ignored when audio is already running.
    const char* currentDriverName = SDL_GetCurrentAudioDriver();
    if (currentDriverName == nullptr || std::string_view(currentDriverName) != driverName)
    {
        SD_LOG(
            err, "Cannot switch to audio driver '{}' while audio is running on '{}'", driverName,
            currentDriverName != nullptr ? currentDriverName : "unknown");
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        restoreHint();
        return false;
    }

    m_initialized = true;
    return true;
}

void AudioSubsystem::Shutdown()
{
    if (m_initialized)
    {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        m_initialized = false;
    }
}

std::vector<std::string> AudioSubsystem::GetAvailableDriverNames()
{
    const int driverCount = SDL_GetNumAudioDrivers();
    std::vector<std::string> driverNames;
    driverNames.reserve(static_cast<size_t>(driverCount));
    for (int index = 0; index < driverCount; ++index)
    {
        driverNames.emplace_back(SDL_GetAudioDriver(index));
    }

    return driverNames;
}

const char* AudioSubsystem::GetDriverName() const
{
    assert(m_initialized);
    return SDL_GetCurrentAudioDriver();
}

std::vector<AudioDeviceInfo> AudioSubsystem::GetPlaybackDevices() const
{
    assert(m_initialized);
    int deviceCount = 0;
    SDL_AudioDeviceID* deviceIds = SDL_GetAudioPlaybackDevices(&deviceCount);
    return DescribeDevices(deviceIds, deviceCount, "SDL_GetAudioPlaybackDevices");
}

std::vector<AudioDeviceInfo> AudioSubsystem::GetRecordingDevices() const
{
    assert(m_initialized);
    int deviceCount = 0;
    SDL_AudioDeviceID* deviceIds = SDL_GetAudioRecordingDevices(&deviceCount);
    return DescribeDevices(deviceIds, deviceCount, "SDL_GetAudioRecordingDevices");
}

} // namespace sd
