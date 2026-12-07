#include <SweetDream/Media/AudioTrack.h>

#include <SweetDream/Core/IO/Logging.h>
#include <SweetDream/Media/AudioData.h>
#include <SweetDream/Media/AudioGroup.h>
#include <SweetDream/Media/AudioMixer.h>
#include <SweetDream/Media/AudioStream.h>

#include <SDL3/SDL.h>

#include <algorithm>
#include <cassert>
#include <cmath>
#include <limits>
#include <utility>

namespace sd
{

namespace
{

// The sample rate of the input of a track, or a value <= 0 without an input.
[[nodiscard]] Sint64 GetFramesPerSecond(MIX_Track* track)
{
    return MIX_TrackMSToFrames(track, 1000);
}

} // namespace

SDL_PropertiesID CreateAudioPlayProperties(const AudioPlayOptions& options)
{
    const SDL_PropertiesID properties = SDL_CreateProperties();
    if (properties == 0)
    {
        SD_LOG(err, "SDL_CreateProperties failed: {}", SDL_GetError());
        return 0;
    }

    const bool succeeded =
        SDL_SetNumberProperty(properties, MIX_PROP_PLAY_LOOPS_NUMBER, options.loops) &&
        SDL_SetNumberProperty(properties, MIX_PROP_PLAY_START_FRAME_NUMBER, options.startFrame) &&
        SDL_SetNumberProperty(
            properties, MIX_PROP_PLAY_LOOP_START_FRAME_NUMBER, options.loopStartFrame) &&
        SDL_SetNumberProperty(properties, MIX_PROP_PLAY_MAX_FRAME_NUMBER, options.maxFrame) &&
        SDL_SetNumberProperty(
            properties, MIX_PROP_PLAY_FADE_IN_FRAMES_NUMBER, options.fadeInFrames) &&
        SDL_SetFloatProperty(
            properties, MIX_PROP_PLAY_FADE_IN_START_GAIN_FLOAT, options.fadeInStartGain) &&
        SDL_SetNumberProperty(
            properties, MIX_PROP_PLAY_APPEND_SILENCE_FRAMES_NUMBER, options.appendSilenceFrames) &&
        SDL_SetBooleanProperty(
            properties, MIX_PROP_PLAY_HALT_WHEN_EXHAUSTED_BOOLEAN, options.haltWhenExhausted) &&
        SDL_SetNumberProperty(properties, MIX_PROP_PLAY_START_ORDER_NUMBER, options.startOrder);
    if (!succeeded)
    {
        SD_LOG(err, "Cannot set audio play properties: {}", SDL_GetError());
        SDL_DestroyProperties(properties);
        return 0;
    }

    return properties;
}

AudioTrack::~AudioTrack()
{
    Destroy();
}

bool AudioTrack::Create(rad::Ref<AudioMixer> mixer)
{
    if (m_handle != nullptr)
    {
        SD_LOG(err, "AudioTrack::Create called for an existing track");
        return false;
    }

    if (mixer == nullptr || !mixer->IsCreated())
    {
        SD_LOG(err, "AudioTrack::Create requires a created mixer");
        return false;
    }

    m_handle = MIX_CreateTrack(mixer->GetHandle());
    if (m_handle == nullptr)
    {
        SD_LOG(err, "MIX_CreateTrack failed: {}", SDL_GetError());
        return false;
    }

    // The mixer holds the SDL_mixer initialization this track relies on.
    m_mixer = std::move(mixer);
    return true;
}

void AudioTrack::Destroy()
{
    if (m_handle != nullptr)
    {
        MIX_DestroyTrack(m_handle);
        m_handle = nullptr;
    }

    // Released after the track that reads from it.
    m_audioStream.reset();
    m_mixer.reset();
}

SDL_PropertiesID AudioTrack::GetProperties() const
{
    assert(m_handle != nullptr);
    return MIX_GetTrackProperties(m_handle);
}

bool AudioTrack::SetAudio(const AudioData* audio)
{
    assert(m_handle != nullptr);
    if (!MIX_SetTrackAudio(m_handle, audio != nullptr ? audio->GetHandle() : nullptr))
    {
        return false;
    }

    m_audioStream.reset();
    return true;
}

bool AudioTrack::SetAudioStream(rad::Ref<AudioStream> stream)
{
    assert(m_handle != nullptr);
    if (stream != nullptr && !stream->IsCreated())
    {
        SD_LOG(err, "AudioTrack::SetAudioStream requires a created stream");
        return false;
    }

    if (!MIX_SetTrackAudioStream(m_handle, stream != nullptr ? stream->GetHandle() : nullptr))
    {
        return false;
    }

    // The previous stream is released only now that the track no longer reads from it.
    m_audioStream = std::move(stream);
    return true;
}

bool AudioTrack::SetGroup(const AudioGroup* group)
{
    assert(m_handle != nullptr);
    return MIX_SetTrackGroup(m_handle, group != nullptr ? group->GetHandle() : nullptr);
}

bool AudioTrack::AddTag(const char* tag)
{
    assert(m_handle != nullptr);
    return MIX_TagTrack(m_handle, tag);
}

void AudioTrack::RemoveTag(const char* tag)
{
    assert(m_handle != nullptr);
    // SDL treats a null tag as all tags; RemoveAllTags is the explicit way to ask for that.
    if (tag != nullptr)
    {
        MIX_UntagTrack(m_handle, tag);
    }
}

void AudioTrack::RemoveAllTags()
{
    assert(m_handle != nullptr);
    MIX_UntagTrack(m_handle, nullptr);
}

std::vector<std::string> AudioTrack::GetTags() const
{
    assert(m_handle != nullptr);
    int tagCount = 0;
    char** tags = MIX_GetTrackTags(m_handle, &tagCount);
    if (tags == nullptr)
    {
        SD_LOG(err, "MIX_GetTrackTags failed: {}", SDL_GetError());
        return {};
    }

    std::vector<std::string> tagNames;
    tagNames.reserve(static_cast<size_t>(tagCount));
    for (int index = 0; index < tagCount; ++index)
    {
        tagNames.emplace_back(tags[index]);
    }

    SDL_free(tags);
    return tagNames;
}

bool AudioTrack::Play(const AudioPlayOptions& options)
{
    assert(m_handle != nullptr);
    const SDL_PropertiesID properties = CreateAudioPlayProperties(options);
    if (properties == 0)
    {
        return false;
    }

    const bool succeeded = MIX_PlayTrack(m_handle, properties);
    SDL_DestroyProperties(properties);
    return succeeded;
}

bool AudioTrack::PlayAudio(const AudioData& audio, const AudioPlayOptions& options)
{
    assert(m_handle != nullptr);
    // Locked so the mixer never mixes the new audio with the previous playback state.
    const AudioMixerLock lock(*m_mixer);
    return SetAudio(&audio) && Play(options);
}

bool AudioTrack::Stop(Sint64 fadeOutFrames)
{
    assert(m_handle != nullptr);
    return MIX_StopTrack(m_handle, fadeOutFrames);
}

bool AudioTrack::FadeOut(double seconds)
{
    assert(m_handle != nullptr);
    // Without an input there is nothing to fade, so the track just stops.
    const Sint64 fadeOutFrames = std::max<Sint64>(SecondsToFrames(seconds), 0);
    return MIX_StopTrack(m_handle, fadeOutFrames);
}

bool AudioTrack::Pause()
{
    assert(m_handle != nullptr);
    return MIX_PauseTrack(m_handle);
}

bool AudioTrack::Resume()
{
    assert(m_handle != nullptr);
    return MIX_ResumeTrack(m_handle);
}

bool AudioTrack::IsPlaying() const
{
    assert(m_handle != nullptr);
    return MIX_TrackPlaying(m_handle);
}

bool AudioTrack::IsPaused() const
{
    assert(m_handle != nullptr);
    return MIX_TrackPaused(m_handle);
}

bool AudioTrack::SetLoops(int loops)
{
    assert(m_handle != nullptr);
    return MIX_SetTrackLoops(m_handle, loops);
}

int AudioTrack::GetLoops() const
{
    assert(m_handle != nullptr);
    return MIX_GetTrackLoops(m_handle);
}

bool AudioTrack::SetPlaybackPosition(Sint64 frame)
{
    assert(m_handle != nullptr);
    return MIX_SetTrackPlaybackPosition(m_handle, frame);
}

Sint64 AudioTrack::GetPlaybackPosition() const
{
    assert(m_handle != nullptr);
    return MIX_GetTrackPlaybackPosition(m_handle);
}

Sint64 AudioTrack::GetRemaining() const
{
    assert(m_handle != nullptr);
    return MIX_GetTrackRemaining(m_handle);
}

Sint64 AudioTrack::GetFadeFrames() const
{
    assert(m_handle != nullptr);
    return MIX_GetTrackFadeFrames(m_handle);
}

bool AudioTrack::SetGain(float gain)
{
    assert(m_handle != nullptr);
    return MIX_SetTrackGain(m_handle, gain);
}

float AudioTrack::GetGain() const
{
    assert(m_handle != nullptr);
    return MIX_GetTrackGain(m_handle);
}

bool AudioTrack::SetFrequencyRatio(float ratio)
{
    assert(m_handle != nullptr);
    return MIX_SetTrackFrequencyRatio(m_handle, ratio);
}

float AudioTrack::GetFrequencyRatio() const
{
    assert(m_handle != nullptr);
    return MIX_GetTrackFrequencyRatio(m_handle);
}

bool AudioTrack::SetStereo(const MIX_StereoGains& gains)
{
    assert(m_handle != nullptr);
    return MIX_SetTrackStereo(m_handle, &gains);
}

bool AudioTrack::SetPan(float pan)
{
    assert(m_handle != nullptr);
    const float clampedPan = std::clamp(pan, -1.0f, 1.0f);
    const MIX_StereoGains gains = {
        std::min(1.0f, 1.0f - clampedPan), std::min(1.0f, 1.0f + clampedPan)};
    return MIX_SetTrackStereo(m_handle, &gains);
}

bool AudioTrack::Set3DPosition(const MIX_Point3D& position)
{
    assert(m_handle != nullptr);
    return MIX_SetTrack3DPosition(m_handle, &position);
}

bool AudioTrack::Get3DPosition(MIX_Point3D* position) const
{
    assert(m_handle != nullptr);
    return MIX_GetTrack3DPosition(m_handle, position);
}

bool AudioTrack::DisableSpatialization()
{
    assert(m_handle != nullptr);
    return MIX_SetTrack3DPosition(m_handle, nullptr);
}

bool AudioTrack::SetOutputChannelMap(std::span<const int> channelMap)
{
    assert(m_handle != nullptr);
    if (channelMap.empty())
    {
        return MIX_SetTrackOutputChannelMap(m_handle, nullptr, 0);
    }

    if (channelMap.size() > static_cast<size_t>(std::numeric_limits<int>::max()))
    {
        SD_LOG(err, "AudioTrack::SetOutputChannelMap cannot map {} channels", channelMap.size());
        return false;
    }

    return MIX_SetTrackOutputChannelMap(
        m_handle, channelMap.data(), static_cast<int>(channelMap.size()));
}

bool AudioTrack::SetStoppedCallback(MIX_TrackStoppedCallback callback, void* userData)
{
    assert(m_handle != nullptr);
    return MIX_SetTrackStoppedCallback(m_handle, callback, userData);
}

bool AudioTrack::SetRawCallback(MIX_TrackMixCallback callback, void* userData)
{
    assert(m_handle != nullptr);
    return MIX_SetTrackRawCallback(m_handle, callback, userData);
}

bool AudioTrack::SetCookedCallback(MIX_TrackMixCallback callback, void* userData)
{
    assert(m_handle != nullptr);
    return MIX_SetTrackCookedCallback(m_handle, callback, userData);
}

Sint64 AudioTrack::SecondsToFrames(double seconds) const
{
    assert(m_handle != nullptr);
    const Sint64 framesPerSecond = GetFramesPerSecond(m_handle);
    if (framesPerSecond <= 0)
    {
        return -1;
    }

    return std::llround(seconds * static_cast<double>(framesPerSecond));
}

double AudioTrack::FramesToSeconds(Sint64 frames) const
{
    assert(m_handle != nullptr);
    const Sint64 framesPerSecond = GetFramesPerSecond(m_handle);
    if (framesPerSecond <= 0)
    {
        return -1.0;
    }

    return static_cast<double>(frames) / static_cast<double>(framesPerSecond);
}

} // namespace sd
