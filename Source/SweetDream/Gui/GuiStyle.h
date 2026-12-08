#pragma once

#include <imgui.h>

namespace sd
{

// The style presets of SetGuiStyle. DearImGui is the default style of Dear ImGui, with its
// dark or light colors. The others each follow a design system, with that system's default
// (unbranded) colors:
// - FluentDesign: Microsoft's Windows 11 (WinUI) fills and strokes with the default accent.
// - AppleHumanInterface: Apple's system blue and gray scale with translucent fills.
// - MaterialDesign3: Google's baseline color scheme, tonal surfaces, and state layers.
// - AdobeSpectrum: Adobe's Spectrum 2 gray and blue scales.
enum class GuiStylePreset
{
    DearImGui,
    FluentDesign,
    AppleHumanInterface,
    MaterialDesign3,
    AdobeSpectrum,
}; // enum class GuiStylePreset

enum class GuiColorScheme
{
    Light,
    Dark,
}; // enum class GuiColorScheme

// Sets the style to the colors, corner radii, and spacing of the preset, for scale 1.
// Everything is replaced except the font size and scale factors (FontSizeBase, FontScaleMain,
// FontScaleDpi), which are kept.
// For a design system, colors are its published values. Sizes are adapted to the compact
// controls of Dear ImGui, whose height follows the font size, rather than each system's
// touch-sized defaults. Dear ImGui draws no shadows, blur, or per-widget shapes, so elevation
// is conveyed by surface colors and borders only.
//
// Sizes replace any earlier scaling, so call ImGuiStyle::ScaleAllSizes afterwards for a scaled
// display. VulkanGuiContext::SetStyle does both for its window: pass it the preset to use
// the style as it is, or a style set here and then adjusted. ImPlot follows the Dear ImGui
// colors by default.
void SetGuiStyle(
    ImGuiStyle& style, GuiStylePreset stylePreset,
    GuiColorScheme colorScheme = GuiColorScheme::Dark);

} // namespace sd
