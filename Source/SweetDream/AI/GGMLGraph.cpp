#include <SweetDream/AI/GGMLGraph.h>

#include <SweetDream/Core/IO/Logging.h>

#include <limits>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

namespace sd
{

rad::Ref<GGMLGraph> GGMLGraph::Create(rad::Ref<GGMLContext> context, size_t capacity)
{
    if (!context || !context->IsInitialized())
    {
        SD_LOG(err, "GGMLGraph requires an initialized GGMLContext");
        return nullptr;
    }
    if (capacity == 0 || capacity > static_cast<size_t>(std::numeric_limits<int>::max()) / 2 ||
        capacity > std::numeric_limits<size_t>::max() / (16 * sizeof(void*)))
    {
        SD_LOG(err, "GGMLGraph capacity is invalid");
        return nullptr;
    }

    const size_t graphByteSize = ggml_graph_overhead_custom(capacity, false);
    if (!detail::CanAllocateGGMLObject(context->GetHandle(), graphByteSize))
    {
        SD_LOG(err, "GGMLGraph does not fit in the context's remaining memory");
        return nullptr;
    }

    ggml_cgraph* handle = ggml_new_graph_custom(context->GetHandle(), capacity, false);
    if (handle == nullptr)
    {
        SD_LOG(err, "ggml_new_graph_custom failed");
        return nullptr;
    }
    return rad::Ref<GGMLGraph>{new GGMLGraph{std::move(context), handle, capacity}};
}

GGMLGraph::GGMLGraph(rad::Ref<GGMLContext> context, ggml_cgraph* handle, size_t capacity) :
    m_context{std::move(context)},
    m_handle{handle},
    m_capacity{capacity}
{
}

size_t GGMLGraph::GetNodeCount() const noexcept
{
    return static_cast<size_t>(ggml_graph_n_nodes(m_handle));
}

bool GGMLGraph::AddOutput(const rad::Ref<GGMLTensor>& output)
{
    if (!output || output->GetContext() != m_context)
    {
        SD_LOG(err, "GGMLGraph::AddOutput tensor must belong to the graph context");
        return false;
    }

    std::vector<ggml_tensor*> pending{output->GetHandle()};
    std::unordered_set<ggml_tensor*> newTensors;
    size_t newNodeCount = 0;
    size_t newLeafCount = 0;
    while (!pending.empty())
    {
        ggml_tensor* tensor = pending.back();
        pending.pop_back();
        if (m_tensors.contains(tensor) || !newTensors.insert(tensor).second)
        {
            continue;
        }
        if (tensor->op == GGML_OP_NONE && (tensor->flags & GGML_TENSOR_FLAG_PARAM) == 0)
        {
            ++newLeafCount;
        }
        else
        {
            ++newNodeCount;
        }
        for (ggml_tensor* source : tensor->src)
        {
            if (source != nullptr)
            {
                pending.push_back(source);
            }
        }
    }

    if (newNodeCount > m_capacity - GetNodeCount() || newLeafCount > m_capacity - m_leafCount)
    {
        SD_LOG(err, "GGMLGraph output exceeds the graph capacity");
        return false;
    }

    ggml_build_forward_expand(m_handle, output->GetHandle());
    output->SetOutput();
    m_tensors.insert(newTensors.begin(), newTensors.end());
    m_leafCount += newLeafCount;
    return true;
}

rad::Ref<GGMLTensor> GGMLGraph::GetNode(size_t index) const
{
    if (index >= GetNodeCount())
    {
        SD_LOG(err, "GGMLGraph::GetNode index is out of range");
        return nullptr;
    }
    ggml_tensor* tensor = ggml_graph_node(m_handle, static_cast<int>(index));
    return GGMLTensor::WrapBorrowed(m_context, tensor);
}

rad::Ref<GGMLTensor> GGMLGraph::FindTensor(std::string_view name) const
{
    const std::string terminatedName{name};
    ggml_tensor* tensor = ggml_graph_get_tensor(m_handle, terminatedName.c_str());
    if (tensor == nullptr)
    {
        return nullptr;
    }
    return GGMLTensor::WrapBorrowed(m_context, tensor);
}

void GGMLGraph::Clear()
{
    ggml_graph_clear(m_handle);
    m_leafCount = 0;
    m_tensors.clear();
}

} // namespace sd
