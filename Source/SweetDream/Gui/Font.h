#pragma once

#include <rad/Core/FilePath.h>
#include <rad/Core/Span.h>

#include <imgui.h>

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace sd
{

// Languages a system font is chosen for. English stands for every language written in Latin
// script; fonts for the other languages also contain Latin characters.
enum class FontLanguage
{
    English,
    SimplifiedChinese,
    TraditionalChinese,
    Japanese,
    Korean,
}; // enum class FontLanguage

// Whether characters share one advance width, as code and logs need. In a monospaced font
// Latin characters share one advance, and so do the full-width characters of each other
// language. A full-width character is only exactly two Latin ones wide in a font designed
// with both.
enum class FontSpacing
{
    Proportional,
    Monospaced,
}; // enum class FontSpacing

// The weight and slant of a font. Only faces that fonts actually have are used, as nothing
// is emboldened or slanted artificially. Chinese, Japanese, and Korean fonts have no italic
// faces, so Italic and BoldItalic give those languages their regular and bold faces.
enum class FontStyle
{
    Regular,
    Bold,
    Italic,
    BoldItalic,
}; // enum class FontStyle

// Identifies one face of a font file; faceIndex selects it within a collection (.ttc). This
// only names where the face is: it holds no font data, and the file is read when the face
// is added to an atlas.
struct FontFace
{
    rad::FilePath path;
    uint32_t faceIndex = 0;
}; // struct FontFace

// A font file to look for in the font directories.
struct FontCandidate
{
    // A file name, or an absolute path to look nowhere else.
    rad::FilePath fileName;
    // Selects the face within a collection (.ttc); empty selects the first face of the
    // requested style.
    std::string postScriptName;
}; // struct FontCandidate

// How FontLibrary::AddFonts chooses the fonts for its languages.
struct FontOptions
{
    FontSpacing spacing = FontSpacing::Proportional;
    FontStyle style = FontStyle::Regular;
    // Size passed to the atlas; 0 keeps the Dear ImGui default size.
    float sizePixels = 0.0f;
    // Fonts and directories preferred over the system's, as for FontLibrary::FindFont.
    std::vector<FontCandidate> candidates;
    std::vector<rad::FilePath> directories;
}; // struct FontOptions

// The bytes of font files by path, as FontLibrary keeps them. The entries of a map stay where
// they are, which the atlases reading them rely on.
using FontDataMap = std::map<rad::FilePath, std::vector<uint8_t>>;

// Finds fonts installed with the system, or shipped with the application, and adds them to
// Dear ImGui font atlases:
//
//     sd::FontLibrary fonts;
//     ImFont* font = fonts.AddFonts(atlas, {SimplifiedChinese, Japanese});
//     ImFont* bold = fonts.AddFonts(atlas, {SimplifiedChinese, Japanese}, {.style = Bold});
//     ImFont* code = fonts.AddFonts(atlas, {SimplifiedChinese}, {.spacing = Monospaced});
//
// A font file is read once and shared by the fonts made from it: the fonts of different
// spacings and styles mostly merge the same Chinese, Japanese, and Korean files (10-20 MB
// each). The atlases keep using that data, so the library must outlive every atlas it added
// fonts to. VulkanGuiContext owns one for its atlas; see VulkanGuiContext::AddFonts.
class FontLibrary
{
public:
    FontLibrary() = default;

    FontLibrary(const FontLibrary&) = delete;
    FontLibrary& operator=(const FontLibrary&) = delete;
    FontLibrary(FontLibrary&&) = delete;
    FontLibrary& operator=(FontLibrary&&) = delete;

    // Finds an installed font of the style for the language, or nullopt if there is none in
    // a format Dear ImGui can load. A style is not replaced by another one: where the
    // preferred font has no such face, a later font that does is used.
    // - Proportional: the UI font of the platform's design guidelines, falling back to other
    //   fonts commonly installed with the system:
    //   - Windows: Segoe UI, Microsoft YaHei UI, Microsoft JhengHei UI, Yu Gothic UI, Malgun
    //     Gothic.
    //   - macOS: San Francisco, PingFang, Hiragino Sans, Apple SD Gothic Neo.
    //   - Android: Roboto, Noto Sans CJK, and Droid Sans fallback fonts when usable.
    //   - Linux: Noto Sans, Noto Sans CJK (Source Han Sans).
    // - Monospaced, English: Consolas, Menlo, or DejaVu Sans Mono, which have every style,
    //   so that all styles share one column width; then Cascadia Mono, SF Mono, Noto Sans
    //   Mono, or Android's Droid Sans Mono.
    // - Monospaced, other languages: the first of the proportional fonts above whose
    //   full-width characters are measured to share one advance, e.g. Yu Gothic rather than
    //   Yu Gothic UI, which narrows the kana.
    // Variable fonts use their default instance; CFF2 outlines are not supported.
    //
    // Fonts shipped with the application, or otherwise preferred over the system's, take
    // part through the last two parameters:
    // - candidates are tried in order before the fonts above. A candidate is used only if it
    //   is of the style, has the language's characters and, for monospace, passes the same
    //   measurement, so one list can serve several languages and styles.
    // - directories are searched, with their subdirectories, before the system font
    //   directories.
    [[nodiscard]] std::optional<FontFace> FindFont(
        FontLanguage language = FontLanguage::English,
        FontSpacing spacing = FontSpacing::Proportional, FontStyle style = FontStyle::Regular,
        rad::Span<const FontCandidate> candidates = {},
        rad::Span<const rad::FilePath> directories = {});

    // Adds one font covering English and the given languages to the atlas and returns it, or
    // nullptr with the atlas unchanged if no font could be added. List languages by
    // priority: Chinese, Japanese, and Korean share Han characters, so the first language
    // decides which regional glyph shapes are used and later ones only fill in what is still
    // missing. A language without a usable font is logged and skipped. Fonts are found as by
    // FindFont.
    // - Proportional: merges the fonts of the languages into the English font.
    // - Monospaced: the same with monospaced fonts, as code editors do (e.g. Consolas with
    //   Microsoft YaHei). Latin text aligns, and so does text of another language, but lines
    //   mixing the two do not. For that, list a font designed with both, such as Sarasa
    //   Mono, as a candidate: it then provides the Latin characters too. Returns nullptr
    //   without an English monospaced font, as the other fonts' Latin is proportional.
    //
    // Dear ImGui uses the first font of an atlas by default, so on an atlas without fonts
    // the result replaces the embedded default font; otherwise select it with
    // ImGuiIO::FontDefault or ImGui::PushFont. Glyphs are rasterized on demand.
    ImFont* AddFonts(
        ImFontAtlas* atlas, rad::Span<const FontLanguage> languages = {},
        const FontOptions& options = {});

    // Adds one font made of exactly the given faces, for combinations AddFonts does not
    // choose, such as a specific pairing or an icon font. FindFont returns nullopt for a
    // font that is not installed, so check its result before using it:
    //
    //     std::vector<sd::FontFace> faces;
    //     for (const auto& face : {fonts.FindFont(English, Monospaced), fonts.FindFont(Japanese)})
    //     {
    //         if (face)
    //         {
    //             faces.push_back(*face);
    //         }
    //     }
    //     faces.push_back({assetDirectory / "Icons.ttf"});
    //     ImFont* font = fonts.MergeFonts(atlas, faces);
    //
    // A character is taken from the first face that has it, so list faces by priority. Each
    // face is checked first: one that is missing, not a complete TrueType or CFF font, or
    // has no such faceIndex is logged as an error and left out, and the others are still
    // used. Returns the font, or nullptr with the atlas unchanged if none could be added.
    // Nothing is measured: the faces decide whether columns align.
    ImFont* MergeFonts(
        ImFontAtlas* atlas, rad::Span<const FontFace> faces, float sizePixels = 0.0f);

private:
    [[nodiscard]] std::vector<rad::FilePath> ListDirectories(
        rad::Span<const rad::FilePath> preferredDirectories);

    // The font files in use, shared by every font made from them. Dear ImGui reads them for
    // as long as the atlas exists.
    FontDataMap m_fontData;
    // The system font directories, listed on first use.
    std::vector<rad::FilePath> m_systemDirectories;
}; // class FontLibrary

} // namespace sd
