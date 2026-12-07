#include <SweetDream/Media/AudioBuffer.h>

#include <SweetDream/Core/IO/Logging.h>
#include <SweetDream/Media/AudioDecoder.h>

#include <SDL3/SDL.h>

#include <algorithm>
#include <string>

namespace sd
{

AudioBuffer::~AudioBuffer()
{
    Destroy();
}

bool AudioBuffer::LoadWAV(const rad::FilePath& path)
{
    const std::string utf8Path = rad::ToUtf8(path);
    SDL_AudioSpec format = {};
    Uint8* data = nullptr;
    Uint32 size = 0;
    if (!SDL_LoadWAV(utf8Path.c_str(), &format, &data, &size))
    {
        SD_LOG(err, "SDL_LoadWAV failed for '{}': {}", utf8Path, SDL_GetError());
        return false;
    }

    Destroy();
    m_format = format;
    m_data = data;
    m_size = size;
    return true;
}

bool AudioBuffer::Load(const rad::FilePath& path)
{
    const std::string utf8Path = rad::ToUtf8(path);
    AudioDecoder decoder;
    if (!decoder.Open(path))
    {
        return false;
    }

    return Decode(decoder, utf8Path.c_str());
}

bool AudioBuffer::LoadMemory(std::span<const std::byte> encodedData)
{
    AudioDecoder decoder;
    if (!decoder.OpenMemory(encodedData))
    {
        return false;
    }

    return Decode(decoder, "memory");
}

bool AudioBuffer::Decode(AudioDecoder& decoder, const char* name)
{
    SDL_AudioSpec format = {};
    if (!decoder.GetFormat(&format))
    {
        SD_LOG(err, "Cannot query the audio format of '{}': {}", name, SDL_GetError());
        return false;
    }

    const size_t frameSize = SDL_AUDIO_FRAMESIZE(format);
    if (frameSize == 0)
    {
        SD_LOG(err, "'{}' has an unsupported audio format", name);
        return false;
    }

    if (SDL_GetBooleanProperty(
            decoder.GetProperties(), MIX_PROP_METADATA_DURATION_INFINITE_BOOLEAN, false))
    {
        SD_LOG(err, "Cannot load '{}' into memory: its audio never ends", name);
        return false;
    }

    // Whole frames, so a short read only happens at the end of the file.
    const size_t chunkSize = frameSize * 16384;
    Uint8* data = nullptr;
    size_t size = 0;
    size_t capacity = 0;
    while (true)
    {
        if (capacity - size < chunkSize)
        {
            const size_t grownCapacity = std::max(capacity * 2, size + chunkSize);
            Uint8* grownData = static_cast<Uint8*>(SDL_realloc(data, grownCapacity));
            if (grownData == nullptr)
            {
                SD_LOG(err, "Cannot allocate {} bytes for '{}'", grownCapacity, name);
                SDL_free(data);
                return false;
            }

            data = grownData;
            capacity = grownCapacity;
        }

        const std::span<std::byte> chunk(reinterpret_cast<std::byte*>(data + size), chunkSize);
        const int decodedSize = decoder.Decode(chunk, format);
        if (decodedSize < 0)
        {
            SD_LOG(err, "MIX_DecodeAudio failed for '{}': {}", name, SDL_GetError());
            SDL_free(data);
            return false;
        }

        if (decodedSize == 0)
        {
            break;
        }

        size += static_cast<size_t>(decodedSize);
    }

    Destroy();
    m_format = format;
    m_data = data;
    m_size = size;
    return true;
}

void AudioBuffer::Destroy()
{
    SDL_free(m_data);
    m_format = {};
    m_data = nullptr;
    m_size = 0;
}

std::span<const std::byte> AudioBuffer::GetData() const noexcept
{
    return {reinterpret_cast<const std::byte*>(m_data), m_size};
}

} // namespace sd
