#include <SweetDream/AI/GGMLTensor.h>

#include <SweetDream/Core/IO/Logging.h>

#include <ggml-backend.h>

#include <cstring>
#include <limits>
#include <string>
#include <utility>

namespace sd
{
namespace
{

[[nodiscard]] bool ValidateShape(
    ggml_type type, std::span<const int64_t> shape, int64_t* elementCount = nullptr,
    size_t* byteSize = nullptr)
{
    if (type < 0 || type >= GGML_TYPE_COUNT)
    {
        SD_LOG(err, "GGMLTensor type is invalid");
        return false;
    }
    if (shape.empty() || shape.size() > GGML_MAX_DIMS)
    {
        SD_LOG(err, "GGMLTensor shape must contain between 1 and {} dimensions", GGML_MAX_DIMS);
        return false;
    }
    for (const int64_t dimension : shape)
    {
        if (dimension <= 0)
        {
            SD_LOG(err, "GGMLTensor dimensions must be greater than zero");
            return false;
        }
    }

    const int64_t blockSize = ggml_blck_size(type);
    const size_t typeSize = ggml_type_size(type);
    if (blockSize <= 0 || typeSize == 0 || shape.front() % blockSize != 0)
    {
        SD_LOG(err, "GGMLTensor's first dimension must be a multiple of its type's block size");
        return false;
    }

    int64_t count = 1;
    for (const int64_t dimension : shape)
    {
        if (dimension > std::numeric_limits<int64_t>::max() / count)
        {
            SD_LOG(err, "GGMLTensor element count is too large");
            return false;
        }
        count *= dimension;
    }
    if (elementCount != nullptr)
    {
        *elementCount = count;
    }

    if (byteSize != nullptr)
    {
        const int64_t blocks = shape.front() / blockSize;
        const uintmax_t maxSize = std::numeric_limits<size_t>::max();
        if (static_cast<uintmax_t>(blocks) > maxSize / typeSize)
        {
            SD_LOG(err, "GGMLTensor byte size is too large");
            return false;
        }
        size_t size = static_cast<size_t>(blocks) * typeSize;
        for (const int64_t dimension : shape.subspan(1))
        {
            const auto dimensionValue = static_cast<uintmax_t>(dimension);
            if (dimensionValue > maxSize)
            {
                SD_LOG(err, "GGMLTensor byte size is too large");
                return false;
            }
            const auto factor = static_cast<size_t>(dimensionValue);
            if (factor > std::numeric_limits<size_t>::max() / size)
            {
                SD_LOG(err, "GGMLTensor byte size is too large");
                return false;
            }
            size *= factor;
        }
        *byteSize = size;
    }
    return true;
}

[[nodiscard]] bool CanAllocateTensor(
    const rad::Ref<GGMLContext>& context, size_t tensorDataSize)
{
    if (GGML_TENSOR_SIZE > std::numeric_limits<size_t>::max() - tensorDataSize)
    {
        return false;
    }
    const size_t allocationSize = GGML_TENSOR_SIZE + tensorDataSize;
    if (allocationSize > std::numeric_limits<size_t>::max() - (GGML_MEM_ALIGN - 1))
    {
        return false;
    }
    const size_t paddedSize =
        (allocationSize + GGML_MEM_ALIGN - 1) / GGML_MEM_ALIGN * GGML_MEM_ALIGN;
    const size_t objectSize = ggml_tensor_overhead() - GGML_TENSOR_SIZE;
    const size_t used = ggml_used_mem(context->GetHandle());
    const size_t capacity = ggml_get_mem_size(context->GetHandle());
    if (objectSize > capacity - used || paddedSize > capacity - used - objectSize)
    {
        SD_LOG(err, "GGMLTensor does not fit in the context's remaining memory");
        return false;
    }
    return true;
}

} // namespace

rad::Ref<GGMLTensor> GGMLTensor::Create(
    rad::Ref<GGMLContext> context, ggml_type type, std::span<const int64_t> shape)
{
    if (!context || !context->IsInitialized())
    {
        SD_LOG(err, "GGMLTensor requires an initialized GGMLContext");
        return nullptr;
    }

    size_t dataSize = 0;
    if (!ValidateShape(type, shape, nullptr, &dataSize))
    {
        return nullptr;
    }
    if (ggml_get_no_alloc(context->GetHandle()))
    {
        dataSize = 0;
    }
    if (!CanAllocateTensor(context, dataSize))
    {
        return nullptr;
    }

    ggml_tensor* handle =
        ggml_new_tensor(context->GetHandle(), type, static_cast<int>(shape.size()), shape.data());
    if (handle == nullptr)
    {
        SD_LOG(err, "ggml_new_tensor failed");
        return nullptr;
    }
    return rad::Ref<GGMLTensor>{new GGMLTensor{std::move(context), handle}};
}

rad::Ref<GGMLTensor> GGMLTensor::WrapBorrowed(rad::Ref<GGMLContext> context, ggml_tensor* tensor)
{
    if (!context || !context->IsInitialized() || tensor == nullptr)
    {
        SD_LOG(err, "GGMLTensor::WrapBorrowed requires an initialized context and tensor");
        return nullptr;
    }
    return rad::Ref<GGMLTensor>{new GGMLTensor{std::move(context), tensor}};
}

GGMLTensor::GGMLTensor(rad::Ref<GGMLContext> context, ggml_tensor* handle) :
    m_context{std::move(context)},
    m_handle{handle}
{
}

ggml_type GGMLTensor::GetType() const noexcept
{
    return m_handle->type;
}

std::string_view GGMLTensor::GetTypeName() const noexcept
{
    return ggml_type_name(GetType());
}

int GGMLTensor::GetDimensionCount() const noexcept
{
    return ggml_n_dims(m_handle);
}

std::span<const int64_t> GGMLTensor::GetShape() const noexcept
{
    return {m_handle->ne, static_cast<size_t>(GetDimensionCount())};
}

std::span<const size_t> GGMLTensor::GetByteStrides() const noexcept
{
    return {m_handle->nb, static_cast<size_t>(GetDimensionCount())};
}

int64_t GGMLTensor::GetElementCount() const noexcept
{
    return ggml_nelements(m_handle);
}

size_t GGMLTensor::GetByteSize() const noexcept
{
    return ggml_nbytes(m_handle);
}

std::string_view GGMLTensor::GetName() const noexcept
{
    return ggml_get_name(m_handle);
}

bool GGMLTensor::IsScalar() const noexcept
{
    return ggml_is_scalar(m_handle);
}

bool GGMLTensor::IsVector() const noexcept
{
    return ggml_is_vector(m_handle);
}

bool GGMLTensor::IsMatrix() const noexcept
{
    return ggml_is_matrix(m_handle);
}

bool GGMLTensor::IsContiguous() const noexcept
{
    return ggml_is_contiguous(m_handle);
}

bool GGMLTensor::IsView() const noexcept
{
    return ggml_is_view(m_handle);
}

bool GGMLTensor::IsInput() const noexcept
{
    return (m_handle->flags & GGML_TENSOR_FLAG_INPUT) != 0;
}

bool GGMLTensor::IsOutput() const noexcept
{
    return (m_handle->flags & GGML_TENSOR_FLAG_OUTPUT) != 0;
}

bool GGMLTensor::IsParameter() const noexcept
{
    return (m_handle->flags & GGML_TENSOR_FLAG_PARAM) != 0;
}

void GGMLTensor::SetName(std::string_view name)
{
    const std::string terminatedName{name};
    ggml_set_name(m_handle, terminatedName.c_str());
}

void GGMLTensor::SetInput()
{
    ggml_set_input(m_handle);
}

void GGMLTensor::SetOutput()
{
    ggml_set_output(m_handle);
}

void GGMLTensor::SetParameter()
{
    ggml_set_param(m_handle);
}

rad::Ref<GGMLTensor> GGMLTensor::Reshape(std::span<const int64_t> shape) const
{
    int64_t elementCount = 0;
    if (!ValidateShape(GetType(), shape, &elementCount))
    {
        return nullptr;
    }
    if (elementCount != GetElementCount())
    {
        SD_LOG(err, "GGMLTensor::Reshape element count must remain unchanged");
        return nullptr;
    }
    if (!CanAllocateTensor(m_context, 0))
    {
        return nullptr;
    }

    ggml_tensor* handle = nullptr;
    switch (shape.size())
    {
    case 1:
        handle = ggml_reshape_1d(m_context->GetHandle(), m_handle, shape[0]);
        break;
    case 2:
        handle = ggml_reshape_2d(m_context->GetHandle(), m_handle, shape[0], shape[1]);
        break;
    case 3:
        handle = ggml_reshape_3d(m_context->GetHandle(), m_handle, shape[0], shape[1], shape[2]);
        break;
    case 4:
        handle = ggml_reshape_4d(
            m_context->GetHandle(), m_handle, shape[0], shape[1], shape[2], shape[3]);
        break;
    }
    if (handle == nullptr)
    {
        SD_LOG(err, "ggml_reshape failed");
        return nullptr;
    }
    return rad::Ref<GGMLTensor>{new GGMLTensor{m_context, handle}};
}

rad::Ref<GGMLTensor> GGMLTensor::Transpose() const
{
    if (!CanAllocateTensor(m_context, 0))
    {
        return nullptr;
    }
    ggml_tensor* handle = ggml_transpose(m_context->GetHandle(), m_handle);
    if (handle == nullptr)
    {
        SD_LOG(err, "ggml_transpose failed");
        return nullptr;
    }
    return rad::Ref<GGMLTensor>{new GGMLTensor{m_context, handle}};
}

bool GGMLTensor::CopyFrom(std::span<const std::byte> data) const
{
    if (!IsContiguous())
    {
        SD_LOG(err, "GGMLTensor::CopyFrom requires a contiguous tensor");
        return false;
    }
    if (data.size() != GetByteSize())
    {
        SD_LOG(err, "GGMLTensor::CopyFrom data size does not match tensor size");
        return false;
    }
    if (m_handle->buffer != nullptr)
    {
        ggml_backend_tensor_set(m_handle, data.data(), 0, data.size());
        return true;
    }
    if (m_handle->data == nullptr)
    {
        SD_LOG(err, "GGMLTensor has no allocated data");
        return false;
    }
    std::memcpy(m_handle->data, data.data(), data.size());
    return true;
}

bool GGMLTensor::CopyTo(std::span<std::byte> data) const
{
    if (!IsContiguous())
    {
        SD_LOG(err, "GGMLTensor::CopyTo requires a contiguous tensor");
        return false;
    }
    if (data.size() != GetByteSize())
    {
        SD_LOG(err, "GGMLTensor::CopyTo data size does not match tensor size");
        return false;
    }
    if (m_handle->buffer != nullptr)
    {
        ggml_backend_tensor_get(m_handle, data.data(), 0, data.size());
        return true;
    }
    if (m_handle->data == nullptr)
    {
        SD_LOG(err, "GGMLTensor has no allocated data");
        return false;
    }
    std::memcpy(data.data(), m_handle->data, data.size());
    return true;
}

} // namespace sd
