#pragma once

#include <rad/Core/RefCounted.h>

#include <SweetDream/Media/AudioMixer.h>
#include <SweetDream/Media/AudioStream.h>

#include <SDL3_mixer/SDL_mixer.h>

#include <span>
#include <string>
#include <vector>

namespace sd
{

class AudioData;
class AudioGroup;

// How AudioTrack::Play mixes the input of a track. Positions and lengths are in sample frames
// of the input; AudioTrack::SecondsToFrames converts a time.
struct AudioPlayOptions
{
    // Times to return to the loop start after reaching the end; -1 loops forever.
    int loops = 0;
    // Where to start. A position after the start requires an input that can seek.
    Sint64 startFrame = 0;
    // Where each loop returns to, which lets an intro before it play only once.
    Sint64 loopStartFrame = 0;
    // Treat this position as the end of the input; -1 plays all of it.
    Sint64 maxFrame = -1;
    // Rise from fadeInStartGain to full volume over this many frames.
    Sint64 fadeInFrames = 0;
    float fadeInStartGain = 0.0f;
    // Silence mixed after the last loop before the track stops, such as for an effect tail.
    Sint64 appendSilenceFrames = 0;
    // Stop the track once its input runs out. Clear it for an AudioStream input that is fed
    // while playing, so the track waits for more data instead, mixing silence meanwhile.
    bool haltWhenExhausted = true;
    // For module music, the order to start from instead of startFrame; -1 to not use it.
    int startOrder = -1;
}; // struct AudioPlayOptions

// The options as SDL properties, for MIX_PlayTrack and MIX_PlayTag.
// Returns 0 on failure; otherwise release them with SDL_DestroyProperties.
[[nodiscard]] SDL_PropertiesID CreateAudioPlayProperties(const AudioPlayOptions& options);

// Owns a MIX_Track: one input being mixed by an AudioMixer, with its own playback state and
// gain. Tracks are meant to be reused for different audio rather than made per sound.
class AudioTrack final : public rad::RefCounted<AudioTrack>
{
public:
    AudioTrack() = default;
    ~AudioTrack();

    AudioTrack(const AudioTrack&) = delete;
    AudioTrack& operator=(const AudioTrack&) = delete;

    // The track keeps the mixer alive, as destroying a mixer destroys its SDL tracks.
    [[nodiscard]] bool Create(rad::Ref<AudioMixer> mixer);
    // Stops the track immediately.
    void Destroy();

    [[nodiscard]] bool IsCreated() const noexcept { return m_handle != nullptr; }
    [[nodiscard]] MIX_Track* GetHandle() const noexcept { return m_handle; }
    [[nodiscard]] AudioMixer* GetMixer() const noexcept { return m_mixer.get(); }
    // A place to store data of the application with the track, such as the object a
    // callback should reach. Returns 0 on failure.
    [[nodiscard]] SDL_PropertiesID GetProperties() const;

    // Sets what the track plays; pass nullptr to remove it, which stops the track. SDL keeps
    // the audio alive while the track uses it, so the AudioData can be destroyed meanwhile.
    bool SetAudio(const AudioData* audio);
    // Mixes what the stream provides for Read, such as decoded video audio or generated
    // samples; pass nullptr to remove it. The track keeps the stream alive while it is the
    // input. A stream can feed one track only, and cannot seek, so it does not loop.
    bool SetAudioStream(rad::Ref<AudioStream> stream);
    [[nodiscard]] AudioStream* GetAudioStream() const noexcept { return m_audioStream.get(); }

    // Mixes the track into the group instead of directly into the output; pass nullptr to
    // return it to the default group of the mixer. Both must belong to the same mixer.
    bool SetGroup(const AudioGroup* group);

    // Tags let the AudioMixer control several tracks at once, such as everything in "game".
    bool AddTag(const char* tag);
    void RemoveTag(const char* tag);
    void RemoveAllTags();
    // In no particular order. Returns an empty list on failure.
    [[nodiscard]] std::vector<std::string> GetTags() const;

    // Starts mixing from the start position, restarting a track that is already playing.
    bool Play(const AudioPlayOptions& options = {});
    // Sets the audio and starts it as one change to the mix.
    bool PlayAudio(const AudioData& audio, const AudioPlayOptions& options = {});
    // Fades to silence over the given frames of the input before stopping; 0 stops at once.
    bool Stop(Sint64 fadeOutFrames = 0);
    // Stop with the fade given as a time, converted for the current input.
    bool FadeOut(double seconds);
    // A paused track keeps its position and resumes from it.
    bool Pause();
    bool Resume();
    // Whether the track is being mixed: started, and neither paused nor stopped.
    [[nodiscard]] bool IsPlaying() const;
    [[nodiscard]] bool IsPaused() const;

    // Replaces the loops remaining for a track that is not stopped; -1 loops forever.
    bool SetLoops(int loops);
    [[nodiscard]] int GetLoops() const;
    // Seeks within the input, which must support it.
    bool SetPlaybackPosition(Sint64 frame);
    // The frame mixed next, or -1 on failure.
    [[nodiscard]] Sint64 GetPlaybackPosition() const;
    // The frames left before the end of the input, ignoring loops, or -1 if unknown.
    [[nodiscard]] Sint64 GetRemaining() const;
    // The frames left in a fade: positive fading in, negative fading out, 0 otherwise.
    [[nodiscard]] Sint64 GetFadeFrames() const;

    bool SetGain(float gain);
    [[nodiscard]] float GetGain() const;
    // Changes speed and pitch together: 2 plays twice as fast, an octave higher.
    bool SetFrequencyRatio(float ratio);
    [[nodiscard]] float GetFrequencyRatio() const;

    // Spatialization has three exclusive modes: none (the default), forced stereo, and 3D.
    // Stereo mixes the track to the front left and right speakers only, scaled by the gains,
    // which pans it.
    bool SetStereo(const MIX_StereoGains& gains);
    // SetStereo as a balance from -1, left only, to 1, right only. Both sides stay at full
    // volume in the center, so 0 does not make the track quieter.
    bool SetPan(float pan);
    // Mixes the track as mono placed relative to a listener at the origin: right-handed, +x
    // right, +y up, -z forward. It gets quieter with distance and is spread over the speakers.
    bool Set3DPosition(const MIX_Point3D& position);
    // The origin unless the track is in 3D mode.
    bool Get3DPosition(MIX_Point3D* position) const;
    bool DisableSpatialization();
    // Reorders the channels of the track before they are mixed: each entry is the channel
    // that input channel is sent to, or -1 to mute it. An empty map restores the default.
    bool SetOutputChannelMap(std::span<const int> channelMap);

    // SDL calls the callback, possibly on the audio device thread, when the track stops by
    // running out of input or by Stop; not when it is paused or destroyed. It may change the
    // input of the track and restart it. Pass nullptr to remove it.
    bool SetStoppedCallback(MIX_TrackStoppedCallback callback, void* userData);
    // SDL calls these as the track is mixed, possibly on the audio device thread, with float
    // samples the callback may modify: raw ones as they come from the input, cooked ones after
    // gain, fading, frequency ratio and spatialization. They must not change the track.
    bool SetRawCallback(MIX_TrackMixCallback callback, void* userData);
    bool SetCookedCallback(MIX_TrackMixCallback callback, void* userData);

    // Converts between time and sample frames of the current input.
    // Returns -1 without an input.
    [[nodiscard]] Sint64 SecondsToFrames(double seconds) const;
    [[nodiscard]] double FramesToSeconds(Sint64 frames) const;

private:
    rad::Ref<AudioMixer> m_mixer;
    // SDL does not own the stream of a track, unlike its MIX_Audio.
    rad::Ref<AudioStream> m_audioStream;
    MIX_Track* m_handle = nullptr;
}; // class AudioTrack

} // namespace sd
