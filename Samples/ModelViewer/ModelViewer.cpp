#include <SweetDream/Scene/Import/SceneImporter.h>

#include <boost/nowide/args.hpp>
#include <boost/nowide/iostream.hpp>

#include <cstddef>
#include <cstdlib>
#include <format>
#include <ostream>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace sd
{
namespace
{

constexpr std::string_view usage =
    "Usage: ModelViewer [--summary] [--triangulate] <model-file>\n"
    "Inspect a static scene without rendering. --summary hides the node tree.\n";

void PrintScene(const Scene& scene, bool summaryOnly)
{
    struct Entry
    {
        const SceneNode* node;
        std::size_t depth;
    };
    std::vector<Entry> pending;
    const auto pushNodes = [&pending](auto nodes, std::size_t depth)
    {
        for (auto it = nodes.rbegin(); it != nodes.rend(); ++it)
        {
            pending.push_back({it->get(), depth});
        }
    };
    const auto roots = scene.GetRoots();
    pushNodes(roots, 0);

    std::unordered_set<const Mesh*> meshes;
    std::unordered_set<const Material*> materials;
    std::unordered_set<const Texture*> textures;
    std::size_t nodeCount = 0, meshReferences = 0, cameras = 0, lights = 0;
    std::size_t vertices = 0, points = 0, lines = 0, triangles = 0, polygons = 0;
    std::size_t externalTextures = 0;
    auto& out = boost::nowide::cout;
    if (!summaryOnly)
    {
        out << "Nodes:\n";
    }
    while (!pending.empty())
    {
        const auto [node, depth] = pending.back();
        pending.pop_back();
        ++nodeCount;
        meshReferences += node->m_meshes.size();
        cameras += node->m_camera.has_value();
        lights += node->m_light.has_value();
        if (!summaryOnly)
        {
            const auto& world = node->GetCachedWorldTransform().value();
            std::string_view cameraLabel;
            if (node->m_camera)
            {
                cameraLabel = node->m_camera->m_type == CameraType::Perspective
                    ? " | perspective camera" : " | orthographic camera";
            }
            out << std::format("{}- {} | meshes: {} | world position: ({:.6g}, {:.6g}, {:.6g}){}{}\n",
                std::string(depth * 2, ' '), node->m_name.empty() ? "<unnamed>" : node->m_name,
                node->m_meshes.size(), world(0, 3), world(1, 3), world(2, 3),
                cameraLabel, node->m_light ? " | light" : "");
        }
        for (const auto& mesh : node->m_meshes)
        {
            if (!meshes.insert(mesh.get()).second)
            {
                continue;
            }
            vertices += mesh->m_positions.size();
            for (const auto& primitive : mesh->m_primitives)
            {
                switch (primitive.m_topology)
                {
                case MeshTopology::PointList: points += primitive.m_indices.size(); break;
                case MeshTopology::LineList: lines += primitive.m_indices.size() / 2; break;
                case MeshTopology::TriangleList: triangles += primitive.m_indices.size() / 3; break;
                case MeshTopology::PolygonList: polygons += primitive.m_faceVertexCounts.size(); break;
                }
                const auto& material = primitive.m_material;
                if (material && materials.insert(material.get()).second)
                {
                    for (const auto* slot : {&material->m_baseColorTexture, &material->m_metallicRoughnessTexture,
                                             &material->m_normalTexture, &material->m_occlusionTexture,
                                             &material->m_emissiveTexture})
                    {
                        if (*slot)
                        {
                            const auto* texture = slot->value().m_texture.get();
                            if (textures.insert(texture).second && texture->m_sourceType == TextureSourceType::ExternalFile)
                            {
                                ++externalTextures;
                            }
                        }
                    }
                }
            }
        }
        pushNodes(node->GetChildren(), depth + 1);
    }
    out << std::format(
        "Scene: {} root(s), {} node(s), {} camera(s), {} light(s)\n"
        "Geometry: {} unique mesh(es), {} mesh reference(s), {} vertices\n"
        "Topology: {} points, {} lines, {} triangles, {} polygon-list faces\n"
        "Assets: {} material(s), {} texture(s) ({} external, {} embedded)\n",
        roots.size(), nodeCount, cameras, lights,
        meshes.size(), meshReferences, vertices,
        points, lines, triangles, polygons,
        materials.size(), textures.size(), externalTextures, textures.size() - externalTextures);
}

[[nodiscard]] int UsageError(std::string_view message)
{
    boost::nowide::cerr << std::format("ModelViewer: {}\n{}", message, usage);
    return EXIT_FAILURE;
}

[[nodiscard]] int Run(int argc, char** argv)
{
    SceneImporter::Options options;
    bool summaryOnly = false;
    bool parseOptions = true;
    std::string_view model;
    for (int i = 1; i < argc; ++i)
    {
        const std::string_view arg = argv[i];
        if (parseOptions && (arg == "--help" || arg == "-h"))
        {
            boost::nowide::cout << usage;
            return EXIT_SUCCESS;
        }
        if (parseOptions && arg == "--")
        {
            parseOptions = false;
        }
        else if (parseOptions && arg == "--summary")
        {
            summaryOnly = true;
        }
        else if (parseOptions && arg == "--triangulate")
        {
            options.triangulate = true;
        }
        else if (parseOptions && arg.starts_with('-'))
        {
            return UsageError(std::format("unknown option: {}", arg));
        }
        else if (!model.empty())
        {
            return UsageError("expected exactly one model file");
        }
        else
        {
            model = arg;
        }
    }
    if (model.empty())
    {
        return UsageError("expected a model file");
    }

    const auto scene = SceneImporter::Import(rad::MakeFilePath(model), options);
    if (!scene)
    {
        boost::nowide::cerr << std::format("ModelViewer: {}\n", scene.error().m_message);
        return EXIT_FAILURE;
    }
    PrintScene(*scene.value(), summaryOnly);
    return EXIT_SUCCESS;
}

} // namespace
} // namespace sd

int main(int argc, char** argv)
{
    boost::nowide::args utf8Arguments(argc, argv);
    return sd::Run(argc, argv);
}
