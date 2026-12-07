#include <SweetDream/Media/AudioMetadata.h>

#include <SDL3_mixer/SDL_mixer.h>

#include <algorithm>
#include <limits>

namespace sd
{

namespace
{

[[nodiscard]] std::string ReadString(SDL_PropertiesID properties, const char* name)
{
    const char* value = SDL_GetStringProperty(properties, name, nullptr);
    return value != nullptr ? std::string(value) : std::string();
}

[[nodiscard]] int ReadNumber(SDL_PropertiesID properties, const char* name)
{
    const Sint64 value = SDL_GetNumberProperty(properties, name, 0);
    return static_cast<int>(std::clamp<Sint64>(value, 0, std::numeric_limits<int>::max()));
}

} // namespace

AudioMetadata ReadAudioMetadata(SDL_PropertiesID properties)
{
    AudioMetadata metadata;
    metadata.title = ReadString(properties, MIX_PROP_METADATA_TITLE_STRING);
    metadata.artist = ReadString(properties, MIX_PROP_METADATA_ARTIST_STRING);
    metadata.album = ReadString(properties, MIX_PROP_METADATA_ALBUM_STRING);
    metadata.copyright = ReadString(properties, MIX_PROP_METADATA_COPYRIGHT_STRING);
    metadata.trackNumber = ReadNumber(properties, MIX_PROP_METADATA_TRACK_NUMBER);
    metadata.totalTracks = ReadNumber(properties, MIX_PROP_METADATA_TOTAL_TRACKS_NUMBER);
    metadata.year = ReadNumber(properties, MIX_PROP_METADATA_YEAR_NUMBER);
    return metadata;
}

} // namespace sd
