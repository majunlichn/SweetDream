#pragma once

#include <SDL3/SDL_properties.h>

#include <string>

namespace sd
{

// What an audio file says about itself, such as in ID3 tags. Files often leave fields out,
// and nothing checks that the ones present are right.
struct AudioMetadata
{
    // Empty when the file does not provide them.
    std::string title;
    std::string artist;
    std::string album;
    std::string copyright;
    // 0 when the file does not provide them.
    int trackNumber = 0;
    int totalTracks = 0;
    int year = 0;
}; // struct AudioMetadata

// Reads the metadata SDL_mixer stores in the properties of a MIX_Audio or MIX_AudioDecoder;
// AudioData::GetMetadata and AudioDecoder::GetMetadata call it.
[[nodiscard]] AudioMetadata ReadAudioMetadata(SDL_PropertiesID properties);

} // namespace sd
