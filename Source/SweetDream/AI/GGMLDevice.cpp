#include <SweetDream/AI/GGMLDevice.h>

namespace sd
{

std::vector<rad::Ref<GGMLDevice>> GGMLDevice::Enumerate()
{
    std::vector<rad::Ref<GGMLDevice>> devices;
    const size_t count = ggml_backend_dev_count();
    devices.reserve(count);
    for (size_t index = 0; index < count; ++index)
    {
        devices.emplace_back(new GGMLDevice{ggml_backend_dev_get(index)});
    }
    return devices;
}

rad::Ref<GGMLDevice> GGMLDevice::GetDefault()
{
    ggml_backend_dev_t handle = ggml_backend_dev_by_type(GGML_BACKEND_DEVICE_TYPE_GPU);
    if (handle == nullptr)
    {
        handle = ggml_backend_dev_by_type(GGML_BACKEND_DEVICE_TYPE_CPU);
    }
    return handle != nullptr ? rad::Ref<GGMLDevice>{new GGMLDevice{handle}} : nullptr;
}

GGMLDevice::GGMLDevice(ggml_backend_dev_t handle) :
    m_handle{handle}
{
}

std::string_view GGMLDevice::GetName() const noexcept
{
    return ggml_backend_dev_name(m_handle);
}

std::string_view GGMLDevice::GetDescription() const noexcept
{
    return ggml_backend_dev_description(m_handle);
}

std::string_view GGMLDevice::GetDeviceId() const noexcept
{
    ggml_backend_dev_props properties{};
    ggml_backend_dev_get_props(m_handle, &properties);
    return properties.device_id != nullptr ? properties.device_id : "";
}

enum ggml_backend_dev_type GGMLDevice::GetDeviceType() const noexcept
{
    return ggml_backend_dev_type(m_handle);
}

ggml_backend_dev_caps GGMLDevice::GetCapabilities() const noexcept
{
    ggml_backend_dev_props properties{};
    ggml_backend_dev_get_props(m_handle, &properties);
    return properties.caps;
}

void GGMLDevice::GetMemoryInfo(size_t& available, size_t& total) const noexcept
{
    ggml_backend_dev_memory(m_handle, &available, &total);
}

} // namespace sd
