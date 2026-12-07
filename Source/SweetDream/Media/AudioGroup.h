#pragma once

#include <rad/Core/RefCounted.h>

#include <SweetDream/Media/AudioMixer.h>

#include <SDL3_mixer/SDL_mixer.h>

namespace sd
{

// Owns a MIX_Group: a submix of the AudioTracks assigned to it by AudioTrack::SetGroup, which
// can be processed as one before it joins the output of the mixer.
class AudioGroup final : public rad::RefCounted<AudioGroup>
{
public:
    AudioGroup() = default;
    ~AudioGroup();

    AudioGroup(const AudioGroup&) = delete;
    AudioGroup& operator=(const AudioGroup&) = delete;

    // The group keeps the mixer alive, as destroying a mixer destroys its SDL groups.
    [[nodiscard]] bool Create(rad::Ref<AudioMixer> mixer);
    // Its tracks return to the default group of the mixer and keep playing.
    void Destroy();

    [[nodiscard]] bool IsCreated() const noexcept { return m_handle != nullptr; }
    [[nodiscard]] MIX_Group* GetHandle() const noexcept { return m_handle; }
    [[nodiscard]] AudioMixer* GetMixer() const noexcept { return m_mixer.get(); }
    // A place to store data of the application with the group. Returns 0 on failure.
    [[nodiscard]] SDL_PropertiesID GetProperties() const;

    // SDL calls the callback, possibly on the audio device thread, with the float samples of
    // the mixed tracks of the group, which it may modify, such as to apply an effect to all
    // of them. Pass nullptr to remove it.
    bool SetPostMixCallback(MIX_GroupMixCallback callback, void* userData);

private:
    rad::Ref<AudioMixer> m_mixer;
    MIX_Group* m_handle = nullptr;
}; // class AudioGroup

} // namespace sd
