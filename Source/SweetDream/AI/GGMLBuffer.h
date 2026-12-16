#pragma once

#include <SweetDream/AI/GGMLDevice.h>

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace sd
{

class GGMLBackend;

// Owns a backend buffer and retains its backend for the buffer's lifetime.
class GGMLBuffer final : public rad::RefCounted<GGMLBuffer>
{
public:
    ~GGMLBuffer();

    [[nodiscard]] ggml_backend_buffer_t GetHandle() const noexcept { return m_handle; }
    [[nodiscard]] std::string_view GetName() const noexcept;
    [[nodiscard]] size_t GetSize() const noexcept;
    [[nodiscard]] size_t GetAlignment() const noexcept;
    [[nodiscard]] bool IsHost() const noexcept;
    [[nodiscard]] void* GetData() const noexcept;

    void Clear(uint8_t value = 0) const;
    void SetUsage(ggml_backend_buffer_usage usage);
    [[nodiscard]] ggml_backend_buffer_usage GetUsage() const noexcept;

private:
    friend class GGMLBackend;

    GGMLBuffer(rad::Ref<GGMLBackend> backend, ggml_backend_buffer_t handle);

    rad::Ref<GGMLBackend> m_backend;
    ggml_backend_buffer_t m_handle;
}; // class GGMLBuffer

} // namespace sd
