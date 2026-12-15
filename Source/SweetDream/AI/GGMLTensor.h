#pragma once

#include <SweetDream/AI/GGMLContext.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace sd
{

// Borrows a tensor descriptor and data owned by a GGMLContext, retaining the context for its lifetime.
class GGMLTensor final : public rad::RefCounted<GGMLTensor>
{
public:
    [[nodiscard]] static rad::Ref<GGMLTensor> Create(
        rad::Ref<GGMLContext> context, ggml_type type, std::span<const int64_t> shape);
    [[nodiscard]] static rad::Ref<GGMLTensor> WrapBorrowed(
        rad::Ref<GGMLContext> context, ggml_tensor* tensor);

    [[nodiscard]] rad::Ref<GGMLContext> GetContext() const noexcept { return m_context; }
    [[nodiscard]] ggml_tensor* GetHandle() const noexcept { return m_handle; }

    [[nodiscard]] ggml_type GetType() const noexcept;
    [[nodiscard]] std::string_view GetTypeName() const noexcept;
    [[nodiscard]] int GetDimensionCount() const noexcept;
    [[nodiscard]] std::span<const int64_t> GetShape() const noexcept;
    [[nodiscard]] std::span<const size_t> GetByteStrides() const noexcept;
    [[nodiscard]] int64_t GetElementCount() const noexcept;
    [[nodiscard]] size_t GetByteSize() const noexcept;
    [[nodiscard]] std::string_view GetName() const noexcept;

    [[nodiscard]] bool IsScalar() const noexcept;
    [[nodiscard]] bool IsVector() const noexcept;
    [[nodiscard]] bool IsMatrix() const noexcept;
    [[nodiscard]] bool IsContiguous() const noexcept;
    [[nodiscard]] bool IsView() const noexcept;
    [[nodiscard]] bool IsInput() const noexcept;
    [[nodiscard]] bool IsOutput() const noexcept;
    [[nodiscard]] bool IsParameter() const noexcept;

    void SetName(std::string_view name);
    void SetInput();
    void SetOutput();
    void SetParameter();

    [[nodiscard]] rad::Ref<GGMLTensor> Reshape(std::span<const int64_t> shape) const;
    [[nodiscard]] rad::Ref<GGMLTensor> Transpose() const;
    [[nodiscard]] bool CopyFrom(std::span<const std::byte> data) const;
    [[nodiscard]] bool CopyTo(std::span<std::byte> data) const;

private:
    GGMLTensor(rad::Ref<GGMLContext> context, ggml_tensor* handle);

    rad::Ref<GGMLContext> m_context;
    ggml_tensor* m_handle;
}; // class GGMLTensor

} // namespace sd
