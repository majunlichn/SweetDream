#include <SweetDream/Media/AudioData.h>

#include <SweetDream/Core/IO/Logging.h>
#include <SweetDream/Media/AudioBuffer.h>
#include <SweetDream/Media/AudioMixer.h>

#include <SDL3/SDL.h>

#include <cassert>
#include <cmath>
#include <limits>
#include <string>

namespace sd
{

namespace
{

[[nodiscard]] MIX_Mixer* GetMixerHandle(const AudioMixer* mixer)
{
    return mixer != nullptr ? mixer->GetHandle() : nullptr;
}

} // namespace

AudioData::~AudioData()
{
    Destroy();
}

bool AudioData::Load(const rad::FilePath& path, const AudioLoadOptions& options)
{
    const std::string utf8Path = rad::ToUtf8(path);
    SDL_IOStream* stream = SDL_IOFromFile(utf8Path.c_str(), "rb");
    if (stream == nullptr)
    {
        SD_LOG(err, "Cannot open audio file '{}': {}", utf8Path, SDL_GetError());
        return false;
    }

    return LoadIO(stream, options, utf8Path.c_str());
}

bool AudioData::LoadMemory(std::span<const std::byte> encodedData, const AudioLoadOptions& options)
{
    SDL_IOStream* stream = SDL_IOFromConstMem(encodedData.data(), encodedData.size());
    if (stream == nullptr)
    {
        SD_LOG(err, "SDL_IOFromConstMem failed: {}", SDL_GetError());
        return false;
    }

    return LoadIO(stream, options, "memory");
}

bool AudioData::LoadIO(SDL_IOStream* stream, const AudioLoadOptions& options, const char* name)
{
    // SDL_mixer reference-counts its initialization, so each loaded audio holds its own
    // reference; this one is handed to Replace.
    if (!MIX_Init())
    {
        SD_LOG(err, "MIX_Init failed: {}", SDL_GetError());
        SDL_CloseIO(stream);
        return false;
    }

    const SDL_PropertiesID properties = SDL_CreateProperties();
    const bool hasProperties =
        properties != 0 &&
        SDL_SetPointerProperty(properties, MIX_PROP_AUDIO_LOAD_IOSTREAM_POINTER, stream) &&
        SDL_SetBooleanProperty(properties, MIX_PROP_AUDIO_LOAD_CLOSEIO_BOOLEAN, true) &&
        SDL_SetBooleanProperty(
            properties, MIX_PROP_AUDIO_LOAD_PREDECODE_BOOLEAN, options.predecode) &&
        SDL_SetBooleanProperty(
            properties, MIX_PROP_AUDIO_LOAD_IGNORE_LOOPS_BOOLEAN, options.ignoreLoops) &&
        SDL_SetBooleanProperty(
            properties, MIX_PROP_AUDIO_LOAD_SKIP_METADATA_TAGS_BOOLEAN, options.skipMetadataTags) &&
        SDL_SetPointerProperty(
            properties, MIX_PROP_AUDIO_LOAD_PREFERRED_MIXER_POINTER,
            GetMixerHandle(options.mixer)) &&
        (options.decoderName == nullptr ||
         SDL_SetStringProperty(properties, MIX_PROP_AUDIO_DECODER_STRING, options.decoderName));
    if (!hasProperties)
    {
        SD_LOG(err, "Cannot set audio load properties: {}", SDL_GetError());
        SDL_DestroyProperties(properties);
        SDL_CloseIO(stream);
        MIX_Quit();
        return false;
    }

    // Closes the stream whether it succeeds or not.
    MIX_Audio* handle = MIX_LoadAudioWithProperties(properties);
    if (handle == nullptr)
    {
        SD_LOG(err, "Cannot load audio from '{}': {}", name, SDL_GetError());
    }

    SDL_DestroyProperties(properties);
    return Replace(handle);
}

bool AudioData::LoadRaw(
    std::span<const std::byte> samples, const SDL_AudioSpec& format, const AudioMixer* mixer)
{
    if (!MIX_Init())
    {
        SD_LOG(err, "MIX_Init failed: {}", SDL_GetError());
        return false;
    }

    MIX_Audio* handle =
        MIX_LoadRawAudio(GetMixerHandle(mixer), samples.data(), samples.size(), &format);
    if (handle == nullptr)
    {
        SD_LOG(err, "MIX_LoadRawAudio failed: {}", SDL_GetError());
    }

    return Replace(handle);
}

bool AudioData::LoadBuffer(const AudioBuffer& buffer, const AudioMixer* mixer)
{
    if (!buffer.IsLoaded())
    {
        SD_LOG(err, "AudioData::LoadBuffer requires a loaded buffer");
        return false;
    }

    return LoadRaw(buffer.GetData(), buffer.GetFormat(), mixer);
}

bool AudioData::CreateSineWave(
    int frequencyHz, float amplitude, Sint64 durationMilliseconds, const AudioMixer* mixer)
{
    if (durationMilliseconds <= 0)
    {
        SD_LOG(
            err, "AudioData::CreateSineWave requires a duration; "
                 "use CreateEndlessSineWave for a wave that never ends");
        return false;
    }

    SDL_AudioSpec format = {SDL_AUDIO_F32, 1, 48000};
    if (mixer != nullptr && mixer->IsCreated())
    {
        SDL_AudioSpec mixerFormat = {};
        if (mixer->GetFormat(&mixerFormat) && mixerFormat.freq > 0)
        {
            format.freq = mixerFormat.freq;
        }
    }

    const Sint64 maxFrameCount =
        static_cast<Sint64>(std::numeric_limits<size_t>::max() / sizeof(float) / 2);
    if (durationMilliseconds > maxFrameCount / format.freq)
    {
        SD_LOG(err, "AudioData::CreateSineWave cannot hold {} ms", durationMilliseconds);
        return false;
    }

    const size_t frameCount = static_cast<size_t>(durationMilliseconds * format.freq / 1000);
    const size_t sampleSize = frameCount * sizeof(float);
    float* samples = static_cast<float*>(SDL_malloc(sampleSize));
    if (frameCount == 0 || samples == nullptr)
    {
        SD_LOG(err, "AudioData::CreateSineWave cannot allocate {} frames", frameCount);
        SDL_free(samples);
        return false;
    }

    const double radiansPerFrame = 2.0 * SDL_PI_D * frequencyHz / format.freq;
    for (size_t frame = 0; frame < frameCount; ++frame)
    {
        samples[frame] =
            amplitude * static_cast<float>(std::sin(radiansPerFrame * static_cast<double>(frame)));
    }

    const bool succeeded =
        LoadRaw({reinterpret_cast<const std::byte*>(samples), sampleSize}, format, mixer);
    SDL_free(samples);
    return succeeded;
}

bool AudioData::CreateEndlessSineWave(int frequencyHz, float amplitude, const AudioMixer* mixer)
{
    if (!MIX_Init())
    {
        SD_LOG(err, "MIX_Init failed: {}", SDL_GetError());
        return false;
    }

    MIX_Audio* handle = MIX_CreateSineWaveAudio(GetMixerHandle(mixer), frequencyHz, amplitude, -1);
    if (handle == nullptr)
    {
        SD_LOG(err, "MIX_CreateSineWaveAudio failed: {}", SDL_GetError());
    }

    return Replace(handle);
}

bool AudioData::Replace(MIX_Audio* handle)
{
    if (handle == nullptr)
    {
        MIX_Quit();
        return false;
    }

    Destroy();
    m_handle = handle;
    m_mixerLibraryInitialized = true;
    return true;
}

void AudioData::Destroy()
{
    if (m_handle != nullptr)
    {
        MIX_DestroyAudio(m_handle);
        m_handle = nullptr;
    }

    if (m_mixerLibraryInitialized)
    {
        MIX_Quit();
        m_mixerLibraryInitialized = false;
    }
}

bool AudioData::GetFormat(SDL_AudioSpec* format) const
{
    assert(m_handle != nullptr);
    return MIX_GetAudioFormat(m_handle, format);
}

Sint64 AudioData::GetDuration() const
{
    assert(m_handle != nullptr);
    return MIX_GetAudioDuration(m_handle);
}

double AudioData::GetDurationSeconds() const
{
    assert(m_handle != nullptr);
    const Sint64 frameCount = MIX_GetAudioDuration(m_handle);
    if (frameCount == MIX_DURATION_INFINITE)
    {
        return std::numeric_limits<double>::infinity();
    }

    return frameCount >= 0 ? FramesToSeconds(frameCount) : -1.0;
}

AudioMetadata AudioData::GetMetadata() const
{
    return ReadAudioMetadata(GetProperties());
}

SDL_PropertiesID AudioData::GetProperties() const
{
    assert(m_handle != nullptr);
    return MIX_GetAudioProperties(m_handle);
}

Sint64 AudioData::SecondsToFrames(double seconds) const
{
    assert(m_handle != nullptr);
    const Sint64 framesPerSecond = MIX_AudioMSToFrames(m_handle, 1000);
    if (framesPerSecond <= 0)
    {
        return -1;
    }

    return std::llround(seconds * static_cast<double>(framesPerSecond));
}

double AudioData::FramesToSeconds(Sint64 frames) const
{
    assert(m_handle != nullptr);
    const Sint64 framesPerSecond = MIX_AudioMSToFrames(m_handle, 1000);
    if (framesPerSecond <= 0)
    {
        return -1.0;
    }

    return static_cast<double>(frames) / static_cast<double>(framesPerSecond);
}

} // namespace sd
