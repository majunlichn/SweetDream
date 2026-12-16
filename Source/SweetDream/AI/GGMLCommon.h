#pragma once

#include <cstddef>

#include <rad/Core/RefCounted.h>

#include <ggml.h>
#include <ggml-backend.h>

namespace sd
{

namespace detail
{

[[nodiscard]] bool CanAllocateGGMLObject(ggml_context* context, size_t byteSize);

} // namespace detail

} // namespace sd
