#pragma once

#include <SweetDream/AI/GGMLTensor.h>

#include <cstddef>
#include <string_view>
#include <unordered_set>

namespace sd
{

// Borrows a compute graph owned by a GGMLContext, retaining the context for its lifetime.
class GGMLGraph final : public rad::RefCounted<GGMLGraph>
{
public:
    [[nodiscard]] static rad::Ref<GGMLGraph> Create(
        rad::Ref<GGMLContext> context, size_t capacity = GGML_DEFAULT_GRAPH_SIZE);

    [[nodiscard]] rad::Ref<GGMLContext> GetContext() const noexcept { return m_context; }
    [[nodiscard]] ggml_cgraph* GetHandle() const noexcept { return m_handle; }
    [[nodiscard]] size_t GetCapacity() const noexcept { return m_capacity; }
    [[nodiscard]] size_t GetNodeCount() const noexcept;

    [[nodiscard]] bool AddOutput(const rad::Ref<GGMLTensor>& output);
    [[nodiscard]] rad::Ref<GGMLTensor> GetNode(size_t index) const;
    [[nodiscard]] rad::Ref<GGMLTensor> FindTensor(std::string_view name) const;
    void Clear();

private:
    GGMLGraph(rad::Ref<GGMLContext> context, ggml_cgraph* handle, size_t capacity);

    rad::Ref<GGMLContext> m_context;
    ggml_cgraph* m_handle;
    size_t m_capacity;
    size_t m_leafCount = 0;
    std::unordered_set<ggml_tensor*> m_tensors;
}; // class GGMLGraph

} // namespace sd
