#pragma once

#include <SweetDream/GPU/Vulkan/VulkanCommon.h>
#include <SweetDream/Scene/Camera.h>

#include <rad/Math/Matrix.h>
#include <rad/Math/Vector.h>

#include <memory>

namespace sd
{

struct PreparedModel;
class VulkanCommandBuffer;
class VulkanDevice;
} // namespace sd

class PbrForwardRenderer
{
public:
    enum class AnisotropyLevel
    {
        None,
        Low,
        Medium,
        High
    };

    static constexpr auto DefaultAnisotropyLevel = AnisotropyLevel::Medium;

    struct View
    {
        rad::Matrix4f worldToView; // Rigid transform, right-handed with -Z forward.
        rad::Matrix4f projection; // Zero-to-one clip depth, before the Vulkan Y flip.
        sd::CameraType type;
    };

    struct DisplaySettings
    {
        float exposureEV = 0.0f;
        float keyLight = 1.0f;
        float ambientLight = 1.0f;
        float background = 40.0f / 255.0f; // Display-space grayscale.
    };

    PbrForwardRenderer(sd::VulkanDevice* device, uint32_t frameSlotCount);
    ~PbrForwardRenderer();

    // Consumes the prepared upload data. The caller waits for previous frames before replacing the scene.
    void SetScene(sd::PreparedModel model);
    [[nodiscard]] AnisotropyLevel GetAnisotropyLevel() const noexcept;
    // Call between frame recordings. Waits for in-flight work only if bindings need to change.
    void SetAnisotropyLevel(AnisotropyLevel level);
    // The caller waits for previous frames before replacing render targets.
    void Resize(vk::Format colorFormat, vk::Extent2D extent);
    // The slot must be idle. Records the offscreen scene pass and makes it ready to sample.
    void DrawScene(sd::VulkanCommandBuffer* command, uint32_t slot, const View& view,
                   const vk::Rect2D& viewport, const DisplaySettings& settings);
    // After DrawScene, record into the active swapchain rendering scope.
    void DrawDisplay(sd::VulkanCommandBuffer* command, uint32_t slot);

private:
    struct State;
    std::unique_ptr<State> m_state;
}; // class PbrForwardRenderer
