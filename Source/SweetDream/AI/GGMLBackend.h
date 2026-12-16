#pragma once

#include <SweetDream/AI/GGMLBuffer.h>
#include <SweetDream/AI/GGMLGraph.h>

#include <cstddef>
#include <string_view>

namespace sd
{

// Owns an execution backend and retains its registry-owned device description.
class GGMLBackend final : public rad::RefCounted<GGMLBackend>
{
public:
    ~GGMLBackend();

    [[nodiscard]] static rad::Ref<GGMLBackend> Create(
        rad::Ref<GGMLDevice> device, std::string_view parameters = {});
    [[nodiscard]] static rad::Ref<GGMLBackend> CreateBest();

    [[nodiscard]] ggml_backend_t GetHandle() const noexcept { return m_handle; }
    [[nodiscard]] rad::Ref<GGMLDevice> GetDevice() const noexcept { return m_device; }
    [[nodiscard]] std::string_view GetName() const noexcept;
    [[nodiscard]] size_t GetAlignment() const noexcept;
    [[nodiscard]] size_t GetMaximumBufferSize() const noexcept;

    [[nodiscard]] rad::Ref<GGMLBuffer> CreateBuffer(size_t byteSize);
    [[nodiscard]] bool Compute(const rad::Ref<GGMLGraph>& graph) const;
    [[nodiscard]] bool ComputeAsync(const rad::Ref<GGMLGraph>& graph) const;
    void Synchronize() const;

private:
    GGMLBackend(rad::Ref<GGMLDevice> device, ggml_backend_t handle);

    rad::Ref<GGMLDevice> m_device;
    ggml_backend_t m_handle;
}; // class GGMLBackend

} // namespace sd
