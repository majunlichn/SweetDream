#include <SweetDream/Media/AudioMixer.h>

#include <SweetDream/Core/IO/Logging.h>
#include <SweetDream/Media/AudioData.h>
#include <SweetDream/Media/AudioGroup.h>
#include <SweetDream/Media/AudioTrack.h>

#include <SDL3/SDL.h>

#include <cassert>
#include <limits>

namespace sd
{

AudioMixer::~AudioMixer()
{
    Destroy();
}

bool AudioMixer::Open(SDL_AudioDeviceID device, const SDL_AudioSpec* format)
{
    if (m_handle != nullptr)
    {
        SD_LOG(err, "AudioMixer::Open called for an existing mixer");
        return false;
    }

    // SDL_mixer reference-counts its initialization, so each mixer holds its own reference.
    if (!MIX_Init())
    {
        SD_LOG(err, "MIX_Init failed: {}", SDL_GetError());
        return false;
    }

    m_handle = MIX_CreateMixerDevice(device, format);
    if (m_handle == nullptr)
    {
        SD_LOG(err, "MIX_CreateMixerDevice failed: {}", SDL_GetError());
        MIX_Quit();
        return false;
    }

    m_mixerLibraryInitialized = true;
    return true;
}

bool AudioMixer::Create(const SDL_AudioSpec& format)
{
    if (m_handle != nullptr)
    {
        SD_LOG(err, "AudioMixer::Create called for an existing mixer");
        return false;
    }

    if (!MIX_Init())
    {
        SD_LOG(err, "MIX_Init failed: {}", SDL_GetError());
        return false;
    }

    m_handle = MIX_CreateMixer(&format);
    if (m_handle == nullptr)
    {
        SD_LOG(err, "MIX_CreateMixer failed: {}", SDL_GetError());
        MIX_Quit();
        return false;
    }

    m_mixerLibraryInitialized = true;
    return true;
}

void AudioMixer::Destroy()
{
    if (m_handle != nullptr)
    {
        // Also closes the device opened by Open.
        MIX_DestroyMixer(m_handle);
        m_handle = nullptr;
    }

    if (m_mixerLibraryInitialized)
    {
        MIX_Quit();
        m_mixerLibraryInitialized = false;
    }
}

rad::Ref<AudioTrack> AudioMixer::CreateTrack()
{
    // Taking a reference to a mixer that has none would destroy it when released.
    if (use_count() == 0)
    {
        SD_LOG(err, "AudioMixer::CreateTrack requires a mixer held by a rad::Ref");
        return nullptr;
    }

    rad::Ref<AudioTrack> track(new AudioTrack);
    return track->Create(rad::Ref<AudioMixer>(this)) ? track : nullptr;
}

rad::Ref<AudioGroup> AudioMixer::CreateGroup()
{
    if (use_count() == 0)
    {
        SD_LOG(err, "AudioMixer::CreateGroup requires a mixer held by a rad::Ref");
        return nullptr;
    }

    rad::Ref<AudioGroup> group(new AudioGroup);
    return group->Create(rad::Ref<AudioMixer>(this)) ? group : nullptr;
}

int AudioMixer::GetLibraryVersion()
{
    return MIX_Version();
}

bool AudioMixer::GetFormat(SDL_AudioSpec* format) const
{
    assert(m_handle != nullptr);
    return MIX_GetMixerFormat(m_handle, format);
}

SDL_AudioDeviceID AudioMixer::GetDevice() const
{
    assert(m_handle != nullptr);
    return static_cast<SDL_AudioDeviceID>(
        SDL_GetNumberProperty(GetProperties(), MIX_PROP_MIXER_DEVICE_NUMBER, 0));
}

SDL_PropertiesID AudioMixer::GetProperties() const
{
    assert(m_handle != nullptr);
    return MIX_GetMixerProperties(m_handle);
}

bool AudioMixer::SetGain(float gain)
{
    assert(m_handle != nullptr);
    return MIX_SetMixerGain(m_handle, gain);
}

float AudioMixer::GetGain() const
{
    assert(m_handle != nullptr);
    return MIX_GetMixerGain(m_handle);
}

bool AudioMixer::SetFrequencyRatio(float ratio)
{
    assert(m_handle != nullptr);
    return MIX_SetMixerFrequencyRatio(m_handle, ratio);
}

float AudioMixer::GetFrequencyRatio() const
{
    assert(m_handle != nullptr);
    return MIX_GetMixerFrequencyRatio(m_handle);
}

void AudioMixer::Lock()
{
    assert(m_handle != nullptr);
    MIX_LockMixer(m_handle);
}

void AudioMixer::Unlock()
{
    assert(m_handle != nullptr);
    MIX_UnlockMixer(m_handle);
}

bool AudioMixer::PlayAudio(const AudioData& audio)
{
    assert(m_handle != nullptr);
    return MIX_PlayAudio(m_handle, audio.GetHandle());
}

bool AudioMixer::StopAllTracks(Sint64 fadeOutMilliseconds)
{
    assert(m_handle != nullptr);
    return MIX_StopAllTracks(m_handle, fadeOutMilliseconds);
}

bool AudioMixer::PauseAllTracks()
{
    assert(m_handle != nullptr);
    return MIX_PauseAllTracks(m_handle);
}

bool AudioMixer::ResumeAllTracks()
{
    assert(m_handle != nullptr);
    return MIX_ResumeAllTracks(m_handle);
}

bool AudioMixer::PlayTag(const char* tag, const AudioPlayOptions& options)
{
    assert(m_handle != nullptr);
    const SDL_PropertiesID properties = CreateAudioPlayProperties(options);
    if (properties == 0)
    {
        return false;
    }

    const bool succeeded = MIX_PlayTag(m_handle, tag, properties);
    SDL_DestroyProperties(properties);
    return succeeded;
}

bool AudioMixer::StopTag(const char* tag, Sint64 fadeOutMilliseconds)
{
    assert(m_handle != nullptr);
    return MIX_StopTag(m_handle, tag, fadeOutMilliseconds);
}

bool AudioMixer::PauseTag(const char* tag)
{
    assert(m_handle != nullptr);
    return MIX_PauseTag(m_handle, tag);
}

bool AudioMixer::ResumeTag(const char* tag)
{
    assert(m_handle != nullptr);
    return MIX_ResumeTag(m_handle, tag);
}

bool AudioMixer::SetTagGain(const char* tag, float gain)
{
    assert(m_handle != nullptr);
    return MIX_SetTagGain(m_handle, tag, gain);
}

bool AudioMixer::SetPostMixCallback(MIX_PostMixCallback callback, void* userData)
{
    assert(m_handle != nullptr);
    return MIX_SetPostMixCallback(m_handle, callback, userData);
}

int AudioMixer::Generate(std::span<std::byte> data)
{
    assert(m_handle != nullptr);
    if (data.size() > static_cast<size_t>(std::numeric_limits<int>::max()))
    {
        SD_LOG(err, "AudioMixer::Generate cannot mix {} bytes in one call", data.size());
        return -1;
    }

    return MIX_Generate(m_handle, data.data(), static_cast<int>(data.size()));
}

} // namespace sd
