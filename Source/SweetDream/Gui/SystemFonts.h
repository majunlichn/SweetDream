#pragma once

#include <SweetDream/Gui/Font.h>

#include <span>
#include <string_view>

namespace sd
{

// One file and face of a system font; an empty fileName means the font has no such style.
struct SystemFontVariant
{
    std::u8string_view fileName;
    // Selects the face within a collection; empty selects the first face of the style.
    std::string_view postScriptName = {};
}; // struct SystemFontVariant

// The styles of one design, so that a style is not taken from a different design while an
// earlier one is installed. Chinese, Japanese, and Korean fonts have no italic faces.
struct SystemFontFamily
{
    SystemFontVariant regular;
    SystemFontVariant bold = {};
    SystemFontVariant italic = {};
    SystemFontVariant boldItalic = {};
}; // struct SystemFontFamily

// Returns the fonts known to be installed with the system for the language, ordered by
// preference. The spacing selects among English fonts only; whether a font of another
// language is monospaced is left to be measured. FontLibrary searches these after an
// application's own candidates.
[[nodiscard]] std::span<const SystemFontFamily> GetSystemFontFamilies(
    FontLanguage language, FontSpacing spacing);

} // namespace sd
