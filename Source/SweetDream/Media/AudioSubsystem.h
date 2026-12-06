#pragma once

#include <rad/Core/RefCounted.h>

#include <SDL3/SDL_audio.h>

#include <string>
#include <vector>

namespace sd
{

// A snapshot of a physical audio device, taken when the devices were listed.
struct AudioDeviceInfo
{
    // Pass to AudioStream::Open. Valid until the device is removed or audio shuts down.
    SDL_AudioDeviceID id = 0;
    std::string name;
    // The format the device prefers; opening a stream with it avoids conversion.
    SDL_AudioSpec format = {};
}; // struct AudioDeviceInfo

// Keeps SDL audio initialized, so listed devices stay valid and hot-plug events arrive.
// Shut down every AudioSubsystem before the Application shuts SDL down.
class AudioSubsystem final : public rad::RefCounted<AudioSubsystem>
{
public:
    AudioSubsystem() = default;
    ~AudioSubsystem();

    AudioSubsystem(const AudioSubsystem&) = delete;
    AudioSubsystem& operator=(const AudioSubsystem&) = delete;

    // Pass a name from GetAvailableDriverNames to require that backend instead of letting SDL
    // choose; the choice then also applies to later initializations. SDL only selects a
    // backend when audio starts, so this fails while streams or other instances keep audio
    // running on a different one: destroy them first to switch.
    [[nodiscard]] bool Init(const char* driverName = nullptr);
    void Shutdown();
    [[nodiscard]] bool IsInitialized() const noexcept { return m_initialized; }

    // The audio backends built into SDL, in the order SDL tries them. Does not require Init.
    [[nodiscard]] static std::vector<std::string> GetAvailableDriverNames();
    // The audio backend in use, such as "wasapi" or "alsa".
    [[nodiscard]] const char* GetDriverName() const;

    // Physical devices currently connected; the system defaults are not listed, use
    // SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK and SDL_AUDIO_DEVICE_DEFAULT_RECORDING for those.
    // Returns an empty list on failure.
    [[nodiscard]] std::vector<AudioDeviceInfo> GetPlaybackDevices() const;
    [[nodiscard]] std::vector<AudioDeviceInfo> GetRecordingDevices() const;

private:
    bool m_initialized = false;
}; // class AudioSubsystem

} // namespace sd
