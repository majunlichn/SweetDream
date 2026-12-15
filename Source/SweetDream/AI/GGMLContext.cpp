#include <SweetDream/AI/GGMLContext.h>

#include <SweetDream/Core/IO/Logging.h>

#include <cstdint>
#include <limits>

namespace sd
{

GGMLContext::~GGMLContext()
{
    Destroy();
}

rad::Ref<GGMLContext> GGMLContext::Create(const ggml_init_params& params)
{
    rad::Ref<GGMLContext> context{new GGMLContext};
    return context->Init(params) ? context : nullptr;
}

bool GGMLContext::Init(const ggml_init_params& params)
{
    if (m_handle != nullptr)
    {
        SD_LOG(err, "GGMLContext::Init called for an existing context");
        return false;
    }
    if (params.mem_buffer != nullptr)
    {
        if (params.mem_size == 0)
        {
            SD_LOG(err, "GGMLContext memory buffer must not be empty");
            return false;
        }
        if (reinterpret_cast<std::uintptr_t>(params.mem_buffer) % GGML_MEM_ALIGN != 0)
        {
            SD_LOG(err, "GGMLContext memory buffer must be aligned to {} bytes", GGML_MEM_ALIGN);
            return false;
        }
    }
    else if (params.mem_size > std::numeric_limits<size_t>::max() - (GGML_MEM_ALIGN - 1))
    {
        SD_LOG(err, "GGMLContext memory size is too large to align");
        return false;
    }

    m_handle = ggml_init(params);
    if (m_handle == nullptr)
    {
        SD_LOG(err, "ggml_init failed");
        return false;
    }
    return true;
}

void GGMLContext::Destroy()
{
    if (m_handle != nullptr)
    {
        ggml_free(m_handle);
        m_handle = nullptr;
    }
}

} // namespace sd
