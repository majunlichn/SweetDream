#include <SweetDream/Gui/GuiStyle.h>

#include <cassert>
#include <cstdint>

namespace sd
{
namespace
{

// The colors a design system assigns to the parts of a UI; ApplyPalette maps them to the
// Dear ImGui colors. Each group of three is the color at rest, hovered, and pressed.
struct Palette
{
    ImVec4 window;
    // Menus, combo lists, and tooltips.
    ImVec4 popup;
    // Title bars of unfocused windows, menu bars, and table headers.
    ImVec4 titleBar;
    ImVec4 titleBarFocused;
    ImVec4 text;
    // Hints such as menu shortcuts; disabled widgets are faded by ImGuiStyle::DisabledAlpha.
    ImVec4 textSecondary;
    ImVec4 border;
    // Text inputs, sliders, checkboxes, and combo boxes.
    ImVec4 field;
    ImVec4 fieldHovered;
    ImVec4 fieldActive;
    ImVec4 button;
    ImVec4 buttonHovered;
    ImVec4 buttonActive;
    // Selected list items, collapsing headers, and selected tabs.
    ImVec4 highlight;
    ImVec4 highlightHovered;
    ImVec4 highlightActive;
    // Check marks, slider grabs, links, and focus indicators.
    ImVec4 accent;
    ImVec4 accentHovered;
    ImVec4 accentActive;
    // The accent as a text color.
    ImVec4 link;
    // Dims the content behind a modal window.
    ImVec4 scrim;
}; // struct Palette

[[nodiscard]] ImVec4 Rgb(uint32_t rgb, float alpha = 1.0f)
{
    return ImVec4(
        static_cast<float>((rgb >> 16) & 0xFF) / 255.0f,
        static_cast<float>((rgb >> 8) & 0xFF) / 255.0f, static_cast<float>(rgb & 0xFF) / 255.0f,
        alpha);
}

// Colors written as #AARRGGBB, as the Fluent resources are.
[[nodiscard]] ImVec4 Argb(uint32_t argb)
{
    return Rgb(argb & 0xFFFFFF, static_cast<float>(argb >> 24) / 255.0f);
}

[[nodiscard]] ImVec4 WithAlpha(const ImVec4& color, float alpha)
{
    return ImVec4(color.x, color.y, color.z, alpha);
}

// The color of top drawn over base.
[[nodiscard]] ImVec4 Over(const ImVec4& top, const ImVec4& base)
{
    const float baseWeight = base.w * (1.0f - top.w);
    const float alpha = top.w + baseWeight;
    if (alpha <= 0.0f)
    {
        return ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
    }
    return ImVec4(
        (top.x * top.w + base.x * baseWeight) / alpha,
        (top.y * top.w + base.y * baseWeight) / alpha,
        (top.z * top.w + base.z * baseWeight) / alpha, alpha);
}

// WinUI theme resources of Windows 11, with the default blue accent: light themes use
// SystemAccentColorDark1 and dark themes SystemAccentColorLight2.
[[nodiscard]] Palette CreateFluentDesignPalette(bool dark)
{
    Palette palette;
    // SolidBackgroundFillColor Base, Secondary, and Tertiary; popups use the solid fallback
    // of the acrylic flyout background.
    palette.window = dark ? Rgb(0x202020) : Rgb(0xF3F3F3);
    palette.popup = dark ? Rgb(0x2C2C2C) : Rgb(0xF9F9F9);
    palette.titleBar = dark ? Rgb(0x1C1C1C) : Rgb(0xEEEEEE);
    palette.titleBarFocused = dark ? Rgb(0x282828) : Rgb(0xF9F9F9);
    // TextFillColor Primary and Secondary.
    palette.text = dark ? Argb(0xFFFFFFFF) : Argb(0xE4000000);
    palette.textSecondary = dark ? Argb(0xC5FFFFFF) : Argb(0x9E000000);
    // SurfaceStrokeColorDefault.
    palette.border = Argb(0x66757575);
    // ControlFillColor Default, Secondary, and Tertiary.
    palette.field = dark ? Argb(0x0FFFFFFF) : Argb(0xB3FFFFFF);
    palette.fieldHovered = dark ? Argb(0x15FFFFFF) : Argb(0x80F9F9F9);
    palette.fieldActive = dark ? Argb(0x08FFFFFF) : Argb(0x4DF9F9F9);
    palette.button = palette.field;
    palette.buttonHovered = palette.fieldHovered;
    palette.buttonActive = palette.fieldActive;
    // ControlAltFillColor Tertiary and Quarternary. Fluent marks a selected item with an
    // accent indicator that Dear ImGui does not draw, so these are its stronger subtle fills.
    palette.highlight = dark ? Argb(0x0BFFFFFF) : Argb(0x0F000000);
    palette.highlightHovered = dark ? Argb(0x12FFFFFF) : Argb(0x18000000);
    palette.highlightActive = Over(palette.highlightHovered, palette.highlight);
    // AccentFillColor Default, Secondary (90%), and Tertiary (80%).
    palette.accent = dark ? Rgb(0x4CC2FF) : Rgb(0x0067C0);
    palette.accentHovered = WithAlpha(palette.accent, 0.9f);
    palette.accentActive = WithAlpha(palette.accent, 0.8f);
    palette.link = palette.accent;
    // SmokeFillColorDefault.
    palette.scrim = Argb(0x4D000000);
    return palette;
}

// The system blue and gray scale of the Human Interface Guidelines, with the label,
// separator, and fill colors that UIKit derives from them.
[[nodiscard]] Palette CreateAppleHumanInterfacePalette(bool dark)
{
    const ImVec4 gray2 = dark ? Rgb(0x636366) : Rgb(0xAEAEB2);
    const ImVec4 gray3 = dark ? Rgb(0x48484A) : Rgb(0xC7C7CC);
    const ImVec4 gray4 = dark ? Rgb(0x3A3A3C) : Rgb(0xD1D1D6);
    const ImVec4 gray5 = dark ? Rgb(0x2C2C2E) : Rgb(0xE5E5EA);
    const ImVec4 gray6 = dark ? Rgb(0x1C1C1E) : Rgb(0xF2F2F7);
    const ImVec4 blue = dark ? Rgb(0x0091FF) : Rgb(0x0088FF);
    const ImVec4 fill = Rgb(0x787880, dark ? 0.36f : 0.20f);
    const ImVec4 secondaryFill = Rgb(0x787880, dark ? 0.32f : 0.16f);
    const ImVec4 tertiaryFill = Rgb(0x767680, dark ? 0.24f : 0.12f);

    Palette palette;
    palette.window = gray6;
    palette.popup = dark ? gray5 : Rgb(0xFFFFFF);
    palette.titleBar = gray5;
    palette.titleBarFocused = gray4;
    palette.text = dark ? Rgb(0xFFFFFF) : Rgb(0x000000);
    palette.textSecondary = dark ? Rgb(0xEBEBF5, 0.6f) : Rgb(0x3C3C43, 0.6f);
    palette.border = dark ? Rgb(0x545458, 0.6f) : Rgb(0x3C3C43, 0.29f);
    palette.field = dark ? gray5 : Rgb(0xFFFFFF);
    palette.fieldHovered = Over(tertiaryFill, palette.field);
    palette.fieldActive = Over(fill, palette.field);
    palette.button = tertiaryFill;
    palette.buttonHovered = secondaryFill;
    palette.buttonActive = fill;
    // Opaque steps of the gray scale, visible on both the window and popups.
    palette.highlight = dark ? gray4 : gray5;
    palette.highlightHovered = dark ? gray3 : gray4;
    palette.highlightActive = dark ? gray2 : gray3;
    // The guidelines define no hover state; a pressed control fades.
    palette.accent = blue;
    palette.accentHovered = WithAlpha(blue, 0.85f);
    palette.accentActive = WithAlpha(blue, 0.7f);
    palette.link = blue;
    palette.scrim = Rgb(0x000000, 0.4f);
    return palette;
}

// Material Design 3 baseline scheme (md.sys.color), with hover and pressed drawn as state
// layers: the content color over its container at md.sys.state opacity.
[[nodiscard]] Palette CreateMaterialDesign3Palette(bool dark)
{
    const ImVec4 surface = dark ? Rgb(0x141218) : Rgb(0xFEF7FF);
    const ImVec4 surfaceContainer = dark ? Rgb(0x211F26) : Rgb(0xF3EDF7);
    const ImVec4 surfaceContainerHigh = dark ? Rgb(0x2B2930) : Rgb(0xECE6F0);
    const ImVec4 surfaceContainerHighest = dark ? Rgb(0x36343B) : Rgb(0xE6E0E9);
    const ImVec4 onSurface = dark ? Rgb(0xE6E0E9) : Rgb(0x1D1B20);
    const ImVec4 onSurfaceVariant = dark ? Rgb(0xCAC4D0) : Rgb(0x49454F);
    const ImVec4 outlineVariant = dark ? Rgb(0x49454F) : Rgb(0xCAC4D0);
    const ImVec4 primary = dark ? Rgb(0xD0BCFF) : Rgb(0x6750A4);
    const ImVec4 onPrimary = dark ? Rgb(0x381E72) : Rgb(0xFFFFFF);
    const ImVec4 primaryContainer = dark ? Rgb(0x4F378B) : Rgb(0xEADDFF);
    const ImVec4 secondaryContainer = dark ? Rgb(0x4A4458) : Rgb(0xE8DEF8);
    const ImVec4 onSecondaryContainer = dark ? Rgb(0xE8DEF8) : Rgb(0x1D192B);
    constexpr float HoverOpacity = 0.08f;
    constexpr float PressedOpacity = 0.12f;
    const auto withStateLayer = [](const ImVec4& container, const ImVec4& content, float opacity)
    { return Over(WithAlpha(content, opacity), container); };

    Palette palette;
    palette.window = surface;
    palette.popup = surfaceContainer;
    palette.titleBar = surfaceContainerHigh;
    palette.titleBarFocused = primaryContainer;
    palette.text = onSurface;
    palette.textSecondary = onSurfaceVariant;
    palette.border = outlineVariant;
    // Filled text field.
    palette.field = surfaceContainerHighest;
    palette.fieldHovered = withStateLayer(surfaceContainerHighest, onSurface, HoverOpacity);
    palette.fieldActive = withStateLayer(surfaceContainerHighest, onSurface, PressedOpacity);
    // Filled tonal button; the same container marks selected list items.
    palette.button = secondaryContainer;
    palette.buttonHovered = withStateLayer(secondaryContainer, onSecondaryContainer, HoverOpacity);
    palette.buttonActive = withStateLayer(secondaryContainer, onSecondaryContainer, PressedOpacity);
    palette.highlight = palette.button;
    palette.highlightHovered = palette.buttonHovered;
    palette.highlightActive = palette.buttonActive;
    palette.accent = primary;
    palette.accentHovered = withStateLayer(primary, onPrimary, HoverOpacity);
    palette.accentActive = withStateLayer(primary, onPrimary, PressedOpacity);
    palette.link = primary;
    palette.scrim = Rgb(0x000000, 0.32f);
    return palette;
}

// Spectrum 2 design tokens: the gray scale by its token number, and the blue accent.
[[nodiscard]] Palette CreateAdobeSpectrumPalette(bool dark)
{
    const ImVec4 gray25 = dark ? Rgb(0x111111) : Rgb(0xFFFFFF);
    const ImVec4 gray50 = dark ? Rgb(0x1B1B1B) : Rgb(0xF8F8F8);
    const ImVec4 gray75 = dark ? Rgb(0x222222) : Rgb(0xF3F3F3);
    const ImVec4 gray100 = dark ? Rgb(0x2C2C2C) : Rgb(0xE9E9E9);
    const ImVec4 gray200 = dark ? Rgb(0x323232) : Rgb(0xE1E1E1);
    const ImVec4 gray300 = dark ? Rgb(0x393939) : Rgb(0xDADADA);
    const ImVec4 gray400 = dark ? Rgb(0x444444) : Rgb(0xC6C6C6);
    const ImVec4 gray700 = dark ? Rgb(0xAFAFAF) : Rgb(0x505050);
    const ImVec4 gray800 = dark ? Rgb(0xDBDBDB) : Rgb(0x292929);

    Palette palette;
    // background-layer-1-color and background-elevated-color.
    palette.window = gray50;
    palette.popup = dark ? gray75 : gray25;
    palette.titleBar = gray75;
    palette.titleBarFocused = gray100;
    // neutral-content-color-default and neutral-subdued-content-color-default.
    palette.text = gray800;
    palette.textSecondary = gray700;
    palette.border = gray300;
    palette.field = gray25;
    palette.fieldHovered = gray75;
    palette.fieldActive = gray100;
    palette.button = gray100;
    palette.buttonHovered = gray200;
    palette.buttonActive = gray300;
    // menu-item-background-color-hover, and the next steps of the gray scale.
    palette.highlight = dark ? gray200 : gray100;
    palette.highlightHovered = dark ? gray300 : gray200;
    palette.highlightActive = dark ? gray400 : gray300;
    // accent-background-color default, hover, and down: blue-900 and blue-1000 in light
    // themes, blue-800 and blue-700 in dark themes.
    palette.accent = dark ? Rgb(0x4069FD) : Rgb(0x3B63FB);
    palette.accentHovered = dark ? Rgb(0x345BF8) : Rgb(0x274DEA);
    palette.accentActive = palette.accentHovered;
    // accent-content-color-default: blue-900.
    palette.link = dark ? Rgb(0x5681FF) : Rgb(0x3B63FB);
    // overlay-color at overlay-opacity.
    palette.scrim = Rgb(0x000000, dark ? 0.6f : 0.4f);
    return palette;
}

void ApplyPalette(ImGuiStyle& style, const Palette& palette)
{
    const ImVec4 transparent(0.0f, 0.0f, 0.0f, 0.0f);
    ImVec4* colors = style.Colors;
    colors[ImGuiCol_Text] = palette.text;
    colors[ImGuiCol_TextDisabled] = palette.textSecondary;
    colors[ImGuiCol_WindowBg] = palette.window;
    colors[ImGuiCol_ChildBg] = transparent;
    colors[ImGuiCol_PopupBg] = palette.popup;
    colors[ImGuiCol_Border] = palette.border;
    colors[ImGuiCol_BorderShadow] = transparent;
    colors[ImGuiCol_FrameBg] = palette.field;
    colors[ImGuiCol_FrameBgHovered] = palette.fieldHovered;
    colors[ImGuiCol_FrameBgActive] = palette.fieldActive;
    colors[ImGuiCol_TitleBg] = palette.titleBar;
    colors[ImGuiCol_TitleBgActive] = palette.titleBarFocused;
    colors[ImGuiCol_TitleBgCollapsed] = palette.titleBar;
    colors[ImGuiCol_MenuBarBg] = palette.titleBar;
    // Overlay scrollbars: a translucent grab without a track.
    colors[ImGuiCol_ScrollbarBg] = transparent;
    colors[ImGuiCol_ScrollbarGrab] = WithAlpha(palette.text, 0.25f);
    colors[ImGuiCol_ScrollbarGrabHovered] = WithAlpha(palette.text, 0.4f);
    colors[ImGuiCol_ScrollbarGrabActive] = WithAlpha(palette.text, 0.55f);
    // The mark is also the dot of a radio button, which is drawn on the field color, so a
    // checked box is tinted rather than filled with the accent. A stronger tint leaves the
    // mark too little contrast in light schemes.
    colors[ImGuiCol_CheckMark] = palette.accent;
    colors[ImGuiCol_CheckboxSelectedBg] = Over(WithAlpha(palette.accent, 0.1f), palette.field);
    colors[ImGuiCol_SliderGrab] = palette.accent;
    colors[ImGuiCol_SliderGrabActive] = palette.accentActive;
    colors[ImGuiCol_Button] = palette.button;
    colors[ImGuiCol_ButtonHovered] = palette.buttonHovered;
    colors[ImGuiCol_ButtonActive] = palette.buttonActive;
    colors[ImGuiCol_Header] = palette.highlight;
    colors[ImGuiCol_HeaderHovered] = palette.highlightHovered;
    colors[ImGuiCol_HeaderActive] = palette.highlightActive;
    colors[ImGuiCol_Separator] = palette.border;
    colors[ImGuiCol_SeparatorHovered] = palette.accentHovered;
    colors[ImGuiCol_SeparatorActive] = palette.accentActive;
    colors[ImGuiCol_ResizeGrip] = palette.border;
    colors[ImGuiCol_ResizeGripHovered] = palette.accentHovered;
    colors[ImGuiCol_ResizeGripActive] = palette.accentActive;
    colors[ImGuiCol_InputTextCursor] = palette.text;
    // Tabs are plain text until hovered or selected; the accent line marks the focused bar.
    colors[ImGuiCol_TabHovered] = palette.highlightHovered;
    colors[ImGuiCol_Tab] = transparent;
    colors[ImGuiCol_TabSelected] = palette.highlight;
    colors[ImGuiCol_TabSelectedOverline] = palette.accent;
    colors[ImGuiCol_TabDimmed] = transparent;
    colors[ImGuiCol_TabDimmedSelected] = palette.highlight;
    colors[ImGuiCol_TabDimmedSelectedOverline] = palette.border;
    colors[ImGuiCol_PlotLines] = palette.accent;
    colors[ImGuiCol_PlotLinesHovered] = palette.accentHovered;
    colors[ImGuiCol_PlotHistogram] = palette.accent;
    colors[ImGuiCol_PlotHistogramHovered] = palette.accentHovered;
    colors[ImGuiCol_TableHeaderBg] = palette.titleBar;
    // Table borders overlap where they cross, so they are made opaque.
    colors[ImGuiCol_TableBorderStrong] = Over(palette.border, palette.window);
    colors[ImGuiCol_TableBorderLight] =
        Over(WithAlpha(palette.border, palette.border.w * 0.5f), palette.window);
    colors[ImGuiCol_TableRowBg] = transparent;
    colors[ImGuiCol_TableRowBgAlt] = WithAlpha(palette.text, 0.04f);
    colors[ImGuiCol_TextLink] = palette.link;
    // Faint enough for the text to stay readable on the light accents of dark schemes.
    colors[ImGuiCol_TextSelectedBg] = WithAlpha(palette.accent, 0.2f);
    colors[ImGuiCol_TreeLines] = palette.border;
    colors[ImGuiCol_DragDropTarget] = palette.accent;
    colors[ImGuiCol_DragDropTargetBg] = transparent;
    colors[ImGuiCol_UnsavedMarker] = palette.text;
    colors[ImGuiCol_NavCursor] = palette.accent;
    colors[ImGuiCol_NavWindowingHighlight] = WithAlpha(palette.text, 0.7f);
    colors[ImGuiCol_NavWindowingDimBg] = palette.scrim;
    colors[ImGuiCol_ModalWindowDimBg] = palette.scrim;
}

// Sizes shared by the design systems: spacing on their 4-pixel grid, thin overlay
// scrollbars, and fully rounded scrollbar and slider grabs.
void ApplyCommonSizes(ImGuiStyle& style)
{
    style.WindowPadding = ImVec2(12.0f, 12.0f);
    style.ItemSpacing = ImVec2(8.0f, 8.0f);
    style.ItemInnerSpacing = ImVec2(8.0f, 4.0f);
    style.CellPadding = ImVec2(8.0f, 4.0f);
    style.ScrollbarSize = 12.0f;
    style.ScrollbarRounding = 6.0f;
    style.GrabMinSize = 12.0f;
    style.GrabRounding = 12.0f;
    style.SeparatorTextBorderSize = 1.0f;
    style.TabBarOverlineSize = 2.0f;
    style.WindowBorderSize = 1.0f;
    style.ChildBorderSize = 1.0f;
    style.PopupBorderSize = 1.0f;
}

} // namespace

void SetGuiStyle(ImGuiStyle& style, GuiStylePreset stylePreset, GuiColorScheme colorScheme)
{
    const bool dark = (colorScheme == GuiColorScheme::Dark);
    const float fontSizeBase = style.FontSizeBase;
    const float fontScaleMain = style.FontScaleMain;
    const float fontScaleDpi = style.FontScaleDpi;
    // Start from the defaults, so that nothing of the previous style or its scaling remains.
    style = ImGuiStyle();
    style.FontSizeBase = fontSizeBase;
    style.FontScaleMain = fontScaleMain;
    style.FontScaleDpi = fontScaleDpi;
    if (stylePreset == GuiStylePreset::DearImGui)
    {
        // The defaults are the dark style.
        if (!dark)
        {
            ImGui::StyleColorsLight(&style);
        }
        return;
    }
    ApplyCommonSizes(style);
    switch (stylePreset)
    {
    case GuiStylePreset::FluentDesign:
        ApplyPalette(style, CreateFluentDesignPalette(dark));
        // ControlCornerRadius (4), OverlayCornerRadius (8), and the button padding of WinUI.
        style.WindowRounding = 8.0f;
        style.ChildRounding = 4.0f;
        style.PopupRounding = 8.0f;
        style.FrameRounding = 4.0f;
        style.TabRounding = 4.0f;
        style.MenuItemRounding = 4.0f;
        style.FramePadding = ImVec2(11.0f, 5.0f);
        style.FrameBorderSize = 1.0f;
        style.DisabledAlpha = 0.36f;
        break;
    case GuiStylePreset::AppleHumanInterface:
        ApplyPalette(style, CreateAppleHumanInterfacePalette(dark));
        // macOS proportions: 10 for windows, 6 for controls, centered window titles.
        style.WindowRounding = 10.0f;
        style.ChildRounding = 8.0f;
        style.PopupRounding = 8.0f;
        style.FrameRounding = 6.0f;
        style.TabRounding = 6.0f;
        style.MenuItemRounding = 5.0f;
        style.FramePadding = ImVec2(10.0f, 4.0f);
        style.FrameBorderSize = 1.0f;
        style.WindowTitleAlign = ImVec2(0.5f, 0.5f);
        style.DisabledAlpha = 0.3f;
        break;
    case GuiStylePreset::MaterialDesign3:
        ApplyPalette(style, CreateMaterialDesign3Palette(dark));
        // Shape scale: small (8) for controls, medium (12) for windows, extra small (4) for
        // menus, whose items are not rounded. Tonal containers need no outline. Disabled
        // content is 38% opaque.
        style.WindowRounding = 12.0f;
        style.ChildRounding = 12.0f;
        style.PopupRounding = 4.0f;
        style.FrameRounding = 8.0f;
        style.TabRounding = 8.0f;
        style.FramePadding = ImVec2(12.0f, 8.0f);
        style.FrameBorderSize = 0.0f;
        style.DisabledAlpha = 0.38f;
        break;
    case GuiStylePreset::AdobeSpectrum:
        ApplyPalette(style, CreateAdobeSpectrumPalette(dark));
        // corner-radius-medium-default (8) for controls, large-default (10) for containers,
        // component-edge-to-text-100 (12), and opacity-disabled.
        style.WindowRounding = 10.0f;
        style.ChildRounding = 8.0f;
        style.PopupRounding = 10.0f;
        style.FrameRounding = 8.0f;
        style.TabRounding = 8.0f;
        style.MenuItemRounding = 8.0f;
        style.FramePadding = ImVec2(12.0f, 6.0f);
        style.FrameBorderSize = 1.0f;
        style.DisabledAlpha = 0.3f;
        break;
    default:
        assert(false && "Unknown GuiStylePreset");
        break;
    }
    // Sizes that Dear ImGui expects to follow the frame padding and rounding.
    style.SeparatorTextPadding.y = style.FramePadding.y;
    style.ColumnsMinSpacing = style.FramePadding.x + 2.0f;
    style.DragDropTargetRounding = style.FrameRounding;
}

} // namespace sd
