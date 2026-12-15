#pragma once

#include <rad/Core/RefCounted.h>

#include <ggml.h>

namespace sd
{

// Owns a ggml context and the tensors and graphs allocated in it.
class GGMLContext final : public rad::RefCounted<GGMLContext>
{
public:
    GGMLContext() = default;
    ~GGMLContext();

    GGMLContext(const GGMLContext&) = delete;
    GGMLContext& operator=(const GGMLContext&) = delete;

    // Returns null if initialization fails.
    [[nodiscard]] static rad::Ref<GGMLContext> Create(const ggml_init_params& params);

    // A caller-supplied mem_buffer must be GGML_MEM_ALIGN-aligned and remain valid until
    // Destroy or this object's destruction. This also applies to Create.
    // Initialization fails if the context is already initialized, leaving it unchanged.
    [[nodiscard]] bool Init(const ggml_init_params& params);
    // Safe to call multiple times.
    void Destroy();

    [[nodiscard]] bool IsInitialized() const noexcept { return m_handle != nullptr; }
    [[nodiscard]] ggml_context* GetHandle() const noexcept { return m_handle; }

private:
    ggml_context* m_handle = nullptr;
}; // class GGMLContext

} // namespace sd
