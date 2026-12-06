#include <SweetDream/Media/AudioStream.h>

#include <SweetDream/Core/IO/Logging.h>

#include <SDL3/SDL.h>

#include <algorithm>
#include <cassert>
#include <limits>

namespace sd
{

AudioStream::~AudioStream()
{
    Destroy();
}

bool AudioStream::Open(SDL_AudioDeviceID device, const SDL_AudioSpec& format)
{
    if (m_handle != nullptr)
    {
        SD_LOG(err, "AudioStream::Open called for an existing stream");
        return false;
    }

    // SDL reference-counts subsystems, so each open stream holds its own reference.
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
    {
        SD_LOG(err, "SDL_InitSubSystem(SDL_INIT_AUDIO) failed: {}", SDL_GetError());
        return false;
    }

    m_handle = SDL_OpenAudioDeviceStream(device, &format, nullptr, nullptr);
    if (m_handle == nullptr)
    {
        SD_LOG(err, "SDL_OpenAudioDeviceStream failed: {}", SDL_GetError());
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return false;
    }

    m_audioSubsystemInitialized = true;
    return true;
}

bool AudioStream::Create(const SDL_AudioSpec& source, const SDL_AudioSpec& destination)
{
    if (m_handle != nullptr)
    {
        SD_LOG(err, "AudioStream::Create called for an existing stream");
        return false;
    }

    m_handle = SDL_CreateAudioStream(&source, &destination);
    if (m_handle == nullptr)
    {
        SD_LOG(err, "SDL_CreateAudioStream failed: {}", SDL_GetError());
        return false;
    }

    return true;
}

void AudioStream::Destroy()
{
    if (m_handle != nullptr)
    {
        // Also closes the device opened by Open.
        SDL_DestroyAudioStream(m_handle);
        m_handle = nullptr;
    }

    if (m_audioSubsystemInitialized)
    {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        m_audioSubsystemInitialized = false;
    }
}

SDL_AudioDeviceID AudioStream::GetDevice() const
{
    assert(m_handle != nullptr);
    return SDL_GetAudioStreamDevice(m_handle);
}

bool AudioStream::GetFormat(SDL_AudioSpec* source, SDL_AudioSpec* destination) const
{
    assert(m_handle != nullptr);
    return SDL_GetAudioStreamFormat(m_handle, source, destination);
}

bool AudioStream::SetFormat(const SDL_AudioSpec* source, const SDL_AudioSpec* destination)
{
    assert(m_handle != nullptr);
    return SDL_SetAudioStreamFormat(m_handle, source, destination);
}

bool AudioStream::Write(std::span<const std::byte> data)
{
    assert(m_handle != nullptr);
    if (data.size() > static_cast<size_t>(std::numeric_limits<int>::max()))
    {
        SD_LOG(err, "AudioStream::Write cannot queue {} bytes in one call", data.size());
        return false;
    }

    return SDL_PutAudioStreamData(m_handle, data.data(), static_cast<int>(data.size()));
}

bool AudioStream::WritePlanar(std::span<const void* const> channels, int frameCount)
{
    assert(m_handle != nullptr);
    return SDL_PutAudioStreamPlanarData(
        m_handle, channels.data(), static_cast<int>(channels.size()), frameCount);
}

int AudioStream::Read(std::span<std::byte> data)
{
    assert(m_handle != nullptr);
    const size_t size = std::min(data.size(), static_cast<size_t>(std::numeric_limits<int>::max()));
    return SDL_GetAudioStreamData(m_handle, data.data(), static_cast<int>(size));
}

int AudioStream::GetAvailable() const
{
    assert(m_handle != nullptr);
    return SDL_GetAudioStreamAvailable(m_handle);
}

int AudioStream::GetQueued() const
{
    assert(m_handle != nullptr);
    return SDL_GetAudioStreamQueued(m_handle);
}

double AudioStream::GetQueuedSeconds() const
{
    assert(m_handle != nullptr);

    // Lock so the format and the queued size describe the same state.
    SDL_AudioSpec source = {};
    if (!SDL_LockAudioStream(m_handle))
    {
        return -1.0;
    }
    const bool hasFormat = SDL_GetAudioStreamFormat(m_handle, &source, nullptr);
    const int queuedBytes = SDL_GetAudioStreamQueued(m_handle);
    SDL_UnlockAudioStream(m_handle);

    const int bytesPerSecond = SDL_AUDIO_FRAMESIZE(source) * source.freq;
    if (!hasFormat || queuedBytes < 0 || bytesPerSecond <= 0)
    {
        return -1.0;
    }

    return static_cast<double>(queuedBytes) / bytesPerSecond;
}

bool AudioStream::Flush()
{
    assert(m_handle != nullptr);
    return SDL_FlushAudioStream(m_handle);
}

bool AudioStream::Clear()
{
    assert(m_handle != nullptr);
    return SDL_ClearAudioStream(m_handle);
}

bool AudioStream::Pause()
{
    assert(m_handle != nullptr);
    return SDL_PauseAudioStreamDevice(m_handle);
}

bool AudioStream::Resume()
{
    assert(m_handle != nullptr);
    return SDL_ResumeAudioStreamDevice(m_handle);
}

bool AudioStream::IsPaused() const
{
    assert(m_handle != nullptr);
    return SDL_AudioStreamDevicePaused(m_handle);
}

bool AudioStream::SetGain(float gain)
{
    assert(m_handle != nullptr);
    return SDL_SetAudioStreamGain(m_handle, gain);
}

float AudioStream::GetGain() const
{
    assert(m_handle != nullptr);
    return SDL_GetAudioStreamGain(m_handle);
}

bool AudioStream::SetFrequencyRatio(float ratio)
{
    assert(m_handle != nullptr);
    return SDL_SetAudioStreamFrequencyRatio(m_handle, ratio);
}

float AudioStream::GetFrequencyRatio() const
{
    assert(m_handle != nullptr);
    return SDL_GetAudioStreamFrequencyRatio(m_handle);
}

bool AudioStream::SetGetCallback(SDL_AudioStreamCallback callback, void* userData)
{
    assert(m_handle != nullptr);
    return SDL_SetAudioStreamGetCallback(m_handle, callback, userData);
}

bool AudioStream::SetPutCallback(SDL_AudioStreamCallback callback, void* userData)
{
    assert(m_handle != nullptr);
    return SDL_SetAudioStreamPutCallback(m_handle, callback, userData);
}

bool AudioStream::Lock()
{
    assert(m_handle != nullptr);
    return SDL_LockAudioStream(m_handle);
}

bool AudioStream::Unlock()
{
    assert(m_handle != nullptr);
    return SDL_UnlockAudioStream(m_handle);
}

} // namespace sd
