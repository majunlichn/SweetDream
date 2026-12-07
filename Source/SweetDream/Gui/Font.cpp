#include <SweetDream/Gui/Font.h>

#include <SweetDream/Core/IO/Logging.h>

#include <SDL3/SDL_stdinc.h>

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <fstream>
#include <functional>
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

struct SystemFontCandidate
{
    std::u8string_view fileName;
    // Selects the face within a collection; empty selects the first face.
    std::string_view postScriptName;
}; // struct SystemFontCandidate

// Candidates are ordered by preference. Variable fonts are only listed where their default
// instance is the regular weight, as the stb_truetype rasterizer ignores variation axes.
#if defined(_WIN32)

constexpr SystemFontCandidate EnglishFonts[] = {
    {u8"segoeui.ttf", {}},
    {u8"tahoma.ttf", {}},
    {u8"arial.ttf", {}},
};
constexpr SystemFontCandidate EnglishMonospaceFonts[] = {
    {u8"CascadiaMono.ttf", {}},
    {u8"consola.ttf", {}},
    {u8"lucon.ttf", {}},
    {u8"cour.ttf", {}},
};
constexpr SystemFontCandidate SimplifiedChineseFonts[] = {
    {u8"msyh.ttc", "MicrosoftYaHeiUI"},
    {u8"msyh.ttf", {}},
    {u8"simhei.ttf", {}},
    {u8"simsun.ttc", "SimSun"},
};
constexpr SystemFontCandidate TraditionalChineseFonts[] = {
    {u8"msjh.ttc", "MicrosoftJhengHeiUIRegular"},
    {u8"msjh.ttf", {}},
    {u8"mingliu.ttc", {}},
};
constexpr SystemFontCandidate JapaneseFonts[] = {
    {u8"YuGothM.ttc", "YuGothicUI-Regular"},
    {u8"meiryo.ttc", "MeiryoUI"},
    {u8"msgothic.ttc", "MS-UIGothic"},
};
constexpr SystemFontCandidate KoreanFonts[] = {
    {u8"malgun.ttf", {}},
    {u8"gulim.ttc", {}},
};

#elif defined(__APPLE__)

constexpr SystemFontCandidate EnglishFonts[] = {
    {u8"SFNS.ttf", {}},
    {u8"SFNSText.ttf", {}},
    {u8"HelveticaNeue.ttc", "HelveticaNeue"},
    {u8"Helvetica.ttc", "Helvetica"},
    {u8"Geneva.ttf", {}},
};
constexpr SystemFontCandidate EnglishMonospaceFonts[] = {
    {u8"SFNSMono.ttf", {}},
    {u8"Menlo.ttc", "Menlo-Regular"},
    {u8"Monaco.ttf", {}},
    {u8"Courier New.ttf", {}},
};
constexpr SystemFontCandidate SimplifiedChineseFonts[] = {
    {u8"PingFang.ttc", "PingFangSC-Regular"},
    {u8"Hiragino Sans GB.ttc", "HiraginoSansGB-W3"},
    {u8"STHeiti Light.ttc", "STHeitiSC-Light"},
};
constexpr SystemFontCandidate TraditionalChineseFonts[] = {
    {u8"PingFang.ttc", "PingFangTC-Regular"},
    {u8"STHeiti Light.ttc", "STHeitiTC-Light"},
    {u8"Hiragino Sans GB.ttc", "HiraginoSansGB-W3"},
};
constexpr SystemFontCandidate JapaneseFonts[] = {
    // "Hiragino Kaku Gothic W3.ttc" in Japanese, escaped to be independent of source encoding.
    {u8"\u30D2\u30E9\u30AE\u30CE\u89D2\u30B4\u30B7\u30C3\u30AF W3.ttc", "HiraginoSans-W3"},
    {u8"Hiragino Sans GB.ttc", "HiraginoSansGB-W3"},
};
constexpr SystemFontCandidate KoreanFonts[] = {
    {u8"AppleSDGothicNeo.ttc", "AppleSDGothicNeo-Regular"},
    {u8"AppleGothic.ttf", {}},
};

#else

constexpr SystemFontCandidate EnglishFonts[] = {
    {u8"NotoSans-Regular.ttf", {}},
    {u8"NotoSans[wght].ttf", {}},
    {u8"AdwaitaSans-Regular.ttf", {}},
    {u8"Inter-Regular.ttf", {}},
    {u8"Cantarell-Regular.otf", {}},
    {u8"Ubuntu-R.ttf", {}},
    {u8"DejaVuSans.ttf", {}},
    {u8"LiberationSans-Regular.ttf", {}},
    {u8"FreeSans.ttf", {}},
};
constexpr SystemFontCandidate EnglishMonospaceFonts[] = {
    {u8"NotoSansMono-Regular.ttf", {}},
    {u8"NotoSansMono[wght].ttf", {}},
    {u8"AdwaitaMono-Regular.ttf", {}},
    {u8"DejaVuSansMono.ttf", {}},
    {u8"UbuntuMono-R.ttf", {}},
    {u8"LiberationMono-Regular.ttf", {}},
    {u8"FreeMono.ttf", {}},
};
constexpr SystemFontCandidate SimplifiedChineseFonts[] = {
    {u8"NotoSansCJK-Regular.ttc", "NotoSansCJKsc-Regular"},
    {u8"NotoSansCJKsc-Regular.otf", {}},
    {u8"NotoSansSC-Regular.otf", {}},
    {u8"NotoSansSC-Regular.ttf", {}},
    {u8"SourceHanSans-Regular.ttc", "SourceHanSansSC-Regular"},
    {u8"SourceHanSansSC-Regular.otf", {}},
    {u8"SourceHanSansCN-Regular.otf", {}},
    {u8"wqy-microhei.ttc", {}},
    {u8"wqy-zenhei.ttc", {}},
    {u8"DroidSansFallbackFull.ttf", {}},
};
constexpr SystemFontCandidate TraditionalChineseFonts[] = {
    {u8"NotoSansCJK-Regular.ttc", "NotoSansCJKtc-Regular"},
    {u8"NotoSansCJKtc-Regular.otf", {}},
    {u8"NotoSansTC-Regular.otf", {}},
    {u8"NotoSansTC-Regular.ttf", {}},
    {u8"SourceHanSans-Regular.ttc", "SourceHanSansTC-Regular"},
    {u8"SourceHanSansTC-Regular.otf", {}},
    {u8"SourceHanSansTW-Regular.otf", {}},
    {u8"wqy-microhei.ttc", {}},
    {u8"wqy-zenhei.ttc", {}},
    {u8"DroidSansFallbackFull.ttf", {}},
};
constexpr SystemFontCandidate JapaneseFonts[] = {
    {u8"NotoSansCJK-Regular.ttc", "NotoSansCJKjp-Regular"},
    {u8"NotoSansCJKjp-Regular.otf", {}},
    {u8"NotoSansJP-Regular.otf", {}},
    {u8"NotoSansJP-Regular.ttf", {}},
    {u8"SourceHanSans-Regular.ttc", "SourceHanSans-Regular"},
    {u8"SourceHanSansJP-Regular.otf", {}},
    {u8"ipagp.ttf", {}},
    {u8"VL-PGothic-Regular.ttf", {}},
    {u8"TakaoPGothic.ttf", {}},
    {u8"wqy-microhei.ttc", {}},
    {u8"DroidSansFallbackFull.ttf", {}},
};
constexpr SystemFontCandidate KoreanFonts[] = {
    {u8"NotoSansCJK-Regular.ttc", "NotoSansCJKkr-Regular"},
    {u8"NotoSansCJKkr-Regular.otf", {}},
    {u8"NotoSansKR-Regular.otf", {}},
    {u8"NotoSansKR-Regular.ttf", {}},
    {u8"SourceHanSans-Regular.ttc", "SourceHanSansK-Regular"},
    {u8"SourceHanSansKR-Regular.otf", {}},
    {u8"NanumGothic.ttf", {}},
    {u8"UnDotum.ttf", {}},
    {u8"wqy-microhei.ttc", {}},
    {u8"DroidSansFallbackFull.ttf", {}},
};

#endif

// Dual-width monospace fonts, whose full-width characters take two columns of their own
// Latin characters. These are open-source fonts on every platform: the ones shipped with
// Windows (SimHei, MS Gothic, GulimChe) are dated, so the system's monospace and UI fonts
// are mixed instead.
constexpr SystemFontCandidate SimplifiedChineseMonospaceFonts[] = {
    {u8"SarasaMonoSC-Regular.ttf", {}},
    {u8"sarasa-mono-sc-regular.ttf", {}},
    {u8"Sarasa-Regular.ttc", "Sarasa-Mono-SC-Regular"},
    {u8"sarasa-regular.ttc", "Sarasa-Mono-SC-Regular"},
    {u8"NotoSansCJK-Regular.ttc", "NotoSansMonoCJKsc-Regular"},
    {u8"NotoSansMonoCJKsc-Regular.otf", {}},
    {u8"SourceHanMono.ttc", "SourceHanMonoSC-Regular"},
    {u8"SourceHanMonoSC-Regular.otf", {}},
    {u8"wqy-zenhei.ttc", "WenQuanYiZenHeiMono"},
    {u8"wqy-microhei.ttc", "WenQuanYiMicroHeiMono"},
};
constexpr SystemFontCandidate TraditionalChineseMonospaceFonts[] = {
    {u8"SarasaMonoTC-Regular.ttf", {}},
    {u8"sarasa-mono-tc-regular.ttf", {}},
    {u8"Sarasa-Regular.ttc", "Sarasa-Mono-TC-Regular"},
    {u8"sarasa-regular.ttc", "Sarasa-Mono-TC-Regular"},
    {u8"NotoSansCJK-Regular.ttc", "NotoSansMonoCJKtc-Regular"},
    {u8"NotoSansMonoCJKtc-Regular.otf", {}},
    {u8"SourceHanMono.ttc", "SourceHanMonoTC-Regular"},
    {u8"SourceHanMonoTC-Regular.otf", {}},
    {u8"wqy-zenhei.ttc", "WenQuanYiZenHeiMono"},
    {u8"wqy-microhei.ttc", "WenQuanYiMicroHeiMono"},
};
constexpr SystemFontCandidate JapaneseMonospaceFonts[] = {
    {u8"SarasaMonoJ-Regular.ttf", {}},
    {u8"sarasa-mono-j-regular.ttf", {}},
    {u8"Sarasa-Regular.ttc", "Sarasa-Mono-J-Regular"},
    {u8"sarasa-regular.ttc", "Sarasa-Mono-J-Regular"},
    {u8"NotoSansCJK-Regular.ttc", "NotoSansMonoCJKjp-Regular"},
    {u8"NotoSansMonoCJKjp-Regular.otf", {}},
    {u8"SourceHanMono.ttc", "SourceHanMono-Regular"},
    {u8"SourceHanMono-Regular.otf", {}},
    {u8"ipag.ttf", {}},
    {u8"VL-Gothic-Regular.ttf", {}},
};
constexpr SystemFontCandidate KoreanMonospaceFonts[] = {
    {u8"SarasaMonoK-Regular.ttf", {}},
    {u8"sarasa-mono-k-regular.ttf", {}},
    {u8"Sarasa-Regular.ttc", "Sarasa-Mono-K-Regular"},
    {u8"sarasa-regular.ttc", "Sarasa-Mono-K-Regular"},
    {u8"NotoSansCJK-Regular.ttc", "NotoSansMonoCJKkr-Regular"},
    {u8"NotoSansMonoCJKkr-Regular.otf", {}},
    {u8"SourceHanMono.ttc", "SourceHanMonoK-Regular"},
    {u8"SourceHanMonoK-Regular.otf", {}},
    {u8"D2Coding.ttf", {}},
    {u8"NanumGothicCoding.ttf", {}},
};

[[nodiscard]] std::span<const SystemFontCandidate> GetCandidates(
    FontLanguage language, FontSpacing spacing)
{
    const bool monospace = (spacing == FontSpacing::Monospaced);
    switch (language)
    {
    case FontLanguage::English:
        return monospace ? std::span<const SystemFontCandidate>(EnglishMonospaceFonts)
                         : EnglishFonts;
    case FontLanguage::SimplifiedChinese:
        return monospace ? std::span<const SystemFontCandidate>(SimplifiedChineseMonospaceFonts)
                         : SimplifiedChineseFonts;
    case FontLanguage::TraditionalChinese:
        return monospace ? std::span<const SystemFontCandidate>(TraditionalChineseMonospaceFonts)
                         : TraditionalChineseFonts;
    case FontLanguage::Japanese:
        return monospace ? std::span<const SystemFontCandidate>(JapaneseMonospaceFonts)
                         : JapaneseFonts;
    case FontLanguage::Korean:
        return monospace ? std::span<const SystemFontCandidate>(KoreanMonospaceFonts) : KoreanFonts;
    }
    return {};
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

#else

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

// Lists the preferred directories followed by the system and user font directories,
// including nested ones: Linux distributions group fonts into per-package subdirectories
// whose names differ between distributions.
[[nodiscard]] std::vector<rad::FilePath> GetFontDirectories(
    std::span<const rad::FilePath> preferredDirectories)
{
    namespace fs = std::filesystem;
    std::error_code error;
    std::vector<rad::FilePath> roots(preferredDirectories.begin(), preferredDirectories.end());
#if defined(_WIN32)
    AppendWindowsFontDirectories(roots);
#elif defined(__APPLE__)
    roots.emplace_back("/System/Library/Fonts");
    roots.emplace_back("/Library/Fonts");
    AppendEnvironmentDirectory(roots, "HOME", "Library/Fonts");
    // Newer releases keep some system fonts, such as PingFang, in downloadable font assets.
    for (fs::directory_iterator it("/System/Library/AssetsV2", error), end; !error && (it != end);
         it.increment(error))
    {
        if (it->path().filename().string().starts_with("com_apple_MobileAsset_Font"))
        {
            roots.push_back(it->path());
        }
    }
#else
    if (SDL_getenv("XDG_DATA_HOME") != nullptr)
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

    // Deep enough for the layouts above, and bounds traversal through symlink cycles.
    constexpr int MaxNestingDepth = 3;
    std::vector<rad::FilePath> directories;
    for (const rad::FilePath& root : roots)
    {
        error.clear();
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

struct FaceInfo
{
    // Whether the face has the tables the rasterizer needs, within the file: TrueType (glyf)
    // or CFF outlines, but not CFF2 or other formats used by some variable and
    // system-private fonts. Dear ImGui asserts on a face it cannot load, so this is checked
    // before one is handed over.
    bool isLoadable = false;
    std::string postScriptName;
}; // struct FaceInfo

// Reads the sfnt table directory at faceOffset, without loading the glyph data.
[[nodiscard]] std::optional<FaceInfo> ReadFaceInfo(
    std::ifstream& file, uint64_t fileSize, uint64_t faceOffset)
{
    constexpr size_t TableRecordSize = 16;
    constexpr size_t NameRecordSize = 12;
    constexpr uint32_t PostScriptNameId = 6;
    constexpr uint32_t MacintoshPlatformId = 1;
    constexpr size_t MaxNameLength = 256;

    std::array<uint8_t, 12> header;
    if (!ReadAt(file, faceOffset, header))
    {
        return std::nullopt;
    }
    std::vector<uint8_t> tables(ReadBigEndian16(header.data() + 4) * TableRecordSize);
    if (!ReadAt(file, faceOffset + header.size(), tables))
    {
        return std::nullopt;
    }

    FaceInfo info;
    uint64_t nameTableOffset = 0;
    std::vector<std::string_view> completeTables;
    for (size_t offset = 0; offset < tables.size(); offset += TableRecordSize)
    {
        const std::string_view tag(reinterpret_cast<const char*>(tables.data() + offset), 4);
        const uint64_t tableOffset = ReadBigEndian32(tables.data() + offset + 8);
        const uint64_t tableLength = ReadBigEndian32(tables.data() + offset + 12);
        if (tableOffset + tableLength > fileSize)
        {
            continue;
        }
        completeTables.push_back(tag);
        if (tag == "name")
        {
            nameTableOffset = tableOffset;
        }
    }
    const auto hasTable = [&](std::string_view tag)
    { return std::ranges::find(completeTables, tag) != completeTables.end(); };
    info.isLoadable = hasTable("cmap") && hasTable("head") && hasTable("hhea") &&
                      hasTable("hmtx") &&
                      ((hasTable("glyf") && hasTable("loca")) || hasTable("CFF "));
    if (nameTableOffset == 0)
    {
        return info;
    }

    std::array<uint8_t, 6> nameHeader;
    if (!ReadAt(file, nameTableOffset, nameHeader))
    {
        return info;
    }
    const uint64_t stringStorageOffset = nameTableOffset + ReadBigEndian16(nameHeader.data() + 4);
    std::vector<uint8_t> records(ReadBigEndian16(nameHeader.data() + 2) * NameRecordSize);
    if (!ReadAt(file, nameTableOffset + nameHeader.size(), records))
    {
        return info;
    }
    for (size_t offset = 0; offset < records.size(); offset += NameRecordSize)
    {
        const uint8_t* record = records.data() + offset;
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
            info.postScriptName.push_back(static_cast<char>(name[index]));
        }
        break;
    }
    return info;
}

// An open font file and where each of its faces starts.
struct FontFile
{
    std::ifstream stream;
    uint64_t size = 0;
    std::vector<uint32_t> faceOffsets;
}; // struct FontFile

[[nodiscard]] std::optional<FontFile> OpenFontFile(const rad::FilePath& path)
{
    constexpr uint32_t MaxFaceCount = 256;

    FontFile file;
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

// Returns the index of the face to load from the file, if it has one Dear ImGui can use.
[[nodiscard]] std::optional<uint32_t> FindFace(
    const rad::FilePath& path, std::string_view postScriptName)
{
    std::optional<FontFile> file = OpenFontFile(path);
    if (!file)
    {
        return std::nullopt;
    }
    for (uint32_t faceIndex = 0; faceIndex < file->faceOffsets.size(); ++faceIndex)
    {
        const std::optional<FaceInfo> info =
            ReadFaceInfo(file->stream, file->size, file->faceOffsets[faceIndex]);
        if (!info)
        {
            return std::nullopt;
        }
        if (postScriptName.empty() || (info->postScriptName == postScriptName))
        {
            return info->isLoadable ? std::optional<uint32_t>(faceIndex) : std::nullopt;
        }
    }
    return std::nullopt;
}

// Returns why Dear ImGui cannot load the face, or nullptr if it can.
[[nodiscard]] const char* GetFaceError(const FontFace& face)
{
    std::error_code error;
    if (!std::filesystem::is_regular_file(face.path, error))
    {
        return "the file does not exist";
    }
    std::optional<FontFile> file = OpenFontFile(face.path);
    if (!file)
    {
        return "the file cannot be read";
    }
    if (face.faceIndex >= file->faceOffsets.size())
    {
        return "the file has no face with that index";
    }
    const std::optional<FaceInfo> info =
        ReadFaceInfo(file->stream, file->size, file->faceOffsets[face.faceIndex]);
    if (!info || !info->isLoadable)
    {
        return "it is not a complete TrueType or CFF font";
    }
    return nullptr;
}

using FontFilter = std::function<bool(const FontFace&)>;

// Returns the face of the file at the path, if it is loadable and accepted.
[[nodiscard]] std::optional<FontFace> FindFileAt(
    rad::FilePath path, std::string_view postScriptName, const FontFilter& filter)
{
    std::error_code error;
    if (!std::filesystem::is_regular_file(path, error))
    {
        return std::nullopt;
    }
    const std::optional<uint32_t> faceIndex = FindFace(path, postScriptName);
    if (!faceIndex)
    {
        return std::nullopt;
    }
    FontFace face{std::move(path), *faceIndex};
    return (!filter || filter(face)) ? std::optional<FontFace>(std::move(face)) : std::nullopt;
}

// Returns the file's face from the first directory where it is loadable and accepted. An
// absolute path is looked up as it is.
[[nodiscard]] std::optional<FontFace> FindFile(
    std::span<const rad::FilePath> directories, const rad::FilePath& fileName,
    std::string_view postScriptName, const FontFilter& filter)
{
    if (fileName.is_absolute())
    {
        return FindFileAt(fileName, postScriptName, filter);
    }
    for (const rad::FilePath& directory : directories)
    {
        if (std::optional<FontFace> face = FindFileAt(directory / fileName, postScriptName, filter))
        {
            return face;
        }
    }
    return std::nullopt;
}

// Whether the face has a character that text in the language cannot do without.
[[nodiscard]] bool CoversLanguage(const FontFace& face, FontLanguage language)
{
    ImWchar character = 'A';
    switch (language)
    {
    case FontLanguage::English:
        break;
    case FontLanguage::SimplifiedChinese:
        character = 0x6C49;
        break;
    case FontLanguage::TraditionalChinese:
        character = 0x6F22;
        break;
    case FontLanguage::Japanese:
        character = 0x3042;
        break;
    case FontLanguage::Korean:
        character = 0xD55C;
        break;
    }

    const std::string path = rad::ToUtf8(face.path);
    ImFontAtlas atlas;
    ImFontConfig config;
    config.FontNo = face.faceIndex;
    ImFont* font = atlas.AddFontFromFileTTF(path.c_str(), 0.0f, &config);
    return (font != nullptr) && font->IsGlyphInFont(character);
}

// Returns the first accepted font: a preferred candidate that covers the language, or else
// one of the fonts known to be installed with the system.
[[nodiscard]] std::optional<FontFace> SearchFont(
    std::span<const rad::FilePath> directories, FontLanguage language, FontSpacing spacing,
    std::span<const FontCandidate> preferredCandidates, const FontFilter& filter = {})
{
    const FontFilter preferredFilter = [&](const FontFace& face)
    { return CoversLanguage(face, language) && (!filter || filter(face)); };
    for (const FontCandidate& candidate : preferredCandidates)
    {
        if (std::optional<FontFace> face = FindFile(
                directories, candidate.fileName, candidate.postScriptName, preferredFilter))
        {
            return face;
        }
    }
    for (const SystemFontCandidate& candidate : GetCandidates(language, spacing))
    {
        if (std::optional<FontFace> face = FindFile(
                directories, rad::FilePath(candidate.fileName), candidate.postScriptName, filter))
        {
            return face;
        }
    }
    return std::nullopt;
}

[[nodiscard]] bool IsNearlyEqual(float left, float right)
{
    constexpr float Tolerance = 0.01f;
    return std::abs(left - right) <= Tolerance * std::max(std::abs(left), std::abs(right));
}

// Returns the width of the face's columns, as the advance of its Latin characters relative
// to the font size, if they share one advance. With requireDualWidth, also only if its
// full-width characters take exactly two columns. Font names do not guarantee either, so
// the face is loaded to measure it.
[[nodiscard]] std::optional<float> MeasureColumnAdvance(const FontFace& face, bool requireDualWidth)
{
    constexpr float MeasureSizePixels = 32.0f;
    constexpr ImWchar FullWidthCharacter = 0x3000; // Ideographic space.

    const std::string path = rad::ToUtf8(face.path);
    ImFontAtlas atlas;
    ImFontConfig config;
    config.FontNo = face.faceIndex;
    ImFont* font = atlas.AddFontFromFileTTF(path.c_str(), MeasureSizePixels, &config);
    if ((font == nullptr) || !font->IsGlyphInFont('i') || !font->IsGlyphInFont('W'))
    {
        return std::nullopt;
    }
    ImFontBaked* baked = font->GetFontBaked(MeasureSizePixels);
    if (baked == nullptr)
    {
        return std::nullopt;
    }
    const float columnAdvance = baked->GetCharAdvance('W');
    if (!IsNearlyEqual(baked->GetCharAdvance('i'), columnAdvance))
    {
        return std::nullopt;
    }
    if (requireDualWidth &&
        (!font->IsGlyphInFont(FullWidthCharacter) ||
         !IsNearlyEqual(baked->GetCharAdvance(FullWidthCharacter), 2.0f * columnAdvance)))
    {
        return std::nullopt;
    }
    return columnAdvance / MeasureSizePixels;
}

// Adds the face to the atlas, merging it into the font added before if there is one.
[[nodiscard]] ImFont* AddFace(
    ImFontAtlas* atlas, const FontFace& face, bool merge, float sizePixels, FontLanguage language)
{
    const std::string path = rad::ToUtf8(face.path);
    ImFontConfig config;
    config.FontNo = face.faceIndex;
    config.MergeMode = merge;
    ImFont* font = atlas->AddFontFromFileTTF(path.c_str(), sizePixels, &config);
    if (font == nullptr)
    {
        SD_LOG(err, "Failed to load font '{}' (face {})", path, face.faceIndex);
        return nullptr;
    }
    SD_LOG(
        info, "Using font '{}' (face {}) for {} text", path, face.faceIndex,
        GetLanguageName(language));
    return font;
}

// English first, then the other languages by priority, each listed once.
[[nodiscard]] std::vector<FontLanguage> GetLanguageOrder(rad::Span<const FontLanguage> languages)
{
    std::vector<FontLanguage> order{FontLanguage::English};
    for (const FontLanguage language : languages)
    {
        if (std::ranges::find(order, language) == order.end())
        {
            order.push_back(language);
        }
    }
    return order;
}

ImFont* AddProportionalFonts(
    ImFontAtlas* atlas, rad::Span<const FontLanguage> languages, float sizePixels,
    std::span<const FontCandidate> preferredCandidates,
    std::span<const rad::FilePath> preferredDirectories)
{
    const std::vector<rad::FilePath> directories = GetFontDirectories(preferredDirectories);
    std::vector<rad::FilePath> addedFiles;
    ImFont* font = nullptr;
    for (const FontLanguage language : GetLanguageOrder(languages))
    {
        const std::optional<FontFace> face =
            SearchFont(directories, language, FontSpacing::Proportional, preferredCandidates);
        if (!face)
        {
            SD_LOG(warn, "No usable font found for {} text", GetLanguageName(language));
            continue;
        }
        // The regional faces of one file share a glyph set, so another face would only add
        // memory.
        if (std::ranges::find(addedFiles, face->path) != addedFiles.end())
        {
            continue;
        }
        if (ImFont* added = AddFace(atlas, *face, font != nullptr, sizePixels, language))
        {
            font = added;
            addedFiles.push_back(face->path);
        }
    }
    return font;
}

// Columns only stay aligned within one design, so a dual-width font of the first language
// also provides the Latin characters; otherwise the English monospace font does. Each
// language is then merged from a dual-width font with the same columns, or else from its
// proportional font, which leaves that language's characters out of the column grid.
ImFont* AddMonospaceFonts(
    ImFontAtlas* atlas, rad::Span<const FontLanguage> languages, float sizePixels,
    std::span<const FontCandidate> preferredCandidates,
    std::span<const rad::FilePath> preferredDirectories)
{
    const std::vector<rad::FilePath> directories = GetFontDirectories(preferredDirectories);
    const std::vector<FontLanguage> order = GetLanguageOrder(languages);

    float columnAdvance = 0.0f;
    const auto measureColumns = [&columnAdvance](bool requireDualWidth)
    {
        return [&columnAdvance, requireDualWidth](const FontFace& candidate)
        {
            const std::optional<float> advance = MeasureColumnAdvance(candidate, requireDualWidth);
            columnAdvance = advance.value_or(columnAdvance);
            return advance.has_value();
        };
    };
    FontLanguage baseLanguage = FontLanguage::English;
    std::optional<FontFace> baseFace;
    if (order.size() > 1)
    {
        baseLanguage = order[1];
        baseFace = SearchFont(
            directories, baseLanguage, FontSpacing::Monospaced, preferredCandidates,
            measureColumns(true));
    }
    if (!baseFace)
    {
        baseLanguage = FontLanguage::English;
        baseFace = SearchFont(
            directories, baseLanguage, FontSpacing::Monospaced, preferredCandidates,
            measureColumns(false));
    }
    if (!baseFace)
    {
        SD_LOG(warn, "No usable monospace font found");
        return nullptr;
    }
    ImFont* font = AddFace(atlas, *baseFace, false, sizePixels, baseLanguage);
    if (font == nullptr)
    {
        return nullptr;
    }

    std::vector<rad::FilePath> addedFiles{baseFace->path};
    for (const FontLanguage language : order)
    {
        if ((language == FontLanguage::English) || (language == baseLanguage))
        {
            continue;
        }
        std::optional<FontFace> face = SearchFont(
            directories, language, FontSpacing::Monospaced, preferredCandidates,
            [&](const FontFace& candidate)
            {
                const std::optional<float> advance = MeasureColumnAdvance(candidate, true);
                return advance && IsNearlyEqual(*advance, columnAdvance);
            });
        if (!face)
        {
            face =
                SearchFont(directories, language, FontSpacing::Proportional, preferredCandidates);
            if (!face)
            {
                SD_LOG(warn, "No usable font found for {} text", GetLanguageName(language));
                continue;
            }
            SD_LOG(
                warn,
                "No monospace font with matching columns found for {} text; its "
                "characters will not be two columns wide",
                GetLanguageName(language));
        }
        if (std::ranges::find(addedFiles, face->path) != addedFiles.end())
        {
            continue;
        }
        if (AddFace(atlas, *face, true, sizePixels, language) != nullptr)
        {
            addedFiles.push_back(face->path);
        }
    }
    return font;
}

} // namespace

std::optional<FontFace> FindFont(
    FontLanguage language, FontSpacing spacing, rad::Span<const FontCandidate> candidates,
    rad::Span<const rad::FilePath> directories)
{
    FontFilter filter;
    if (spacing == FontSpacing::Monospaced)
    {
        filter = [language](const FontFace& face)
        { return MeasureColumnAdvance(face, language != FontLanguage::English).has_value(); };
    }
    return SearchFont(GetFontDirectories(directories), language, spacing, candidates, filter);
}

ImFont* AddFonts(
    ImFontAtlas* atlas, rad::Span<const FontLanguage> languages, FontSpacing spacing,
    float sizePixels, rad::Span<const FontCandidate> candidates,
    rad::Span<const rad::FilePath> directories)
{
    assert(atlas != nullptr);
    return (spacing == FontSpacing::Monospaced)
               ? AddMonospaceFonts(atlas, languages, sizePixels, candidates, directories)
               : AddProportionalFonts(atlas, languages, sizePixels, candidates, directories);
}

ImFont* MergeFonts(ImFontAtlas* atlas, rad::Span<const FontFace> faces, float sizePixels)
{
    assert(atlas != nullptr);
    ImFont* font = nullptr;
    for (const FontFace& face : faces)
    {
        const std::string path = rad::ToUtf8(face.path);
        if (const char* faceError = GetFaceError(face))
        {
            SD_LOG(err, "Cannot load font '{}' (face {}): {}", path, face.faceIndex, faceError);
            continue;
        }
        ImFontConfig config;
        config.FontNo = face.faceIndex;
        config.MergeMode = (font != nullptr);
        ImFont* added = atlas->AddFontFromFileTTF(path.c_str(), sizePixels, &config);
        if (added == nullptr)
        {
            SD_LOG(err, "Failed to load font '{}' (face {})", path, face.faceIndex);
            continue;
        }
        font = added;
        SD_LOG(info, "Using font '{}' (face {})", path, face.faceIndex);
    }
    return font;
}

} // namespace sd
