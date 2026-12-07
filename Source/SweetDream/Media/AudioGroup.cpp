#include <SweetDream/Media/AudioGroup.h>

#include <SweetDream/Core/IO/Logging.h>
#include <SweetDream/Media/AudioMixer.h>

#include <SDL3/SDL.h>

#include <cassert>
#include <utility>

namespace sd
{

AudioGroup::~AudioGroup()
{
    Destroy();
}

bool AudioGroup::Create(rad::Ref<AudioMixer> mixer)
{
    if (m_handle != nullptr)
    {
        SD_LOG(err, "AudioGroup::Create called for an existing group");
        return false;
    }

    if (mixer == nullptr || !mixer->IsCreated())
    {
        SD_LOG(err, "AudioGroup::Create requires a created mixer");
        return false;
    }

    m_handle = MIX_CreateGroup(mixer->GetHandle());
    if (m_handle == nullptr)
    {
        SD_LOG(err, "MIX_CreateGroup failed: {}", SDL_GetError());
        return false;
    }

    // The mixer holds the SDL_mixer initialization this group relies on.
    m_mixer = std::move(mixer);
    return true;
}

void AudioGroup::Destroy()
{
    if (m_handle != nullptr)
    {
        MIX_DestroyGroup(m_handle);
        m_handle = nullptr;
    }

    m_mixer.reset();
}

SDL_PropertiesID AudioGroup::GetProperties() const
{
    assert(m_handle != nullptr);
    return MIX_GetGroupProperties(m_handle);
}

bool AudioGroup::SetPostMixCallback(MIX_GroupMixCallback callback, void* userData)
{
    assert(m_handle != nullptr);
    return MIX_SetGroupPostMixCallback(m_handle, callback, userData);
}

} // namespace sd
