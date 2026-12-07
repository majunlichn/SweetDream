#pragma once

#include <rad/Core/FilePath.h>
#include <rad/Core/RefCounted.h>

#include <SDL3/SDL_audio.h>

#include <cstddef>
#include <span>

namespace sd
{

class AudioDecoder;

// Owns audio samples loaded into memory, together with their format.
class AudioBuffer final : public rad::RefCounted<AudioBuffer>
{
public:
    AudioBuffer() = default;
    ~AudioBuffer();

    AudioBuffer(const AudioBuffer&) = delete;
    AudioBuffer& operator=(const AudioBuffer&) = delete;

    // Loads a whole WAV file, replacing the current content.
    // The buffer is left unchanged on failure.
    [[nodiscard]] bool LoadWAV(const rad::FilePath& path);
    // Decodes a whole audio file in any format SDL_mixer can decode, in the format the file
    // starts in, replacing the current content. Fails for audio without an end.
    // The buffer is left unchanged on failure.
    [[nodiscard]] bool Load(const rad::FilePath& path);
    // Decodes the content of an audio file held in memory, such as one read from an archive.
    // The data is only read during the call.
    [[nodiscard]] bool LoadMemory(std::span<const std::byte> encodedData);
    void Destroy();

    [[nodiscard]] bool IsLoaded() const noexcept { return m_data != nullptr; }
    // The format of GetData; open or create an AudioStream with it to play the samples.
    [[nodiscard]] const SDL_AudioSpec& GetFormat() const noexcept { return m_format; }
    // Interleaved samples, valid until the buffer is reloaded or destroyed.
    [[nodiscard]] std::span<const std::byte> GetData() const noexcept;

private:
    // Decodes everything the decoder provides, replacing the current content. The name
    // describes the source in diagnostics.
    [[nodiscard]] bool Decode(AudioDecoder& decoder, const char* name);

    SDL_AudioSpec m_format = {};
    // Allocated by SDL.
    Uint8* m_data = nullptr;
    size_t m_size = 0;
}; // class AudioBuffer

} // namespace sd
