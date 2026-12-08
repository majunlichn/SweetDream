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

// Whether characters share one advance width, as code, logs, and aligned columns need.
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

// Finds an installed font of the style for the language, or nullopt if there is none in a
// format Dear ImGui can load. A style is not replaced by another one: where the preferred
// font has no such face, a later font that does is used.
// - Proportional: the UI font of the platform's design guidelines, falling back to other
//   fonts commonly installed with the system:
//   - Windows: Segoe UI, Microsoft YaHei UI, Microsoft JhengHei UI, Yu Gothic UI, Malgun Gothic.
//   - macOS: San Francisco, PingFang, Hiragino Sans, Apple SD Gothic Neo.
//   - Linux: Noto Sans, Noto Sans CJK (Source Han Sans).
// - Monospaced, English: Consolas, Menlo, or DejaVu Sans Mono, which have every style, so
//   that all styles share one column width; then Cascadia Mono, SF Mono, Noto Sans Mono.
// - Monospaced, other languages: a font whose full-width characters are measured to take
//   exactly two columns of its own Latin characters. These are open-source fonts that may
//   be installed, such as Sarasa Mono, Noto Sans Mono CJK, and WenQuanYi Mono; systems
//   ship none worth using, so this is often nullopt.
//
// Fonts shipped with the application, or otherwise preferred over the system's, take part
// through the last two parameters:
// - candidates are tried in order before the fonts above. A candidate is used only if it is
//   of the style, has the language's characters and, for monospace, passes the same
//   measurement, so one list can serve several languages and styles.
// - directories are searched, with their subdirectories, before the system font directories.
[[nodiscard]] std::optional<FontFace> FindFont(
    FontLanguage language = FontLanguage::English, FontSpacing spacing = FontSpacing::Proportional,
    FontStyle style = FontStyle::Regular, rad::Span<const FontCandidate> candidates = {},
    rad::Span<const rad::FilePath> directories = {});

// How AddFonts chooses the fonts for its languages.
struct FontOptions
{
    FontSpacing spacing = FontSpacing::Proportional;
    FontStyle style = FontStyle::Regular;
    // Size passed to the atlas; 0 keeps the Dear ImGui default size.
    float sizePixels = 0.0f;
    // Fonts and directories preferred over the system's, as for FindFont.
    std::vector<FontCandidate> candidates;
    std::vector<rad::FilePath> directories;
}; // struct FontOptions

// Adds one font covering English and the given languages to the atlas and returns it, or
// nullptr with the atlas unchanged if no font could be added:
//
//     ImFont* font = sd::AddFonts(atlas, {SimplifiedChinese, Japanese});
//     ImFont* bold = sd::AddFonts(atlas, {SimplifiedChinese, Japanese}, {.style = Bold});
//     ImFont* code = sd::AddFonts(atlas, {}, {.spacing = Monospaced});
//
// List languages by priority: Chinese, Japanese, and Korean share Han characters, so the
// first language decides which regional glyph shapes are used and later ones only fill in
// what is still missing. A language without a usable font is logged and skipped. Fonts are
// found as by FindFont.
// - Proportional: merges the fonts of the languages into the English font.
// - Monospaced: columns only stay aligned within one design, so a monospace font of the
//   first language also provides the Latin characters; otherwise the English monospace font
//   does. Each other language is merged from a monospace font measured to have the same
//   columns. A language without one is merged from its proportional font instead, as code
//   editors do (e.g. Consolas with Microsoft YaHei): Latin text keeps its fixed width, but
//   that language's characters are not two columns wide, which is logged.
//
// Dear ImGui uses the first font of an atlas by default, so on an atlas without fonts the
// result replaces the embedded default font; otherwise select it with ImGuiIO::FontDefault
// or ImGui::PushFont. Glyphs are rasterized on demand, but each font file stays in memory
// (10-20 MB per CJK font), and each call loads its files again; use a FontLibrary to share
// them between fonts.
ImFont* AddFonts(
    ImFontAtlas* atlas, rad::Span<const FontLanguage> languages = {},
    const FontOptions& options = {});

// Adds one font made of exactly the given faces, for combinations AddFonts does not choose,
// such as a specific pairing or an icon font. FindFont returns nullopt for a font that is
// not installed, so check its result before using it:
//
//     std::vector<sd::FontFace> faces;
//     for (const auto& face : {sd::FindFont(English, Monospaced), sd::FindFont(Japanese)})
//     {
//         if (face)
//         {
//             faces.push_back(*face);
//         }
//     }
//     faces.push_back({assetDirectory / "Icons.ttf"});
//     ImFont* font = sd::MergeFonts(atlas, faces);
//
// A character is taken from the first face that has it, so list faces by priority. Each
// face is checked first: one that is missing, not a complete TrueType or CFF font, or has no
// such faceIndex is logged as an error and left out, and the others are still used. Returns
// the font, or nullptr with the atlas unchanged if none could be added. Nothing is measured:
// the faces decide whether columns align.
ImFont* MergeFonts(ImFontAtlas* atlas, rad::Span<const FontFace> faces, float sizePixels = 0.0f);

// Finds and adds fonts as the functions above do, and keeps what they load, for an
// application that adds several fonts:
// - A font file is read once and shared by the fonts made from it. The fonts of different
//   spacings and styles mostly merge the same Chinese, Japanese, and Korean files, which
//   would otherwise be loaded again for each font.
// - The system font directories are listed once.
//
// The atlases keep using the font data, so the library must outlive every atlas it added
// fonts to. VulkanGuiContext owns one for its atlas; see VulkanGuiContext::AddFonts.
//
//     sd::FontLibrary fonts;
//     ImFont* font = fonts.AddFonts(atlas, {SimplifiedChinese, Japanese});
//     ImFont* bold = fonts.AddFonts(atlas, {SimplifiedChinese, Japanese}, {.style = Bold});
//     ImFont* code = fonts.AddFonts(atlas, {SimplifiedChinese}, {.spacing = Monospaced});
class FontLibrary
{
public:
    FontLibrary() = default;

    FontLibrary(const FontLibrary&) = delete;
    FontLibrary& operator=(const FontLibrary&) = delete;
    FontLibrary(FontLibrary&&) = delete;
    FontLibrary& operator=(FontLibrary&&) = delete;

    // Same as sd::FindFont.
    [[nodiscard]] std::optional<FontFace> FindFont(
        FontLanguage language = FontLanguage::English,
        FontSpacing spacing = FontSpacing::Proportional, FontStyle style = FontStyle::Regular,
        rad::Span<const FontCandidate> candidates = {},
        rad::Span<const rad::FilePath> directories = {});

    // Same as sd::AddFonts and sd::MergeFonts, sharing the font files with fonts added
    // before.
    ImFont* AddFonts(
        ImFontAtlas* atlas, rad::Span<const FontLanguage> languages = {},
        const FontOptions& options = {});
    ImFont* MergeFonts(
        ImFontAtlas* atlas, rad::Span<const FontFace> faces, float sizePixels = 0.0f);

private:
    [[nodiscard]] std::vector<rad::FilePath> ListDirectories(
        rad::Span<const rad::FilePath> preferredDirectories);

    // The bytes of the font files in use by path, shared by every font made from them. Dear
    // ImGui reads them for as long as the atlas exists; the entries of a map stay where
    // they are.
    std::map<rad::FilePath, std::vector<uint8_t>> m_files;
    // The system font directories, listed on first use.
    std::vector<rad::FilePath> m_systemDirectories;
}; // class FontLibrary

} // namespace sd
