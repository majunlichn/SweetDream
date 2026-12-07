#include <SweetDream/Media/AudioDecoder.h>

#include <SweetDream/Core/IO/Logging.h>

#include <SDL3/SDL.h>

#include <algorithm>
#include <cassert>
#include <limits>
#include <string>

namespace sd
{

AudioDecoder::~AudioDecoder()
{
    Destroy();
}

bool AudioDecoder::Open(const rad::FilePath& path)
{
    if (m_handle != nullptr)
    {
        SD_LOG(err, "AudioDecoder::Open called for an open decoder");
        return false;
    }

    // SDL_mixer reference-counts its initialization, so each decoder holds its own reference.
    if (!MIX_Init())
    {
        SD_LOG(err, "MIX_Init failed: {}", SDL_GetError());
        return false;
    }

    const std::string utf8Path = rad::ToUtf8(path);
    m_handle = MIX_CreateAudioDecoder(utf8Path.c_str(), 0);
    if (m_handle == nullptr)
    {
        SD_LOG(err, "MIX_CreateAudioDecoder failed for '{}': {}", utf8Path, SDL_GetError());
        MIX_Quit();
        return false;
    }

    m_mixerLibraryInitialized = true;
    return true;
}

bool AudioDecoder::OpenMemory(std::span<const std::byte> encodedData)
{
    if (m_handle != nullptr)
    {
        SD_LOG(err, "AudioDecoder::OpenMemory called for an open decoder");
        return false;
    }

    if (!MIX_Init())
    {
        SD_LOG(err, "MIX_Init failed: {}", SDL_GetError());
        return false;
    }

    SDL_IOStream* stream = SDL_IOFromConstMem(encodedData.data(), encodedData.size());
    if (stream == nullptr)
    {
        SD_LOG(err, "SDL_IOFromConstMem failed: {}", SDL_GetError());
        MIX_Quit();
        return false;
    }

    // The decoder owns the stream, and closes it even when this fails.
    m_handle = MIX_CreateAudioDecoder_IO(stream, true, 0);
    if (m_handle == nullptr)
    {
        SD_LOG(err, "MIX_CreateAudioDecoder_IO failed: {}", SDL_GetError());
        MIX_Quit();
        return false;
    }

    m_mixerLibraryInitialized = true;
    return true;
}

std::vector<std::string> AudioDecoder::GetAvailableDecoderNames()
{
    // The decoders are only known while SDL_mixer is initialized.
    if (!MIX_Init())
    {
        SD_LOG(err, "MIX_Init failed: {}", SDL_GetError());
        return {};
    }

    const int decoderCount = MIX_GetNumAudioDecoders();
    std::vector<std::string> decoderNames;
    decoderNames.reserve(static_cast<size_t>(decoderCount));
    for (int index = 0; index < decoderCount; ++index)
    {
        if (const char* name = MIX_GetAudioDecoder(index))
        {
            decoderNames.emplace_back(name);
        }
    }

    MIX_Quit();
    return decoderNames;
}

void AudioDecoder::Destroy()
{
    if (m_handle != nullptr)
    {
        MIX_DestroyAudioDecoder(m_handle);
        m_handle = nullptr;
    }

    if (m_mixerLibraryInitialized)
    {
        MIX_Quit();
        m_mixerLibraryInitialized = false;
    }
}

bool AudioDecoder::GetFormat(SDL_AudioSpec* format) const
{
    assert(m_handle != nullptr);
    return MIX_GetAudioDecoderFormat(m_handle, format);
}

SDL_PropertiesID AudioDecoder::GetProperties() const
{
    assert(m_handle != nullptr);
    return MIX_GetAudioDecoderProperties(m_handle);
}

AudioMetadata AudioDecoder::GetMetadata() const
{
    return ReadAudioMetadata(GetProperties());
}

int AudioDecoder::Decode(std::span<std::byte> data, const SDL_AudioSpec& format)
{
    assert(m_handle != nullptr);
    const size_t size = std::min(data.size(), static_cast<size_t>(std::numeric_limits<int>::max()));
    return MIX_DecodeAudio(m_handle, data.data(), static_cast<int>(size), &format);
}

} // namespace sd
