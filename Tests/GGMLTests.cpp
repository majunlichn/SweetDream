#include <SweetDream/AI/GGMLContext.h>
#include <SweetDream/AI/GGMLGraph.h>
#include <SweetDream/AI/GGMLTensor.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <limits>
#include <span>

namespace
{

TEST(GGMLContext, RejectedInitLeavesTheObjectUnchanged)
{
    sd::GGMLContext context;
    alignas(GGML_MEM_ALIGN) std::array<std::byte, 4096> buffer = {};

    // Invalid caller-owned memory must not reach ggml's assertions.
    {
        EXPECT_FALSE(context.Init({buffer.size() - 1, buffer.data() + 1, false}));
        EXPECT_FALSE(context.Init({0, buffer.data(), false}));
        EXPECT_FALSE(context.Init({std::numeric_limits<size_t>::max(), nullptr, false}));
        EXPECT_FALSE(context.IsInitialized());
    }
}

TEST(GGMLContext, RejectedReinitKeepsTheExistingContext)
{
    sd::GGMLContext context;
    ASSERT_TRUE(context.Init({4096, nullptr, false}));
    ggml_context* handle = context.GetHandle();

    // A failed reinitialization must not replace or destroy the active context.
    {
        EXPECT_FALSE(context.Init({4096, nullptr, true}));
        EXPECT_EQ(context.GetHandle(), handle);
        EXPECT_TRUE(context.IsInitialized());
    }
}

TEST(GGMLContext, DestroyIsRepeatableAndAllowsReinit)
{
    sd::GGMLContext context;
    alignas(GGML_MEM_ALIGN) std::array<std::byte, 4096> buffer = {};

    // Destruction is repeatable and permits another initialization.
    {
        ASSERT_TRUE(context.Init({buffer.size(), buffer.data(), false}));
        context.Destroy();
        context.Destroy();
        EXPECT_FALSE(context.IsInitialized());
        ASSERT_TRUE(context.Init({4096, nullptr, true}));
    }
}

TEST(GGMLContext, FactoryReturnsOnlyInitializedContext)
{
    alignas(GGML_MEM_ALIGN) std::array<std::byte, 4096> buffer = {};

    // The factory publishes only successfully initialized contexts.
    {
        EXPECT_EQ(sd::GGMLContext::Create({0, buffer.data(), false}), nullptr);
        const rad::Ref<sd::GGMLContext> created = sd::GGMLContext::Create({4096, nullptr, true});
        ASSERT_NE(created, nullptr);
        EXPECT_TRUE(created->IsInitialized());
    }
}

TEST(GGMLTensor, InvalidCreationLeavesTheContextUsable)
{
    const rad::Ref<sd::GGMLContext> context =
        sd::GGMLContext::Create({1024 * 1024, nullptr, false});
    ASSERT_NE(context, nullptr);

    // Inputs that would otherwise trigger ggml assertions are rejected first.
    {
        const std::array<int64_t, 1> scalarShape{1};
        EXPECT_EQ(sd::GGMLTensor::Create(nullptr, GGML_TYPE_F32, scalarShape), nullptr);
        EXPECT_EQ(sd::GGMLTensor::Create(context, GGML_TYPE_F32, {}), nullptr);
        EXPECT_EQ(
            sd::GGMLTensor::Create(context, GGML_TYPE_F32, std::array<int64_t, 2>{2, 0}), nullptr);
        EXPECT_EQ(
            sd::GGMLTensor::Create(context, GGML_TYPE_Q4_0, std::array<int64_t, 1>{31}), nullptr);
        EXPECT_EQ(
            sd::GGMLTensor::Create(context, GGML_TYPE_F32, std::array<int64_t, 2>{INT64_MAX, 2}),
            nullptr);
        EXPECT_EQ(
            sd::GGMLTensor::Create(context, GGML_TYPE_F32, std::array<int64_t, 1>{1000000}),
            nullptr);
    }

    // Rejected allocations must not consume or invalidate the context.
    {
        const rad::Ref<sd::GGMLTensor> tensor =
            sd::GGMLTensor::Create(context, GGML_TYPE_F32, std::array<int64_t, 2>{2, 3});
        EXPECT_NE(tensor, nullptr);
    }
}

TEST(GGMLTensor, MetadataFlagsAndDataCopyRoundTrip)
{
    const rad::Ref<sd::GGMLContext> context = sd::GGMLContext::Create({4096, nullptr, false});
    ASSERT_NE(context, nullptr);

    const std::array<int64_t, 2> shape{2, 3};
    const rad::Ref<sd::GGMLTensor> tensor = sd::GGMLTensor::Create(context, GGML_TYPE_F32, shape);
    ASSERT_NE(tensor, nullptr);
    EXPECT_EQ(tensor->GetType(), GGML_TYPE_F32);
    EXPECT_EQ(tensor->GetTypeName(), "f32");
    EXPECT_EQ(tensor->GetDimensionCount(), 2);
    EXPECT_TRUE(std::ranges::equal(tensor->GetShape(), std::array<int64_t, 2>{2, 3}));
    EXPECT_EQ(tensor->GetElementCount(), 6);
    EXPECT_EQ(tensor->GetByteSize(), 6 * sizeof(float));
    EXPECT_TRUE(tensor->IsMatrix());
    EXPECT_TRUE(tensor->IsContiguous());

    tensor->SetName("weights");
    tensor->SetInput();
    tensor->SetOutput();
    tensor->SetParameter();
    EXPECT_EQ(tensor->GetName(), "weights");
    EXPECT_TRUE(tensor->IsInput());
    EXPECT_TRUE(tensor->IsOutput());
    EXPECT_TRUE(tensor->IsParameter());

    const std::array<float, 6> source{1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f};
    ASSERT_TRUE(tensor->CopyFrom(std::as_bytes(std::span{source})));
    std::array<float, 6> destination{};
    ASSERT_TRUE(tensor->CopyTo(std::as_writable_bytes(std::span{destination})));
    EXPECT_EQ(destination, source);

    // Copy APIs reject mismatched buffers without changing existing data.
    {
        std::array<std::byte, 1> wrongSize{};
        EXPECT_FALSE(tensor->CopyFrom(wrongSize));
        EXPECT_FALSE(tensor->CopyTo(wrongSize));
        ASSERT_TRUE(tensor->CopyTo(std::as_writable_bytes(std::span{destination})));
        EXPECT_EQ(destination, source);
    }
}

TEST(GGMLTensor, ViewsShareStorageAndRetainTheContext)
{
    rad::Ref<sd::GGMLTensor> reshaped;
    {
        const rad::Ref<sd::GGMLContext> context = sd::GGMLContext::Create({4096, nullptr, false});
        ASSERT_NE(context, nullptr);
        const rad::Ref<sd::GGMLTensor> tensor =
            sd::GGMLTensor::Create(context, GGML_TYPE_F32, std::array<int64_t, 2>{2, 3});
        ASSERT_NE(tensor, nullptr);

        const std::array<float, 6> source{1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f};
        ASSERT_TRUE(tensor->CopyFrom(std::as_bytes(std::span{source})));
        EXPECT_EQ(tensor->Reshape(std::array<int64_t, 2>{2, 2}), nullptr);
        reshaped = tensor->Reshape(std::array<int64_t, 2>{3, 2});
        ASSERT_NE(reshaped, nullptr);
        EXPECT_TRUE(reshaped->IsView());
        EXPECT_EQ(reshaped->GetContext(), context);
        EXPECT_EQ(reshaped->GetByteSize(), tensor->GetByteSize());
    }

    // The view remains valid after the original tensor and local context are released.
    {
        const std::array<float, 6> expected{1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f};
        std::array<float, 6> actual{};
        ASSERT_TRUE(reshaped->CopyTo(std::as_writable_bytes(std::span{actual})));
        EXPECT_EQ(actual, expected);
    }
}

TEST(GGMLTensor, NonContiguousViewsRejectFlatDataCopy)
{
    const rad::Ref<sd::GGMLContext> context = sd::GGMLContext::Create({4096, nullptr, false});
    ASSERT_NE(context, nullptr);
    const rad::Ref<sd::GGMLTensor> tensor =
        sd::GGMLTensor::Create(context, GGML_TYPE_F32, std::array<int64_t, 2>{2, 3});
    ASSERT_NE(tensor, nullptr);
    const rad::Ref<sd::GGMLTensor> transposed = tensor->Transpose();
    ASSERT_NE(transposed, nullptr);

    // A flat copy would silently read the permuted bytes in storage order.
    {
        EXPECT_TRUE(transposed->IsView());
        EXPECT_FALSE(transposed->IsContiguous());
        EXPECT_TRUE(std::ranges::equal(transposed->GetShape(), std::array<int64_t, 2>{3, 2}));
        std::array<std::byte, 6 * sizeof(float)> data{};
        EXPECT_FALSE(transposed->CopyFrom(data));
        EXPECT_FALSE(transposed->CopyTo(data));
    }
}

TEST(GGMLTensor, NoAllocTensorRejectsHostDataAccess)
{
    const rad::Ref<sd::GGMLContext> context = sd::GGMLContext::Create({4096, nullptr, true});
    ASSERT_NE(context, nullptr);
    const rad::Ref<sd::GGMLTensor> tensor =
        sd::GGMLTensor::Create(context, GGML_TYPE_F32, std::array<int64_t, 1>{4});
    ASSERT_NE(tensor, nullptr);
    const std::array<std::byte, 4 * sizeof(float)> source{};
    std::array<std::byte, 4 * sizeof(float)> destination{};

    // no_alloc tensors need backend allocation before host transfer.
    {
        EXPECT_FALSE(tensor->CopyFrom(source));
        EXPECT_FALSE(tensor->CopyTo(destination));
    }
}

TEST(GGMLGraph, AddOutputBuildsTheForwardGraph)
{
    const rad::Ref<sd::GGMLContext> context =
        sd::GGMLContext::Create({1024 * 1024, nullptr, false});
    ASSERT_NE(context, nullptr);
    const rad::Ref<sd::GGMLGraph> graph = sd::GGMLGraph::Create(context, 8);
    ASSERT_NE(graph, nullptr);
    const rad::Ref<sd::GGMLTensor> lhs =
        sd::GGMLTensor::Create(context, GGML_TYPE_F32, std::array<int64_t, 1>{4});
    const rad::Ref<sd::GGMLTensor> rhs =
        sd::GGMLTensor::Create(context, GGML_TYPE_F32, std::array<int64_t, 1>{4});
    ASSERT_NE(lhs, nullptr);
    ASSERT_NE(rhs, nullptr);
    lhs->SetName("lhs");
    rhs->SetName("rhs");
    const rad::Ref<sd::GGMLTensor> output = sd::GGMLTensor::WrapBorrowed(
        context, ggml_add(context->GetHandle(), lhs->GetHandle(), rhs->GetHandle()));
    ASSERT_NE(output, nullptr);
    output->SetName("sum");

    // A graph includes the output node and exposes named leaves and nodes.
    {
        ASSERT_TRUE(graph->AddOutput(output));
        EXPECT_TRUE(output->IsOutput());
        EXPECT_EQ(graph->GetNodeCount(), 1);
        EXPECT_EQ(graph->GetNode(0)->GetHandle(), output->GetHandle());
        EXPECT_EQ(graph->FindTensor("sum")->GetHandle(), output->GetHandle());
        EXPECT_EQ(graph->FindTensor("lhs")->GetHandle(), lhs->GetHandle());
        EXPECT_EQ(graph->FindTensor("missing"), nullptr);
    }
}

TEST(GGMLGraph, InvalidCreationLeavesTheContextUsable)
{
    const rad::Ref<sd::GGMLContext> context = sd::GGMLContext::Create({4096, nullptr, false});
    ASSERT_NE(context, nullptr);

    EXPECT_EQ(sd::GGMLGraph::Create(nullptr, 8), nullptr);
    EXPECT_EQ(sd::GGMLGraph::Create(context, 0), nullptr);
    EXPECT_EQ(sd::GGMLGraph::Create(context, SIZE_MAX), nullptr);
    EXPECT_EQ(sd::GGMLGraph::Create(context), nullptr);
    EXPECT_NE(sd::GGMLGraph::Create(context, 8), nullptr);
}

TEST(GGMLGraph, RejectedOutputLeavesTheGraphUnchanged)
{
    const rad::Ref<sd::GGMLContext> context =
        sd::GGMLContext::Create({1024 * 1024, nullptr, false});
    const rad::Ref<sd::GGMLContext> otherContext =
        sd::GGMLContext::Create({1024 * 1024, nullptr, false});
    ASSERT_NE(context, nullptr);
    ASSERT_NE(otherContext, nullptr);
    const rad::Ref<sd::GGMLGraph> graph = sd::GGMLGraph::Create(context, 2);
    const rad::Ref<sd::GGMLGraph> undersizedGraph = sd::GGMLGraph::Create(context, 1);
    const rad::Ref<sd::GGMLTensor> lhs =
        sd::GGMLTensor::Create(context, GGML_TYPE_F32, std::array<int64_t, 1>{4});
    const rad::Ref<sd::GGMLTensor> rhs =
        sd::GGMLTensor::Create(context, GGML_TYPE_F32, std::array<int64_t, 1>{4});
    const rad::Ref<sd::GGMLTensor> output = sd::GGMLTensor::WrapBorrowed(
        context, ggml_add(context->GetHandle(), lhs->GetHandle(), rhs->GetHandle()));
    const rad::Ref<sd::GGMLTensor> foreign =
        sd::GGMLTensor::Create(otherContext, GGML_TYPE_F32, std::array<int64_t, 1>{4});
    ASSERT_NE(graph, nullptr);
    ASSERT_NE(undersizedGraph, nullptr);
    ASSERT_NE(output, nullptr);
    ASSERT_NE(foreign, nullptr);

    // Capacity and ownership failures must not partially add graph entries.
    {
        EXPECT_FALSE(graph->AddOutput(nullptr));
        EXPECT_FALSE(graph->AddOutput(foreign));
        EXPECT_FALSE(undersizedGraph->AddOutput(output));
        EXPECT_EQ(undersizedGraph->GetNodeCount(), 0);
        EXPECT_TRUE(graph->AddOutput(output));
        EXPECT_EQ(graph->GetNodeCount(), 1);
        graph->Clear();
        EXPECT_EQ(graph->GetNodeCount(), 0);
        EXPECT_TRUE(graph->AddOutput(output));
    }
}

TEST(GGMLGraph, RetainsItsContext)
{
    rad::Ref<sd::GGMLGraph> graph;
    {
        const rad::Ref<sd::GGMLContext> context =
            sd::GGMLContext::Create({1024 * 1024, nullptr, false});
        ASSERT_NE(context, nullptr);
        graph = sd::GGMLGraph::Create(context, 4);
        ASSERT_NE(graph, nullptr);
        EXPECT_EQ(graph->GetContext(), context);
    }
    EXPECT_TRUE(graph->GetContext()->IsInitialized());
}

} // namespace
