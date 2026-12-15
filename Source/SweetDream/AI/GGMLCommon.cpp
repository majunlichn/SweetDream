#include <SweetDream/AI/GGMLCommon.h>

namespace sd::detail
{

bool CanAllocateGGMLObject(ggml_context* context, size_t byteSize)
{
    if (context == nullptr)
    {
        return false;
    }
    const size_t used = ggml_used_mem(context);
    const size_t capacity = ggml_get_mem_size(context);
    return used <= capacity && byteSize <= capacity - used;
}

} // namespace sd::detail
