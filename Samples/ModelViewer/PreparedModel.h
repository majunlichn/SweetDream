#pragma once

#include "TextureSlots.h"

#include <SweetDream/Scene/Scene.h>

#include <rad/Core/FilePath.h>
#include <rad/IO/Image.h>

#include <array>
#include <unordered_map>

namespace sd
{

struct PreparedModel
{
    using MaterialBindings = std::array<const TextureBinding*, TextureSlots.size()>;

    struct Vertex
    {
        float position[3];
        float normal[3];
        float color[4];
        float uv[4];
        float tangent[4]; // w is zero if there is no authored tangent.
    };

    struct Material
    {
        const sd::Material* source;
        MaterialBindings bindings;
    };

    struct Primitive
    {
        uint32_t firstIndex;
        uint32_t indexCount;
        MeshTopology topology;
        std::size_t material;
        std::optional<rad::Vector3d> blendCenter; // Mesh-local bounds center for sorting.
    };

    struct Mesh
    {
        std::vector<Vertex> vertices;
        std::vector<uint32_t> indices;
        std::vector<Primitive> primitives;
    };

    struct Instance
    {
        std::size_t mesh;
        rad::Matrix4d transform;
    };

    // Owns the data borrowed by materials and image keys.
    rad::Ref<Scene> scene;
    rad::FilePath path;
    std::vector<Mesh> meshes;
    // These transforms place the model inside the unit sphere at the origin.
    std::vector<Instance> instances;
    std::vector<Material> materials;
    // Raw RGBA8 images can be uploaded directly from their ImageAsset.
    std::unordered_map<const ImageAsset*, rad::ImageUnorm8> decodedImages;
}; // struct PreparedModel

[[nodiscard]] PreparedModel PrepareModel(const rad::FilePath& path);

} // namespace sd
