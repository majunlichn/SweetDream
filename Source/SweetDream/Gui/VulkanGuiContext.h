#pragma once

#include <SweetDream/GPU/Vulkan/VulkanCommon.h>
#include <SweetDream/Gui/Font.h>
#include <SweetDream/Gui/GuiStyle.h>

#include <imgui.h>

#include <SDL3/SDL_events.h>

struct ImPlotContext;

namespace sd
{

class VulkanCommandBuffer;
class VulkanDescriptorPool;
class VulkanWindow;

// Dear ImGui context bound to a VulkanWindow (SDL3 platform + Vulkan renderer).
// Record with Render() inside a non-MSAA dynamic-rendering pass whose color
// attachment format is provided by the window swapchain / OnRenderTargetChanged().
class VulkanGuiContext
{
public:
    VulkanGuiContext();
    ~VulkanGuiContext();

    VulkanGuiContext(const VulkanGuiContext&) = delete;
    VulkanGuiContext& operator=(const VulkanGuiContext&) = delete;
    VulkanGuiContext(VulkanGuiContext&&) = delete;
    VulkanGuiContext& operator=(VulkanGuiContext&&) = delete;

    // Window must already have a device and swapchain (queue, frame lag, color format).
    // descriptorPool is optional: if null, ImGui creates a minimal internal pool.
    // A user pool must have VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT, and
    // at least IMGUI_IMPL_VULKAN_MINIMUM_SAMPLED_IMAGE_POOL_SIZE SAMPLED_IMAGE
    // descriptors plus IMGUI_IMPL_VULKAN_MINIMUM_SAMPLER_POOL_SIZE SAMPLER
    // descriptors (see imgui_impl_vulkan.h; currently 8 and 2).
    [[nodiscard]] bool Init(VulkanWindow* window);
    [[nodiscard]] bool Init(VulkanWindow* window, rad::Ref<VulkanDescriptorPool> descriptorPool);
    void Shutdown();

    [[nodiscard]] VulkanWindow* GetWindow() const noexcept { return m_window; }

    [[nodiscard]] ImGuiIO& GetIO() const;
    [[nodiscard]] ImGuiStyle& GetStyle() const;
    // Replaces the style with one given for scale 1, such as SetGuiStyle sets (see
    // GuiStyle.h) or a default ImGuiStyle: its sizes are scaled for the window's display, and
    // the font size and scale in use are kept. Call between frames. Init sets the DearImGui
    // preset with its dark colors.
    void SetStyle(const ImGuiStyle& style);
    // Sets a style preset: SetGuiStyle followed by SetStyle.
    void SetStyle(GuiStylePreset stylePreset, GuiColorScheme colorScheme = GuiColorScheme::Dark);

    // Adds one font covering English and the given languages to this context's atlas, as
    // FontLibrary::AddFonts does. The first font added becomes the default; ImGui embeds a default
    // font if none are added. Font files are shared between the fonts added here.
    ImFont* AddFonts(rad::Span<const FontLanguage> languages = {}, const FontOptions& options = {});
    // For FindFont and MergeFonts with GetIO().Fonts, sharing font files with AddFonts. The
    // library is kept for the lifetime of this object, beyond Shutdown().
    [[nodiscard]] FontLibrary& GetFontLibrary() noexcept { return m_fontLibrary; }

    ImFont* AddFontFromFileTTF(
        const char* filename, float sizePixels = 0.0f, const ImFontConfig* fontCfg = nullptr,
        const ImWchar* glyphRanges = nullptr);

    // Feed SDL events before NewFrame(). Check GetIO().WantCapture* to gate app input.
    bool ProcessEvent(const SDL_Event& event);

    void NewFrame();
    // Requires an active non-MSAA color attachment matching the Init/OnRenderTargetChanged format.
    void Render(VulkanCommandBuffer* commandBuffer);

    // Rebuild the ImGui pipeline when the UI color attachment format changes.
    // No-op if unchanged. Device should be idle (e.g. after recreating the target).
    // When switching between sRGB and non-sRGB, re-register any custom ImGui Vulkan textures.
    void OnRenderTargetChanged(vk::Format colorFormat);

    // Call after VulkanWindow has recreated the swapchain (device idle).
    // ImGui's in-flight buffer count follows MaxFrameLag, not swapchain image
    // count, so this is a no-op unless that lag changes. Format: OnRenderTargetChanged().
    void OnSwapchainRecreated();

private:
    [[nodiscard]] bool InitVulkanBackend();
    void MakeCurrent() const;
    void CreateMainPipeline();

    // Non-owning; the window must outlive this initialized context.
    VulkanWindow* m_window = nullptr;
    ImGuiContext* m_imgui = nullptr;
    ImPlotContext* m_implot = nullptr;
    // Holds the font data the atlas of m_imgui reads; Shutdown() destroys that atlas first.
    FontLibrary m_fontLibrary;
    rad::Ref<VulkanDescriptorPool> m_descriptorPool;
    vk::Format m_colorFormat = vk::Format::eUndefined;
}; // class VulkanGuiContext

} // namespace sd
