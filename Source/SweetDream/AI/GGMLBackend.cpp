#include <SweetDream/AI/GGMLBackend.h>

#include <SweetDream/Core/IO/Logging.h>

#include <string>
#include <utility>

namespace sd
{

rad::Ref<GGMLBackend> GGMLBackend::Create(rad::Ref<GGMLDevice> device, std::string_view parameters)
{
    if (!device)
    {
        SD_LOG(err, "GGMLBackend::Create requires a device");
        return nullptr;
    }
    const std::string terminatedParameters{parameters};
    ggml_backend_t handle = ggml_backend_dev_init(
        device->GetHandle(), terminatedParameters.empty() ? nullptr : terminatedParameters.c_str());
    if (handle == nullptr)
    {
        SD_LOG(err, "ggml_backend_dev_init failed");
        return nullptr;
    }
    return rad::Ref<GGMLBackend>{new GGMLBackend{std::move(device), handle}};
}

rad::Ref<GGMLBackend> GGMLBackend::CreateBest()
{
    const rad::Ref<GGMLDevice> device = GGMLDevice::GetDefault();
    if (!device)
    {
        SD_LOG(err, "GGMLBackend::CreateBest found no available device");
        return nullptr;
    }
    return Create(device);
}

GGMLBackend::GGMLBackend(rad::Ref<GGMLDevice> device, ggml_backend_t handle) :
    m_device{std::move(device)},
    m_handle{handle}
{
}

GGMLBackend::~GGMLBackend()
{
    ggml_backend_free(m_handle);
}

std::string_view GGMLBackend::GetName() const noexcept
{
    return ggml_backend_name(m_handle);
}

size_t GGMLBackend::GetAlignment() const noexcept
{
    return ggml_backend_get_alignment(m_handle);
}

size_t GGMLBackend::GetMaximumBufferSize() const noexcept
{
    return ggml_backend_get_max_size(m_handle);
}

rad::Ref<GGMLBuffer> GGMLBackend::CreateBuffer(size_t byteSize)
{
    if (byteSize == 0 || byteSize > GetMaximumBufferSize())
    {
        SD_LOG(err, "GGMLBackend buffer size is invalid");
        return nullptr;
    }
    ggml_backend_buffer_t handle = ggml_backend_alloc_buffer(m_handle, byteSize);
    if (handle == nullptr)
    {
        SD_LOG(err, "ggml_backend_alloc_buffer failed");
        return nullptr;
    }
    return rad::Ref<GGMLBuffer>{new GGMLBuffer{this, handle}};
}

bool GGMLBackend::Compute(const rad::Ref<GGMLGraph>& graph) const
{
    if (!graph)
    {
        SD_LOG(err, "GGMLBackend::Compute requires a graph");
        return false;
    }
    const ggml_status status = ggml_backend_graph_compute(m_handle, graph->GetHandle());
    if (status != GGML_STATUS_SUCCESS)
    {
        SD_LOG(err, "GGML graph computation failed: {}", ggml_status_to_string(status));
        return false;
    }
    return true;
}

bool GGMLBackend::ComputeAsync(const rad::Ref<GGMLGraph>& graph) const
{
    if (!graph)
    {
        SD_LOG(err, "GGMLBackend::ComputeAsync requires a graph");
        return false;
    }
    const ggml_status status = ggml_backend_graph_compute_async(m_handle, graph->GetHandle());
    if (status != GGML_STATUS_SUCCESS)
    {
        SD_LOG(
            err, "GGML asynchronous graph computation failed: {}", ggml_status_to_string(status));
        return false;
    }
    return true;
}

void GGMLBackend::Synchronize() const
{
    ggml_backend_synchronize(m_handle);
}

} // namespace sd
