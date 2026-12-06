#include <SweetDream/Media/AudioBuffer.h>

#include <SweetDream/Core/IO/Logging.h>

#include <SDL3/SDL.h>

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
