#pragma once

#include <SweetDream/AI/GGMLCommon.h>

#include <cstddef>
#include <string_view>
#include <vector>

namespace sd
{

// Borrows a device owned by the ggml backend registry.
class GGMLDevice final : public rad::RefCounted<GGMLDevice>
{
public:
    [[nodiscard]] static std::vector<rad::Ref<GGMLDevice>> Enumerate();
    [[nodiscard]] static rad::Ref<GGMLDevice> GetDefault();

    [[nodiscard]] ggml_backend_dev_t GetHandle() const noexcept { return m_handle; }
    [[nodiscard]] std::string_view GetName() const noexcept;
    [[nodiscard]] std::string_view GetDescription() const noexcept;
    [[nodiscard]] std::string_view GetDeviceId() const noexcept;
    [[nodiscard]] enum ggml_backend_dev_type GetDeviceType() const noexcept;
    [[nodiscard]] ggml_backend_dev_caps GetCapabilities() const noexcept;
    void GetMemoryInfo(size_t& available, size_t& total) const noexcept;

private:
    explicit GGMLDevice(ggml_backend_dev_t handle);

    ggml_backend_dev_t m_handle;
}; // class GGMLDevice

} // namespace sd
