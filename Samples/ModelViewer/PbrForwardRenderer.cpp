#include "PbrForwardRenderer.h"
#include "PreparedModel.h"

#include <SweetDream/Core/IO/Logging.h>
#include <SweetDream/GPU/Vulkan/VulkanBuffer.h>
#include <SweetDream/GPU/Vulkan/VulkanCommand.h>
#include <SweetDream/GPU/Vulkan/VulkanDescriptor.h>
#include <SweetDream/GPU/Vulkan/VulkanFence.h>
#include <SweetDream/GPU/Vulkan/VulkanImage.h>
#include <SweetDream/GPU/Vulkan/VulkanMipmap.h>
#include <SweetDream/GPU/Vulkan/VulkanPipeline.h>
#include <SweetDream/GPU/Vulkan/VulkanQueue.h>
#include <SweetDream/GPU/Vulkan/VulkanSampler.h>
#include <SweetDream/GPU/Vulkan/VulkanUploader.h>

#include <Eigen/Geometry>
#include <Eigen/LU>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include <stdexcept>
#include <unordered_map>

using namespace sd;

namespace
{

constexpr uint32_t VertexSpirv[] =
#include "Generated/PbrForwardVert.inc"
    ;
constexpr uint32_t FragmentSpirv[] =
#include "Generated/PbrForwardFrag.inc"
    ;
constexpr uint32_t DisplayVertexSpirv[] =
#include "Generated/DisplayEncodeVert.inc"
    ;
constexpr uint32_t DisplayFragmentSpirv[] =
#include "Generated/DisplayEncodeFrag.inc"
    ;

constexpr auto ViewStages = vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment;
constexpr auto UniformType = vk::DescriptorType::eUniformBuffer;
constexpr auto SamplerDescriptorType = vk::DescriptorType::eCombinedImageSampler;
constexpr auto DisplayImageType = vk::DescriptorType::eSampledImage;
constexpr auto LinearColorFormat = vk::Format::eR16G16B16A16Sfloat;
constexpr auto Graphics = vk::PipelineBindPoint::eGraphics;
constexpr auto TextureSlotCount = static_cast<uint32_t>(TextureSlots.size());
constexpr std::array Topologies{
    vk::PrimitiveTopology::ePointList, vk::PrimitiveTopology::eLineList,
    vk::PrimitiveTopology::eTriangleList};

using Vertex = PreparedModel::Vertex;

struct ViewUniform
{
    rad::Matrix4f viewProjection;
    rad::Vector4f eye;
    rad::Vector4f lighting;
};

struct ObjectUniform
{
    rad::Matrix4f model;
    rad::Matrix4f normal = rad::Matrix4f::Zero();
};

struct MaterialUniform
{
    rad::Vector4f baseColor;
    rad::Vector4f emissiveCutoff;
    rad::Vector4f factors;
    std::array<int32_t, 4> modes;
    std::array<int32_t, 8> uvSets;
};

static_assert(sizeof(ViewUniform) == 96 && offsetof(ViewUniform, lighting) == 80);
static_assert(sizeof(ObjectUniform) == 128 && offsetof(ObjectUniform, normal) == 64);
static_assert(sizeof(MaterialUniform) == 96 && offsetof(MaterialUniform, uvSets) == 64);

using MaterialSamplers = std::array<vk::Sampler, TextureSlotCount>;

struct CachedSampler
{
    SamplerDesc desc;
    float anisotropy;
    rad::Ref<VulkanSampler> sampler;
};

struct MaterialResources
{
    rad::Ref<VulkanBuffer> uniform;
    rad::Ref<VulkanDescriptorSet> set;
    std::array<rad::Ref<VulkanImageView>, TextureSlotCount> views;
    std::array<SamplerDesc, TextureSlotCount> samplerDescs;
    MaterialSamplers samplers;
};

struct Primitive
{
    uint32_t firstIndex;
    uint32_t indexCount;
    std::size_t pipeline;
    std::size_t material;
    std::optional<rad::Vector3d> blendCenter;
};

struct Geometry
{
    rad::Ref<VulkanBuffer> vertices;
    rad::Ref<VulkanBuffer> indices;
    std::vector<Primitive> primitives;
};

struct Instance
{
    std::size_t geometry;
    ObjectUniform transform;
};

struct RenderScene
{
    std::vector<CachedSampler> samplerCache;
    std::vector<MaterialResources> materials;
    std::vector<Geometry> geometry;
    std::vector<Instance> instances;
};

struct ImageVariant
{
    bool mipmaps = false;
    rad::Ref<VulkanImageView> view;
};

struct ImageVariants
{
    std::optional<ImageVariant> linear;
    std::optional<ImageVariant> srgb;
};

using SceneImages = std::unordered_map<const ImageAsset*, ImageVariants>;

rad::Ref<VulkanImage> RecordImageUpload(
    VulkanDevice* device, VulkanCommandBuffer* command, VulkanBuffer* staging, vk::Extent2D extent,
    vk::Format format, uint32_t levels, bool mutableFormat)
{
    auto usage = vk::ImageUsageFlagBits::eSampled | vk::ImageUsageFlagBits::eTransferDst;
    if (levels > 1)
    {
        usage |= vk::ImageUsageFlagBits::eTransferSrc;
    }
    vk::ImageCreateInfo info;
    if (mutableFormat)
    {
        info.flags = vk::ImageCreateFlagBits::eMutableFormat;
    }
    info.imageType = vk::ImageType::e2D;
    info.format = format;
    info.extent = vk::Extent3D{extent.width, extent.height, 1};
    info.mipLevels = levels;
    info.arrayLayers = 1;
    info.usage = usage;
    VmaAllocationCreateInfo allocation{};
    allocation.usage = VMA_MEMORY_USAGE_AUTO;
    auto image = device->CreateImage(info, allocation);

    using Layout = vk::ImageLayout;
    using Stage = vk::PipelineStageFlagBits2;
    using Access = vk::AccessFlagBits2;
    constexpr auto color = vk::ImageAspectFlagBits::eColor;
    const auto handle = image->GetHandle();
    command->ImageMemoryBarrier(
        handle, {color, 0, levels, 0, 1}, Layout::eUndefined, Layout::eTransferDstOptimal,
        Stage::eNone, Access::eNone, Stage::eAllTransfer, Access::eTransferWrite);
    vk::BufferImageCopy copy;
    copy.imageSubresource = {color, 0, 0, 1};
    copy.imageExtent = vk::Extent3D{extent.width, extent.height, 1};
    command->CopyBufferToImage(staging->GetHandle(), handle, Layout::eTransferDstOptimal, copy);

    auto width = static_cast<int32_t>(extent.width);
    auto height = static_cast<int32_t>(extent.height);
    for (uint32_t level = 1; level < levels; ++level)
    {
        const vk::ImageSubresourceRange previous{color, level - 1, 1, 0, 1};
        command->ImageMemoryBarrier(
            handle, previous, Layout::eTransferDstOptimal, Layout::eTransferSrcOptimal,
            Stage::eAllTransfer, Access::eTransferWrite, Stage::eBlit, Access::eTransferRead);
        const int32_t nextWidth = std::max(1, width / 2);
        const int32_t nextHeight = std::max(1, height / 2);
        vk::ImageBlit region;
        region.srcSubresource = {color, level - 1, 0, 1};
        region.dstSubresource = {color, level, 0, 1};
        region.srcOffsets[1] = vk::Offset3D{width, height, 1};
        region.dstOffsets[1] = vk::Offset3D{nextWidth, nextHeight, 1};
        command->BlitImage(
            handle, Layout::eTransferSrcOptimal, handle, Layout::eTransferDstOptimal, region,
            vk::Filter::eLinear);
        command->ImageMemoryBarrier(
            handle, previous, Layout::eTransferSrcOptimal, Layout::eShaderReadOnlyOptimal,
            Stage::eBlit, Access::eTransferRead, Stage::eFragmentShader,
            Access::eShaderSampledRead);
        width = nextWidth;
        height = nextHeight;
    }
    command->ImageMemoryBarrier(
        handle, {color, levels - 1, 1, 0, 1}, Layout::eTransferDstOptimal,
        Layout::eShaderReadOnlyOptimal, Stage::eAllTransfer, Access::eTransferWrite,
        Stage::eFragmentShader, Access::eShaderSampledRead);
    return image;
}

rad::Ref<VulkanBuffer> UploadImageVariants(
    VulkanDevice* device, VulkanCommandBuffer* command, const PreparedModel& model,
    const ImageAsset* asset, ImageVariants& variants)
{
    constexpr std::array<unsigned char, 4> white{255, 255, 255, 255};
    const void* pixels = white.data();
    vk::Extent2D extent{1, 1};
    std::string label = "default texture";
    if (asset)
    {
        label = asset->m_name.empty() ? "embedded image" : asset->m_name;
        if (asset->m_sourceType == ImageSourceType::Rgba8)
        {
            extent = vk::Extent2D{asset->m_width, asset->m_height};
            pixels = asset->m_bytes.data();
        }
        else
        {
            if (asset->m_sourceType == ImageSourceType::ExternalFile)
            {
                label = rad::ToUtf8(asset->m_path);
            }
            const auto& decoded = model.decodedImages.at(asset);
            extent = vk::Extent2D{
                static_cast<uint32_t>(decoded.Width()), static_cast<uint32_t>(decoded.Height())};
            pixels = decoded.Data();
        }
    }

    const uint32_t maximum = device->GetProperties().limits.maxImageDimension2D;
    if (extent.width == 0 || extent.height == 0 || extent.width > maximum ||
        extent.height > maximum)
    {
        throw std::runtime_error("Invalid texture dimensions for this GPU: " + label);
    }
    constexpr auto linearFormat = vk::Format::eR8G8B8A8Unorm;
    constexpr auto srgbFormat = vk::Format::eR8G8B8A8Srgb;
    const uint32_t requestedLevels = VulkanMipmap::GetMipLevelCount(extent);
    const auto getLevels = [&](const std::optional<ImageVariant>& variant,
                               vk::Format format) -> uint32_t
    {
        if (!variant)
        {
            return 0;
        }
        const auto features = device->GetPhysicalDevice()
                                  .getFormatProperties(format, device->GetDispatcher())
                                  .optimalTilingFeatures;
        using Feature = vk::FormatFeatureFlagBits;
        constexpr auto required =
            Feature::eSampledImage | Feature::eSampledImageFilterLinear | Feature::eTransferDst;
        if ((features & required) != required)
        {
            throw std::runtime_error("GPU does not support filtering this image format: " + label);
        }
        if (variant->mipmaps && requestedLevels > 1)
        {
            constexpr auto blit = Feature::eBlitSrc | Feature::eBlitDst;
            if ((features & blit) == blit)
            {
                return requestedLevels;
            }
            SD_LOG(warn, "Mipmaps unavailable for {} ({})", label, vk::to_string(format));
        }
        return 1;
    };
    const uint32_t linearLevels = getLevels(variants.linear, linearFormat);
    const uint32_t srgbLevels = getLevels(variants.srgb, srgbFormat);
    const vk::DeviceSize size = static_cast<vk::DeviceSize>(extent.width) * extent.height * 4;
    auto staging = device->CreateUploadBuffer(size);
    staging->WriteHost(pixels, size);

    constexpr auto color = vk::ImageAspectFlagBits::eColor;
    const auto makeView = [](VulkanImage* image, vk::Format format, uint32_t levels)
    { return image->CreateView(vk::ImageViewType::e2D, format, {color, 0, levels, 0, 1}); };
    if (linearLevels > 1 && srgbLevels > 1)
    {
        // Both roles require mips; the blit filters in the underlying image's format.
        const auto linear = RecordImageUpload(
            device, command, staging.get(), extent, linearFormat, linearLevels, false);
        const auto srgb = RecordImageUpload(
            device, command, staging.get(), extent, srgbFormat, srgbLevels, false);
        variants.linear->view = makeView(linear.get(), linearFormat, linearLevels);
        variants.srgb->view = makeView(srgb.get(), srgbFormat, srgbLevels);
    }
    else
    {
        const auto format = linearLevels >= srgbLevels ? linearFormat : srgbFormat;
        const auto image = RecordImageUpload(
            device, command, staging.get(), extent, format, std::max(linearLevels, srgbLevels),
            linearLevels != 0 && srgbLevels != 0);
        if (variants.linear)
        {
            variants.linear->view = makeView(image.get(), linearFormat, linearLevels);
        }
        if (variants.srgb)
        {
            variants.srgb->view = makeView(image.get(), srgbFormat, srgbLevels);
        }
    }
    return staging;
}

void UploadSceneImages(VulkanDevice* device, const PreparedModel& model, SceneImages& images)
{
    auto pool = device->CreateCommandPool(
        VulkanQueueFamily::Graphics, vk::CommandPoolCreateFlagBits::eTransient);
    const auto command = pool->AllocateCommandBuffer(vk::CommandBufferLevel::ePrimary);
    std::vector<rad::Ref<VulkanBuffer>> staging;
    staging.reserve(images.size());
    command->Begin();
    for (auto& [asset, variants] : images)
    {
        staging.push_back(UploadImageVariants(device, command.get(), model, asset, variants));
    }
    command->End();
    const auto fence = device->CreateFence();
    device->GetQueue(VulkanQueueFamily::Graphics)->Submit(command.get(), fence.get());
    if (fence->Wait() != vk::Result::eSuccess)
    {
        throw std::runtime_error("Model texture upload did not complete");
    }
}

float ResolveAnisotropy(const VulkanDevice& device, PbrForwardRenderer::AnisotropyLevel level)
{
    using Level = PbrForwardRenderer::AnisotropyLevel;
    float requested = 1.0f;
    switch (level)
    {
    case Level::None:
        return 1.0f;
    case Level::Low:
        requested = 2.0f;
        break;
    case Level::Medium:
        requested = 4.0f;
        break;
    case Level::High:
        requested = 8.0f;
        break;
    default:
        throw std::invalid_argument("Invalid anisotropy level");
    }
    return device.GetEnabledFeatures().samplerAnisotropy
               ? std::min(requested, device.GetProperties().limits.maxSamplerAnisotropy)
               : 1.0f;
}

vk::SamplerAddressMode ToAddressMode(TextureWrap wrap)
{
    switch (wrap)
    {
    case TextureWrap::ClampToEdge:
        return vk::SamplerAddressMode::eClampToEdge;
    case TextureWrap::MirroredRepeat:
        return vk::SamplerAddressMode::eMirroredRepeat;
    case TextureWrap::Repeat:
        return vk::SamplerAddressMode::eRepeat;
    }
    throw std::invalid_argument("Invalid texture wrap mode");
}

vk::Filter ToFilter(TextureFilter filter)
{
    switch (filter)
    {
    case TextureFilter::Nearest:
        return vk::Filter::eNearest;
    case TextureFilter::Linear:
        return vk::Filter::eLinear;
    }
    throw std::invalid_argument("Invalid texture filter");
}

vk::SamplerMipmapMode ToMipmapMode(TextureMipFilter filter)
{
    switch (filter)
    {
    case TextureMipFilter::None:
    case TextureMipFilter::Nearest:
        return vk::SamplerMipmapMode::eNearest;
    case TextureMipFilter::Linear:
        return vk::SamplerMipmapMode::eLinear;
    }
    throw std::invalid_argument("Invalid texture mip filter");
}

vk::Sampler GetSampler(
    VulkanDevice* device, std::vector<CachedSampler>& cache, const SamplerDesc& desc,
    float anisotropy)
{
    const auto existing = std::ranges::find_if(
        cache, [&](const CachedSampler& entry)
        { return entry.desc == desc && entry.anisotropy == anisotropy; });
    if (existing != cache.end())
    {
        return existing->sampler->GetHandle();
    }

    vk::SamplerCreateInfo info;
    info.minFilter = ToFilter(desc.m_minFilter);
    info.magFilter = ToFilter(desc.m_magFilter);
    info.addressModeU = ToAddressMode(desc.m_wrapU);
    info.addressModeV = ToAddressMode(desc.m_wrapV);
    info.mipmapMode = ToMipmapMode(desc.m_mipFilter);
    // With nearest mip selection, 0.25 keeps mip zero but permits the minification filter.
    info.maxLod = desc.m_mipFilter == TextureMipFilter::None ? 0.25f : VK_LOD_CLAMP_NONE;
    info.anisotropyEnable = anisotropy > 1.0f;
    info.maxAnisotropy = anisotropy;
    cache.push_back({desc, anisotropy, device->CreateSampler(info)});
    return cache.back().sampler->GetHandle();
}

MaterialSamplers ResolveMaterialSamplers(
    VulkanDevice* device, std::vector<CachedSampler>& cache, const MaterialResources& material,
    float maxAnisotropy)
{
    MaterialSamplers samplers;
    for (std::size_t i = 0; i < samplers.size(); ++i)
    {
        const auto& desc = material.samplerDescs[i];
        const bool trilinear = desc.m_minFilter == TextureFilter::Linear &&
                               desc.m_magFilter == TextureFilter::Linear &&
                               desc.m_mipFilter == TextureMipFilter::Linear &&
                               material.views[i]->GetSubresourceRange().levelCount > 1;
        samplers[i] = GetSampler(device, cache, desc, trilinear ? maxAnisotropy : 1.0f);
    }
    return samplers;
}

void WriteMaterialImages(
    VulkanDevice* device, MaterialResources& material, const MaterialSamplers& samplers)
{
    std::array<vk::DescriptorImageInfo, TextureSlotCount> images;
    std::array<vk::WriteDescriptorSet, TextureSlotCount> writes;
    uint32_t count = 0;
    for (uint32_t i = 0; i < samplers.size(); ++i)
    {
        if (samplers[i] != material.samplers[i])
        {
            images[count] = {
                samplers[i], material.views[i]->GetHandle(),
                vk::ImageLayout::eShaderReadOnlyOptimal};
            writes[count] = {material.set->GetHandle(), i + 1,         0, 1,
                             SamplerDescriptorType,     &images[count]};
            ++count;
        }
    }
    device->UpdateDescriptorSets(
        vk::ArrayProxy<const vk::WriteDescriptorSet>{count, writes.data()});
    material.samplers = samplers;
}

bool UsesSrgb(std::size_t slot, const TextureBinding* binding)
{
    return binding && TextureSlots[slot].srgb;
}

MaterialResources CreateMaterial(
    VulkanDevice* device, const SceneImages& images, std::vector<CachedSampler>& cache,
    float maxAnisotropy, const PreparedModel::Material& prepared, rad::Ref<VulkanDescriptorSet> set)
{
    const Material defaults;
    const Material& material = prepared.source ? *prepared.source : defaults;
    MaterialResources resources{};
    resources.set = std::move(set);
    MaterialUniform uniform{
        material.m_baseColor,
        {material.m_emissive.x(), material.m_emissive.y(), material.m_emissive.z(),
         material.m_alphaCutoff},
        {material.m_metallic, material.m_roughness, material.m_normalScale,
         material.m_occlusionStrength},
        {material.m_alphaMode == AlphaMode::Blend  ? 2
         : material.m_alphaMode == AlphaMode::Mask ? 1
                                                   : 0,
         material.m_doubleSided ? 1 : 0, 0, 0},
        {-1, -1, -1, -1, -1, -1, -1, -1}};
    constexpr SamplerDesc fallbackSampler{
        TextureWrap::ClampToEdge, TextureWrap::ClampToEdge, TextureFilter::Linear,
        TextureFilter::Linear, TextureMipFilter::None};
    for (uint32_t i = 0; i < prepared.bindings.size(); ++i)
    {
        const auto* binding = prepared.bindings[i];
        if (binding)
        {
            uniform.uvSets[i] = static_cast<int32_t>(binding->m_texCoord);
        }
        const auto& variants = images.at(binding ? binding->m_texture.m_image.get() : nullptr);
        resources.views[i] = (UsesSrgb(i, binding) ? variants.srgb : variants.linear).value().view;
        resources.samplerDescs[i] = binding ? binding->m_texture.m_sampler : fallbackSampler;
    }
    resources.uniform = device->CreateUniformBuffer(sizeof(uniform));
    resources.uniform->WriteHost(&uniform, sizeof(uniform));
    resources.set->WriteBuffer(0, UniformType, resources.uniform.get());
    WriteMaterialImages(
        device, resources, ResolveMaterialSamplers(device, cache, resources, maxAnisotropy));
    return resources;
}

Geometry UploadMesh(VulkanDevice* device, VulkanUploader* uploader, PreparedModel::Mesh prepared)
{
    Geometry geometry;
    const auto vertexBytes = prepared.vertices.size() * sizeof(Vertex);
    geometry.vertices = device->CreateVertexBuffer(vertexBytes);
    uploader->UploadBuffer(geometry.vertices.get(), prepared.vertices.data(), vertexBytes);
    const auto indexBytes = prepared.indices.size() * sizeof(uint32_t);
    geometry.indices = device->CreateIndexBuffer(indexBytes);
    uploader->UploadBuffer(geometry.indices.get(), prepared.indices.data(), indexBytes);
    geometry.primitives.reserve(prepared.primitives.size());
    for (const auto& primitive : prepared.primitives)
    {
        std::size_t topology;
        switch (primitive.topology)
        {
        case MeshTopology::PointList:
            topology = 0;
            break;
        case MeshTopology::LineList:
            topology = 1;
            break;
        case MeshTopology::TriangleList:
            topology = 2;
            break;
        default:
            throw std::runtime_error("PbrForwardRenderer requires triangulated polygon meshes");
        }
        geometry.primitives.push_back(
            {primitive.firstIndex, primitive.indexCount,
             topology * 2 + (primitive.blendCenter ? 1 : 0), primitive.material,
             primitive.blendCenter});
    }
    return geometry;
}

RenderScene UploadScene(
    VulkanDevice* device, PreparedModel& model, VulkanDescriptorSetLayout* layout,
    float maxAnisotropy)
{
    RenderScene result;
    {
        const auto uploader = device->CreateUploader();
        result.geometry.reserve(model.meshes.size());
        for (auto& mesh : model.meshes)
        {
            result.geometry.push_back(UploadMesh(device, uploader.get(), std::move(mesh)));
        }
        uploader->SubmitAndWait();
    }
    result.instances.reserve(model.instances.size());
    for (const auto& [mesh, matrix] : model.instances)
    {
        ObjectUniform transform{matrix.cast<float>()};
        const rad::Matrix3d linear = matrix.topLeftCorner<3, 3>();
        const double determinant = linear.determinant();
        if (determinant != 0.0)
        {
            const rad::Matrix3d normal = linear.inverse().transpose();
            transform.normal.topLeftCorner<3, 3>() =
                (normal / normal.cwiseAbs().maxCoeff()).cast<float>();
        }
        transform.normal(3, 3) = determinant < 0.0 ? -1.0f : 1.0f;
        if (!transform.model.allFinite() || !transform.normal.allFinite())
        {
            throw std::runtime_error("Mesh transform exceeds the renderer's numeric range");
        }
        result.instances.push_back({mesh, transform});
    }

    if (model.materials.size() > std::numeric_limits<uint32_t>::max() / TextureSlotCount)
    {
        throw std::runtime_error("Scene has too many materials");
    }
    const auto count = static_cast<uint32_t>(model.materials.size());
    const std::array sizes{
        vk::DescriptorPoolSize{UniformType, count},
        vk::DescriptorPoolSize{SamplerDescriptorType, count * TextureSlotCount}};
    const auto pool = device->CreateDescriptorPool(count, sizes);
    auto sets = pool->Allocate(std::vector<vk::DescriptorSetLayout>(count, layout->GetHandle()));
    result.materials.reserve(count);
    SceneImages images;
    for (const auto& material : model.materials)
    {
        for (std::size_t slot = 0; slot < material.bindings.size(); ++slot)
        {
            const auto* binding = material.bindings[slot];
            const auto* texture = binding ? &binding->m_texture : nullptr;
            auto& variants = images[texture ? texture->m_image.get() : nullptr];
            auto& variant = UsesSrgb(slot, binding) ? variants.srgb : variants.linear;
            if (!variant)
            {
                variant.emplace();
            }
            variant->mipmaps |= texture && texture->m_sampler.m_mipFilter != TextureMipFilter::None;
        }
    }
    UploadSceneImages(device, model, images);
    for (std::size_t i = 0; i < model.materials.size(); ++i)
    {
        result.materials.push_back(CreateMaterial(
            device, images, result.samplerCache, maxAnisotropy, model.materials[i],
            std::move(sets[i])));
    }
    return result;
}

vk::Format FindDepthFormat(VulkanDevice* device)
{
    for (const auto format : {vk::Format::eD32Sfloat, vk::Format::eD16Unorm})
    {
        if (device->GetPhysicalDevice()
                .getFormatProperties(format, device->GetDispatcher())
                .optimalTilingFeatures &
            vk::FormatFeatureFlagBits::eDepthStencilAttachment)
        {
            return format;
        }
    }
    throw std::runtime_error("No supported depth format");
}

float SrgbToLinear(float value)
{
    return value <= 0.04045f ? value / 12.92f : std::pow((value + 0.055f) / 1.055f, 2.4f);
}

} // namespace

struct PbrForwardRenderer::State
{
    struct Frame
    {
        rad::Ref<VulkanBuffer> uniform;
        rad::Ref<VulkanDescriptorSet> set;
        rad::Ref<VulkanImageView> depth;
        rad::Ref<VulkanImageView> linearColor;
        rad::Ref<VulkanDescriptorSet> displaySet;
    };

    VulkanDevice* device;
    AnisotropyLevel anisotropy = DefaultAnisotropyLevel;
    float maxAnisotropy;
    vk::Format colorFormat = vk::Format::eUndefined;
    vk::Format depthFormat;
    vk::Extent2D extent;
    rad::Ref<VulkanDescriptorSetLayout> viewLayout;
    rad::Ref<VulkanDescriptorSetLayout> materialLayout;
    rad::Ref<VulkanPipelineLayout> layout;
    std::array<rad::Ref<VulkanGraphicsPipeline>, Topologies.size() * 2> pipelines;
    rad::Ref<VulkanDescriptorSetLayout> displaySetLayout;
    rad::Ref<VulkanPipelineLayout> displayLayout;
    rad::Ref<VulkanGraphicsPipeline> displayPipeline;
    std::vector<Frame> frames;
    RenderScene scene;
};

PbrForwardRenderer::PbrForwardRenderer(VulkanDevice* device, uint32_t frameSlotCount) :
    m_state(std::make_unique<State>())
{
    if (frameSlotCount == 0)
    {
        throw std::invalid_argument("PbrForwardRenderer requires at least one frame slot");
    }
    auto& s = *m_state;
    s.device = device;
    s.maxAnisotropy = ResolveAnisotropy(*device, s.anisotropy);
    s.depthFormat = FindDepthFormat(device);
    using Feature = vk::FormatFeatureFlagBits;
    constexpr auto required =
        Feature::eColorAttachment | Feature::eColorAttachmentBlend | Feature::eSampledImage;
    const auto features = device->GetPhysicalDevice()
                              .getFormatProperties(LinearColorFormat, device->GetDispatcher())
                              .optimalTilingFeatures;
    if ((features & required) != required)
    {
        throw std::runtime_error(
            "ModelViewer requires a blendable, sampled RGBA16F color attachment");
    }

    s.viewLayout = device->CreateDescriptorSetLayout(
        MakeDescriptorSetLayoutBinding(0, UniformType, ViewStages));
    std::array<vk::DescriptorSetLayoutBinding, TextureSlotCount + 1> bindings;
    for (uint32_t i = 0; i < bindings.size(); ++i)
    {
        bindings[i] = MakeDescriptorSetLayoutBinding(
            i, i == 0 ? UniformType : SamplerDescriptorType, vk::ShaderStageFlagBits::eFragment);
    }
    s.materialLayout = device->CreateDescriptorSetLayout(bindings);
    s.layout = device->CreatePipelineLayout(
        std::array{s.viewLayout->GetHandle(), s.materialLayout->GetHandle()},
        vk::PushConstantRange{vk::ShaderStageFlagBits::eVertex, 0, sizeof(ObjectUniform)});
    s.displaySetLayout = device->CreateDescriptorSetLayout(
        MakeDescriptorSetLayoutBinding(0, DisplayImageType, vk::ShaderStageFlagBits::eFragment));
    s.displayLayout = device->CreatePipelineLayout(s.displaySetLayout->GetHandle());

    const auto pool = device->CreateDescriptorPool(
        frameSlotCount, vk::DescriptorPoolSize{UniformType, frameSlotCount});
    auto sets = pool->Allocate(
        std::vector<vk::DescriptorSetLayout>(frameSlotCount, s.viewLayout->GetHandle()));
    const auto displayPool = device->CreateDescriptorPool(
        frameSlotCount, vk::DescriptorPoolSize{DisplayImageType, frameSlotCount});
    auto displaySets = displayPool->Allocate(
        std::vector<vk::DescriptorSetLayout>(frameSlotCount, s.displaySetLayout->GetHandle()));
    s.frames.reserve(frameSlotCount);
    for (uint32_t slot = 0; slot < frameSlotCount; ++slot)
    {
        auto uniform = device->CreateUniformBuffer(sizeof(ViewUniform));
        auto& set = sets[slot];
        set->WriteBuffer(0, UniformType, uniform.get());
        s.frames.push_back(
            {std::move(uniform), std::move(set), {}, {}, std::move(displaySets[slot])});
    }

    const auto vertex = device->CreateShaderModule(VertexSpirv);
    const auto fragment = device->CreateShaderModule(FragmentSpirv);
    for (std::size_t topology = 0; topology < Topologies.size(); ++topology)
    {
        for (bool blend : {false, true})
        {
            VulkanGraphicsPipelineCreateInfo info;
            info.m_stages.emplace_back(vk::ShaderStageFlagBits::eVertex, vertex);
            auto& frag = info.m_stages.emplace_back(vk::ShaderStageFlagBits::eFragment, fragment);
            frag.SetSpecialization<vk::Bool32>(0, topology == 2);
            info.m_vertexInputState.bindings = {{0, sizeof(Vertex), vk::VertexInputRate::eVertex}};
            info.m_vertexInputState.attributes = {
                {0, 0, vk::Format::eR32G32B32Sfloat, offsetof(Vertex, position)},
                {1, 0, vk::Format::eR32G32B32Sfloat, offsetof(Vertex, normal)},
                {2, 0, vk::Format::eR32G32B32A32Sfloat, offsetof(Vertex, color)},
                {3, 0, vk::Format::eR32G32B32A32Sfloat, offsetof(Vertex, uv)},
                {4, 0, vk::Format::eR32G32B32A32Sfloat, offsetof(Vertex, tangent)}};
            info.m_inputAssemblyState.topology = Topologies[topology];
            info.m_depthStencilState.depthTestEnable = VK_TRUE;
            info.m_depthStencilState.depthWriteEnable = blend ? VK_FALSE : VK_TRUE;
            info.m_depthStencilState.depthCompareOp = vk::CompareOp::eLessOrEqual;
            auto attachment = MakeOpaqueColorBlendAttachmentState();
            if (blend)
            {
                attachment.blendEnable = VK_TRUE;
                attachment.srcColorBlendFactor = vk::BlendFactor::eSrcAlpha;
                attachment.dstColorBlendFactor = vk::BlendFactor::eOneMinusSrcAlpha;
                attachment.srcAlphaBlendFactor = vk::BlendFactor::eOne;
                attachment.dstAlphaBlendFactor = vk::BlendFactor::eOneMinusSrcAlpha;
            }
            info.m_colorBlendState.attachments = {attachment};
            info.m_colorAttachmentFormats = {LinearColorFormat};
            info.m_depthAttachmentFormat = s.depthFormat;
            info.m_layout = s.layout;
            s.pipelines[topology * 2 + (blend ? 1 : 0)] = device->CreateGraphicsPipeline(info);
        }
    }
}

PbrForwardRenderer::~PbrForwardRenderer() = default;

void PbrForwardRenderer::SetScene(PreparedModel model)
{
    auto& s = *m_state;
    s.scene = UploadScene(s.device, model, s.materialLayout.get(), s.maxAnisotropy);
}

PbrForwardRenderer::AnisotropyLevel PbrForwardRenderer::GetAnisotropyLevel() const noexcept
{
    return m_state->anisotropy;
}

void PbrForwardRenderer::SetAnisotropyLevel(AnisotropyLevel level)
{
    auto& s = *m_state;
    const float maxAnisotropy = ResolveAnisotropy(*s.device, level);
    if (maxAnisotropy != s.maxAnisotropy)
    {
        struct Update
        {
            MaterialResources* material;
            MaterialSamplers samplers;
        };
        std::vector<Update> pending;
        for (auto& material : s.scene.materials)
        {
            auto samplers =
                ResolveMaterialSamplers(s.device, s.scene.samplerCache, material, maxAnisotropy);
            if (samplers != material.samplers)
            {
                pending.push_back({&material, samplers});
            }
        }
        if (!pending.empty())
        {
            s.device->WaitIdle();
            for (const auto& [material, samplers] : pending)
            {
                WriteMaterialImages(s.device, *material, samplers);
            }
        }
    }
    s.anisotropy = level;
    s.maxAnisotropy = maxAnisotropy;
}

void PbrForwardRenderer::Resize(vk::Format colorFormat, vk::Extent2D extent)
{
    auto& s = *m_state;
    if (s.colorFormat != colorFormat)
    {
        VulkanGraphicsPipelineCreateInfo info;
        info.m_stages.emplace_back(
            vk::ShaderStageFlagBits::eVertex, s.device->CreateShaderModule(DisplayVertexSpirv));
        auto& frag = info.m_stages.emplace_back(
            vk::ShaderStageFlagBits::eFragment, s.device->CreateShaderModule(DisplayFragmentSpirv));
        frag.SetSpecialization<vk::Bool32>(0, !IsSrgbColorFormat(colorFormat));
        info.m_colorBlendState.attachments = {MakeOpaqueColorBlendAttachmentState()};
        info.m_colorAttachmentFormats = {colorFormat};
        info.m_layout = s.displayLayout;
        s.displayPipeline = s.device->CreateGraphicsPipeline(info);
        s.colorFormat = colorFormat;
    }
    if (s.extent != extent)
    {
        for (auto& frame : s.frames)
        {
            frame.depth = s.device
                              ->CreateImage2D(
                                  extent.width, extent.height, s.depthFormat,
                                  vk::ImageUsageFlagBits::eDepthStencilAttachment)
                              ->CreateView2D();
            frame.linearColor =
                s.device
                    ->CreateImage2D(
                        extent.width, extent.height, LinearColorFormat,
                        vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eSampled)
                    ->CreateView2D();
            const vk::DescriptorImageInfo image{
                {}, frame.linearColor->GetHandle(), vk::ImageLayout::eShaderReadOnlyOptimal};
            s.device->UpdateDescriptorSets(
                vk::WriteDescriptorSet{
                    frame.displaySet->GetHandle(), 0, 0, 1, DisplayImageType, &image});
        }
        s.extent = extent;
    }
}

void PbrForwardRenderer::DrawScene(
    VulkanCommandBuffer* command, uint32_t slot, const View& view, const vk::Rect2D& viewport,
    const DisplaySettings& settings)
{
    auto& s = *m_state;
    auto& frame = s.frames[slot];
    const float width = static_cast<float>(viewport.extent.width);
    const float height = static_cast<float>(viewport.extent.height);
    const auto& worldToView = view.worldToView;
    const rad::Vector3f eye =
        -worldToView.topLeftCorner<3, 3>().transpose() * worldToView.col(3).head<3>();
    auto projection = view.projection;
    projection.row(1) *= -1.0f;
    const rad::Vector4f viewOrigin =
        view.type == CameraType::Orthographic
            ? rad::Vector4f{worldToView(2, 0), worldToView(2, 1), worldToView(2, 2), 0.0f}
            : rad::Vector4f{eye.x(), eye.y(), eye.z(), 1.0f};
    const ViewUniform uniform{
        projection * worldToView,
        viewOrigin,
        {std::exp2(settings.exposureEV), settings.keyLight, settings.ambientLight, 0.0f}};
    frame.uniform->WriteHost(&uniform, sizeof(uniform));

    using Layout = vk::ImageLayout;
    using Stage = vk::PipelineStageFlagBits2;
    using Access = vk::AccessFlagBits2;
    command->ImageMemoryBarrier(
        frame.depth->GetImage()->GetHandle(), frame.depth->GetSubresourceRange(),
        vk::ImageLayout::eUndefined, vk::ImageLayout::eDepthStencilAttachmentOptimal, Stage::eNone,
        {}, Stage::eEarlyFragmentTests | Stage::eLateFragmentTests,
        Access::eDepthStencilAttachmentRead | Access::eDepthStencilAttachmentWrite);
    auto* sceneColor = frame.linearColor.get();
    command->ImageMemoryBarrier(
        sceneColor->GetImage()->GetHandle(), sceneColor->GetSubresourceRange(), Layout::eUndefined,
        Layout::eColorAttachmentOptimal, Stage::eNone, {}, Stage::eColorAttachmentOutput,
        Access::eColorAttachmentWrite);
    VulkanRenderingAttachmentInfo colorAttachment{sceneColor, Layout::eColorAttachmentOptimal};
    const float background = SrgbToLinear(settings.background);
    const vk::ClearColorValue backgroundColor(std::array{background, background, background, 1.0f});
    const bool letterboxed = viewport.extent != s.extent;
    colorAttachment.clearValue.color =
        letterboxed ? vk::ClearColorValue(std::array{0.0f, 0.0f, 0.0f, 1.0f}) : backgroundColor;
    VulkanRenderingAttachmentInfo depth{
        frame.depth.get(), vk::ImageLayout::eDepthStencilAttachmentOptimal,
        vk::AttachmentLoadOp::eClear, vk::AttachmentStoreOp::eDontCare};
    depth.clearValue.depthStencil = vk::ClearDepthStencilValue{1.0f, 0};
    const vk::Rect2D area{{0, 0}, s.extent};
    command->BeginRendering({colorAttachment}, &depth, nullptr, &area);
    if (letterboxed)
    {
        command->ClearAttachments(
            vk::ClearAttachment{vk::ImageAspectFlagBits::eColor, 0, backgroundColor},
            vk::ClearRect{viewport, 0, 1});
    }
    command->SetViewportWithCount(
        vk::Viewport{
            static_cast<float>(viewport.offset.x), static_cast<float>(viewport.offset.y), width,
            height, 0.0f, 1.0f});
    command->SetScissorWithCount(viewport);
    const auto layout = s.layout->GetHandle();
    command->BindDescriptorSets(Graphics, layout, 0, frame.set->GetHandle());
    const auto draw = [&](const Instance& instance, const Primitive& primitive)
    {
        const auto& geometry = s.scene.geometry[instance.geometry];
        command->BindPipeline(Graphics, s.pipelines[primitive.pipeline]->GetHandle());
        command->BindDescriptorSets(
            Graphics, layout, 1, s.scene.materials[primitive.material].set->GetHandle());
        command->PushConstants(
            layout, vk::ShaderStageFlagBits::eVertex, 0, sizeof(ObjectUniform),
            &instance.transform);
        command->BindVertexBuffers(0, geometry.vertices->GetHandle(), vk::DeviceSize{0});
        command->BindIndexBuffer(geometry.indices->GetHandle(), 0, vk::IndexType::eUint32);
        command->DrawIndexed(primitive.indexCount, 1, primitive.firstIndex, 0, 0);
    };
    struct TransparentDraw
    {
        const Instance* instance;
        const Primitive* primitive;
        double depth;
    };
    std::vector<TransparentDraw> transparent;
    for (const auto& instance : s.scene.instances)
    {
        const auto viewDepth =
            worldToView.row(2).cast<double>() * instance.transform.model.cast<double>();
        for (const auto& primitive : s.scene.geometry[instance.geometry].primitives)
        {
            if (primitive.blendCenter)
            {
                const double depth = -viewDepth.dot(primitive.blendCenter->homogeneous());
                transparent.push_back({&instance, &primitive, depth});
            }
            else
            {
                draw(instance, primitive);
            }
        }
    }
    std::ranges::stable_sort(transparent, std::greater{}, &TransparentDraw::depth);
    for (const auto& item : transparent)
    {
        draw(*item.instance, *item.primitive);
    }
    command->EndRendering();

    command->ImageMemoryBarrier(
        sceneColor->GetImage()->GetHandle(), sceneColor->GetSubresourceRange(),
        Layout::eColorAttachmentOptimal, Layout::eShaderReadOnlyOptimal,
        Stage::eColorAttachmentOutput, Access::eColorAttachmentWrite, Stage::eFragmentShader,
        Access::eShaderSampledRead);
}

void PbrForwardRenderer::DrawDisplay(VulkanCommandBuffer* command, uint32_t slot)
{
    auto& s = *m_state;
    const vk::Rect2D area{{0, 0}, s.extent};
    command->BindPipeline(Graphics, s.displayPipeline->GetHandle());
    command->BindDescriptorSets(
        Graphics, s.displayLayout->GetHandle(), 0, s.frames[slot].displaySet->GetHandle());
    command->SetViewportWithCount(
        vk::Viewport{
            0.0f, 0.0f, static_cast<float>(s.extent.width), static_cast<float>(s.extent.height),
            0.0f, 1.0f});
    command->SetScissorWithCount(area);
    command->Draw(3, 1, 0, 0);
}
