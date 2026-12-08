#include <SweetDream/Gui/VulkanGuiContext.h>
#include <SweetDream/Gui/VulkanWindow.h>

#include <SweetDream/GPU/Vulkan/VulkanCommand.h>
#include <SweetDream/GPU/Vulkan/VulkanDescriptor.h>
#include <SweetDream/GPU/Vulkan/VulkanDevice.h>
#include <SweetDream/GPU/Vulkan/VulkanInstance.h>
#include <SweetDream/GPU/Vulkan/VulkanQueue.h>
#include <SweetDream/Core/IO/Logging.h>

#include <imgui_impl_sdl3.h>
#include <imgui_impl_vulkan.h>
#include <implot.h>

#include <algorithm>
#include <cassert>
#include <exception>
#include <stdexcept>
#include <utility>

namespace sd
{
namespace
{

constexpr uint32_t ImGuiLinearOutputSpirv[] =
#include "Generated/SweetDream/Gui/ImGuiLinearOutput.inc"
    ;

void CheckVkResult(VkResult err)
{
    if (err < 0)
    {
        SD_LOG(err, "ImGui Vulkan: {}", vk::to_string(static_cast<vk::Result>(err)));
    }
}

} // namespace

VulkanGuiContext::VulkanGuiContext() = default;

VulkanGuiContext::~VulkanGuiContext()
{
    Shutdown();
}

bool VulkanGuiContext::Init(VulkanWindow* window)
{
    return Init(window, {});
}

bool VulkanGuiContext::Init(VulkanWindow* window, rad::Ref<VulkanDescriptorPool> descriptorPool)
{
    if (m_imgui != nullptr)
    {
        SD_LOG(err, "VulkanGuiContext::Init called while already initialized");
        return false;
    }
    if ((window == nullptr) || !window->IsCreated())
    {
        SD_LOG(err, "VulkanGuiContext::Init requires a created window");
        return false;
    }
    if ((window->GetDevice() == nullptr) || (window->GetSwapchain() == nullptr))
    {
        SD_LOG(err, "VulkanGuiContext::Init requires a window with a device and swapchain");
        return false;
    }
    const vk::Format colorFormat = window->GetSwapchain()->GetImageFormat();
    if (colorFormat == vk::Format::eUndefined)
    {
        SD_LOG(err, "VulkanGuiContext::Init requires a valid swapchain color format");
        return false;
    }

    VulkanDevice* device = window->GetDevice();
    VulkanInstance* instance = device->GetInstance();
    if (instance == nullptr)
    {
        SD_LOG(err, "VulkanGuiContext requires a Vulkan instance");
        return false;
    }
    if (!device->HasQueueFamily(VulkanQueueFamily::Graphics))
    {
        SD_LOG(err, "VulkanGuiContext requires a graphics queue");
        return false;
    }
    const uint32_t frameLag = window->GetMaxFrameLag();
    if (frameLag < 2)
    {
        SD_LOG(err, "VulkanGuiContext requires window MaxFrameLag >= 2 (got {})", frameLag);
        return false;
    }
    if (descriptorPool)
    {
        if (descriptorPool->GetDevice() != device)
        {
            SD_LOG(err, "VulkanGuiContext descriptor pool must belong to the window device");
            return false;
        }
        if (!HasAllBits(
                descriptorPool->GetFlags(), vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet))
        {
            SD_LOG(
                err, "VulkanGuiContext descriptor pool requires "
                     "VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT");
            return false;
        }
    }

    m_window = window;
    m_descriptorPool = std::move(descriptorPool);
    m_colorFormat = colorFormat;

    IMGUI_CHECKVERSION();
    m_imgui = ImGui::CreateContext();
    if (m_imgui == nullptr)
    {
        SD_LOG(err, "ImGui::CreateContext failed");
        Shutdown();
        return false;
    }
    m_implot = ImPlot::CreateContext();
    if (m_implot == nullptr)
    {
        SD_LOG(err, "ImPlot::CreateContext failed");
        Shutdown();
        return false;
    }

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    SetStyle(GuiStylePreset::DearImGui);

    if (!ImGui_ImplSDL3_InitForVulkan(m_window->GetHandle()))
    {
        SD_LOG(err, "ImGui_ImplSDL3_InitForVulkan failed");
        Shutdown();
        return false;
    }

    if (!ImGui_ImplVulkan_LoadFunctions(
            static_cast<uint32_t>(device->GetApiVersion()),
            [](const char* functionName, void* userData) -> PFN_vkVoidFunction
            { return static_cast<VulkanInstance*>(userData)->GetProcAddr(functionName); },
            instance))
    {
        SD_LOG(err, "ImGui_ImplVulkan_LoadFunctions failed");
        Shutdown();
        return false;
    }

    if (!InitVulkanBackend())
    {
        Shutdown();
        return false;
    }
    return true;
}

bool VulkanGuiContext::InitVulkanBackend()
{
    VulkanDevice* device = m_window->GetDevice();
    const uint32_t frameLag = m_window->GetMaxFrameLag();
    ImGui_ImplVulkan_InitInfo initInfo = {};
    initInfo.ApiVersion = static_cast<uint32_t>(device->GetApiVersion());
    initInfo.Instance = static_cast<VkInstance>(device->GetInstance()->GetHandle());
    initInfo.PhysicalDevice = static_cast<VkPhysicalDevice>(device->GetPhysicalDevice());
    initInfo.Device = static_cast<VkDevice>(device->GetHandle());
    initInfo.QueueFamily = device->GetQueueFamilyIndex(VulkanQueueFamily::Graphics);
    initInfo.Queue = device->GetQueue(VulkanQueueFamily::Graphics)->GetHandle();
    if (m_descriptorPool)
    {
        initInfo.DescriptorPool = static_cast<VkDescriptorPool>(m_descriptorPool->GetHandle());
    }
    else
    {
        initInfo.DescriptorPoolSize = IMGUI_IMPL_VULKAN_MINIMUM_SAMPLED_IMAGE_POOL_SIZE;
    }
    // Vertex/index buffer ring and texture-destroy delay: frames in flight, not swapchain images.
    initInfo.MinImageCount = frameLag;
    initInfo.ImageCount = frameLag;

    initInfo.UseDynamicRendering = true;
    initInfo.PipelineInfoMain.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
    initInfo.PipelineInfoMain.PipelineRenderingCreateInfo.sType =
        VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO_KHR;
    initInfo.PipelineInfoMain.PipelineRenderingCreateInfo.colorAttachmentCount = 1;
    initInfo.PipelineInfoMain.PipelineRenderingCreateInfo.pColorAttachmentFormats =
        reinterpret_cast<const VkFormat*>(&m_colorFormat);

    initInfo.CheckVkResultFn = &CheckVkResult;
    if (IsSrgbColorFormat(m_colorFormat))
    {
        initInfo.CustomShaderFragCreateInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        initInfo.CustomShaderFragCreateInfo.codeSize = sizeof(ImGuiLinearOutputSpirv);
        initInfo.CustomShaderFragCreateInfo.pCode = ImGuiLinearOutputSpirv;
    }

    if (!ImGui_ImplVulkan_Init(&initInfo))
    {
        SD_LOG(err, "ImGui_ImplVulkan_Init failed");
        return false;
    }

    return true;
}

void VulkanGuiContext::Shutdown()
{
    if (m_imgui == nullptr)
    {
        m_descriptorPool.reset();
        m_window = nullptr;
        m_colorFormat = vk::Format::eUndefined;
        return;
    }

    MakeCurrent();
    ImGuiIO& io = ImGui::GetIO();

    if ((io.BackendRendererUserData != nullptr) && (m_window != nullptr) &&
        (m_window->GetDevice() != nullptr))
    {
        try
        {
            m_window->WaitIdle();
        }
        catch (const std::exception& exception)
        {
            SD_LOG(err, "VulkanGuiContext::Shutdown WaitIdle failed: {}", exception.what());
        }
    }

    if (io.BackendRendererUserData != nullptr)
    {
        ImGui_ImplVulkan_Shutdown();
    }
    if (io.BackendPlatformUserData != nullptr)
    {
        ImGui_ImplSDL3_Shutdown();
    }

    if (m_implot != nullptr)
    {
        ImPlot::DestroyContext(m_implot);
        m_implot = nullptr;
    }
    ImGui::DestroyContext(m_imgui);
    m_imgui = nullptr;
    m_descriptorPool.reset();
    m_window = nullptr;
    m_colorFormat = vk::Format::eUndefined;
}

void VulkanGuiContext::MakeCurrent() const
{
    assert(m_imgui != nullptr);
    ImGui::SetCurrentContext(m_imgui);
    if (m_implot != nullptr)
    {
        ImPlot::SetCurrentContext(m_implot);
    }
}

ImGuiIO& VulkanGuiContext::GetIO() const
{
    MakeCurrent();
    return ImGui::GetIO();
}

ImGuiStyle& VulkanGuiContext::GetStyle() const
{
    MakeCurrent();
    return ImGui::GetStyle();
}

void VulkanGuiContext::SetStyle(const ImGuiStyle& style)
{
    MakeCurrent();
    ImGuiStyle& currentStyle = ImGui::GetStyle();
    const float fontSizeBase = currentStyle.FontSizeBase;
    const float fontScaleMain = currentStyle.FontScaleMain;
    const float displayScale = std::max(m_window->GetDisplayScale(), 1.0f);
    currentStyle = style;
    currentStyle.ScaleAllSizes(displayScale);
    currentStyle.FontSizeBase = fontSizeBase;
    currentStyle.FontScaleMain = fontScaleMain;
    currentStyle.FontScaleDpi = displayScale;
}

void VulkanGuiContext::SetStyle(GuiStylePreset stylePreset, GuiColorScheme colorScheme)
{
    ImGuiStyle style;
    SetGuiStyle(style, stylePreset, colorScheme);
    SetStyle(style);
}

ImFont* VulkanGuiContext::AddFonts(
    rad::Span<const FontLanguage> languages, const FontOptions& options)
{
    MakeCurrent();
    return m_fontLibrary.AddFonts(ImGui::GetIO().Fonts, languages, options);
}

ImFont* VulkanGuiContext::AddFontFromFileTTF(
    const char* filename, float sizePixels, const ImFontConfig* fontCfg, const ImWchar* glyphRanges)
{
    assert(filename != nullptr);
    MakeCurrent();
    ImFont* font =
        ImGui::GetIO().Fonts->AddFontFromFileTTF(filename, sizePixels, fontCfg, glyphRanges);
    if (font == nullptr)
    {
        SD_LOG(err, "VulkanGuiContext::AddFontFromFileTTF failed to load '{}'", filename);
    }
    return font;
}

bool VulkanGuiContext::ProcessEvent(const SDL_Event& event)
{
    if (m_imgui == nullptr)
    {
        return false;
    }

    MakeCurrent();
    return ImGui_ImplSDL3_ProcessEvent(&event);
}

void VulkanGuiContext::NewFrame()
{
    MakeCurrent();
    ImGui_ImplVulkan_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
}

void VulkanGuiContext::Render(VulkanCommandBuffer* commandBuffer)
{
    assert(commandBuffer != nullptr);
    MakeCurrent();

    ImGui::Render();
    ImDrawData* drawData = ImGui::GetDrawData();
    if ((drawData == nullptr) || (drawData->DisplaySize.x <= 0.0f) ||
        (drawData->DisplaySize.y <= 0.0f))
    {
        return;
    }

    ImGui_ImplVulkan_RenderDrawData(
        drawData, static_cast<VkCommandBuffer>(commandBuffer->GetHandle()));
}

void VulkanGuiContext::CreateMainPipeline()
{
    ImGui_ImplVulkan_PipelineInfo pipelineInfo = {};
    pipelineInfo.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
    pipelineInfo.PipelineRenderingCreateInfo.sType =
        VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO_KHR;
    pipelineInfo.PipelineRenderingCreateInfo.colorAttachmentCount = 1;
    pipelineInfo.PipelineRenderingCreateInfo.pColorAttachmentFormats =
        reinterpret_cast<const VkFormat*>(&m_colorFormat);
    ImGui_ImplVulkan_CreateMainPipeline(&pipelineInfo);
}

void VulkanGuiContext::OnRenderTargetChanged(vk::Format colorFormat)
{
    if (m_imgui == nullptr)
    {
        return;
    }
    if (colorFormat == vk::Format::eUndefined)
    {
        SD_LOG(err, "VulkanGuiContext::OnRenderTargetChanged requires a valid colorFormat");
        return;
    }
    if (colorFormat == m_colorFormat)
    {
        return;
    }

    MakeCurrent();
    const bool shaderChanged = IsSrgbColorFormat(colorFormat) != IsSrgbColorFormat(m_colorFormat);
    m_colorFormat = colorFormat;
    if (shaderChanged)
    {
        ImGui_ImplVulkan_Shutdown();
        if (!InitVulkanBackend())
        {
            throw std::runtime_error(
                "Failed to reinitialize the ImGui Vulkan backend for the new color format");
        }
    }
    else
    {
        CreateMainPipeline();
    }
}

void VulkanGuiContext::OnSwapchainRecreated()
{
    if ((m_imgui == nullptr) || (m_window == nullptr))
    {
        return;
    }

    const uint32_t frameLag = m_window->GetMaxFrameLag();
    if (frameLag < 2)
    {
        SD_LOG(
            err, "VulkanGuiContext::OnSwapchainRecreated requires MaxFrameLag >= 2 (got {})",
            frameLag);
        return;
    }

    MakeCurrent();
    // No-op while MaxFrameLag is unchanged. Safe after CreateSwapchain's WaitIdle.
    ImGui_ImplVulkan_SetMinImageCount(frameLag);
}

} // namespace sd
