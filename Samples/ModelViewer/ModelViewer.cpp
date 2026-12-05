#include "ModelViewer.h"

#include "CameraController.h"
#include "PbrForwardRenderer.h"
#include "PreparedModel.h"
#include "SceneInspector.h"

#include <SweetDream/Core/IO/Logging.h>
#include <SweetDream/GPU/Vulkan/VulkanCommand.h>
#include <SweetDream/GPU/Vulkan/VulkanImage.h>
#include <SweetDream/GPU/Vulkan/VulkanQueue.h>
#include <SweetDream/Gui/VulkanGuiContext.h>
#include <SweetDream/Gui/VulkanWindow.h>
#include <SweetDream/Platform/Application.h>

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <future>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace
{

using namespace sd;

enum class CameraMode
{
    Orbit,
    FreeFly
};

struct AspectPreset
{
    const char* label;
    float ratio;
};

constexpr AspectPreset AspectPresets[] = {
    {"Auto", 0.0f},         {"1:1", 1.0f},          {"4:3", 4.0f / 3.0f},
    {"16:9", 16.0f / 9.0f}, {"21:9", 21.0f / 9.0f},
};

vk::Rect2D FitCameraViewport(vk::Extent2D extent, float ratio)
{
    auto fitted = extent;
    if (ratio > 0.0f)
    {
        const auto width = static_cast<float>(extent.width);
        const auto height = static_cast<float>(extent.height);
        if (width > height * ratio)
        {
            fitted.width = std::max(1u, static_cast<uint32_t>(std::round(height * ratio)));
        }
        else
        {
            fitted.height = std::max(1u, static_cast<uint32_t>(std::round(width / ratio)));
        }
    }
    return {
        {static_cast<int32_t>((extent.width - fitted.width) / 2),
         static_cast<int32_t>((extent.height - fitted.height) / 2)},
        fitted};
}

enum class DragAction
{
    None,
    Orbit,
    Pan,
    Zoom,
    MouseLook,
    ContinuousLook,
    TouchLook
};

constexpr Uint8 GetDragButton(DragAction action)
{
    switch (action)
    {
    case DragAction::Orbit:
    case DragAction::TouchLook:
        return SDL_BUTTON_LEFT;
    case DragAction::Pan:
    case DragAction::MouseLook:
        return SDL_BUTTON_RIGHT;
    case DragAction::Zoom:
        return SDL_BUTTON_MIDDLE;
    case DragAction::ContinuousLook:
    case DragAction::None:
        return 0;
    }
    return 0;
}

void SDLCALL OpenDialogFinished(void* userdata, const char* const* files, int) noexcept
{
    const std::unique_ptr<std::promise<rad::FilePath>> result{
        static_cast<std::promise<rad::FilePath>*>(userdata)};
    try
    {
        if (!files)
        {
            throw std::runtime_error(SDL_GetError());
        }
        result->set_value(*files ? rad::MakeFilePath(*files) : rad::FilePath{});
    }
    catch (const std::exception&)
    {
        result->set_exception(std::current_exception());
    }
}

class ModelViewer final : public Application
{
public:
    ModelViewer(rad::FilePath initialModel, uint32_t frameLimit) :
        m_pendingModel(std::move(initialModel)),
        m_framesRemaining(frameLimit)
    {
    }

protected:
    bool OnInitialize() override
    {
        constexpr SDL_Point largerSize{1600, 900};
        SDL_Point windowSize{1280, 800};
        const auto display = SDL_GetPrimaryDisplay();
        SDL_Rect usableBounds{};
        if (display == 0 || !SDL_GetDisplayUsableBounds(display, &usableBounds))
        {
            SD_LOG(warn, "Could not query the primary display's usable bounds: {}", SDL_GetError());
        }
        else if (usableBounds.w >= largerSize.x && usableBounds.h >= largerSize.y)
        {
            windowSize = largerSize;
        }
        m_window = rad::Ref<VulkanWindow>{new VulkanWindow};
        if (!m_window->Create(
                "ModelViewer", windowSize.x, windowSize.y,
                SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY) ||
            !RegisterEventHandler(m_window))
        {
            throw std::runtime_error("Failed to create/register the ModelViewer window");
        }
        if (!m_window->SetAspectRatio(1.0f, 0.0f))
        {
            SD_LOG(warn, "Could not set the ModelViewer window aspect ratio: {}", SDL_GetError());
        }
        auto instance = VulkanInstance::Create(
            "ModelViewer", VK_MAKE_API_VERSION(0, 1, 0, 0), "SweetDream",
            VK_MAKE_API_VERSION(0, 0, 0, 0), GetVulkanInstanceExtensions());
        if (!instance || !m_window->CreateVulkanSurface(instance))
        {
            throw std::runtime_error("Failed to create the ModelViewer Vulkan instance/surface");
        }
        const auto& devices = instance->GetPhysicalDevices();
        const auto selected = std::ranges::find_if(
            devices, [this](vk::PhysicalDevice device) { return m_window->CanPresent(device); });
        if (selected == devices.end())
        {
            throw std::runtime_error("No Vulkan device can present to the ModelViewer window");
        }
        if (!m_window->SetDevice(
                rad::Ref<VulkanDevice>{new VulkanDevice(
                    instance, *selected, m_window->GetVulkanSurface()->GetHandle())}))
        {
            throw std::runtime_error("Failed to bind the ModelViewer Vulkan device");
        }
        const auto result = m_window->CreateSwapchain({.preferSrgb = true});
        if (result != vk::Result::eSuccess)
        {
            throw std::runtime_error(
                "Failed to create ModelViewer swapchain: " + vk::to_string(result));
        }
        auto* device = m_window->GetDevice();
        const uint32_t frameSlotCount = m_window->GetMaxFrameLag();
        m_renderer = std::make_unique<PbrForwardRenderer>(device, frameSlotCount);
        const auto commandPool = device->CreateCommandPool(
            VulkanQueueFamily::Graphics, vk::CommandPoolCreateFlagBits::eResetCommandBuffer);
        m_commands =
            commandPool->AllocateCommandBuffers(vk::CommandBufferLevel::ePrimary, frameSlotCount);
        UpdateRenderTargets();
        if (!m_gui.Init(m_window.get()))
        {
            throw std::runtime_error("Failed to initialize ModelViewer ImGui context");
        }
        return true;
    }

    bool OnEvent(const SDL_Event& event) override
    {
        const bool continuousLook = m_dragAction == DragAction::ContinuousLook;
        if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT &&
            event.button.clicks == 2 && event.button.which != SDL_TOUCH_MOUSEID &&
            event.button.which != SDL_PEN_MOUSEID && m_cameraMode == CameraMode::FreeFly &&
            event.button.windowID == SDL_GetWindowID(m_window->GetHandle()))
        {
            if (continuousLook)
            {
                StopDrag();
                return true;
            }
            if (m_dragAction == DragAction::None && !m_gui.GetIO().WantCaptureMouse)
            {
                StartMouseLook(DragAction::ContinuousLook);
                return true;
            }
        }
        if (!continuousLook ||
            (event.type != SDL_EVENT_MOUSE_MOTION && event.type != SDL_EVENT_MOUSE_BUTTON_DOWN &&
             event.type != SDL_EVENT_MOUSE_WHEEL))
        {
            m_gui.ProcessEvent(event);
        }
        const auto& io = m_gui.GetIO();
        switch (event.type)
        {
        case SDL_EVENT_DROP_FILE:
            if (event.drop.data && *event.drop.data)
            {
                QueueLoad(rad::MakeFilePath(event.drop.data));
            }
            break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            StopDrag();
            break;
        case SDL_EVENT_KEY_DOWN:
            if (!event.key.repeat)
            {
                if (event.key.scancode == SDL_SCANCODE_ESCAPE && m_dragAction != DragAction::None)
                {
                    StopDrag();
                    return true;
                }
                if (event.key.scancode == SDL_SCANCODE_F1)
                {
                    m_togglePanel = !m_togglePanel;
                    return true;
                }
                if (!io.WantTextInput && event.key.scancode == SDL_SCANCODE_O &&
                    (event.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)))
                {
                    OpenModelDialog();
                    return true;
                }
                if (!io.WantTextInput && event.key.scancode == SDL_SCANCODE_F5)
                {
                    ReloadModel();
                    return true;
                }
                if (io.WantCaptureKeyboard && !continuousLook)
                {
                    break;
                }
                if (event.key.scancode == SDL_SCANCODE_TAB)
                {
                    SetCameraMode(
                        m_cameraMode == CameraMode::Orbit ? CameraMode::FreeFly
                                                          : CameraMode::Orbit);
                    return true;
                }
                if (event.key.scancode == SDL_SCANCODE_F)
                {
                    m_camera.FrameModel(GetCameraAspect());
                    return true;
                }
            }
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            if (!io.WantCaptureMouse && m_dragAction == DragAction::None)
            {
                StartDrag(event.button);
            }
            break;
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (event.button.button == GetDragButton(m_dragAction))
            {
                StopDrag();
            }
            break;
        case SDL_EVENT_MOUSE_MOTION:
            UpdateDrag(event.motion.xrel, event.motion.yrel);
            break;
        case SDL_EVENT_MOUSE_WHEEL:
            if (!io.WantCaptureMouse || m_dragAction != DragAction::None)
            {
                const float direction =
                    event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1.0f : 1.0f;
                const float steps = direction * event.wheel.y;
                if (m_cameraMode == CameraMode::Orbit)
                {
                    m_camera.Zoom(steps);
                }
                else
                {
                    m_camera.AdjustFlySpeed(steps);
                }
            }
            break;
        }
        return false;
    }

    void OnFrame() override
    {
        if (m_window->IsCloseRequested())
        {
            RequestExit();
            return;
        }
        PollOpenDialog();
        PollModelLoad();

        const auto status = m_window->AcquireNextFrame();
        if (status == FrameStatus::OutOfDate || status == FrameStatus::SurfaceLost)
        {
            const auto result = m_window->CreateSwapchain();
            if (result == vk::Result::eSuccess)
            {
                UpdateRenderTargets();
                m_gui.OnSwapchainRecreated();
                m_gui.OnRenderTargetChanged(m_window->GetSwapchain()->GetImageFormat());
            }
            else if (
                result != vk::Result::eNotReady && result != vk::Result::eErrorSurfaceLostKHR &&
                result != vk::Result::eErrorOutOfDateKHR)
            {
                throw std::runtime_error(
                    "ModelViewer swapchain recreation failed: " + vk::to_string(result));
            }
            else
            {
                SDL_Delay(16);
            }
            return;
        }
        if (status == FrameStatus::Skip)
        {
            SDL_Delay(16);
            return;
        }
        if (status != FrameStatus::Ready)
        {
            throw std::runtime_error("ModelViewer could not acquire a frame");
        }

        m_gui.NewFrame();
        MoveCamera();
        const auto panelTopRight = DrawPanel();
        DrawResourceInfo(
            m_resourceInfo, m_modelDirectory, std::exchange(m_focusResourceInfo, false),
            panelTopRight);
        DrawLoadError();
        RenderFrame();
        if (m_framesRemaining != 0 && !IsLoading() && --m_framesRemaining == 0)
        {
            RequestExit(m_modelPath.empty() && m_loadFailed ? EXIT_FAILURE : EXIT_SUCCESS);
        }
    }

    void OnShutdown() override
    {
        if (m_import)
        {
            m_import->result.wait();
        }
        if (m_window)
        {
            StopDrag();
            std::exception_ptr waitError;
            try
            {
                m_window->WaitIdle();
            }
            catch (const vk::SystemError&)
            {
                waitError = std::current_exception();
            }
            m_gui.Shutdown();
            m_commands.clear();
            m_renderer.reset();
            m_window->Destroy();
            m_window.reset();
            if (waitError)
            {
                std::rethrow_exception(waitError);
            }
        }
    }

private:
    struct ModelImport
    {
        rad::FilePath path;
        std::future<PreparedModel> result;
    };

    struct LoadError
    {
        std::string heading;
        std::string reason;
        std::chrono::steady_clock::time_point expires;
    };

    void OpenModelDialog()
    {
        if (m_dialogResult.valid())
        {
            return;
        }
        static constexpr SDL_DialogFileFilter filters[]{
            {"glTF models", "gltf;glb"}, {"All files", "*"}};
        StopDrag();
        // The callback owns its promise even if the app is closed before the dialog completes.
        auto result = std::make_unique<std::promise<rad::FilePath>>();
        m_dialogResult = result->get_future();
        SDL_ShowOpenFileDialog(
            OpenDialogFinished, result.release(), m_window->GetHandle(), filters,
            SDL_arraysize(filters), nullptr, false);
    }

    void PollOpenDialog()
    {
        if (!m_dialogResult.valid() ||
            m_dialogResult.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
        {
            return;
        }
        try
        {
            auto path = m_dialogResult.get();
            if (!path.empty())
            {
                QueueLoad(std::move(path));
            }
        }
        catch (const std::exception& error)
        {
            ShowLoadError("Cannot open the file dialog", error.what());
        }
    }

    void QueueLoad(rad::FilePath path)
    {
        m_pendingModel = std::move(path);
        m_loadFailed = false;
    }

    [[nodiscard]] bool IsLoading() const { return m_import.has_value() || !m_pendingModel.empty(); }

    [[nodiscard]] bool CanReload() const
    {
        return !m_modelPath.empty() && !IsLoading() && !m_dialogResult.valid();
    }

    void ReloadModel()
    {
        if (CanReload())
        {
            QueueLoad(m_modelPath);
        }
    }

    void ShowLoadError(std::string context, std::string_view reason)
    {
        m_loadFailed = true;
        context += ':';
        SD_LOG(err, "{} {}", context, reason);
        if (m_framesRemaining == 0)
        {
            using Clock = std::chrono::steady_clock;
            const auto expires = Clock::now() + std::chrono::seconds(5);
            m_loadError.emplace(std::move(context), std::string(reason), expires);
        }
    }

    void PollModelLoad()
    {
        if (m_import)
        {
            if (m_import->result.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            {
                return;
            }
            auto finished = std::move(*m_import);
            m_import.reset();
            // A newer open request supersedes this result, even if the import finished first.
            if (m_pendingModel.empty())
            {
                try
                {
                    InstallModel(finished.result.get());
                }
                catch (const std::exception& error)
                {
                    ShowLoadError(
                        "Could not import '" + rad::ToUtf8(finished.path) + "'", error.what());
                }
            }
        }
        if (m_pendingModel.empty())
        {
            return;
        }
        auto path = std::exchange(m_pendingModel, {});
        try
        {
            auto result = std::async(std::launch::async, PrepareModel, path);
            m_import.emplace(ModelImport{std::move(path), std::move(result)});
        }
        catch (const std::exception& error)
        {
            ShowLoadError("Could not import '" + rad::ToUtf8(path) + "'", error.what());
        }
    }

    void InstallModel(PreparedModel model)
    {
        auto path = std::move(model.path);
        auto scene = model.scene;
        const bool samePath = m_modelPath == path;
        auto directory = path.parent_path();
        const auto title = "ModelViewer - " + rad::ToUtf8(path.filename());
        m_window->WaitIdle();
        m_renderer->SetScene(std::move(model));
        m_loadError.reset();
        m_resourceInfo = {};
        m_sceneTreeAction = SceneTreeAction::ExpandAll;
        m_scene = std::move(scene);
        m_modelDirectory = std::move(directory);
        m_modelPath = std::move(path);
        if (!m_window->SetTitle(title.c_str()))
        {
            SD_LOG(warn, "Cannot set window title: {}", SDL_GetError());
        }
        if (!samePath)
        {
            m_camera.FrameModel(GetCameraAspect());
        }
        SD_LOG(info, "{} {}", samePath ? "Reloaded" : "Opened", rad::ToUtf8(m_modelPath));
    }

    void UpdateRenderTargets()
    {
        const auto* swapchain = m_window->GetSwapchain();
        m_renderer->Resize(swapchain->GetImageFormat(), swapchain->GetImageExtent());
        UpdateCameraViewport();
    }

    void UpdateCameraViewport()
    {
        const auto extent = m_window->GetSwapchain()->GetImageExtent();
        m_cameraViewport = FitCameraViewport(extent, AspectPresets[m_aspectPreset].ratio);
        m_cameraViewportHeightScale =
            static_cast<float>(m_cameraViewport.extent.height) / static_cast<float>(extent.height);
    }

    [[nodiscard]] float GetCameraAspect() const
    {
        return static_cast<float>(m_cameraViewport.extent.width) /
               static_cast<float>(m_cameraViewport.extent.height);
    }

    void SetCameraMode(CameraMode mode)
    {
        StopDrag();
        if (m_cameraMode != mode && mode == CameraMode::Orbit)
        {
            m_camera.RecenterOrbitPivot();
        }
        m_cameraMode = mode;
    }

    void StartDrag(const SDL_MouseButtonEvent& event)
    {
        if (m_cameraMode == CameraMode::Orbit)
        {
            switch (event.button)
            {
            case SDL_BUTTON_LEFT:
                m_dragAction = DragAction::Orbit;
                break;
            case SDL_BUTTON_RIGHT:
                m_dragAction = DragAction::Pan;
                break;
            case SDL_BUTTON_MIDDLE:
                m_dragAction = DragAction::Zoom;
                break;
            }
        }
        else if (event.button == SDL_BUTTON_LEFT && event.which == SDL_TOUCH_MOUSEID)
        {
            m_dragAction = DragAction::TouchLook;
        }
        else if (event.button == SDL_BUTTON_RIGHT)
        {
            StartMouseLook(DragAction::MouseLook);
        }
    }

    void StartMouseLook(DragAction action)
    {
        if (SDL_SetWindowRelativeMouseMode(m_window->GetHandle(), true))
        {
            m_dragAction = action;
            if (action == DragAction::ContinuousLook)
            {
                m_gui.GetIO().AddMousePosEvent(-FLT_MAX, -FLT_MAX);
            }
        }
        else
        {
            SD_LOG(warn, "Could not start Fly mouse look: {}", SDL_GetError());
        }
    }

    void UpdateDrag(float dx, float dy)
    {
        switch (m_dragAction)
        {
        case DragAction::None:
            break;
        case DragAction::Orbit:
            m_camera.Orbit(dx, dy);
            break;
        case DragAction::MouseLook:
        case DragAction::ContinuousLook:
        case DragAction::TouchLook:
            m_camera.Look(dx, dy);
            break;
        case DragAction::Pan:
            m_camera.Pan(dx, dy, ImGui::GetMainViewport()->Size.y * m_cameraViewportHeightScale);
            break;
        case DragAction::Zoom:
            m_camera.Zoom(-dy / 16.0f);
            break;
        }
    }

    void StopDrag()
    {
        const auto action = std::exchange(m_dragAction, DragAction::None);
        if ((action == DragAction::MouseLook || action == DragAction::ContinuousLook) &&
            !SDL_SetWindowRelativeMouseMode(m_window->GetHandle(), false))
        {
            SD_LOG(warn, "Could not release Fly mouse look: {}", SDL_GetError());
        }
    }

    void MoveCamera()
    {
        const auto& io = m_gui.GetIO();
        if (m_cameraMode != CameraMode::FreeFly ||
            (io.WantCaptureKeyboard && m_dragAction != DragAction::ContinuousLook) ||
            SDL_GetKeyboardFocus() != m_window->GetHandle())
        {
            return;
        }
        const bool* keys = SDL_GetKeyboardState(nullptr);
        const auto axis = [keys](SDL_Scancode positive, SDL_Scancode negative)
        { return static_cast<float>(keys[positive]) - static_cast<float>(keys[negative]); };
        const bool fast = keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT];
        m_camera.MoveFly(
            axis(SDL_SCANCODE_D, SDL_SCANCODE_A), axis(SDL_SCANCODE_E, SDL_SCANCODE_Q),
            axis(SDL_SCANCODE_W, SDL_SCANCODE_S), fast, io.DeltaTime);
    }

    void DrawSceneSettings()
    {
        ImGui::BeginDisabled(m_dialogResult.valid());
        if (ImGui::Button("Open..."))
        {
            OpenModelDialog();
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(!CanReload());
        if (ImGui::Button("Reload"))
        {
            ReloadModel();
        }
        ImGui::EndDisabled();
        if (m_scene)
        {
            const auto& style = ImGui::GetStyle();
            const float actionsWidth = ImGui::CalcTextSize("Expand All").x +
                                       ImGui::CalcTextSize("Collapse All").x +
                                       4.0f * style.FramePadding.x + 2.0f * style.ItemSpacing.x;
            if (ImGui::GetItemRectMax().x + actionsWidth <=
                ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x)
            {
                ImGui::SameLine();
            }
            if (ImGui::Button("Expand All"))
            {
                m_sceneTreeAction = SceneTreeAction::ExpandAll;
            }
            ImGui::SameLine();
            if (ImGui::Button("Collapse All"))
            {
                m_sceneTreeAction = SceneTreeAction::CollapseAll;
            }
        }
        const bool loading = IsLoading();
        if (loading)
        {
            ImGui::TextUnformatted("Loading model...");
        }
        if (m_scene)
        {
            ImGui::Separator();
            if (ImGui::BeginChild("SceneTree"))
            {
                auto resource = DrawSceneTree(
                    *m_scene, m_resourceInfo.m_rowId,
                    std::exchange(m_sceneTreeAction, SceneTreeAction::None));
                if (!std::holds_alternative<std::monostate>(resource.m_item))
                {
                    m_resourceInfo = std::move(resource);
                    m_focusResourceInfo = true;
                }
            }
            ImGui::EndChild();
        }
        else if (!loading)
        {
            ImGui::TextDisabled("No model loaded.");
        }
    }

    void DrawLoadError()
    {
        if (!m_loadError)
        {
            return;
        }
        if (std::chrono::steady_clock::now() >= m_loadError->expires)
        {
            m_loadError.reset();
            return;
        }

        const auto* viewport = ImGui::GetMainViewport();
        const auto& style = ImGui::GetStyle();
        const auto padding = style.WindowPadding;
        const float fontSize = ImGui::GetFontSize();
        const float margin = 2.0f * style.ItemSpacing.y;
        const float maxWidth = viewport->WorkSize.x * 0.75f;
        const float wrapWidth = maxWidth - 2.0f * padding.x;
        const float maxHeight = viewport->WorkSize.y - 2.0f * margin;
        if (wrapWidth <= 0.0f || maxHeight <= 2.0f * padding.y)
        {
            return;
        }

        const char* heading = m_loadError->heading.c_str();
        const char* reason = m_loadError->reason.c_str();
        const auto headingSize = ImGui::CalcTextSize(heading, nullptr, false, wrapWidth);
        const auto reasonSize = ImGui::CalcTextSize(reason, nullptr, false, wrapWidth);
        const float width =
            std::min(maxWidth, std::max(headingSize.x, reasonSize.x) + 2.0f * padding.x);
        const float height = std::min(
            maxHeight, headingSize.y + style.ItemSpacing.y + reasonSize.y + 2.0f * padding.y);
        const ImVec2 topLeft{
            std::floor(viewport->GetWorkCenter().x - width / 2.0f), viewport->WorkPos.y + margin};
        const ImVec2 bottomRight{topLeft.x + width, topLeft.y + height};
        const ImVec2 textPos{topLeft.x + padding.x, topLeft.y + padding.y};
        auto* draw = ImGui::GetForegroundDrawList();
        draw->AddRectFilled(
            topLeft, bottomRight, ImGui::GetColorU32(ImGuiCol_PopupBg), style.PopupRounding);
        draw->PushClipRect(textPos, {bottomRight.x - padding.x, bottomRight.y - padding.y}, true);
        draw->AddText(
            ImGui::GetFont(), fontSize, textPos, ImGui::GetColorU32(ImGuiCol_Text), heading,
            nullptr, wrapWidth);
        draw->AddText(
            ImGui::GetFont(), fontSize,
            {textPos.x, textPos.y + headingSize.y + style.ItemSpacing.y},
            ImGui::GetColorU32(ImGuiCol_TextDisabled), reason, nullptr, wrapWidth);
        draw->PopClipRect();
    }

    void DrawAspectRatioSettings()
    {
        const auto& style = ImGui::GetStyle();
        ImGui::SeparatorText("Aspect Ratio");

        constexpr auto count = std::size(AspectPresets);
        const float buttonWidth =
            (ImGui::GetContentRegionAvail().x - (count - 1) * style.ItemSpacing.x) / count;
        for (std::size_t i = 0; i < count; ++i)
        {
            if (i != 0)
            {
                ImGui::SameLine();
            }
            const bool selected = i == m_aspectPreset;
            ImGui::PushStyleColor(
                ImGuiCol_Button, style.Colors[selected ? ImGuiCol_ButtonActive : ImGuiCol_Button]);
            if (ImGui::Button(AspectPresets[i].label, {buttonWidth, 0.0f}) && !selected)
            {
                m_aspectPreset = i;
                UpdateCameraViewport();
            }
            ImGui::PopStyleColor();
        }
    }

    void DrawCameraSettings()
    {
        const auto dragScale = [](const char* label, float& value)
        {
            return ImGui::DragFloat(
                label, &value, value * 0.01f, 0.0f, 0.0f, "%.4g", ImGuiSliderFlags_NoRoundToFormat);
        };
        int mode = m_cameraMode == CameraMode::Orbit ? 0 : 1;
        if (ImGui::Combo("Mode", &mode, "Orbit\0FreeFly\0"))
        {
            SetCameraMode(mode == 0 ? CameraMode::Orbit : CameraMode::FreeFly);
        }

        int projection = m_camera.GetProjection() == CameraType::Perspective ? 0 : 1;
        if (ImGui::Combo("Projection", &projection, "Perspective\0Orthographic\0"))
        {
            m_camera.SetProjection(
                projection == 0 ? CameraType::Perspective : CameraType::Orthographic);
        }
        if (m_camera.GetProjection() == CameraType::Perspective)
        {
            float fov = m_camera.GetFovDegrees();
            if (ImGui::SliderFloat(
                    "Vertical FOV", &fov, 15.0f, 90.0f, "%.0f deg", ImGuiSliderFlags_ClampOnInput))
            {
                m_camera.SetFovDegrees(fov);
            }
        }
        else
        {
            float height = m_camera.GetOrthoHeight();
            if (dragScale("Ortho height", height))
            {
                m_camera.SetOrthoHeight(height);
            }
        }
        if (m_cameraMode == CameraMode::FreeFly)
        {
            float speed = m_camera.GetFlySpeed();
            if (dragScale("Fly speed", speed))
            {
                m_camera.SetFlySpeed(speed);
            }
            float sensitivity = m_camera.GetLookSensitivity();
            if (ImGui::SliderFloat(
                    "Look sensitivity", &sensitivity, 0.25f, 4.0f, "%.2fx",
                    ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_ClampOnInput))
            {
                m_camera.SetLookSensitivity(sensitivity);
            }
            ImGui::TextDisabled(
                "%s", m_dragAction == DragAction::ContinuousLook
                          ? "Double-click or Esc to release."
                          : "Double-click the viewport to look around.");
        }

        DrawAspectRatioSettings();

        ImGui::SeparatorText("Look At");
        using Axis = CameraController::Axis;
        constexpr struct AxisView
        {
            const char* label;
            Axis axis;
        } axisViews[] = {
            {"+X", Axis::PositiveX}, {"+Y", Axis::PositiveY}, {"+Z", Axis::PositiveZ},
            {"-X", Axis::NegativeX}, {"-Y", Axis::NegativeY}, {"-Z", Axis::NegativeZ},
        };
        const float buttonWidth =
            (ImGui::GetContentRegionAvail().x - 2.0f * ImGui::GetStyle().ItemSpacing.x) / 3.0f;
        for (std::size_t i = 0; i < std::size(axisViews); ++i)
        {
            if (i % 3 != 0)
            {
                ImGui::SameLine();
            }
            if (ImGui::Button(axisViews[i].label, {buttonWidth, 0.0f}))
            {
                m_camera.LookAt(axisViews[i].axis);
            }
        }
    }

    void DrawRenderingSettings()
    {
        if (ImGui::Button("Reset Rendering"))
        {
            m_renderer->SetAnisotropyLevel(PbrForwardRenderer::DefaultAnisotropyLevel);
            m_displaySettings = {};
        }
        ImGui::SetItemTooltip("Restore rendering defaults without changing the model or camera.");

        const auto& style = ImGui::GetStyle();
        const float labelWidth = std::max(
            ImGui::CalcTextSize("Background brightness").x,
            ImGui::CalcTextSize("Texture anisotropy").x);
        const float controlWidth = std::max(
            1.0f, ImGui::GetContentRegionAvail().x - labelWidth - style.ItemInnerSpacing.x);
        ImGui::PushItemWidth(controlWidth);
        constexpr auto sliderFlags = ImGuiSliderFlags_ClampOnInput;

        ImGui::SeparatorText("Display");
        ImGui::SliderFloat(
            "Exposure", &m_displaySettings.exposureEV, -4.0f, 4.0f, "%+.1f EV", sliderFlags);
        ImGui::SetItemTooltip(
            "Adjusts model brightness in stops. +1 EV doubles it; bright highlights may clip.");
        float backgroundPercent = m_displaySettings.background * 100.0f;
        if (ImGui::SliderFloat(
                "Background brightness", &backgroundPercent, 0.0f, 100.0f, "%.0f%%", sliderFlags))
        {
            m_displaySettings.background = backgroundPercent / 100.0f;
        }
        ImGui::SetItemTooltip(
            "Adjusts the viewport's gray background without affecting the model's lighting.");

        ImGui::SeparatorText("Studio Lighting");
        ImGui::SliderFloat(
            "Key light", &m_displaySettings.keyLight, 0.0f, 3.0f, "%.2fx", sliderFlags);
        ImGui::SetItemTooltip(
            "Intensity of the viewer's fixed directional light, not the model's imported lights.");
        ImGui::SliderFloat(
            "Ambient fill", &m_displaySettings.ambientLight, 0.0f, 3.0f, "%.2fx", sliderFlags);
        ImGui::SetItemTooltip(
            "Adds simple fill light to shadowed surfaces, not environment reflections.");

        ImGui::SeparatorText("Textures");
        if (m_window->GetDevice()->GetEnabledFeatures().samplerAnisotropy)
        {
            using Level = PbrForwardRenderer::AnisotropyLevel;
            int selected = static_cast<int>(m_renderer->GetAnisotropyLevel());
            if (ImGui::Combo(
                    "Texture anisotropy", &selected,
                    "Off\0"
                    "2x\0"
                    "4x\0"
                    "8x\0"))
            {
                m_renderer->SetAnisotropyLevel(static_cast<Level>(selected));
            }
            ImGui::SetItemTooltip(
                "Sharpens oblique textures that use trilinear mipmap filtering. Limited by the GPU.");
        }
        else
        {
            ImGui::TextDisabled("Anisotropy unavailable");
            ImGui::SetItemTooltip(
                "The current GPU does not support anisotropic texture filtering.");
        }
        ImGui::PopItemWidth();
    }

    [[nodiscard]] std::optional<ImVec2> DrawPanel()
    {
        const auto* viewport = ImGui::GetMainViewport();
        constexpr float margin = 8.0f;
        constexpr float backgroundOpacity = 0.75f;
        constexpr int minHeight = 320;
        constexpr auto flags = ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar;
        const auto& style = ImGui::GetStyle();
        const auto padding = style.WindowPadding;
        const float tabsWidth = ImGui::CalcTextSize("Scene").x + ImGui::CalcTextSize("Camera").x +
                                ImGui::CalcTextSize("Rendering").x + 6.0f * style.FramePadding.x +
                                2.0f * style.ItemInnerSpacing.x;
        float maxPresetLabelWidth = 0.0f;
        for (const auto& preset : AspectPresets)
        {
            maxPresetLabelWidth =
                std::max(maxPresetLabelWidth, ImGui::CalcTextSize(preset.label).x);
        }
        constexpr auto count = std::size(AspectPresets);
        const float aspectRowWidth = (maxPresetLabelWidth + 2.0f * style.FramePadding.x) * count +
                                     (count - 1) * style.ItemSpacing.x + style.ScrollbarSize;
        const float minContentWidth = std::ceil(std::max(tabsWidth, aspectRowWidth));
        const float horizontalInsets = 2.0f * (margin + padding.x);
        const int minWidth =
            std::max(minHeight, static_cast<int>(std::ceil(minContentWidth + horizontalInsets)));
        if (minWidth != m_minimumWidth)
        {
            m_minimumWidth = minWidth;
            if (!m_window->SetMinimumSize(minWidth, minHeight))
            {
                SD_LOG(
                    warn, "Could not set the ModelViewer minimum window size: {}", SDL_GetError());
            }
        }

        const float width = std::clamp(
            viewport->WorkSize.x - horizontalInsets, 1.0f, std::max(640.0f, minContentWidth));
        const float height = std::max(1.0f, 0.75f * viewport->WorkSize.y - 2.0f * margin);
        ImGui::SetNextWindowPos(
            {viewport->WorkPos.x + margin, viewport->WorkPos.y + margin}, ImGuiCond_Once);
        ImGui::SetNextWindowSize({width + 2.0f * padding.x, height}, ImGuiCond_Once);
        ImGui::SetNextWindowSizeConstraints(
            {minContentWidth + 2.0f * padding.x,
             3.0f * ImGui::GetFrameHeightWithSpacing() + 2.0f * padding.y},
            {FLT_MAX, FLT_MAX});
        if (std::exchange(m_togglePanel, false))
        {
            ImGui::SetNextWindowCollapsed(!m_panelCollapsed);
        }
        ImGui::SetNextWindowBgAlpha(backgroundOpacity);
        for (const ImGuiCol index : {ImGuiCol_TitleBg, ImGuiCol_TitleBgActive})
        {
            auto color = style.Colors[index];
            color.w = backgroundOpacity;
            ImGui::PushStyleColor(index, color);
        }
        std::optional<ImVec2> panelTopRight;
        if (ImGui::Begin("Panel", nullptr, flags))
        {
            if (ImGui::BeginTabBar("PanelTabs"))
            {
                const auto drawTab = [&](const char* label, void (ModelViewer::*draw)())
                {
                    if (ImGui::BeginTabItem(label))
                    {
                        if (ImGui::BeginChild("Contents"))
                        {
                            (this->*draw)();
                        }
                        ImGui::EndChild();
                        ImGui::EndTabItem();
                    }
                };
                drawTab("Scene", &ModelViewer::DrawSceneSettings);
                drawTab("Camera", &ModelViewer::DrawCameraSettings);
                drawTab("Rendering", &ModelViewer::DrawRenderingSettings);
                ImGui::EndTabBar();
            }
            const auto pos = ImGui::GetWindowPos();
            panelTopRight = ImVec2{pos.x + ImGui::GetWindowWidth(), pos.y};
        }
        m_panelCollapsed = ImGui::IsWindowCollapsed();
        ImGui::End();
        ImGui::PopStyleColor(2);
        return panelTopRight;
    }

    void RenderFrame()
    {
        using Layout = vk::ImageLayout;
        using Stage = vk::PipelineStageFlagBits2;
        using Access = vk::AccessFlagBits2;
        const auto slot = m_window->GetFrameSlotIndex();
        auto* command = m_commands[slot].get();
        auto* view = m_window->GetSwapchainImageView();
        const auto image = view->GetImage()->GetHandle();
        const auto& range = view->GetSubresourceRange();
        command->Reset();
        command->Begin();
        command->ImageMemoryBarrier(
            image, range, Layout::eUndefined, Layout::eColorAttachmentOptimal,
            Stage::eColorAttachmentOutput, {}, Stage::eColorAttachmentOutput,
            Access::eColorAttachmentWrite);
        m_renderer->DrawScene(
            command, slot,
            {m_camera.ComputeView(), m_camera.ComputeProjection(GetCameraAspect()),
             m_camera.GetProjection()},
            m_cameraViewport, m_displaySettings);
        const VulkanRenderingAttachmentInfo output{
            view, Layout::eColorAttachmentOptimal, vk::AttachmentLoadOp::eDontCare};
        const vk::Rect2D area{{0, 0}, m_window->GetSwapchain()->GetImageExtent()};
        command->BeginRendering({output}, nullptr, nullptr, &area);
        m_renderer->DrawDisplay(command, slot);
        m_gui.Render(command);
        command->EndRendering();
        command->ImageMemoryBarrier(
            image, range, Layout::eColorAttachmentOptimal, Layout::ePresentSrcKHR,
            Stage::eColorAttachmentOutput, Access::eColorAttachmentWrite, Stage::eNone, {});
        command->End();
        m_window->GetDevice()
            ->GetQueue(VulkanQueueFamily::Graphics)
            ->Submit(
                command, m_window->GetSwapchainImageAcquiredSemaphore(),
                vk::PipelineStageFlagBits::eColorAttachmentOutput,
                m_window->GetRenderCompleteSemaphore(), m_window->GetFrameFence());
        if (!m_window->Present())
        {
            throw std::runtime_error("ModelViewer could not present a frame");
        }
    }

    rad::Ref<VulkanWindow> m_window;
    VulkanGuiContext m_gui;
    std::unique_ptr<PbrForwardRenderer> m_renderer;
    std::vector<rad::Ref<VulkanCommandBuffer>> m_commands;
    CameraController m_camera;
    CameraMode m_cameraMode = CameraMode::Orbit;
    std::size_t m_aspectPreset = 0;
    vk::Rect2D m_cameraViewport;
    float m_cameraViewportHeightScale = 1.0f;
    bool m_panelCollapsed = false;
    bool m_togglePanel = false;
    bool m_loadFailed = false;
    int m_minimumWidth = 0;
    PbrForwardRenderer::DisplaySettings m_displaySettings;
    rad::Ref<Scene> m_scene;
    SceneResource m_resourceInfo;
    SceneTreeAction m_sceneTreeAction = SceneTreeAction::None;
    bool m_focusResourceInfo = false;
    rad::FilePath m_modelPath;
    rad::FilePath m_modelDirectory;
    rad::FilePath m_pendingModel;
    std::optional<ModelImport> m_import;
    std::future<rad::FilePath> m_dialogResult;
    std::optional<LoadError> m_loadError;
    uint32_t m_framesRemaining;
    DragAction m_dragAction = DragAction::None;
}; // class ModelViewer

} // namespace

std::unique_ptr<sd::Application> CreateApplication(rad::FilePath initialModel, uint32_t frameLimit)
{
    return std::make_unique<ModelViewer>(std::move(initialModel), frameLimit);
}
