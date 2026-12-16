#include <SweetDream/AI/GGMLBuffer.h>

#include <SweetDream/AI/GGMLBackend.h>
#include <SweetDream/Core/IO/Logging.h>

#include <utility>

namespace sd
{

GGMLBuffer::GGMLBuffer(rad::Ref<GGMLBackend> backend, ggml_backend_buffer_t handle) :
    m_backend{std::move(backend)},
    m_handle{handle}
{
}

GGMLBuffer::~GGMLBuffer()
{
    ggml_backend_buffer_free(m_handle);
}

std::string_view GGMLBuffer::GetName() const noexcept
{
    return ggml_backend_buffer_name(m_handle);
}

size_t GGMLBuffer::GetSize() const noexcept
{
    return ggml_backend_buffer_get_size(m_handle);
}

size_t GGMLBuffer::GetAlignment() const noexcept
{
    return ggml_backend_buffer_get_alignment(m_handle);
}

bool GGMLBuffer::IsHost() const noexcept
{
    return ggml_backend_buffer_is_host(m_handle);
}

void* GGMLBuffer::GetData() const noexcept
{
    return IsHost() ? ggml_backend_buffer_get_base(m_handle) : nullptr;
}

void GGMLBuffer::Clear(uint8_t value) const
{
    ggml_backend_buffer_clear(m_handle, value);
}

void GGMLBuffer::SetUsage(ggml_backend_buffer_usage usage)
{
    ggml_backend_buffer_set_usage(m_handle, usage);
}

ggml_backend_buffer_usage GGMLBuffer::GetUsage() const noexcept
{
    return ggml_backend_buffer_get_usage(m_handle);
}

} // namespace sd
