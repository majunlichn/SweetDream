#include <SweetDream/Gui/Font.h>

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <optional>
#include <system_error>
#include <vector>

// Every Windows installation has the fonts these tests look for, so not finding them there
// is a defect in the search; other systems may have none installed.
#if defined(_WIN32)
#define SD_TEST_REQUIRE_SYSTEM_FONTS(message) FAIL() << (message)
#else
#define SD_TEST_REQUIRE_SYSTEM_FONTS(message) GTEST_SKIP() << (message)
#endif

namespace
{

struct LanguageSample
{
    sd::FontLanguage language;
    // A character that text in this language needs and the base font lacks.
    ImWchar character;
    // Another one, of a different kind where the language is written with several.
    ImWchar otherCharacter;
}; // struct LanguageSample

constexpr LanguageSample LanguageSamples[] = {
    {sd::FontLanguage::SimplifiedChinese, 0x6C49, 0x8BED},
    {sd::FontLanguage::TraditionalChinese, 0x6F22, 0x8A9E},
    // Hiragana and Han.
    {sd::FontLanguage::Japanese, 0x3042, 0x65E5},
    {sd::FontLanguage::Korean, 0xD55C, 0xAC00},
};

// A directory for font files that no default search would find, removed with its contents.
class TemporaryFontDirectory
{
public:
    TemporaryFontDirectory() :
        m_path(std::filesystem::temp_directory_path() / "SweetDreamFontTests")
    {
        std::filesystem::create_directories(m_path);
    }

    ~TemporaryFontDirectory()
    {
        std::error_code error;
        std::filesystem::remove_all(m_path, error);
    }

    TemporaryFontDirectory(const TemporaryFontDirectory&) = delete;
    TemporaryFontDirectory& operator=(const TemporaryFontDirectory&) = delete;

    [[nodiscard]] const std::filesystem::path& GetPath() const noexcept { return m_path; }

private:
    std::filesystem::path m_path;
}; // class TemporaryFontDirectory

[[nodiscard]] bool IsSameFace(const sd::FontFace& left, const sd::FontFace& right)
{
    return (left.path == right.path) && (left.faceIndex == right.faceIndex);
}

} // namespace

TEST(FontLibrary, AddFontsMergesInstalledLanguagesIntoOneFont)
{
    // Before the atlases, which keep using its font data.
    sd::FontLibrary library;
    if (!library.FindFont())
    {
        SD_TEST_REQUIRE_SYSTEM_FONTS("No known system font is installed");
    }

    // Only languages the machine has a font for can be expected to render.
    std::vector<sd::FontLanguage> languages;
    std::vector<LanguageSample> installed;
    for (const LanguageSample& sample : LanguageSamples)
    {
        if (library.FindFont(sample.language))
        {
            languages.push_back(sample.language);
            installed.push_back(sample);
        }
    }

    ImFontAtlas atlas;
    ImFont* font = library.AddFonts(&atlas, languages);
    ASSERT_NE(font, nullptr);
    EXPECT_EQ(atlas.Fonts.Size, 1);
    EXPECT_TRUE(font->IsGlyphInFont('A'));
    for (const LanguageSample& sample : installed)
    {
        EXPECT_TRUE(font->IsGlyphInFont(sample.character))
            << "language " << static_cast<int>(sample.language);
    }
}

TEST(FontLibrary, AddFontsMonospacedGivesEachKindOfCharacterOneAdvance)
{
    // Before the atlases, which keep using its font data.
    sd::FontLibrary library;
    constexpr sd::FontLanguage English = sd::FontLanguage::English;
    constexpr sd::FontSpacing Monospaced = sd::FontSpacing::Monospaced;
    constexpr float FontSize = 16.0f;
    if (!library.FindFont(English, Monospaced))
    {
        SD_TEST_REQUIRE_SYSTEM_FONTS("No known system monospace font is installed");
    }

    // Latin characters share one advance, and so do the characters of each language, such as
    // kana and Han in Japanese: a font for UI text that narrows the kana must not be used.
    for (const LanguageSample& sample : LanguageSamples)
    {
        if (!library.FindFont(sample.language, Monospaced))
        {
            continue;
        }
        ImFontAtlas atlas;
        ImFont* font = library.AddFonts(&atlas, sample.language, {.spacing = Monospaced});
        ASSERT_NE(font, nullptr);
        ASSERT_TRUE(font->IsGlyphInFont(sample.character))
            << "language " << static_cast<int>(sample.language);
        ImFontBaked* baked = font->GetFontBaked(FontSize);
        EXPECT_EQ(baked->GetCharAdvance('i'), baked->GetCharAdvance('W'));
        EXPECT_FLOAT_EQ(
            baked->GetCharAdvance(sample.character), baked->GetCharAdvance(sample.otherCharacter))
            << "language " << static_cast<int>(sample.language);
    }

    // A font designed with both, listed as a candidate, provides the Latin characters too,
    // so that a full-width character is exactly two of them wide. SimHei ships with Windows.
    {
        constexpr sd::FontLanguage Chinese = sd::FontLanguage::SimplifiedChinese;
        const sd::FontCandidate dualWidthFont{"simhei.ttf", {}};
        const std::optional<sd::FontFace> latinFace =
            library.FindFont(English, Monospaced, sd::FontStyle::Regular, dualWidthFont);
        if (latinFace && (latinFace->path.filename() == "simhei.ttf"))
        {
            ImFontAtlas atlas;
            ImFont* font = library.AddFonts(
                &atlas, Chinese, {.spacing = Monospaced, .candidates = {dualWidthFont}});
            ASSERT_NE(font, nullptr);
            EXPECT_EQ(font->Sources.Size, 1);
            ImFontBaked* baked = font->GetFontBaked(FontSize);
            const float columnAdvance = baked->GetCharAdvance('W');
            EXPECT_EQ(baked->GetCharAdvance('i'), columnAdvance);
            EXPECT_NEAR(baked->GetCharAdvance(0x6C49), 2.0f * columnAdvance, 0.02f * columnAdvance);
        }
    }
}

TEST(FontLibrary, FindFontPrefersCandidatesOnlyForLanguagesTheyCover)
{
    // Before the atlases, which keep using its font data.
    sd::FontLibrary library;
    constexpr sd::FontLanguage English = sd::FontLanguage::English;
    constexpr sd::FontLanguage Korean = sd::FontLanguage::Korean;
    constexpr sd::FontSpacing Proportional = sd::FontSpacing::Proportional;
    constexpr sd::FontStyle Regular = sd::FontStyle::Regular;
    const std::optional<sd::FontFace> systemFont = library.FindFont();
    if (!systemFont)
    {
        SD_TEST_REQUIRE_SYSTEM_FONTS("No known system font is installed");
    }

    // The English system font under a file name that no system has.
    const TemporaryFontDirectory directory;
    const std::filesystem::path preferredPath = directory.GetPath() / "Preferred.ttf";
    std::filesystem::copy_file(systemFont->path, preferredPath);
    const sd::FontCandidate candidate{"Preferred.ttf", {}};

    // A candidate is found by file name in the given directories, or by absolute path.
    {
        const std::optional<sd::FontFace> notSearched =
            library.FindFont(English, Proportional, Regular, candidate);
        ASSERT_TRUE(notSearched);
        EXPECT_EQ(notSearched->path, systemFont->path);

        const std::optional<sd::FontFace> byName =
            library.FindFont(English, Proportional, Regular, candidate, directory.GetPath());
        ASSERT_TRUE(byName);
        EXPECT_EQ(byName->path, preferredPath);

        const std::optional<sd::FontFace> byPath =
            library.FindFont(English, Proportional, Regular, sd::FontCandidate{preferredPath, {}});
        ASSERT_TRUE(byPath);
        EXPECT_EQ(byPath->path, preferredPath);
    }

    // A candidate without Hangul must not displace the Korean font, or a Latin font listed
    // for the UI would leave every other language without glyphs.
    {
        const std::optional<sd::FontFace> korean =
            library.FindFont(Korean, Proportional, Regular, candidate, directory.GetPath());
        EXPECT_EQ(korean.has_value(), library.FindFont(Korean).has_value());
        if (korean)
        {
            EXPECT_NE(korean->path, preferredPath);
        }
    }
}

TEST(FontLibrary, MergeFontsCombinesUsableFacesByPriority)
{
    // Before the atlases, which keep using its font data.
    sd::FontLibrary library;
    const std::optional<sd::FontFace> english = library.FindFont();
    const std::optional<sd::FontFace> korean = library.FindFont(sd::FontLanguage::Korean);
    if (!english || !korean)
    {
        SD_TEST_REQUIRE_SYSTEM_FONTS("No known English and Korean system fonts are installed");
    }

    // Faces that Dear ImGui would assert on rather than report: a missing file, a file that
    // is not a font, a font cut short, and a face index the file does not have.
    const TemporaryFontDirectory directory;
    const sd::FontFace missing{directory.GetPath() / "Missing.ttf"};
    const sd::FontFace notAFont{directory.GetPath() / "NotAFont.ttf"};
    const sd::FontFace truncated{directory.GetPath() / "Truncated.ttf"};
    const sd::FontFace noSuchFace{english->path, 99};
    std::ofstream(notAFont.path, std::ios::binary) << "This file is not a font.";
    std::filesystem::copy_file(english->path, truncated.path);
    std::filesystem::resize_file(truncated.path, std::filesystem::file_size(truncated.path) / 2);
    const std::vector<sd::FontFace> unusable{missing, notAFont, truncated, noSuchFace};

    // An unusable face is left out, and the next one becomes the base of the font.
    {
        std::vector<sd::FontFace> faces = unusable;
        faces.push_back(*english);
        faces.push_back(*korean);
        ImFontAtlas atlas;
        ImFont* font = library.MergeFonts(&atlas, faces);
        ASSERT_NE(font, nullptr);
        EXPECT_EQ(atlas.Fonts.Size, 1);
        EXPECT_TRUE(font->IsGlyphInFont(0xD55C));

        // Latin characters come from the face listed first, not from the Korean font.
        constexpr float FontSize = 16.0f;
        ImFontAtlas englishAtlas;
        ImFont* englishFont = library.MergeFonts(&englishAtlas, *english);
        ASSERT_NE(englishFont, nullptr);
        EXPECT_EQ(
            font->GetFontBaked(FontSize)->GetCharAdvance('W'),
            englishFont->GetFontBaked(FontSize)->GetCharAdvance('W'));
    }

    // Without a usable face the atlas is left as it was.
    {
        ImFontAtlas atlas;
        EXPECT_EQ(library.MergeFonts(&atlas, unusable), nullptr);
        EXPECT_EQ(atlas.Fonts.Size, 0);
    }
}

TEST(FontLibrary, FindFontSelectsFacesOfTheRequestedStyle)
{
    // Before the atlases, which keep using its font data.
    sd::FontLibrary library;
    constexpr sd::FontLanguage English = sd::FontLanguage::English;
    constexpr sd::FontLanguage Korean = sd::FontLanguage::Korean;
    constexpr sd::FontSpacing Proportional = sd::FontSpacing::Proportional;
    const auto find = [&](sd::FontLanguage language, sd::FontStyle style)
    { return library.FindFont(language, Proportional, style); };
    const std::optional<sd::FontFace> regular = find(English, sd::FontStyle::Regular);
    const std::optional<sd::FontFace> bold = find(English, sd::FontStyle::Bold);
    const std::optional<sd::FontFace> italic = find(English, sd::FontStyle::Italic);
    const std::optional<sd::FontFace> boldItalic = find(English, sd::FontStyle::BoldItalic);
    if (!regular || !bold || !italic || !boldItalic)
    {
        SD_TEST_REQUIRE_SYSTEM_FONTS("No known system font is installed in every style");
    }

    // Every style is a face of its own, and the bold one is heavier, so its text is wider.
    {
        const auto measure = [&library](const sd::FontFace& face)
        {
            ImFontAtlas atlas;
            ImFont* font = library.MergeFonts(&atlas, face);
            return (font != nullptr) ? font->GetFontBaked(32.0f)->GetCharAdvance('W') : 0.0f;
        };
        EXPECT_GT(measure(*bold), measure(*regular));
        EXPECT_FALSE(IsSameFace(*italic, *regular));
        EXPECT_FALSE(IsSameFace(*boldItalic, *bold));
        EXPECT_FALSE(IsSameFace(*boldItalic, *italic));
    }

    // Korean fonts have no italic faces, so italic styles give the regular and bold ones.
    {
        const std::optional<sd::FontFace> koreanRegular = find(Korean, sd::FontStyle::Regular);
        const std::optional<sd::FontFace> koreanBold = find(Korean, sd::FontStyle::Bold);
        const std::optional<sd::FontFace> koreanItalic = find(Korean, sd::FontStyle::Italic);
        const std::optional<sd::FontFace> koreanBoldItalic =
            find(Korean, sd::FontStyle::BoldItalic);
        if (koreanRegular && koreanBold)
        {
            EXPECT_FALSE(IsSameFace(*koreanBold, *koreanRegular));
            ASSERT_TRUE(koreanItalic);
            ASSERT_TRUE(koreanBoldItalic);
            EXPECT_TRUE(IsSameFace(*koreanItalic, *koreanRegular));
            EXPECT_TRUE(IsSameFace(*koreanBoldItalic, *koreanBold));
        }
    }

    // A preferred candidate is not used for a style it is not of.
    {
        const std::optional<sd::FontFace> found = library.FindFont(
            English, Proportional, sd::FontStyle::Bold, sd::FontCandidate{regular->path, {}});
        ASSERT_TRUE(found);
        EXPECT_FALSE(IsSameFace(*found, *regular));
    }
}

TEST(FontLibrary, SharesFontFilesBetweenTheFontsItAdds)
{
    // Before the atlases, which keep using its font data.
    sd::FontLibrary library;
    constexpr sd::FontLanguage Korean = sd::FontLanguage::Korean;
    if (!library.FindFont() || !library.FindFont(Korean))
    {
        SD_TEST_REQUIRE_SYSTEM_FONTS("No known English and Korean system fonts are installed");
    }

    ImFontAtlas atlas;
    // Korean fonts have no italic faces, so both fonts merge the same Korean file, whatever
    // English fonts they are based on.
    ImFont* regular = library.AddFonts(&atlas, Korean);
    ImFont* italic = library.AddFonts(&atlas, Korean, {.style = sd::FontStyle::Italic});
    ASSERT_NE(regular, nullptr);
    ASSERT_NE(italic, nullptr);
    ASSERT_NE(regular, italic);

    // The file is read once, and the atlas must not free what the library owns.
    const ImFontConfig* regularKorean = regular->Sources.back();
    const ImFontConfig* italicKorean = italic->Sources.back();
    EXPECT_EQ(regularKorean->FontData, italicKorean->FontData);
    EXPECT_FALSE(regularKorean->FontDataOwnedByAtlas);
    EXPECT_FALSE(italicKorean->FontDataOwnedByAtlas);

    // The shared data still renders in the font added later.
    EXPECT_TRUE(italic->IsGlyphInFont(0xD55C));

    // Another spelling of the path names the same file, which is not read again.
    {
        const std::optional<sd::FontFace> korean = library.FindFont(Korean);
        ASSERT_TRUE(korean);
        const sd::FontFace respelled{
            korean->path.parent_path() / "." / korean->path.filename(), korean->faceIndex};
        ImFont* merged = library.MergeFonts(&atlas, respelled);
        ASSERT_NE(merged, nullptr);
        EXPECT_EQ(merged->Sources.back()->FontData, regularKorean->FontData);
    }
}
