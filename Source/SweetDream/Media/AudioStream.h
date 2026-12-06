#pragma once

#include <rad/Core/RefCounted.h>

#include <SDL3/SDL_audio.h>

#include <cstddef>
#include <ranges>
#include <span>

namespace sd
{

// Owns an SDL_AudioStream: a thread-safe queue that converts audio between formats.
// Destroy every stream before the Application shuts SDL down.
class AudioStream final : public rad::RefCounted<AudioStream>
{
public:
    AudioStream() = default;
    ~AudioStream();

    AudioStream(const AudioStream&) = delete;
    AudioStream& operator=(const AudioStream&) = delete;

    // Opens the device and binds a new stream to it. The format describes the data passed to
    // Write for a playback device, or returned by Read for a recording device; SDL converts
    // to and from the device format. The device starts paused: call Resume to start it.
    [[nodiscard]] bool Open(SDL_AudioDeviceID device, const SDL_AudioSpec& format);
    // Creates a stream without a device, converting written source data to the destination
    // format for Read.
    [[nodiscard]] bool Create(const SDL_AudioSpec& source, const SDL_AudioSpec& destination);
    void Destroy();

    [[nodiscard]] bool IsCreated() const noexcept { return m_handle != nullptr; }
    [[nodiscard]] SDL_AudioStream* GetHandle() const noexcept { return m_handle; }
    // The device bound by Open, or 0 for a stream without a device.
    [[nodiscard]] SDL_AudioDeviceID GetDevice() const;
    bool GetFormat(SDL_AudioSpec* source, SDL_AudioSpec* destination) const;
    // Changes the format of data written or read from now on; pass nullptr to keep a side.
    // Queued data keeps its original format. The side facing a bound device cannot change.
    bool SetFormat(const SDL_AudioSpec* source, const SDL_AudioSpec* destination);

    // Queues data in the source format; the stream copies it.
    bool Write(std::span<const std::byte> data);
    template <std::ranges::contiguous_range Samples>
    bool Write(const Samples& samples)
    {
        const std::span<const std::byte> data = std::as_bytes(std::span(samples));
        return Write(data);
    }
    // Queues planar data, one buffer of frameCount samples per source channel, such as the
    // output of most audio decoders. A null channel buffer is written as silence.
    bool WritePlanar(std::span<const void* const> channels, int frameCount);

    // Reads converted data in the destination format.
    // Returns the number of bytes read, or -1 on failure.
    [[nodiscard]] int Read(std::span<std::byte> data);
    template <std::ranges::contiguous_range Samples>
    [[nodiscard]] int Read(Samples&& samples)
    {
        const std::span<std::byte> data = std::as_writable_bytes(std::span(samples));
        return Read(data);
    }

    // Converted bytes ready for Read, or -1 on failure.
    [[nodiscard]] int GetAvailable() const;
    // Written bytes not yet consumed, or -1 on failure.
    [[nodiscard]] int GetQueued() const;
    // GetQueued as a duration of source audio, or -1 on failure: the amount to subtract from
    // the written time to get a playback clock. Assumes all queued data has the current
    // source format.
    [[nodiscard]] double GetQueuedSeconds() const;
    // Makes all written data available for Read, such as the tail held back for resampling.
    bool Flush();
    // Drops all queued data.
    bool Clear();

    // Device control; only valid for streams created by Open.
    bool Pause();
    bool Resume();
    [[nodiscard]] bool IsPaused() const;

    bool SetGain(float gain);
    [[nodiscard]] float GetGain() const;
    bool SetFrequencyRatio(float ratio);
    [[nodiscard]] float GetFrequencyRatio() const;

    // Pull mode: SDL calls the callback, possibly on the audio device thread, when Read (or
    // the playback device) needs more data than is queued; it should Write the requested
    // amount. Pass nullptr to remove it.
    bool SetGetCallback(SDL_AudioStreamCallback callback, void* userData);
    // SDL calls the callback after data is written, such as by a recording device.
    bool SetPutCallback(SDL_AudioStreamCallback callback, void* userData);
    // Blocks callbacks and other threads, to make several calls atomic.
    bool Lock();
    bool Unlock();

private:
    bool m_audioSubsystemInitialized = false;
    SDL_AudioStream* m_handle = nullptr;
}; // class AudioStream

} // namespace sd
