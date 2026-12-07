#pragma once

#include <rad/Core/FilePath.h>
#include <rad/Core/RefCounted.h>

#include <SweetDream/Media/AudioMetadata.h>

#include <SDL3/SDL_audio.h>
#include <SDL3_mixer/SDL_mixer.h>

#include <cstddef>
#include <ranges>
#include <span>
#include <string>
#include <vector>

namespace sd
{

// Owns a MIX_AudioDecoder: decodes an audio file into samples without playing it. To play a
// file, load it as AudioData instead, which a mixer decodes as needed.
class AudioDecoder final : public rad::RefCounted<AudioDecoder>
{
public:
    AudioDecoder() = default;
    ~AudioDecoder();

    AudioDecoder(const AudioDecoder&) = delete;
    AudioDecoder& operator=(const AudioDecoder&) = delete;

    // Opens an audio file in any format SDL_mixer can decode, positioned at its start.
    [[nodiscard]] bool Open(const rad::FilePath& path);
    // Opens the content of an audio file held in memory, which is not copied: it must stay
    // valid until the decoder is destroyed.
    [[nodiscard]] bool OpenMemory(std::span<const std::byte> encodedData);
    void Destroy();

    // The decoders built into SDL_mixer, such as "WAV" or "DRMP3"; a name is not always a
    // file format. Returns an empty list on failure.
    [[nodiscard]] static std::vector<std::string> GetAvailableDecoderNames();

    [[nodiscard]] bool IsOpen() const noexcept { return m_handle != nullptr; }
    [[nodiscard]] MIX_AudioDecoder* GetHandle() const noexcept { return m_handle; }
    // The format the file starts in; decoding to it avoids conversion.
    bool GetFormat(SDL_AudioSpec* format) const;
    // Metadata of the file, such as MIX_PROP_METADATA_DURATION_FRAMES_NUMBER.
    // Returns 0 on failure.
    [[nodiscard]] SDL_PropertiesID GetProperties() const;
    [[nodiscard]] AudioMetadata GetMetadata() const;

    // Decodes the next part of the file as interleaved samples in the given format, which
    // may differ between calls.
    // Returns the number of bytes decoded, which is less than the size of the buffer at the
    // end of the file and 0 once all of it was decoded, or -1 on failure.
    [[nodiscard]] int Decode(std::span<std::byte> data, const SDL_AudioSpec& format);
    template <std::ranges::contiguous_range Samples>
    [[nodiscard]] int Decode(Samples&& samples, const SDL_AudioSpec& format)
    {
        const std::span<std::byte> data = std::as_writable_bytes(std::span(samples));
        return Decode(data, format);
    }

private:
    bool m_mixerLibraryInitialized = false;
    MIX_AudioDecoder* m_handle = nullptr;
}; // class AudioDecoder

} // namespace sd
