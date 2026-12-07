#pragma once

#include <rad/Core/RefCounted.h>

#include <SDL3/SDL_audio.h>
#include <SDL3_mixer/SDL_mixer.h>

#include <cstddef>
#include <ranges>
#include <span>

namespace sd
{

class AudioData;
class AudioGroup;
class AudioTrack;
struct AudioPlayOptions;

// Owns a MIX_Mixer: mixes the playing AudioTracks into one output, either a playback device or
// audio generated on demand. Destroy every mixer before the Application shuts SDL down.
class AudioMixer final : public rad::RefCounted<AudioMixer>
{
public:
    AudioMixer() = default;
    ~AudioMixer();

    AudioMixer(const AudioMixer&) = delete;
    AudioMixer& operator=(const AudioMixer&) = delete;

    // Opens a playback device and mixes to it; the mixer starts audio itself. The format is a
    // hint for the device, pass nullptr to let SDL choose. Call on the main thread.
    [[nodiscard]] bool Open(
        SDL_AudioDeviceID device = SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,
        const SDL_AudioSpec* format = nullptr);
    // Creates a mixer without a device, which mixes in the given format when Generate is called.
    [[nodiscard]] bool Create(const SDL_AudioSpec& format);
    // Also destroys the SDL tracks and groups of this mixer, so destroy its AudioTracks and
    // AudioGroups first. They keep a reference to the mixer, which makes that the order when
    // it is released instead.
    void Destroy();

    // Creates a track or group of this mixer, which must itself be held by a rad::Ref, as
    // they keep a reference to it. Returns nullptr on failure.
    [[nodiscard]] rad::Ref<AudioTrack> CreateTrack();
    [[nodiscard]] rad::Ref<AudioGroup> CreateGroup();

    // The version of the SDL_mixer library in use, which can be newer than the one built
    // against; read it with SDL_VERSIONNUM_MAJOR and its siblings.
    [[nodiscard]] static int GetLibraryVersion();

    [[nodiscard]] bool IsCreated() const noexcept { return m_handle != nullptr; }
    [[nodiscard]] MIX_Mixer* GetHandle() const noexcept { return m_handle; }
    // The format being mixed: the one the device chose, or the one passed to Create.
    bool GetFormat(SDL_AudioSpec* format) const;
    // The device opened by Open, or 0 for a mixer without a device.
    [[nodiscard]] SDL_AudioDeviceID GetDevice() const;
    // Holds MIX_PROP_MIXER_DEVICE_NUMBER, and can store data of the application.
    // Returns 0 on failure.
    [[nodiscard]] SDL_PropertiesID GetProperties() const;

    // Applied to the mixed output, on top of the gain of each track.
    bool SetGain(float gain);
    [[nodiscard]] float GetGain() const;
    // Changes the speed and pitch of the mixed output, on top of the ratio of each track.
    // Must be between 0.01 and 100.
    bool SetFrequencyRatio(float ratio);
    [[nodiscard]] float GetFrequencyRatio() const;

    // Blocks mixing and changes from other threads, to make several calls take effect on
    // the same sample frame, such as starting tracks together, or to guard state shared
    // with a callback. Recursive; unlock on the same thread, and quickly, as audio stalls
    // meanwhile. Prefer AudioMixerLock, which unlocks when it leaves scope.
    void Lock();
    void Unlock();

    // Plays the audio once from start to finish on a temporary track, which cannot be
    // adjusted or stopped individually; use an AudioTrack for that.
    bool PlayAudio(const AudioData& audio);

    // Stops every track, including those started by PlayAudio. The fade-out is in
    // milliseconds rather than frames, because tracks can have different sample rates.
    bool StopAllTracks(Sint64 fadeOutMilliseconds = 0);
    bool PauseAllTracks();
    bool ResumeAllTracks();

    // Control every track of this mixer with the tag from AudioTrack::AddTag, all at the same
    // moment of the mix. The frames in the play options are those of the input of each track.
    // PlayTag starts the tracks that can start even when it fails for others.
    bool PlayTag(const char* tag, const AudioPlayOptions& options);
    bool StopTag(const char* tag, Sint64 fadeOutMilliseconds = 0);
    bool PauseTag(const char* tag);
    bool ResumeTag(const char* tag);
    // Sets the gain of each tagged track, replacing the one from AudioTrack::SetGain.
    bool SetTagGain(const char* tag, float gain);

    // SDL calls the callback, possibly on the audio device thread, with the float samples of
    // the final mix before they reach the output, which it may modify. Pass nullptr to
    // remove it.
    bool SetPostMixCallback(MIX_PostMixCallback callback, void* userData);

    // Mixes the next part of the output into the buffer, whose size must be a multiple of the
    // frame size; only valid for mixers made by Create. The whole buffer is written, padded
    // with silence once no track has audio left.
    // Returns the number of bytes mixed from tracks, or -1 on failure.
    [[nodiscard]] int Generate(std::span<std::byte> data);
    template <std::ranges::contiguous_range Samples>
    [[nodiscard]] int Generate(Samples&& samples)
    {
        const std::span<std::byte> data = std::as_writable_bytes(std::span(samples));
        return Generate(data);
    }

private:
    bool m_mixerLibraryInitialized = false;
    MIX_Mixer* m_handle = nullptr;
}; // class AudioMixer

// Keeps an AudioMixer locked for a scope, so no path out of it leaves the mixer locked.
class [[nodiscard]] AudioMixerLock final
{
public:
    explicit AudioMixerLock(AudioMixer& mixer) :
        m_mixer(mixer)
    {
        m_mixer.Lock();
    }
    ~AudioMixerLock() { m_mixer.Unlock(); }

    AudioMixerLock(const AudioMixerLock&) = delete;
    AudioMixerLock& operator=(const AudioMixerLock&) = delete;

private:
    AudioMixer& m_mixer;
}; // class AudioMixerLock

} // namespace sd
