#pragma once

#include <rad/Core/FilePath.h>
#include <rad/Core/RefCounted.h>

#include <SweetDream/Media/AudioMetadata.h>

#include <SDL3/SDL_audio.h>
#include <SDL3_mixer/SDL_mixer.h>

#include <cstddef>
#include <span>

namespace sd
{

class AudioBuffer;
class AudioMixer;

// How AudioData loads encoded audio.
struct AudioLoadOptions
{
    // Decode all of it while loading instead of as it plays, trading memory for mixing time,
    // which suits short sounds that play often.
    bool predecode = false;
    // Play from start to finish even if the file specifies loop points.
    bool ignoreLoops = false;
    // Skip looking for tags such as ID3, which loads faster. Only for data known to have
    // none, as some decoders fail on tags they were told to skip.
    bool skipMetadataTags = false;
    // A name from AudioDecoder::GetAvailableDecoderNames to use instead of detecting one.
    const char* decoderName = nullptr;
    // A hint for the format to prepare the audio in; it still plays on any mixer.
    const AudioMixer* mixer = nullptr;
}; // struct AudioLoadOptions

// Owns a MIX_Audio: audio for an AudioMixer to play, such as music or a sound effect. Unlike
// an AudioBuffer its samples cannot be read, as it may still hold the encoded file. One
// AudioData can play on several tracks at once, and on tracks of different mixers.
class AudioData final : public rad::RefCounted<AudioData>
{
public:
    AudioData() = default;
    ~AudioData();

    AudioData(const AudioData&) = delete;
    AudioData& operator=(const AudioData&) = delete;

    // Loads a whole audio file in any format SDL_mixer can decode, replacing the current
    // content. By default it stays encoded in memory and is decoded as it plays.
    // The audio is left unchanged on failure.
    [[nodiscard]] bool Load(const rad::FilePath& path, const AudioLoadOptions& options = {});
    // Loads the content of an audio file held in memory, such as one read from an archive.
    // The data is copied, so it can be released afterwards.
    [[nodiscard]] bool LoadMemory(
        std::span<const std::byte> encodedData, const AudioLoadOptions& options = {});
    // Copies interleaved samples in the given format, such as those of an AudioBuffer.
    [[nodiscard]] bool LoadRaw(
        std::span<const std::byte> samples, const SDL_AudioSpec& format,
        const AudioMixer* mixer = nullptr);
    // Copies the samples of a loaded buffer, which can be destroyed afterwards.
    [[nodiscard]] bool LoadBuffer(const AudioBuffer& buffer, const AudioMixer* mixer = nullptr);
    // Generates a sine wave of an exact length, to have something to play when testing or
    // debugging. The amplitude is between 0 and 1, where 1 is very loud. The samples are
    // made here, at the sample rate of the mixer if given and 48 kHz otherwise, because
    // SDL_mixer 3.2.6 follows its own wave with a duration by uninitialized samples.
    [[nodiscard]] bool CreateSineWave(
        int frequencyHz, float amplitude, Sint64 durationMilliseconds,
        const AudioMixer* mixer = nullptr);
    // Generates a sine wave that never ends: stop the track playing it, or limit it with
    // AudioPlayOptions::maxFrame.
    [[nodiscard]] bool CreateEndlessSineWave(
        int frequencyHz, float amplitude, const AudioMixer* mixer = nullptr);
    // Tracks already playing this audio keep it alive until they stop using it.
    void Destroy();

    [[nodiscard]] bool IsLoaded() const noexcept { return m_handle != nullptr; }
    [[nodiscard]] MIX_Audio* GetHandle() const noexcept { return m_handle; }
    // The format the audio starts in.
    bool GetFormat(SDL_AudioSpec* format) const;
    // The length in sample frames of GetFormat, or MIX_DURATION_UNKNOWN or
    // MIX_DURATION_INFINITE; some decoders can only estimate it.
    [[nodiscard]] Sint64 GetDuration() const;
    // GetDuration as a time: infinity for audio that never ends, or -1 if unknown.
    [[nodiscard]] double GetDurationSeconds() const;
    [[nodiscard]] AudioMetadata GetMetadata() const;
    // Metadata found in the file, such as MIX_PROP_METADATA_TITLE_STRING; often missing.
    // Returns 0 on failure.
    [[nodiscard]] SDL_PropertiesID GetProperties() const;

    // Converts between time and sample frames of GetFormat. Returns -1 on failure.
    [[nodiscard]] Sint64 SecondsToFrames(double seconds) const;
    [[nodiscard]] double FramesToSeconds(Sint64 frames) const;

private:
    // Loads encoded audio from the stream, which is closed, replacing the current content.
    // The name describes the source in diagnostics.
    [[nodiscard]] bool LoadIO(
        SDL_IOStream* stream, const AudioLoadOptions& options, const char* name);
    // Takes ownership of the loaded audio, or releases the library reference on failure.
    [[nodiscard]] bool Replace(MIX_Audio* handle);

    bool m_mixerLibraryInitialized = false;
    MIX_Audio* m_handle = nullptr;
}; // class AudioData

} // namespace sd
