#include <SweetDream/Media/AudioBuffer.h>
#include <SweetDream/Media/AudioData.h>
#include <SweetDream/Media/AudioDecoder.h>
#include <SweetDream/Media/AudioGroup.h>
#include <SweetDream/Media/AudioMixer.h>
#include <SweetDream/Media/AudioStream.h>
#include <SweetDream/Media/AudioSubsystem.h>
#include <SweetDream/Media/AudioTrack.h>

#include <SDL3/SDL.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <span>
#include <string>
#include <system_error>
#include <vector>

namespace
{

// Mixing without a device is deterministic and needs no audio hardware.
constexpr SDL_AudioSpec MixedFormat = {SDL_AUDIO_F32, 1, 48000};
constexpr std::array<float, 4> RampSamples = {0.1f, 0.2f, 0.3f, 0.4f};

[[nodiscard]] rad::Ref<sd::AudioMixer> CreateMemoryMixer()
{
    rad::Ref<sd::AudioMixer> mixer(new sd::AudioMixer);
    return mixer->Create(MixedFormat) ? mixer : nullptr;
}

// A 16-bit mono WAV file whose samples count up from 0, removed when the test ends.
class TemporaryWavFile final
{
public:
    explicit TemporaryWavFile(int frameCount) :
        m_path(std::filesystem::temp_directory_path() / "SweetDreamAudioTests.wav")
    {
        std::vector<int16_t> samples(static_cast<size_t>(frameCount));
        for (size_t frame = 0; frame < samples.size(); ++frame)
        {
            samples[frame] = static_cast<int16_t>(frame % 30000);
        }

        const uint32_t dataSize = static_cast<uint32_t>(samples.size() * sizeof(int16_t));
        std::ofstream file(m_path, std::ios::binary);
        const auto write = [&file](const auto& value)
        { file.write(reinterpret_cast<const char*>(&value), sizeof(value)); };
        file.write("RIFF", 4);
        write(static_cast<uint32_t>(36 + dataSize + 52));
        file.write("WAVEfmt ", 8);
        write(uint32_t{16});
        write(uint16_t{1}); // PCM
        write(uint16_t{1}); // channels
        write(uint32_t{48000});
        write(uint32_t{48000 * sizeof(int16_t)});
        write(uint16_t{sizeof(int16_t)});
        write(uint16_t{16});
        file.write("data", 4);
        write(dataSize);
        file.write(reinterpret_cast<const char*>(samples.data()), dataSize);
        // Tags: a title and an artist, each null-terminated and padded to an even size.
        file.write("LIST", 4);
        write(uint32_t{44});
        file.write("INFOINAM", 8);
        write(uint32_t{12});
        file.write("Test Title\0", 12);
        file.write("IART", 4);
        write(uint32_t{12});
        file.write("Test Artist", 12);
    }

    ~TemporaryWavFile()
    {
        std::error_code error;
        std::filesystem::remove(m_path, error);
    }

    [[nodiscard]] const std::filesystem::path& GetPath() const noexcept { return m_path; }

private:
    std::filesystem::path m_path;
}; // class TemporaryWavFile

[[nodiscard]] std::vector<std::byte> ReadFileBytes(const std::filesystem::path& path)
{
    std::ifstream file(path, std::ios::binary);
    const std::vector<char> content{std::istreambuf_iterator<char>(file), {}};
    const std::span<const std::byte> bytes = std::as_bytes(std::span(content));
    return {bytes.begin(), bytes.end()};
}

TEST(AudioBuffer, LoadDecodesAWholeFileAndKeepsItOnAFailedLoad)
{
    // Long enough to need several decoding steps.
    constexpr int FrameCount = 50000;
    const TemporaryWavFile file(FrameCount);

    sd::AudioBuffer buffer;
    ASSERT_TRUE(buffer.Load(file.GetPath()));
    ASSERT_EQ(buffer.GetFormat().format, SDL_AUDIO_S16);
    EXPECT_EQ(buffer.GetFormat().channels, 1);
    EXPECT_EQ(buffer.GetFormat().freq, 48000);
    ASSERT_EQ(buffer.GetData().size(), FrameCount * sizeof(int16_t));

    const auto readSample = [&buffer](size_t frame)
    {
        int16_t sample = 0;
        std::memcpy(&sample, buffer.GetData().data() + frame * sizeof(int16_t), sizeof(sample));
        return sample;
    };
    EXPECT_EQ(readSample(1), 1);
    EXPECT_EQ(readSample(20000), 20000);
    EXPECT_EQ(readSample(FrameCount - 1), (FrameCount - 1) % 30000);

    const std::byte* loadedData = buffer.GetData().data();
    EXPECT_FALSE(buffer.Load("SweetDreamMissingAudioFile.wav"));
    EXPECT_EQ(buffer.GetData().data(), loadedData);
    EXPECT_EQ(buffer.GetData().size(), FrameCount * sizeof(int16_t));

    // The same file decodes from memory, which is only needed during the call.
    {
        const TemporaryWavFile shortFile(3);
        std::vector<std::byte> encodedData = ReadFileBytes(shortFile.GetPath());
        ASSERT_TRUE(buffer.LoadMemory(encodedData));
        std::ranges::fill(encodedData, std::byte{0xFF});
        ASSERT_EQ(buffer.GetData().size(), 3 * sizeof(int16_t));
        EXPECT_EQ(readSample(2), 2);
    }
}

TEST(AudioData, LoadKeepsTheLoadedFileAndItsTagsOnAFailure)
{
    const TemporaryWavFile file(4);
    sd::AudioData audio;
    ASSERT_TRUE(audio.Load(file.GetPath()));
    MIX_Audio* loadedHandle = audio.GetHandle();
    EXPECT_EQ(audio.GetDuration(), 4);

    // The tags of the file are read, and the fields it lacks stay empty.
    const sd::AudioMetadata metadata = audio.GetMetadata();
    EXPECT_EQ(metadata.title, "Test Title");
    EXPECT_EQ(metadata.artist, "Test Artist");
    EXPECT_TRUE(metadata.album.empty());
    EXPECT_EQ(metadata.year, 0);

    EXPECT_FALSE(audio.Load("SweetDreamMissingAudioFile.wav"));
    EXPECT_EQ(audio.GetHandle(), loadedHandle);
    EXPECT_EQ(audio.GetDuration(), 4);
}

TEST(AudioData, LoadMemoryCopiesTheDataAndUsesTheRequestedDecoder)
{
    const rad::Ref<sd::AudioMixer> mixer = CreateMemoryMixer();
    ASSERT_NE(mixer, nullptr);
    sd::AudioData audio;

    // The encoded data is released before the audio is decoded for playback, with a
    // decoder chosen by name from the available ones.
    {
        const TemporaryWavFile file(4);
        std::vector<std::byte> encodedData = ReadFileBytes(file.GetPath());
        ASSERT_FALSE(encodedData.empty());

        const std::vector<std::string> decoderNames = sd::AudioDecoder::GetAvailableDecoderNames();
        ASSERT_NE(std::ranges::find(decoderNames, "WAV"), decoderNames.end());
        ASSERT_TRUE(audio.LoadMemory(encodedData, {.decoderName = "WAV"}));
        std::ranges::fill(encodedData, std::byte{0xFF});
    }

    EXPECT_EQ(audio.GetDuration(), 4);

    sd::AudioTrack track;
    ASSERT_TRUE(track.Create(mixer));
    ASSERT_TRUE(track.SetAudio(&audio));
    ASSERT_TRUE(track.Play());
    std::array<float, 4> output = {};
    ASSERT_EQ(mixer->Generate(output), static_cast<int>(sizeof(output)));
    EXPECT_NEAR(output[3], 3.0f / 32768.0f, 1e-7f);

    // A decoder that cannot read the data fails instead of falling back to detection.
    {
        const TemporaryWavFile file(4);
        const std::vector<std::byte> encodedData = ReadFileBytes(file.GetPath());
        EXPECT_FALSE(audio.LoadMemory(encodedData, {.decoderName = "NoSuchDecoder"}));
        EXPECT_EQ(audio.GetDuration(), 4);
    }
}

TEST(AudioData, SineWavesEndCleanlyWithAndWithoutADuration)
{
    const rad::Ref<sd::AudioMixer> mixer = CreateMemoryMixer();
    ASSERT_NE(mixer, nullptr);
    sd::AudioTrack track;
    ASSERT_TRUE(track.Create(mixer));

    // Exactly the expected frames are mixed, at the requested amplitude, then silence.
    // 12 kHz peaks on every other frame at 48 kHz.
    const auto expectCleanWave = [&mixer, &track]()
    {
        std::array<float, 1024> output = {};
        output.fill(1.0f);
        ASSERT_EQ(mixer->Generate(output), static_cast<int>(480 * sizeof(float)));
        EXPECT_FALSE(track.IsPlaying());
        EXPECT_NEAR(*std::ranges::max_element(output), 0.5f, 1e-3f);
        EXPECT_NEAR(*std::ranges::min_element(output), -0.5f, 1e-3f);
        EXPECT_TRUE(std::ranges::all_of(
            std::span(output).subspan(480), [](float sample) { return sample == 0.0f; }));
    };

    // A wave with a duration has that length, in frames of the mixer it was made for.
    {
        sd::AudioData audio;
        ASSERT_TRUE(audio.CreateSineWave(12000, 0.5f, 10, mixer.get()));
        EXPECT_EQ(audio.GetDuration(), 480);
        ASSERT_TRUE(track.SetAudio(&audio));
        ASSERT_TRUE(track.Play());
        expectCleanWave();

        EXPECT_FALSE(audio.CreateSineWave(12000, 0.5f, -1));
        EXPECT_EQ(audio.GetDuration(), 480);
    }

    // An endless wave plays until the range given when playing it ends.
    {
        sd::AudioData audio;
        ASSERT_TRUE(audio.CreateEndlessSineWave(12000, 0.5f, mixer.get()));
        EXPECT_EQ(audio.GetDuration(), MIX_DURATION_INFINITE);
        EXPECT_EQ(audio.GetDurationSeconds(), std::numeric_limits<double>::infinity());
        ASSERT_TRUE(track.SetAudio(&audio));
        ASSERT_TRUE(track.Play({.maxFrame = 480}));
        expectCleanWave();
    }
}

TEST(AudioTrack, MixesItsAudioWithTheRequestedLoopsAndRange)
{
    const rad::Ref<sd::AudioMixer> mixer = CreateMemoryMixer();
    ASSERT_NE(mixer, nullptr);

    sd::AudioData audio;
    ASSERT_TRUE(audio.LoadRaw(std::as_bytes(std::span(RampSamples)), MixedFormat, mixer.get()));
    EXPECT_EQ(audio.GetDuration(), 4);

    sd::AudioTrack track;
    ASSERT_TRUE(track.Create(mixer));
    ASSERT_TRUE(track.SetAudio(&audio));

    // One loop plays the audio twice, then the track stops and the mixer pads with silence.
    {
        ASSERT_TRUE(track.Play({.loops = 1}));
        EXPECT_TRUE(track.IsPlaying());

        std::array<float, 12> output = {};
        output.fill(1.0f);
        ASSERT_EQ(mixer->Generate(output), static_cast<int>(8 * sizeof(float)));
        for (size_t frame = 0; frame < 8; ++frame)
        {
            EXPECT_NEAR(output[frame], RampSamples[frame % 4], 1e-6f) << "frame " << frame;
        }
        for (size_t frame = 8; frame < output.size(); ++frame)
        {
            EXPECT_EQ(output[frame], 0.0f) << "frame " << frame;
        }
        EXPECT_FALSE(track.IsPlaying());
    }

    // The start frame skips the beginning of the audio.
    {
        ASSERT_TRUE(track.Play({.startFrame = 2}));

        std::array<float, 4> output = {};
        ASSERT_EQ(mixer->Generate(output), static_cast<int>(2 * sizeof(float)));
        EXPECT_NEAR(output[0], RampSamples[2], 1e-6f);
        EXPECT_NEAR(output[1], RampSamples[3], 1e-6f);
    }
}

TEST(AudioTrack, KeepsItsMixerAndInputAliveWhileItUsesThem)
{
    // The track is the only owner left of the mixer, and SDL of the audio.
    {
        sd::AudioTrack track;
        {
            const rad::Ref<sd::AudioMixer> mixer = CreateMemoryMixer();
            ASSERT_NE(mixer, nullptr);
            ASSERT_TRUE(track.Create(mixer));

            sd::AudioData audio;
            ASSERT_TRUE(audio.LoadRaw(std::as_bytes(std::span(RampSamples)), MixedFormat));
            ASSERT_TRUE(track.SetAudio(&audio));
        }

        ASSERT_NE(track.GetMixer(), nullptr);
        ASSERT_TRUE(track.Play());
        std::array<float, 4> output = {};
        ASSERT_EQ(track.GetMixer()->Generate(output), static_cast<int>(sizeof(output)));
        EXPECT_NEAR(output[3], RampSamples[3], 1e-6f);
    }

    // The track is the only owner left of a stream, until another input replaces it.
    {
        const rad::Ref<sd::AudioMixer> mixer = CreateMemoryMixer();
        ASSERT_NE(mixer, nullptr);
        sd::AudioTrack track;
        ASSERT_TRUE(track.Create(mixer));
        {
            const rad::Ref<sd::AudioStream> stream(new sd::AudioStream);
            ASSERT_TRUE(stream->Create(MixedFormat, MixedFormat));
            ASSERT_TRUE(stream->Write(RampSamples));
            ASSERT_TRUE(stream->Flush());
            ASSERT_TRUE(track.SetAudioStream(stream));
        }

        ASSERT_TRUE(track.Play());
        std::array<float, 8> output = {};
        ASSERT_EQ(mixer->Generate(output), static_cast<int>(4 * sizeof(float)));
        EXPECT_NEAR(output[3], RampSamples[3], 1e-6f);

        ASSERT_TRUE(track.SetAudio(nullptr));
        EXPECT_EQ(track.GetAudioStream(), nullptr);
    }
}

TEST(AudioTrack, StreamInputStopsWhenExhaustedUnlessToldToWait)
{
    const rad::Ref<sd::AudioMixer> mixer = CreateMemoryMixer();
    ASSERT_NE(mixer, nullptr);
    const rad::Ref<sd::AudioStream> stream(new sd::AudioStream);
    ASSERT_TRUE(stream->Create(MixedFormat, MixedFormat));
    sd::AudioTrack track;
    ASSERT_TRUE(track.Create(mixer));
    ASSERT_TRUE(track.SetAudioStream(stream));
    std::array<float, 8> output = {};

    // By default the track stops once the stream has nothing left.
    {
        ASSERT_TRUE(stream->Write(RampSamples));
        ASSERT_TRUE(track.Play());
        ASSERT_EQ(mixer->Generate(output), static_cast<int>(4 * sizeof(float)));
        EXPECT_FALSE(track.IsPlaying());
    }

    // A track told to wait keeps playing, and mixes data written later.
    {
        ASSERT_TRUE(track.Play({.haltWhenExhausted = false}));
        ASSERT_EQ(mixer->Generate(output), 0);
        EXPECT_TRUE(track.IsPlaying());

        ASSERT_TRUE(stream->Write(RampSamples));
        ASSERT_EQ(mixer->Generate(output), static_cast<int>(4 * sizeof(float)));
        EXPECT_NEAR(output[3], RampSamples[3], 1e-6f);
        EXPECT_TRUE(track.IsPlaying());
    }
}

TEST(AudioTrack, ConvertsTimeToFramesOfItsInputRatherThanTheMixer)
{
    const rad::Ref<sd::AudioMixer> mixer = CreateMemoryMixer();
    ASSERT_NE(mixer, nullptr);

    // A tenth of a second at half the sample rate of the mixer.
    const SDL_AudioSpec inputFormat = {SDL_AUDIO_F32, 1, 24000};
    const std::vector<float> samples(2400, 0.25f);
    sd::AudioData audio;
    ASSERT_TRUE(audio.LoadRaw(std::as_bytes(std::span(samples)), inputFormat));
    EXPECT_DOUBLE_EQ(audio.GetDurationSeconds(), 0.1);
    EXPECT_EQ(audio.SecondsToFrames(0.5), 12000);

    sd::AudioTrack track;
    ASSERT_TRUE(track.Create(mixer));
    ASSERT_TRUE(track.PlayAudio(audio));
    EXPECT_TRUE(track.IsPlaying());
    EXPECT_EQ(track.SecondsToFrames(0.5), 12000);
    EXPECT_DOUBLE_EQ(track.FramesToSeconds(12000), 0.5);

    // A fade given as a time lasts that long, then stops the track early.
    ASSERT_TRUE(track.FadeOut(0.01));
    EXPECT_EQ(track.GetFadeFrames(), -240);
    std::array<float, 1024> output = {};
    EXPECT_GT(mixer->Generate(output), 0);
    EXPECT_FALSE(track.IsPlaying());
}

TEST(AudioTrack, PanMovesAMonoTrackBetweenTheSpeakers)
{
    const SDL_AudioSpec stereoFormat = {SDL_AUDIO_F32, 2, 48000};
    const rad::Ref<sd::AudioMixer> mixer(new sd::AudioMixer);
    ASSERT_TRUE(mixer->Create(stereoFormat));

    sd::AudioData audio;
    ASSERT_TRUE(audio.LoadRaw(std::as_bytes(std::span(RampSamples)), MixedFormat));
    sd::AudioTrack track;
    ASSERT_TRUE(track.Create(mixer));
    ASSERT_TRUE(track.SetAudio(&audio));

    // Panning right silences the left speaker.
    {
        ASSERT_TRUE(track.SetPan(1.0f));
        ASSERT_TRUE(track.Play());
        std::array<float, 8> output = {};
        ASSERT_EQ(mixer->Generate(output), static_cast<int>(sizeof(output)));
        EXPECT_EQ(output[6], 0.0f);
        EXPECT_NEAR(output[7], RampSamples[3], 1e-6f);
    }

    // The center keeps both speakers at full volume.
    {
        ASSERT_TRUE(track.SetPan(0.0f));
        ASSERT_TRUE(track.Play());
        std::array<float, 8> output = {};
        ASSERT_EQ(mixer->Generate(output), static_cast<int>(sizeof(output)));
        EXPECT_NEAR(output[6], RampSamples[3], 1e-6f);
        EXPECT_NEAR(output[7], RampSamples[3], 1e-6f);
    }
}

TEST(AudioMixer, CreatesTracksAndGroupsOnlyForASharedMixer)
{
    // The created track and group belong to the mixer and keep it alive.
    {
        rad::Ref<sd::AudioMixer> mixer = CreateMemoryMixer();
        ASSERT_NE(mixer, nullptr);
        const sd::AudioMixer* createdMixer = mixer.get();
        const rad::Ref<sd::AudioTrack> track = mixer->CreateTrack();
        const rad::Ref<sd::AudioGroup> group = mixer->CreateGroup();
        ASSERT_NE(track, nullptr);
        ASSERT_NE(group, nullptr);
        ASSERT_TRUE(track->SetGroup(group.get()));

        mixer.reset();
        EXPECT_EQ(track->GetMixer(), createdMixer);
        EXPECT_EQ(group->GetMixer(), createdMixer);
        EXPECT_TRUE(track->GetMixer()->IsCreated());
    }

    // A mixer nothing shares cannot be kept alive that way, so nothing is created.
    {
        sd::AudioMixer unsharedMixer;
        ASSERT_TRUE(unsharedMixer.Create(MixedFormat));
        EXPECT_EQ(unsharedMixer.CreateTrack(), nullptr);
        EXPECT_EQ(unsharedMixer.CreateGroup(), nullptr);
    }
}

TEST(AudioMixer, OpenedDeviceMixerOwnsItsAudioSubsystemReference)
{
    // The dummy driver makes device mixers work on machines without audio hardware.
    ASSERT_TRUE(SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy"));
    ASSERT_EQ(SDL_WasInit(SDL_INIT_AUDIO), 0u);

    {
        sd::AudioMixer mixer;
        ASSERT_TRUE(mixer.Open());
        EXPECT_NE(SDL_WasInit(SDL_INIT_AUDIO), 0u);

        SDL_AudioSpec format = {};
        ASSERT_TRUE(mixer.GetFormat(&format));
        EXPECT_GT(format.freq, 0);
        EXPECT_NE(mixer.GetDevice(), 0u);
    }

    // Destroying the mixer closes the device and releases the subsystem.
    EXPECT_EQ(SDL_WasInit(SDL_INIT_AUDIO), 0u);
    SDL_ResetHint(SDL_HINT_AUDIO_DRIVER);
}

TEST(AudioStream, ConvertsWrittenSamplesToTheDestinationFormat)
{
    const SDL_AudioSpec source = {SDL_AUDIO_S16, 1, 48000};
    const SDL_AudioSpec destination = {SDL_AUDIO_F32, 2, 48000};

    sd::AudioStream stream;
    ASSERT_TRUE(stream.Create(source, destination));

    // Mono samples are converted to float and duplicated into both channels.
    {
        const std::array<int16_t, 2> input = {16384, -16384};
        ASSERT_TRUE(stream.Write(input));
        ASSERT_TRUE(stream.Flush());

        std::array<float, 8> output = {};
        ASSERT_EQ(stream.GetAvailable(), static_cast<int>(4 * sizeof(float)));
        ASSERT_EQ(stream.Read(output), static_cast<int>(4 * sizeof(float)));
        EXPECT_FLOAT_EQ(output[0], 0.5f);
        EXPECT_FLOAT_EQ(output[1], 0.5f);
        EXPECT_FLOAT_EQ(output[2], -0.5f);
        EXPECT_FLOAT_EQ(output[3], -0.5f);
        EXPECT_EQ(stream.GetAvailable(), 0);
    }

    // Queued source data is reported as a duration until it is dropped.
    {
        const std::array<int16_t, 480> input = {};
        ASSERT_TRUE(stream.Write(input));
        EXPECT_DOUBLE_EQ(stream.GetQueuedSeconds(), 0.01);
        ASSERT_TRUE(stream.Clear());
        EXPECT_DOUBLE_EQ(stream.GetQueuedSeconds(), 0.0);
    }
}

TEST(AudioStream, OpenedDeviceStreamOwnsItsAudioSubsystemReference)
{
    // The dummy driver makes device streams work on machines without audio hardware.
    ASSERT_TRUE(SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy"));
    ASSERT_EQ(SDL_WasInit(SDL_INIT_AUDIO), 0u);

    const SDL_AudioSpec format = {SDL_AUDIO_F32, 2, 48000};
    {
        sd::AudioStream stream;
        ASSERT_TRUE(stream.Open(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, format));
        EXPECT_NE(SDL_WasInit(SDL_INIT_AUDIO), 0u);

        // A stream without a device holds no reference, so destroying it keeps audio running.
        {
            sd::AudioStream converter;
            ASSERT_TRUE(converter.Create(format, format));
        }
        EXPECT_NE(SDL_WasInit(SDL_INIT_AUDIO), 0u);
    }

    // Destroying the stream closes the device and releases the subsystem.
    EXPECT_EQ(SDL_WasInit(SDL_INIT_AUDIO), 0u);
    SDL_ResetHint(SDL_HINT_AUDIO_DRIVER);
}

TEST(AudioSubsystem, ListedDevicesStayUsableWhileTheSubsystemIsInitialized)
{
    ASSERT_EQ(SDL_WasInit(SDL_INIT_AUDIO), 0u);

    {
        // The dummy backend works on machines without audio hardware.
        sd::AudioSubsystem audio;
        ASSERT_TRUE(audio.Init("dummy"));
        EXPECT_STREQ(audio.GetDriverName(), "dummy");

        // Each listed device is described well enough to choose and open it.
        const std::vector<sd::AudioDeviceInfo> devices = audio.GetPlaybackDevices();
        ASSERT_FALSE(devices.empty());
        for (const sd::AudioDeviceInfo& device : devices)
        {
            EXPECT_NE(device.id, 0u);
            EXPECT_FALSE(device.name.empty());
            EXPECT_GT(device.format.freq, 0);
            EXPECT_GT(device.format.channels, 0);
        }

        // A listed device opens with its preferred format, and closing the stream leaves
        // the subsystem, and so the listed IDs, alive.
        {
            sd::AudioStream stream;
            ASSERT_TRUE(stream.Open(devices.front().id, devices.front().format));
        }
        EXPECT_NE(SDL_WasInit(SDL_INIT_AUDIO), 0u);
    }

    EXPECT_EQ(SDL_WasInit(SDL_INIT_AUDIO), 0u);
    SDL_ResetHint(SDL_HINT_AUDIO_DRIVER);
}

} // namespace
