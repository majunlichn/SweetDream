#include <SweetDream/Gui/Font.h>

#include <SweetDream/Core/IO/Logging.h>
#include <SweetDream/Gui/SystemFonts.h>

#include <SDL3/SDL_stdinc.h>

#include <algorithm>
#include <array>
#include <cassert>
#include <climits>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#endif

namespace sd
{
namespace
{

[[nodiscard]] const char* GetStyleName(FontStyle style)
{
    switch (style)
    {
    case FontStyle::Regular:
        return "regular";
    case FontStyle::Bold:
        return "bold";
    case FontStyle::Italic:
        return "italic";
    case FontStyle::BoldItalic:
        return "bold italic";
    }
    return "unknown";
}

[[nodiscard]] const char* GetLanguageName(FontLanguage language)
{
    switch (language)
    {
    case FontLanguage::English:
        return "English";
    case FontLanguage::SimplifiedChinese:
        return "Simplified Chinese";
    case FontLanguage::TraditionalChinese:
        return "Traditional Chinese";
    case FontLanguage::Japanese:
        return "Japanese";
    case FontLanguage::Korean:
        return "Korean";
    }
    return "unknown";
}

#if defined(_WIN32)

// Calls a Windows function that writes a string into a buffer and returns its length, or
// the size it needs if the buffer is too small. Returns an empty string on failure.
template <typename Query>
[[nodiscard]] std::wstring QueryWindowsString(Query query)
{
    std::wstring value(MAX_PATH, L'\0');
    DWORD length = query(value.data(), static_cast<DWORD>(value.size()));
    if (length > value.size())
    {
        value.resize(length);
        length = query(value.data(), static_cast<DWORD>(value.size()));
    }
    value.resize((length < value.size()) ? length : 0);
    return value;
}

// Windows is asked for its directories: processes spell environment variable names in
// different cases ("windir", "WINDIR"), which the case-sensitive SDL_getenv would miss.
void AppendWindowsFontDirectories(std::vector<rad::FilePath>& roots)
{
    const std::wstring windowsDirectory = QueryWindowsString(
        [](wchar_t* buffer, DWORD size) { return GetSystemWindowsDirectoryW(buffer, size); });
    if (!windowsDirectory.empty())
    {
        roots.push_back(rad::FilePath(windowsDirectory) / "Fonts");
    }
    // Fonts installed for the current user only.
    const std::wstring localAppData =
        QueryWindowsString([](wchar_t* buffer, DWORD size)
                           { return GetEnvironmentVariableW(L"LOCALAPPDATA", buffer, size); });
    if (!localAppData.empty())
    {
        roots.push_back(rad::FilePath(localAppData) / "Microsoft" / "Windows" / "Fonts");
    }
}

#elif !defined(__ANDROID__)

void AppendEnvironmentDirectory(
    std::vector<rad::FilePath>& roots, const char* variable, std::string_view subdirectory)
{
    const char* value = SDL_getenv(variable);
    if ((value != nullptr) && (value[0] != '\0'))
    {
        roots.push_back(rad::MakeFilePath(value) / rad::MakeFilePath(subdirectory));
    }
}

#endif

[[nodiscard]] std::vector<rad::FilePath> ListSystemFontRoots()
{
    std::vector<rad::FilePath> roots;
#if defined(_WIN32)
    AppendWindowsFontDirectories(roots);
#elif defined(__ANDROID__)
    roots.emplace_back("/system/fonts");
#elif defined(__APPLE__)
    roots.emplace_back("/System/Library/Fonts");
    roots.emplace_back("/Library/Fonts");
    AppendEnvironmentDirectory(roots, "HOME", "Library/Fonts");
    // Newer releases keep some system fonts, such as PingFang, in downloadable font assets.
    std::error_code error;
    for (std::filesystem::directory_iterator it("/System/Library/AssetsV2", error), end;
         !error && (it != end); it.increment(error))
    {
        if (it->path().filename().string().starts_with("com_apple_MobileAsset_Font"))
        {
            roots.push_back(it->path());
        }
    }
#else
    // An empty value counts as unset.
    const char* dataHome = SDL_getenv("XDG_DATA_HOME");
    if ((dataHome != nullptr) && (dataHome[0] != '\0'))
    {
        AppendEnvironmentDirectory(roots, "XDG_DATA_HOME", "fonts");
    }
    else
    {
        AppendEnvironmentDirectory(roots, "HOME", ".local/share/fonts");
    }
    AppendEnvironmentDirectory(roots, "HOME", ".fonts");
    roots.emplace_back("/usr/local/share/fonts");
    roots.emplace_back("/usr/share/fonts");
#endif
    return roots;
}

// Appends the roots that exist and the directories nested in them: Linux distributions
// group fonts into per-package subdirectories whose names differ between distributions.
void AppendNestedDirectories(
    std::vector<rad::FilePath>& directories, std::span<const rad::FilePath> roots)
{
    namespace fs = std::filesystem;
    // Deep enough for the system font layouts, and bounds traversal through symlink cycles.
    constexpr int MaxNestingDepth = 3;
    for (const rad::FilePath& root : roots)
    {
        std::error_code error;
        if (!fs::is_directory(root, error))
        {
            continue;
        }
        directories.push_back(root);
        const fs::directory_options options = fs::directory_options::skip_permission_denied |
                                              fs::directory_options::follow_directory_symlink;
        for (fs::recursive_directory_iterator it(root, options, error), end; !error && (it != end);
             it.increment(error))
        {
            std::error_code statusError;
            if (!it->is_directory(statusError))
            {
                continue;
            }
            directories.push_back(it->path());
            if (it.depth() + 1 >= MaxNestingDepth)
            {
                it.disable_recursion_pending();
            }
        }
    }
}

[[nodiscard]] std::vector<rad::FilePath> ListSystemFontDirectories()
{
    std::vector<rad::FilePath> directories;
    AppendNestedDirectories(directories, ListSystemFontRoots());
    return directories;
}

// Lists the preferred directories followed by the system and user font directories.
[[nodiscard]] std::vector<rad::FilePath> ListFontDirectories(
    std::span<const rad::FilePath> preferredDirectories,
    std::span<const rad::FilePath> systemDirectories)
{
    std::vector<rad::FilePath> directories;
    AppendNestedDirectories(directories, preferredDirectories);
    directories.insert(directories.end(), systemDirectories.begin(), systemDirectories.end());
    return directories;
}

[[nodiscard]] uint32_t ReadBigEndian16(const uint8_t* bytes)
{
    return (static_cast<uint32_t>(bytes[0]) << 8) | bytes[1];
}

[[nodiscard]] uint32_t ReadBigEndian32(const uint8_t* bytes)
{
    return (ReadBigEndian16(bytes) << 16) | ReadBigEndian16(bytes + 2);
}

[[nodiscard]] bool ReadAt(std::ifstream& file, uint64_t offset, std::span<uint8_t> bytes)
{
    file.clear();
    file.seekg(static_cast<std::streamoff>(offset));
    file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    return static_cast<size_t>(file.gcount()) == bytes.size();
}

// What is searched for, in the terms of the public interface.
struct FontQuery
{
    FontLanguage language = FontLanguage::English;
    FontSpacing spacing = FontSpacing::Proportional;
    FontStyle style = FontStyle::Regular;
}; // struct FontQuery

// Returns the style to look for in a font of the language: Chinese, Japanese, and Korean
// fonts have no italic faces, so their regular and bold ones stand in.
[[nodiscard]] FontStyle GetFaceStyle(FontStyle style, FontLanguage language)
{
    if (language != FontLanguage::English)
    {
        if (style == FontStyle::Italic)
        {
            return FontStyle::Regular;
        }
        if (style == FontStyle::BoldItalic)
        {
            return FontStyle::Bold;
        }
    }
    return style;
}

[[nodiscard]] const SystemFontVariant& GetVariant(const SystemFontFamily& family, FontStyle style)
{
    switch (style)
    {
    case FontStyle::Regular:
        return family.regular;
    case FontStyle::Bold:
        return family.bold;
    case FontStyle::Italic:
        return family.italic;
    case FontStyle::BoldItalic:
        return family.boldItalic;
    }
    return family.regular;
}

// An open font file and where each of its faces starts.
struct FontFileStream
{
    std::ifstream stream;
    uint64_t size = 0;
    std::vector<uint32_t> faceOffsets;
}; // struct FontFileStream

[[nodiscard]] std::optional<FontFileStream> OpenFontFile(const rad::FilePath& path)
{
    constexpr uint32_t MaxFaceCount = 256;

    FontFileStream file;
    file.stream.open(path, std::ios::binary | std::ios::ate);
    if (!file.stream)
    {
        return std::nullopt;
    }
    file.size = static_cast<uint64_t>(file.stream.tellg());
    std::array<uint8_t, 12> header;
    if (!ReadAt(file.stream, 0, header))
    {
        return std::nullopt;
    }

    file.faceOffsets.push_back(0);
    if (std::string_view(reinterpret_cast<const char*>(header.data()), 4) == "ttcf")
    {
        const uint32_t faceCount = std::min(ReadBigEndian32(header.data() + 8), MaxFaceCount);
        std::vector<uint8_t> offsets(faceCount * sizeof(uint32_t));
        if (!ReadAt(file.stream, header.size(), offsets))
        {
            return std::nullopt;
        }
        file.faceOffsets.resize(faceCount);
        for (uint32_t faceIndex = 0; faceIndex < faceCount; ++faceIndex)
        {
            file.faceOffsets[faceIndex] =
                ReadBigEndian32(offsets.data() + faceIndex * sizeof(uint32_t));
        }
    }
    return file;
}

// The tables of a face that are read here; an offset of 0 means the face has no such table.
struct FaceTables
{
    // Whether the face has the tables the rasterizer needs, within the file: TrueType (glyf)
    // or CFF outlines, but not CFF2 or other formats used by some variable and
    // system-private fonts. Dear ImGui asserts on a face it cannot load, so this is checked
    // before one is handed over.
    bool isLoadable = false;
    uint64_t nameTableOffset = 0;
    uint64_t os2TableOffset = 0;
}; // struct FaceTables

// Reads the sfnt table directory of the face, without loading the glyph data.
[[nodiscard]] std::optional<FaceTables> ReadFaceTables(FontFileStream& fontFile, uint32_t faceIndex)
{
    constexpr size_t TableRecordSize = 16;

    std::ifstream& file = fontFile.stream;
    const uint64_t faceOffset = fontFile.faceOffsets[faceIndex];
    std::array<uint8_t, 12> header;
    if (!ReadAt(file, faceOffset, header))
    {
        return std::nullopt;
    }
    std::vector<uint8_t> tableRecords(ReadBigEndian16(header.data() + 4) * TableRecordSize);
    if (!ReadAt(file, faceOffset + header.size(), tableRecords))
    {
        return std::nullopt;
    }

    FaceTables tables;
    std::vector<std::string_view> completeTables;
    for (size_t offset = 0; offset < tableRecords.size(); offset += TableRecordSize)
    {
        const std::string_view tag(reinterpret_cast<const char*>(tableRecords.data() + offset), 4);
        const uint64_t tableOffset = ReadBigEndian32(tableRecords.data() + offset + 8);
        const uint64_t tableLength = ReadBigEndian32(tableRecords.data() + offset + 12);
        if (tableOffset + tableLength > fontFile.size)
        {
            continue;
        }
        completeTables.push_back(tag);
        if (tag == "name")
        {
            tables.nameTableOffset = tableOffset;
        }
        else if (tag == "OS/2")
        {
            tables.os2TableOffset = tableOffset;
        }
    }
    const auto hasTable = [&](std::string_view tag)
    { return std::ranges::find(completeTables, tag) != completeTables.end(); };
    tables.isLoadable = hasTable("cmap") && hasTable("head") && hasTable("hhea") &&
                        hasTable("hmtx") &&
                        ((hasTable("glyf") && hasTable("loca")) || hasTable("CFF "));
    return tables;
}

// Reads the style from the OS/2 table; a face without the table is taken as regular.
[[nodiscard]] FontStyle ReadFaceStyle(std::ifstream& file, uint64_t os2TableOffset)
{
    // Semibold and heavier, as some fonts have no heavier face.
    constexpr uint32_t BoldWeightClass = 600;
    constexpr uint32_t SelectionItalic = 0x001;
    constexpr uint32_t SelectionBold = 0x020;
    constexpr uint32_t SelectionOblique = 0x200;

    std::array<uint8_t, 64> os2Table;
    if ((os2TableOffset == 0) || !ReadAt(file, os2TableOffset, os2Table))
    {
        return FontStyle::Regular;
    }
    const uint32_t weightClass = ReadBigEndian16(os2Table.data() + 4);
    const uint32_t selection = ReadBigEndian16(os2Table.data() + 62);
    const bool bold = (weightClass >= BoldWeightClass) || ((selection & SelectionBold) != 0);
    const bool italic = (selection & (SelectionItalic | SelectionOblique)) != 0;
    if (bold)
    {
        return italic ? FontStyle::BoldItalic : FontStyle::Bold;
    }
    return italic ? FontStyle::Italic : FontStyle::Regular;
}

// Reads the PostScript name from the name table, or returns an empty string without one.
[[nodiscard]] std::string ReadPostScriptName(std::ifstream& file, uint64_t nameTableOffset)
{
    constexpr size_t NameRecordSize = 12;
    constexpr uint32_t PostScriptNameId = 6;
    constexpr uint32_t MacintoshPlatformId = 1;
    constexpr size_t MaxNameLength = 256;

    std::string postScriptName;
    std::array<uint8_t, 6> nameHeader;
    if ((nameTableOffset == 0) || !ReadAt(file, nameTableOffset, nameHeader))
    {
        return postScriptName;
    }
    const uint64_t stringStorageOffset = nameTableOffset + ReadBigEndian16(nameHeader.data() + 4);
    std::vector<uint8_t> nameRecords(ReadBigEndian16(nameHeader.data() + 2) * NameRecordSize);
    if (!ReadAt(file, nameTableOffset + nameHeader.size(), nameRecords))
    {
        return postScriptName;
    }
    for (size_t offset = 0; offset < nameRecords.size(); offset += NameRecordSize)
    {
        const uint8_t* record = nameRecords.data() + offset;
        if (ReadBigEndian16(record + 6) != PostScriptNameId)
        {
            continue;
        }
        std::vector<uint8_t> name(std::min<size_t>(ReadBigEndian16(record + 8), MaxNameLength));
        if (!ReadAt(file, stringStorageOffset + ReadBigEndian16(record + 10), name))
        {
            continue;
        }
        // PostScript names are ASCII, stored as single bytes on the Macintosh platform and
        // as UTF-16BE on the others.
        const size_t bytesPerCharacter = (ReadBigEndian16(record) == MacintoshPlatformId) ? 1 : 2;
        for (size_t index = bytesPerCharacter - 1; index < name.size(); index += bytesPerCharacter)
        {
            postScriptName.push_back(static_cast<char>(name[index]));
        }
        break;
    }
    return postScriptName;
}

// Returns the index of the first face of the file that Dear ImGui can load, is of the style,
// and has the PostScript name if one is given. A face that cannot be read is passed over.
[[nodiscard]] std::optional<uint32_t> FindFaceIndex(
    const rad::FilePath& path, std::string_view postScriptName, FontStyle style)
{
    std::optional<FontFileStream> file = OpenFontFile(path);
    if (!file)
    {
        return std::nullopt;
    }
    for (uint32_t faceIndex = 0; faceIndex < file->faceOffsets.size(); ++faceIndex)
    {
        const std::optional<FaceTables> tables = ReadFaceTables(*file, faceIndex);
        if (!tables || !tables->isLoadable ||
            (ReadFaceStyle(file->stream, tables->os2TableOffset) != style))
        {
            continue;
        }
        if (postScriptName.empty() ||
            (ReadPostScriptName(file->stream, tables->nameTableOffset) == postScriptName))
        {
            return faceIndex;
        }
    }
    return std::nullopt;
}

// Returns why Dear ImGui cannot load the face, or nullptr if it can.
[[nodiscard]] const char* GetFontFaceError(const FontFace& face)
{
    std::error_code error;
    if (!std::filesystem::is_regular_file(face.path, error))
    {
        return "the file does not exist";
    }
    std::optional<FontFileStream> file = OpenFontFile(face.path);
    if (!file)
    {
        return "the file cannot be read";
    }
    if (face.faceIndex >= file->faceOffsets.size())
    {
        return "the file has no face with that index";
    }
    const std::optional<FaceTables> tables = ReadFaceTables(*file, face.faceIndex);
    if (!tables || !tables->isLoadable)
    {
        return "it is not a complete TrueType or CFF font";
    }
    return nullptr;
}

// Returns the path a file's bytes are kept under: absolute and normalized, so that different
// spellings of a path name the same bytes.
[[nodiscard]] rad::FilePath MakeFontDataKey(const rad::FilePath& path)
{
    std::error_code error;
    rad::FilePath key = std::filesystem::weakly_canonical(path, error);
    if (!error)
    {
        return key;
    }
    key = std::filesystem::absolute(path, error);
    return error ? path : key.lexically_normal();
}

// Returns the bytes of the file, which are read on first use and kept, or nullptr if the
// file cannot be read.
[[nodiscard]] const std::vector<uint8_t>* LoadFontData(
    FontDataMap& fontData, const rad::FilePath& path)
{
    rad::FilePath key = MakeFontDataKey(path);
    if (const auto found = fontData.find(key); found != fontData.end())
    {
        return &found->second;
    }
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    const std::streamoff size = file ? static_cast<std::streamoff>(file.tellg()) : 0;
    // Dear ImGui takes the size as an int.
    if ((size <= 0) || (size > INT_MAX))
    {
        return nullptr;
    }
    std::vector<uint8_t> bytes(static_cast<size_t>(size));
    file.seekg(0);
    file.read(reinterpret_cast<char*>(bytes.data()), size);
    if (file.gcount() != size)
    {
        return nullptr;
    }
    return &fontData.emplace(std::move(key), std::move(bytes)).first->second;
}

// Returns the bytes of the file if they are kept, or nullptr.
[[nodiscard]] const std::vector<uint8_t>* FindFontData(
    const FontDataMap& fontData, const rad::FilePath& path)
{
    const auto found = fontData.find(MakeFontDataKey(path));
    return (found != fontData.end()) ? &found->second : nullptr;
}

// Adds the face to the atlas as one font source, merged into the font added before with
// merge. The atlas reads the given bytes of the file, which must outlive it, or without them
// reads the file into memory of its own.
[[nodiscard]] ImFont* AddFontSource(
    ImFontAtlas* atlas, const FontFace& face, bool merge, float sizePixels,
    const std::vector<uint8_t>* data)
{
    ImFontConfig config;
    config.FontNo = face.faceIndex;
    config.MergeMode = merge;
    if (data == nullptr)
    {
        const std::string path = rad::ToUtf8(face.path);
        return atlas->AddFontFromFileTTF(path.c_str(), sizePixels, &config);
    }

    // The caller keeps the bytes, and Dear ImGui does not write to them.
    config.FontDataOwnedByAtlas = false;
    const std::string name = rad::ToUtf8(face.path.filename());
    std::snprintf(config.Name, sizeof(config.Name), "%s", name.c_str());
    return atlas->AddFontFromMemoryTTF(
        const_cast<uint8_t*>(data->data()), static_cast<int>(data->size()), sizePixels, &config);
}

// The size at which a face is loaded only to look at its glyphs.
constexpr float InspectionSizePixels = 32.0f;

// Loads the face into an atlas that is only used to look at its glyphs, from the kept bytes
// of its file if there are any. Nothing is kept for a face that may be turned down.
[[nodiscard]] ImFont* AddFontForInspection(
    ImFontAtlas* atlas, const FontFace& face, const FontDataMap& fontData)
{
    return AddFontSource(
        atlas, face, false, InspectionSizePixels, FindFontData(fontData, face.path));
}

// Returns characters that text in the language cannot do without. Where a language is
// written with several kinds, there is one of each: in a monospaced font all of them share
// one advance.
[[nodiscard]] std::span<const ImWchar> GetSampleCharacters(FontLanguage language)
{
    static constexpr ImWchar EnglishSamples[] = {'i', 'W'};
    static constexpr ImWchar SimplifiedChineseSamples[] = {0x6C49, 0x8BED};
    static constexpr ImWchar TraditionalChineseSamples[] = {0x6F22, 0x8A9E};
    // Hiragana, katakana, a small kana, and Han: fonts for UI text narrow the kana.
    static constexpr ImWchar JapaneseSamples[] = {0x3042, 0x30A2, 0x3063, 0x65E5};
    static constexpr ImWchar KoreanSamples[] = {0xD55C, 0xAC00};
    switch (language)
    {
    case FontLanguage::English:
        return EnglishSamples;
    case FontLanguage::SimplifiedChinese:
        return SimplifiedChineseSamples;
    case FontLanguage::TraditionalChinese:
        return TraditionalChineseSamples;
    case FontLanguage::Japanese:
        return JapaneseSamples;
    case FontLanguage::Korean:
        return KoreanSamples;
    }
    return EnglishSamples;
}

[[nodiscard]] bool IsNearlyEqual(float left, float right)
{
    constexpr float Tolerance = 0.01f;
    return std::abs(left - right) <= Tolerance * std::max(std::abs(left), std::abs(right));
}

// Whether the face has the glyphs the query asks for: the characters of the language, which
// is only in question with checkLanguage, and one advance for them in a monospaced font.
// Font names do not guarantee either, so the face is loaded to look, once, and only if
// there is something to check.
[[nodiscard]] bool HasQueriedGlyphs(
    const FontFace& face, const FontQuery& query, bool checkLanguage, const FontDataMap& fontData)
{
    const bool monospaced = (query.spacing == FontSpacing::Monospaced);
    if (!checkLanguage && !monospaced)
    {
        return true;
    }
    ImFontAtlas atlas;
    ImFont* font = AddFontForInspection(&atlas, face, fontData);
    if (font == nullptr)
    {
        return false;
    }
    const std::span<const ImWchar> samples = GetSampleCharacters(query.language);
    if (!std::ranges::all_of(
            samples, [font](ImWchar character) { return font->IsGlyphInFont(character); }))
    {
        return false;
    }
    if (!monospaced)
    {
        return true;
    }
    ImFontBaked* baked = font->GetFontBaked(InspectionSizePixels);
    if (baked == nullptr)
    {
        return false;
    }
    const float advance = baked->GetCharAdvance(samples.front());
    return std::ranges::all_of(
        samples, [baked, advance](ImWchar character)
        { return IsNearlyEqual(baked->GetCharAdvance(character), advance); });
}

// Returns the face of the file at the path that answers the query, if it has one.
[[nodiscard]] std::optional<FontFace> FindFontFaceAt(
    rad::FilePath path, std::string_view postScriptName, const FontQuery& query, bool checkLanguage,
    const FontDataMap& fontData)
{
    std::error_code error;
    if (!std::filesystem::is_regular_file(path, error))
    {
        return std::nullopt;
    }
    const std::optional<uint32_t> faceIndex =
        FindFaceIndex(path, postScriptName, GetFaceStyle(query.style, query.language));
    if (!faceIndex)
    {
        return std::nullopt;
    }
    FontFace face{std::move(path), *faceIndex};
    return HasQueriedGlyphs(face, query, checkLanguage, fontData)
               ? std::optional<FontFace>(std::move(face))
               : std::nullopt;
}

// Returns the file's face from the first directory where it has one that answers the query.
// An absolute path is looked up as it is.
[[nodiscard]] std::optional<FontFace> FindFontFaceInDirectories(
    const rad::FilePath& fileName, std::string_view postScriptName,
    std::span<const rad::FilePath> directories, const FontQuery& query, bool checkLanguage,
    const FontDataMap& fontData)
{
    if (fileName.is_absolute())
    {
        return FindFontFaceAt(fileName, postScriptName, query, checkLanguage, fontData);
    }
    for (const rad::FilePath& directory : directories)
    {
        if (std::optional<FontFace> face = FindFontFaceAt(
                directory / fileName, postScriptName, query, checkLanguage, fontData))
        {
            return face;
        }
    }
    return std::nullopt;
}

// Returns the first font that answers the query: a preferred candidate, or else one of the
// fonts known to be installed with the system.
[[nodiscard]] std::optional<FontFace> SelectFontFace(
    const FontQuery& query, std::span<const FontCandidate> preferredCandidates,
    std::span<const rad::FilePath> directories, const FontDataMap& fontData)
{
    // A candidate is listed for any language, so it must be checked to have this one's
    // characters; system fonts are listed by language.
    for (const FontCandidate& candidate : preferredCandidates)
    {
        if (std::optional<FontFace> face = FindFontFaceInDirectories(
                candidate.fileName, candidate.postScriptName, directories, query, true, fontData))
        {
            return face;
        }
    }
    const FontStyle faceStyle = GetFaceStyle(query.style, query.language);
    for (const SystemFontFamily& family : GetSystemFontFamilies(query.language, query.spacing))
    {
        const SystemFontVariant& variant = GetVariant(family, faceStyle);
        if (variant.fileName.empty())
        {
            continue;
        }
        if (std::optional<FontFace> face = FindFontFaceInDirectories(
                rad::FilePath(variant.fileName), variant.postScriptName, directories, query, false,
                fontData))
        {
            return face;
        }
    }
    return std::nullopt;
}

// Adds the face to the atlas for use, merged into the font added before with merge, and logs
// the outcome; language tells what the face was chosen for, if for one. The file's bytes are
// read and kept in fontData, so that later fonts share them.
[[nodiscard]] ImFont* AddFontFace(
    ImFontAtlas* atlas, const FontFace& face, bool merge, float sizePixels,
    std::optional<FontLanguage> language, FontDataMap& fontData)
{
    const std::string path = rad::ToUtf8(face.path);
    const std::vector<uint8_t>* data = LoadFontData(fontData, face.path);
    ImFont* font =
        (data != nullptr) ? AddFontSource(atlas, face, merge, sizePixels, data) : nullptr;
    if (font == nullptr)
    {
        SD_LOG(err, "Failed to load font '{}' (face {})", path, face.faceIndex);
        return nullptr;
    }
    if (language)
    {
        SD_LOG(
            info, "Using font '{}' (face {}) for {} text", path, face.faceIndex,
            GetLanguageName(*language));
    }
    else
    {
        SD_LOG(info, "Using font '{}' (face {})", path, face.faceIndex);
    }
    return font;
}

// English first, then the other languages by priority, each listed once.
[[nodiscard]] std::vector<FontLanguage> GetLanguageOrder(rad::Span<const FontLanguage> languages)
{
    std::vector<FontLanguage> orderedLanguages{FontLanguage::English};
    for (const FontLanguage language : languages)
    {
        if (std::ranges::find(orderedLanguages, language) == orderedLanguages.end())
        {
            orderedLanguages.push_back(language);
        }
    }
    return orderedLanguages;
}

} // namespace

std::optional<FontFace> FontLibrary::FindFont(
    FontLanguage language, FontSpacing spacing, FontStyle style,
    rad::Span<const FontCandidate> candidates, rad::Span<const rad::FilePath> directories)
{
    return SelectFontFace(
        {language, spacing, style}, candidates, ListDirectories(directories), m_fontData);
}

ImFont* FontLibrary::AddFonts(
    ImFontAtlas* atlas, rad::Span<const FontLanguage> languages, const FontOptions& options)
{
    assert(atlas != nullptr);
    const bool monospaced = (options.spacing == FontSpacing::Monospaced);
    const std::vector<rad::FilePath> directories = ListDirectories(options.directories);
    std::vector<rad::FilePath> addedFiles;
    ImFont* font = nullptr;
    for (const FontLanguage language : GetLanguageOrder(languages))
    {
        // The Latin characters in fonts of the other languages are proportional, so a
        // monospaced font is not made without the English one.
        if (monospaced && (font == nullptr) && (language != FontLanguage::English))
        {
            break;
        }
        const std::optional<FontFace> face = SelectFontFace(
            {language, options.spacing, options.style}, options.candidates, directories,
            m_fontData);
        if (!face)
        {
            SD_LOG(
                warn, "No usable {} {}font found for {} text", GetStyleName(options.style),
                monospaced ? "monospace " : "", GetLanguageName(language));
            continue;
        }
        // The faces of one file share a glyph set, so another face would only add memory.
        if (std::ranges::find(addedFiles, face->path) != addedFiles.end())
        {
            continue;
        }
        if (ImFont* added = AddFontFace(
                atlas, *face, font != nullptr, options.sizePixels, language, m_fontData))
        {
            font = added;
            addedFiles.push_back(face->path);
        }
    }
    return font;
}

ImFont* FontLibrary::MergeFonts(
    ImFontAtlas* atlas, rad::Span<const FontFace> faces, float sizePixels)
{
    assert(atlas != nullptr);
    ImFont* font = nullptr;
    for (const FontFace& face : faces)
    {
        const std::string path = rad::ToUtf8(face.path);
        if (const char* faceError = GetFontFaceError(face))
        {
            SD_LOG(err, "Cannot load font '{}' (face {}): {}", path, face.faceIndex, faceError);
            continue;
        }
        if (ImFont* added =
                AddFontFace(atlas, face, font != nullptr, sizePixels, std::nullopt, m_fontData))
        {
            font = added;
        }
    }
    return font;
}

std::vector<rad::FilePath> FontLibrary::ListDirectories(
    rad::Span<const rad::FilePath> preferredDirectories)
{
    // A system without font directories is listed again, which costs next to nothing.
    if (m_systemDirectories.empty())
    {
        m_systemDirectories = ListSystemFontDirectories();
    }
    return ListFontDirectories(preferredDirectories, m_systemDirectories);
}

} // namespace sd
