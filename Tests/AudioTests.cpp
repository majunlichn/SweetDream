#include <SweetDream/Media/AudioStream.h>
#include <SweetDream/Media/AudioSubsystem.h>

#include <SDL3/SDL.h>

#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <vector>

namespace
{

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
