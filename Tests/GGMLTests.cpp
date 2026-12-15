#include <SweetDream/AI/GGML.h>

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <limits>

namespace
{

TEST(GGML, ContextInitDestroy)
{
    sd::GGMLContext context;
    alignas(GGML_MEM_ALIGN) std::array<std::byte, 4096> buffer = {};

    // Invalid memory must not reach ggml's alignment assertions.
    {
        EXPECT_FALSE(context.Init({buffer.size() - 1, buffer.data() + 1, false}));
        EXPECT_FALSE(context.Init({0, buffer.data(), false}));
        EXPECT_FALSE(context.Init({std::numeric_limits<size_t>::max(), nullptr, false}));
        EXPECT_FALSE(context.IsInitialized());
    }

    // Reinitialization is rejected until the context is destroyed.
    {
        context.Destroy();
        ASSERT_TRUE(context.Init({buffer.size(), buffer.data(), false}));
        ggml_context* handle = context.GetHandle();
        EXPECT_FALSE(context.Init({buffer.size(), nullptr, true}));
        EXPECT_EQ(context.GetHandle(), handle);
        context.Destroy();
        context.Destroy();
        EXPECT_FALSE(context.IsInitialized());
        ASSERT_TRUE(context.Init({4096, nullptr, true}));
    }

    // The factory returns an initialized context or null on invalid input.
    {
        EXPECT_EQ(sd::GGMLContext::Create({0, buffer.data(), false}), nullptr);
        const rad::Ref<sd::GGMLContext> created = sd::GGMLContext::Create({4096, nullptr, true});
        ASSERT_NE(created, nullptr);
        EXPECT_TRUE(created->IsInitialized());
    }
}

} // namespace
