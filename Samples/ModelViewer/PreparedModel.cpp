#include "PreparedModel.h"

#include <SweetDream/Core/IO/Logging.h>
#include <SweetDream/Scene/Import/SceneImporter.h>

#include <rad/IO/File.h>

#include <algorithm>
#include <filesystem>
#include <limits>
#include <map>
#include <stdexcept>
#include <utility>

namespace sd
{
namespace
{

rad::ImageUnorm8 DecodeImage(const ImageAsset& image)
{
    std::optional<rad::ImageUnorm8> decoded;
    if (image.m_sourceType == ImageSourceType::ExternalFile)
    {
        const auto bytes = rad::File::ReadAllBytes(image.m_path);
        if (!bytes)
        {
            throw std::runtime_error("Cannot read texture: " + rad::ToUtf8(image.m_path));
        }
        decoded = rad::ImageUnorm8::LoadFromMemory(bytes.value().data(), bytes.value().size(), 4);
    }
    else
    {
        decoded = rad::ImageUnorm8::LoadFromMemory(image.m_bytes.data(), image.m_bytes.size(), 4);
    }
    if (!decoded)
    {
        const auto label = image.m_sourceType == ImageSourceType::ExternalFile
                               ? rad::ToUtf8(image.m_path)
                           : image.m_name.empty() ? "embedded image"
                                                  : image.m_name;
        throw std::runtime_error("Cannot decode texture: " + label);
    }
    return std::move(*decoded);
}

PreparedModel::MaterialBindings PrepareBindings(
    PreparedModel& model, const Material* material, unsigned uvMask)
{
    PreparedModel::MaterialBindings bindings{};
    if (!material)
    {
        return bindings;
    }
    for (std::size_t i = 0; i < TextureSlots.size(); ++i)
    {
        const auto& slot = TextureSlots[i];
        const auto& texture = material->*slot.binding;
        if (!texture)
        {
            continue;
        }
        const auto& binding = *texture;
        if (binding.m_texCoord >= 2 || (uvMask & (1u << binding.m_texCoord)) == 0)
        {
            SD_LOG(
                warn, "ModelViewer: material '{}' texture slot {} requires unavailable UV{}",
                material->m_name, slot.label, binding.m_texCoord);
            continue;
        }
        bindings[i] = &binding;
        const auto* image = binding.m_texture.m_image.get();
        if (image->m_sourceType != ImageSourceType::Rgba8 && !model.decodedImages.contains(image))
        {
            model.decodedImages.emplace(image, DecodeImage(*image));
        }
    }
    return bindings;
}

rad::Vector3d PrimitiveCenter(const Mesh& mesh, const MeshPrimitive& primitive)
{
    rad::Vector3f minimum = mesh.m_positions[primitive.m_indices.front()];
    rad::Vector3f maximum = minimum;
    for (auto index : primitive.m_indices)
    {
        minimum = minimum.cwiseMin(mesh.m_positions[index]);
        maximum = maximum.cwiseMax(mesh.m_positions[index]);
    }
    return (minimum.cast<double>() + maximum.cast<double>()) * 0.5;
}

std::vector<PreparedModel::Vertex> PackVertices(const Mesh& mesh)
{
    std::vector<PreparedModel::Vertex> vertices(mesh.m_positions.size());
    for (std::size_t i = 0; i < vertices.size(); ++i)
    {
        auto& vertex = vertices[i];
        std::copy_n(mesh.m_positions[i].data(), 3, vertex.position);
        if (!mesh.m_normals.empty())
        {
            std::copy_n(mesh.m_normals[i].data(), 3, vertex.normal);
        }
        if (!mesh.m_tangents.empty())
        {
            std::copy_n(mesh.m_tangents[i].data(), 4, vertex.tangent);
        }
        std::ranges::fill(vertex.color, 1.0f);
        if (!mesh.m_colors.empty())
        {
            std::copy_n(mesh.m_colors[i].data(), 4, vertex.color);
        }
        for (std::size_t uv = 0; uv < std::min<std::size_t>(mesh.m_texCoords.size(), 2); ++uv)
        {
            if (!mesh.m_texCoords[uv].empty())
            {
                const auto& coord = mesh.m_texCoords[uv][i];
                vertex.uv[uv * 2] = coord.x();
                vertex.uv[uv * 2 + 1] = 1.0f - coord.y(); // Assimp UVs are bottom-left.
            }
        }
    }
    return vertices;
}

} // namespace

PreparedModel PrepareModel(const rad::FilePath& path)
{
    PreparedModel model;
    model.path = std::filesystem::absolute(path).lexically_normal();
    auto imported = SceneImporter::Import(model.path, {.triangulate = true});
    if (!imported)
    {
        throw std::runtime_error(imported.error().m_message);
    }
    model.scene = std::move(imported).value();

    std::unordered_map<const Mesh*, std::size_t> meshIndices;
    using MaterialKey = std::pair<const Material*, unsigned>;
    const auto materialLess = [](const MaterialKey& lhs, const MaterialKey& rhs)
    {
        return lhs.first == rhs.first ? lhs.second < rhs.second
                                      : std::less<const Material*>{}(lhs.first, rhs.first);
    };
    std::map<MaterialKey, std::size_t, decltype(materialLess)> materialIndices(materialLess);

    const auto addMesh = [&](const Mesh& mesh)
    {
        auto& prepared = model.meshes.emplace_back();
        prepared.vertices = PackVertices(mesh);
        prepared.primitives.reserve(mesh.m_primitives.size());
        unsigned uvMask = 0;
        for (std::size_t uv = 0; uv < std::min<std::size_t>(mesh.m_texCoords.size(), 2); ++uv)
        {
            if (!mesh.m_texCoords[uv].empty())
            {
                uvMask |= 1u << uv;
            }
        }
        for (const auto& primitive : mesh.m_primitives)
        {
            const auto* material = primitive.m_material.get();
            const auto [entry, inserted] =
                materialIndices.try_emplace({material, uvMask}, model.materials.size());
            if (inserted)
            {
                model.materials.push_back({material, PrepareBindings(model, material, uvMask)});
            }
            if (primitive.m_indices.size() >
                std::numeric_limits<uint32_t>::max() - prepared.indices.size())
            {
                throw std::runtime_error("Mesh has too many indices");
            }
            auto& item = prepared.primitives.emplace_back(
                static_cast<uint32_t>(prepared.indices.size()),
                static_cast<uint32_t>(primitive.m_indices.size()), primitive.m_topology,
                entry->second);
            if (material && material->m_alphaMode == AlphaMode::Blend)
            {
                item.blendCenter = PrimitiveCenter(mesh, primitive);
            }
            prepared.indices.insert(
                prepared.indices.end(), primitive.m_indices.begin(), primitive.m_indices.end());
        }
    };

    const double infinity = std::numeric_limits<double>::infinity();
    rad::Vector3d minimum = rad::Vector3d::Constant(infinity);
    rad::Vector3d maximum = rad::Vector3d::Constant(-infinity);
    std::vector<const SceneNode*> pending;
    for (const auto& node : model.scene->GetRoots())
    {
        pending.push_back(node.get());
    }
    while (!pending.empty())
    {
        const auto* node = pending.back();
        pending.pop_back();
        for (const auto& child : node->GetChildren())
        {
            pending.push_back(child.get());
        }
        const rad::Matrix4d world = node->GetCachedWorldTransform().value().cast<double>();
        for (const auto& mesh : node->m_meshes)
        {
            if (mesh->m_primitives.empty())
            {
                continue;
            }
            const auto [entry, inserted] = meshIndices.try_emplace(mesh.get(), model.meshes.size());
            if (inserted)
            {
                addMesh(*mesh);
            }
            model.instances.push_back({entry->second, world});
            const auto& bounds = mesh->m_bounds.value();
            const rad::Vector3d lo = bounds.m_min.cast<double>();
            const rad::Vector3d hi = bounds.m_max.cast<double>();
            const auto linear = world.topLeftCorner<3, 3>();
            const rad::Vector3d center = linear * ((lo + hi) * 0.5) + world.col(3).head<3>();
            const rad::Vector3d extent = linear.cwiseAbs() * ((hi - lo) * 0.5);
            minimum = minimum.cwiseMin(center - extent);
            maximum = maximum.cwiseMax(center + extent);
        }
    }
    if (model.instances.empty())
    {
        throw std::runtime_error("Scene contains no renderable meshes");
    }
    const rad::Vector3d center = (minimum + maximum) * 0.5;
    const double radius = (maximum - center).norm();
    const double scale = radius > 0.0 ? 1.0 / radius : 1.0;
    for (auto& instance : model.instances)
    {
        instance.transform.topLeftCorner<3, 3>() *= scale;
        auto translation = instance.transform.col(3).head<3>();
        translation = (translation - center) * scale;
    }
    return model;
}

} // namespace sd
