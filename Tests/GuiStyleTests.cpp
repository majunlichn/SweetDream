#include <SweetDream/Gui/GuiStyle.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <string>

namespace
{

// The opaque color seen where top is drawn over an opaque base.
[[nodiscard]] ImVec4 Composite(const ImVec4& top, const ImVec4& base)
{
    return ImVec4(
        top.x * top.w + base.x * (1.0f - top.w), top.y * top.w + base.y * (1.0f - top.w),
        top.z * top.w + base.z * (1.0f - top.w), 1.0f);
}

// Relative luminance and contrast ratio as defined by WCAG 2.
[[nodiscard]] float GetRelativeLuminance(const ImVec4& color)
{
    const auto linearize = [](float channel)
    {
        return (channel <= 0.04045f) ? (channel / 12.92f)
                                     : std::pow((channel + 0.055f) / 1.055f, 2.4f);
    };
    return 0.2126f * linearize(color.x) + 0.7152f * linearize(color.y) +
           0.0722f * linearize(color.z);
}

// The contrast of content drawn on an opaque background.
[[nodiscard]] float GetContrastRatio(const ImVec4& content, const ImVec4& background)
{
    const float contentLuminance = GetRelativeLuminance(Composite(content, background));
    const float backgroundLuminance = GetRelativeLuminance(background);
    return (std::max(contentLuminance, backgroundLuminance) + 0.05f) /
           (std::min(contentLuminance, backgroundLuminance) + 0.05f);
}

struct NamedStylePreset
{
    sd::GuiStylePreset stylePreset;
    const char* name;
}; // struct NamedStylePreset

// The presets with colors of this framework; DearImGui keeps those of Dear ImGui.
constexpr NamedStylePreset StylePresets[] = {
    {sd::GuiStylePreset::FluentDesign, "FluentDesign"},
    {sd::GuiStylePreset::AppleHumanInterface, "AppleHumanInterface"},
    {sd::GuiStylePreset::MaterialDesign3, "MaterialDesign3"},
    {sd::GuiStylePreset::AdobeSpectrum, "AdobeSpectrum"},
};

} // namespace

TEST(GuiStyle, TextAndMarksStayReadableOnEverySurface)
{
    // WCAG 2 minimum contrast: 4.5 for text, 3 for secondary hints and graphical marks.
    constexpr float TextContrast = 4.5f;
    constexpr float MarkContrast = 3.0f;

    for (const NamedStylePreset& entry : StylePresets)
    {
        for (const sd::GuiColorScheme colorScheme :
             {sd::GuiColorScheme::Light, sd::GuiColorScheme::Dark})
        {
            const bool dark = (colorScheme == sd::GuiColorScheme::Dark);
            SCOPED_TRACE(std::string(entry.name) + (dark ? " dark" : " light"));
            ImGuiStyle style;
            sd::SetGuiStyle(style, entry.stylePreset, colorScheme);
            const ImVec4* colors = style.Colors;
            const ImVec4 window = colors[ImGuiCol_WindowBg];
            const ImVec4 popup = colors[ImGuiCol_PopupBg];

            // The scheme decides which of the window and its text is the bright one.
            {
                ASSERT_EQ(window.w, 1.0f);
                ASSERT_EQ(popup.w, 1.0f);
                EXPECT_EQ(
                    GetRelativeLuminance(window) <
                        GetRelativeLuminance(Composite(colors[ImGuiCol_Text], window)),
                    dark);
            }

            // Text on windows and popups, and on every widget state drawn over them. Many
            // of those colors are translucent, so they are judged as they appear.
            {
                constexpr ImGuiCol WidgetColors[] = {
                    ImGuiCol_FrameBg,       ImGuiCol_FrameBgHovered, ImGuiCol_FrameBgActive,
                    ImGuiCol_Button,        ImGuiCol_ButtonHovered,  ImGuiCol_ButtonActive,
                    ImGuiCol_Header,        ImGuiCol_HeaderHovered,  ImGuiCol_HeaderActive,
                    ImGuiCol_Tab,           ImGuiCol_TabHovered,     ImGuiCol_TabSelected,
                    ImGuiCol_TitleBg,       ImGuiCol_TitleBgActive,  ImGuiCol_MenuBarBg,
                    ImGuiCol_TableHeaderBg, ImGuiCol_TableRowBgAlt,  ImGuiCol_CheckboxSelectedBg,
                };
                for (const ImVec4& surface : {window, popup})
                {
                    EXPECT_GE(GetContrastRatio(colors[ImGuiCol_Text], surface), TextContrast);
                    EXPECT_GE(
                        GetContrastRatio(colors[ImGuiCol_TextDisabled], surface), MarkContrast);
                    for (const ImGuiCol widgetColor : WidgetColors)
                    {
                        EXPECT_GE(
                            GetContrastRatio(
                                colors[ImGuiCol_Text], Composite(colors[widgetColor], surface)),
                            TextContrast)
                            << ImGui::GetStyleColorName(widgetColor);
                    }
                }
            }

            // Selected text in an input being edited, and links on windows and popups. Links
            // are in each system's accent, which is only held to the contrast of a mark:
            // Apple's system blue does not reach that of text.
            {
                const ImVec4 field = Composite(colors[ImGuiCol_FrameBgActive], window);
                EXPECT_GE(
                    GetContrastRatio(
                        colors[ImGuiCol_Text], Composite(colors[ImGuiCol_TextSelectedBg], field)),
                    TextContrast);
                for (const ImVec4& surface : {window, popup})
                {
                    EXPECT_GE(GetContrastRatio(colors[ImGuiCol_TextLink], surface), MarkContrast);
                }
            }

            // The check mark is drawn on a checked box, and as a radio button's dot on the
            // plain frame color; slider grabs are drawn on the frame color too.
            {
                for (const ImGuiCol frameColor : {ImGuiCol_CheckboxSelectedBg, ImGuiCol_FrameBg})
                {
                    const ImVec4 frame = Composite(colors[frameColor], window);
                    EXPECT_GE(GetContrastRatio(colors[ImGuiCol_CheckMark], frame), MarkContrast)
                        << ImGui::GetStyleColorName(frameColor);
                }
                EXPECT_GE(
                    GetContrastRatio(
                        colors[ImGuiCol_SliderGrab], Composite(colors[ImGuiCol_FrameBg], window)),
                    MarkContrast);
            }
        }
    }
}
