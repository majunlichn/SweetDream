#include <SweetDream/Scene/Import/SceneImporter.h>
#include <SweetDream/Scene/Scene.h>

#include <rad/Math/Transform3D.h>
#include <rad/System/TempDirectory.h>

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <fstream>
#include <limits>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{

[[nodiscard]] bool WriteAsset(const rad::FilePath& path, std::string_view text)
{
    std::ofstream file(path, std::ios::binary);
    file << text;
    file.close();
    return static_cast<bool>(file);
}

TEST(SceneImporter, ImportsObjTopologyAndRelativeMaterialTextures)
{
    auto directory = rad::TempDirectory::Create(".");
    ASSERT_TRUE(directory);
    const auto model = directory.value().Path() / rad::MakeFilePath("m\xc3\xa9sh.obj");
    ASSERT_TRUE(WriteAsset(model, R"(mtllib colors.mtl
o Model
v 0 0 0
v 4 0 0
v 4 2 0
v 0 2 0
vt 0 0
vt 1 0
vt 1 1
vt 0 1
usemtl Painted
f 1/1 2/2 3/3 4/4
usemtl Plain
l 1 2
p 4
)"));
    ASSERT_TRUE(WriteAsset(model.parent_path() / "colors.mtl", R"(newmtl Painted
Kd 0.25 0.5 0.75
d 0.5
map_Kd ./textures/albedo.png
newmtl Plain
Kd 1 1 1
)"));

    auto imported = sd::SceneImporter::Import(model, {.metersPerUnit = 0.5f});
    ASSERT_TRUE(imported) << imported.error().m_message;
    ASSERT_FALSE(imported.value()->GetRoots().empty());
    const auto& root = imported.value()->GetRoots().front();
    ASSERT_EQ(root->GetChildren().size(), 1u);
    const auto& meshes = root->GetChildren().front()->m_meshes;
    const sd::MeshPrimitive* surface = nullptr;
    bool point = false;
    bool line = false;
    for (const auto& mesh : meshes)
    {
        for (const auto& primitive : mesh->m_primitives)
        {
            if (primitive.m_topology == sd::MeshTopology::PolygonList)
            {
                surface = &primitive;
                ASSERT_TRUE(mesh->m_bounds);
                EXPECT_TRUE(mesh->m_bounds->m_max.isApprox(rad::Vector3f{2, 1, 0}));
            }
            point |= primitive.m_topology == sd::MeshTopology::PointList;
            line |= primitive.m_topology == sd::MeshTopology::LineList;
        }
    }
    EXPECT_TRUE(point);
    EXPECT_TRUE(line);
    ASSERT_NE(surface, nullptr);
    EXPECT_EQ(surface->m_faceVertexCounts, (std::vector<std::uint32_t>{4}));
    const auto& material = surface->m_material;
    ASSERT_TRUE(material);
    EXPECT_EQ(material->m_alphaMode, sd::AlphaMode::Blend);
    EXPECT_TRUE(material->m_baseColor.isApprox(rad::Vector4f{0.25f, 0.5f, 0.75f, 0.5f}));
    ASSERT_TRUE(material->m_baseColorTexture);
    EXPECT_EQ(material->m_baseColorTexture->m_texture->m_path,
              model.parent_path() / "textures" / "albedo.png");

    auto triangulated = sd::SceneImporter::Import(model, {.triangulate = true});
    ASSERT_TRUE(triangulated) << triangulated.error().m_message;
    const auto roots = triangulated.value()->GetRoots();
    ASSERT_FALSE(roots.empty());
    const auto children = roots.front()->GetChildren();
    ASSERT_EQ(children.size(), 1u);
    std::size_t triangleIndices = 0;
    point = false;
    line = false;
    for (const auto& mesh : children.front()->m_meshes)
    {
        for (const auto& primitive : mesh->m_primitives)
        {
            EXPECT_NE(primitive.m_topology, sd::MeshTopology::PolygonList);
            point |= primitive.m_topology == sd::MeshTopology::PointList;
            line |= primitive.m_topology == sd::MeshTopology::LineList;
            if (primitive.m_topology == sd::MeshTopology::TriangleList)
            {
                triangleIndices += primitive.m_indices.size();
            }
        }
    }
    EXPECT_EQ(triangleIndices, 6u);
    EXPECT_TRUE(point);
    EXPECT_TRUE(line);
}

TEST(SceneImporter, ImportsGltfInstancesWithAnEmbeddedTexture)
{
    auto directory = rad::TempDirectory::Create(".");
    ASSERT_TRUE(directory);
    const auto model = directory.value().Path() / "scene.gltf";
    // The packed buffer contains three positions, two UV sets, and indices.
    ASSERT_TRUE(WriteAsset(model, R"({
 "asset":{"version":"2.0"},
 "buffers":[{"byteLength":90,"uri":"data:application/octet-stream;base64,AAAAAAAAAAAAAAAAAACAPwAAAAAAAAAAAAAAAAAAgD8AAAAAAAAAAAAAAAAAAIA/AAAAAAAAAAAAAIA/AACAPgAAgD4AAEA/AACAPgAAgD4AAEA/AAABAAIA"}],
 "bufferViews":[{"buffer":0,"byteLength":36},{"buffer":0,"byteOffset":36,"byteLength":24},
                {"buffer":0,"byteOffset":60,"byteLength":24},{"buffer":0,"byteOffset":84,"byteLength":6}],
 "accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,1,0]},
              {"bufferView":1,"componentType":5126,"count":3,"type":"VEC2"},
              {"bufferView":2,"componentType":5126,"count":3,"type":"VEC2"},
              {"bufferView":3,"componentType":5123,"count":3,"type":"SCALAR"}],
 "images":[{"uri":"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mP8/x8AAwMCAO+aRIUAAAAASUVORK5CYII="}],
 "textures":[{"source":0}],
 "materials":[{"alphaMode":"MASK",
               "pbrMetallicRoughness":{"baseColorTexture":{"index":0,"texCoord":1},
                                       "metallicRoughnessTexture":{"index":0}}}],
 "meshes":[{"primitives":[{"attributes":{"POSITION":0,"TEXCOORD_0":1,"TEXCOORD_1":2},
                           "indices":3,"material":0}]}],
 "nodes":[{"name":"Rig","translation":[3,0,0],"rotation":[0,0,0.707106781,0.707106781],"children":[1,2]},
          {"name":"Left","mesh":0,"translation":[0,1,0]},
          {"name":"Right","mesh":0,"translation":[0,0,2]}],
 "scenes":[{"nodes":[0]}]
})"));

    const auto imported = sd::SceneImporter::Import(model, {.metersPerUnit = 2.0f});
    ASSERT_TRUE(imported) << imported.error().m_message;
    const auto& roots = imported.value()->GetRoots();
    ASSERT_EQ(roots.size(), 1u);
    const auto children = roots.front()->GetChildren();
    ASSERT_EQ(children.size(), 2u);
    const auto& left = children[0];
    const auto& right = children[1];
    ASSERT_EQ(left->m_meshes.size(), 1u);
    ASSERT_EQ(right->m_meshes.size(), 1u);
    const auto& mesh = left->m_meshes.front();
    ASSERT_TRUE(mesh);
    EXPECT_EQ(mesh, right->m_meshes.front());
    ASSERT_TRUE(left->GetCachedWorldTransform());
    EXPECT_TRUE((left->GetCachedWorldTransform()->topRightCorner<3, 1>().isApprox(rad::Vector3f{4, 0, 0})));
    ASSERT_EQ(mesh->m_primitives.size(), 1u);
    const auto& material = mesh->m_primitives.front().m_material;
    ASSERT_TRUE(material);
    EXPECT_EQ(material->m_alphaMode, sd::AlphaMode::Mask);
    ASSERT_TRUE(material->m_baseColorTexture);
    ASSERT_TRUE(material->m_metallicRoughnessTexture);
    const auto& binding = *material->m_baseColorTexture;
    EXPECT_EQ(binding.m_texCoord, 1u);
    const auto& image = binding.m_texture;
    ASSERT_TRUE(image);
    EXPECT_EQ(image, material->m_metallicRoughnessTexture->m_texture);
    EXPECT_EQ(image->m_sourceType, sd::TextureSourceType::Encoded);
    EXPECT_FALSE(image->m_bytes.empty());
}

TEST(SceneImporter, SkipsInvalidCameraProjectionButKeepsItsNode)
{
    auto directory = rad::TempDirectory::Create(".");
    ASSERT_TRUE(directory);
    const auto model = directory.value().Path() / "cameras.gltf";
    ASSERT_TRUE(WriteAsset(model, R"({
 "asset":{"version":"2.0"},
 "cameras":[{"type":"perspective","perspective":{"yfov":0.8,"znear":0,"zfar":10}},
            {"type":"perspective","perspective":{"yfov":0.8,"znear":0.1,"zfar":10}}],
 "extensionsUsed":["KHR_lights_punctual"],
 "extensions":{"KHR_lights_punctual":{"lights":[{"type":"point","range":5}]}},
 "nodes":[{"name":"Rig","children":[1,2]},
          {"name":"InvalidCamera","camera":0,"translation":[2,0,0]},
          {"name":"ValidCamera","camera":1,"extensions":{"KHR_lights_punctual":{"light":0}}}],
 "scenes":[{"nodes":[0]}]
})"));
    const auto imported = sd::SceneImporter::Import(model);
    ASSERT_TRUE(imported) << imported.error().m_message;
    const auto roots = imported.value()->GetRoots();
    ASSERT_EQ(roots.size(), 1u);
    const auto children = roots.front()->GetChildren();
    ASSERT_EQ(children.size(), 2u);
    EXPECT_EQ(children[0]->m_name, "InvalidCamera");
    EXPECT_FALSE(children[0]->m_camera);
    ASSERT_TRUE(children[0]->GetCachedWorldTransform());
    EXPECT_FLOAT_EQ((*children[0]->GetCachedWorldTransform())(0, 3), 2.0f);
    ASSERT_TRUE(children[1]->m_camera);
    EXPECT_FLOAT_EQ(children[1]->m_camera->m_nearPlane, 0.1f);
    ASSERT_TRUE(children[1]->m_light);
    EXPECT_EQ(children[1]->m_light->m_type, sd::LightType::Point);
}

TEST(SceneImporter, ReportsMissingModel)
{
    auto directory = rad::TempDirectory::Create(".");
    ASSERT_TRUE(directory);
    const auto model = directory.value().Path() / "missing.obj";
    const auto missing = sd::SceneImporter::Import(model);
    ASSERT_FALSE(missing);
    EXPECT_EQ(missing.error().m_code, sd::SceneErrorCode::ImportFailed);
    EXPECT_NE(missing.error().m_message.find("missing.obj"), std::string::npos);
}

[[nodiscard]] rad::Ref<sd::Mesh> MakeTriangle()
{
    auto mesh = sd::Mesh::Create();
    mesh->m_positions = {{-1.0f, 0.0f, 0.0f}, {2.0f, 0.0f, 0.0f}, {0.0f, 3.0f, 0.0f}};
    mesh->m_primitives.push_back({{0, 1, 2}, {}});
    return mesh;
}

TEST(Scene, InstancesShareMeshAndMaterialEdits)
{
    sd::Scene scene;
    const auto texture = sd::Texture::Create();
    texture->m_name = "checker";
    texture->m_path = "checker.png";
    const auto opaque = sd::Material::Create();
    opaque->m_baseColorTexture = sd::TextureBinding{texture};
    const auto transparent = sd::Material::Create();
    transparent->m_baseColorTexture = sd::TextureBinding{texture};
    transparent->m_alphaMode = sd::AlphaMode::Blend;

    auto mesh = MakeTriangle();
    mesh->m_positions.emplace_back(0.0f, 0.0f, 4.0f);
    mesh->m_texCoords = {{{0.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, 1.0f}, {1.0f, 1.0f}}};
    mesh->m_primitives.front().m_material = opaque;
    mesh->m_primitives.push_back({{0, 2, 3}, transparent});

    const auto left = sd::SceneNode::Create();
    left->m_meshes.push_back(mesh);
    const auto right = sd::SceneNode::Create();
    right->m_meshes.push_back(mesh);
    ASSERT_TRUE(scene.AttachNode(left));
    ASSERT_TRUE(scene.AttachNode(right));
    const auto& shared = left->m_meshes.front();
    ASSERT_EQ(shared, mesh);
    ASSERT_EQ(shared, right->m_meshes.front());
    ASSERT_EQ(shared->m_primitives.size(), 2u);
    ASSERT_EQ(shared->m_primitives[0].m_material, opaque);
    ASSERT_EQ(shared->m_primitives[1].m_material, transparent);
    ASSERT_TRUE(opaque->m_baseColorTexture);
    EXPECT_EQ(shared->m_primitives[0].m_material->m_baseColorTexture->m_texture, texture);
    transparent->m_roughness = 0.25f;
    EXPECT_FLOAT_EQ(right->m_meshes.front()->m_primitives[1].m_material->m_roughness, 0.25f);
}

TEST(Mesh, RefreshesOrClearsBoundsAfterGeometryEdits)
{
    const auto mesh = MakeTriangle();
    ASSERT_TRUE(mesh->UpdateBounds());
    mesh->m_positions.emplace_back(4.0f, -2.0f, 5.0f);
    const auto fresh = mesh->ComputeBounds();
    ASSERT_TRUE(fresh);
    EXPECT_TRUE(fresh->m_max.isApprox(rad::Vector3f{4.0f, 3.0f, 5.0f}));
    ASSERT_TRUE(mesh->m_bounds);
    EXPECT_TRUE(mesh->m_bounds->m_max.isApprox(rad::Vector3f{2.0f, 3.0f, 0.0f}));
    ASSERT_TRUE(mesh->UpdateBounds());
    ASSERT_TRUE(mesh->m_bounds);
    EXPECT_TRUE(mesh->m_bounds->m_min.isApprox(rad::Vector3f{-1.0f, -2.0f, 0.0f}));
    EXPECT_TRUE(mesh->m_bounds->m_max.isApprox(fresh->m_max));

    mesh->m_positions.back().z() = std::numeric_limits<float>::quiet_NaN();
    EXPECT_FALSE(mesh->UpdateBounds());
    EXPECT_FALSE(mesh->m_bounds);

    mesh->m_positions = {rad::Vector3f::Zero()};
    ASSERT_TRUE(mesh->UpdateBounds());
    const auto point = mesh->m_bounds;
    ASSERT_TRUE(point);
    EXPECT_TRUE(point->m_min.isZero());
    EXPECT_TRUE(point->m_max.isZero());

    mesh->m_positions.clear();
    EXPECT_FALSE(mesh->UpdateBounds());
    EXPECT_FALSE(mesh->m_bounds);
}

TEST(Scene, PreservesMixedTopologyAndRejectsMalformedPolygonEdits)
{
    sd::Scene scene;
    auto mesh = MakeTriangle();
    mesh->m_positions.emplace_back(-1.0f, 2.0f, 0.0f);
    mesh->m_positions.emplace_back(2.0f, 2.0f, 0.0f);
    mesh->m_primitives.push_back({{0}, {}, sd::MeshTopology::PointList});
    mesh->m_primitives.push_back({{0, 1}, {}, sd::MeshTopology::LineList});
    const std::vector<std::uint32_t> indices{0, 1, 2, 0, 1, 4, 3, 0, 1, 4, 2, 3};
    const std::vector<std::uint32_t> faceVertexCounts{3, 4, 5};
    mesh->m_primitives.push_back({indices, {}, sd::MeshTopology::PolygonList, faceVertexCounts});
    const auto node = sd::SceneNode::Create();
    node->m_meshes.push_back(mesh);
    ASSERT_TRUE(scene.AttachNode(node));
    const auto& stored = node->m_meshes.front();
    ASSERT_EQ(stored->m_primitives.size(), 4u);
    EXPECT_EQ(stored->m_primitives[0].m_topology, sd::MeshTopology::TriangleList);
    EXPECT_EQ(stored->m_primitives[1].m_topology, sd::MeshTopology::PointList);
    EXPECT_EQ(stored->m_primitives[2].m_topology, sd::MeshTopology::LineList);
    EXPECT_EQ(stored->m_primitives[3].m_topology, sd::MeshTopology::PolygonList);
    EXPECT_EQ(stored->m_primitives[3].m_indices, indices);
    EXPECT_EQ(stored->m_primitives[3].m_faceVertexCounts, faceVertexCounts);

    auto& polygons = mesh->m_primitives.back();
    polygons.m_faceVertexCounts.back() = 4;
    const auto incompleteFace = scene.Validate();
    ASSERT_FALSE(incompleteFace);
    EXPECT_EQ(incompleteFace.error().m_code, sd::SceneErrorCode::InvalidMesh);
    polygons.m_faceVertexCounts = faceVertexCounts;
    polygons.m_indices.back() = 5;
    const auto badIndex = scene.Validate();
    ASSERT_FALSE(badIndex);
    EXPECT_EQ(badIndex.error().m_code, sd::SceneErrorCode::InvalidMesh);
}

TEST(Scene, ValidatesTextureEditsWhenSwitchingFromFileToEmbeddedData)
{
    sd::Scene scene;
    const auto texture = sd::Texture::Create();
    texture->m_path = "checker.png";
    const auto material = sd::Material::Create();
    material->m_baseColorTexture = sd::TextureBinding{texture};
    const auto mesh = MakeTriangle();
    mesh->m_texCoords = {{{0.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, 1.0f}}};
    mesh->m_primitives.front().m_material = material;
    const auto node = sd::SceneNode::Create();
    node->m_meshes.push_back(mesh);
    ASSERT_TRUE(scene.AttachNode(node));

    texture->m_sourceType = sd::TextureSourceType::Encoded;
    const auto noBytes = scene.Validate();
    ASSERT_FALSE(noBytes);
    EXPECT_EQ(noBytes.error().m_code, sd::SceneErrorCode::InvalidTexture);
    texture->m_bytes.resize(8);
    EXPECT_TRUE(scene.Validate());

    texture->m_sourceType = sd::TextureSourceType::Rgba8;
    texture->m_width = 2;
    texture->m_height = 2;
    const auto truncatedPixels = scene.Validate();
    ASSERT_FALSE(truncatedPixels);
    EXPECT_EQ(truncatedPixels.error().m_code, sd::SceneErrorCode::InvalidTexture);
    texture->m_bytes.resize(16);
    ASSERT_TRUE(scene.Validate());

    material->m_baseColorTexture->m_texture.reset();
    const auto missingTexture = scene.Validate();
    ASSERT_FALSE(missingTexture);
    EXPECT_EQ(missingTexture.error().m_code, sd::SceneErrorCode::InvalidReference);
}

TEST(Scene, TexturedPrimitiveRequiresItsSelectedUvSet)
{
    sd::Scene scene;
    const auto texture = sd::Texture::Create();
    texture->m_path = "normal.png";
    const auto material = sd::Material::Create();
    material->m_normalTexture = sd::TextureBinding{texture, 1};
    const auto mesh = MakeTriangle();
    mesh->m_name = "Panel";
    mesh->m_primitives.push_back({{0, 1, 2}, material});
    mesh->m_texCoords = {{{0.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, 1.0f}}};
    const auto node = sd::SceneNode::Create();
    node->m_name = "Door";
    node->m_meshes.push_back(mesh);

    const auto missing = scene.AttachNode(node);
    ASSERT_FALSE(missing);
    EXPECT_EQ(missing.error().m_code, sd::SceneErrorCode::InvalidMesh);
    const auto& message = missing.error().m_message;
    for (const auto* part : {"Door", "Panel", "Primitive 1", "normalTexture", "UV set 1"})
    {
        EXPECT_NE(message.find(part), std::string::npos);
    }

    mesh->m_texCoords.emplace_back();
    const auto empty = scene.AttachNode(node);
    ASSERT_FALSE(empty);
    EXPECT_EQ(empty.error().m_code, sd::SceneErrorCode::InvalidMesh);
    mesh->m_texCoords[1] = mesh->m_texCoords[0];
    ASSERT_TRUE(scene.AttachNode(node));
    EXPECT_TRUE(scene.Validate());
}

TEST(Scene, WorldTransformUpdatePublishesOnlyAfterEntireSceneSucceeds)
{
    sd::Scene scene;
    const auto root = scene.AddNode();
    ASSERT_TRUE(root);
    const auto child = scene.AddNode(root.value());
    ASSERT_TRUE(child);
    EXPECT_FALSE(root.value()->GetCachedWorldTransform());
    ASSERT_TRUE(scene.UpdateWorldTransforms());
    root.value()->m_localTransform(0, 3) = 3.0f;
    child.value()->m_localTransform(0, 3) = 2.0f;
    child.value()->m_localTransform(3, 1) = 1.0f;

    const auto currentRoot = scene.GetWorldTransform(root.value());
    ASSERT_TRUE(currentRoot);
    EXPECT_FLOAT_EQ(currentRoot.value()(0, 3), 3.0f);
    const auto currentChild = scene.GetWorldTransform(child.value());
    ASSERT_FALSE(currentChild);
    EXPECT_EQ(currentChild.error().m_code, sd::SceneErrorCode::InvalidTransform);
    const auto update = scene.UpdateWorldTransforms();
    ASSERT_FALSE(update);
    EXPECT_EQ(update.error().m_code, sd::SceneErrorCode::InvalidTransform);
    ASSERT_TRUE(root.value()->GetCachedWorldTransform());
    ASSERT_TRUE(child.value()->GetCachedWorldTransform());
    EXPECT_TRUE(root.value()->GetCachedWorldTransform()->isIdentity());
    EXPECT_TRUE(child.value()->GetCachedWorldTransform()->isIdentity());

    child.value()->m_localTransform(3, 1) = 0.0f;
    ASSERT_TRUE(scene.UpdateWorldTransforms());
    EXPECT_FLOAT_EQ((*root.value()->GetCachedWorldTransform())(0, 3), 3.0f);
    EXPECT_FLOAT_EQ((*child.value()->GetCachedWorldTransform())(0, 3), 5.0f);
}

TEST(Scene, ReparentingPreservesWorldOrLocalAndUpdatesHierarchy)
{
    sd::Scene scene;
    const auto from = sd::SceneNode::Create();
    from->m_localTransform = rad::ScaleMatrix(rad::Vector3f{-2.0f, 3.0f, 1.0f});
    from->m_localTransform(0, 1) = 0.5f;
    ASSERT_TRUE(scene.AttachNode(from));
    const auto to = sd::SceneNode::Create();
    to->m_localTransform = rad::TranslationMatrix(rad::Vector3f{3.0f, 4.0f, 0.0f});
    to->m_localTransform(0, 0) = 0.5f;
    to->m_localTransform(1, 2) = -0.25f;
    ASSERT_TRUE(scene.AttachNode(to));
    const auto child = sd::SceneNode::Create();
    child->m_localTransform = rad::TranslationMatrix(rad::Vector3f{1.0f, 2.0f, 3.0f});
    ASSERT_TRUE(scene.AttachNode(child, from));
    const auto grandchild = scene.AddNode(child);
    ASSERT_TRUE(grandchild);
    const auto before = scene.GetWorldTransform(grandchild.value());
    ASSERT_TRUE(before);
    const rad::Vector3f position = before.value().topRightCorner<3, 1>();
    EXPECT_TRUE(position.isApprox(rad::Vector3f{-1.0f, 6.0f, 3.0f}));

    ASSERT_TRUE(scene.ReparentNode(child, to, sd::Scene::ReparentMode::KeepWorld));
    EXPECT_TRUE(from->GetChildren().empty());
    ASSERT_EQ(to->GetChildren().size(), 1u);
    EXPECT_EQ(to->GetChildren().front(), child);
    EXPECT_EQ(child->GetParent(), to.get());
    ASSERT_TRUE(scene.UpdateWorldTransforms());
    ASSERT_TRUE(grandchild.value()->GetCachedWorldTransform());
    EXPECT_TRUE(grandchild.value()->GetCachedWorldTransform()->isApprox(before.value()));

    const auto local = child->m_localTransform;
    ASSERT_TRUE(scene.ReparentNode(child, {}));
    const auto rootWorld = scene.GetWorldTransform(child);
    ASSERT_TRUE(rootWorld);
    EXPECT_TRUE(rootWorld.value().isApprox(local));
    EXPECT_EQ(scene.GetRoots().back(), child);
    ASSERT_TRUE(scene.UpdateWorldTransforms());
    ASSERT_TRUE(child->GetCachedWorldTransform());
    EXPECT_TRUE(child->GetCachedWorldTransform()->isApprox(local));
}

TEST(Scene, RejectedReparentKeepsTheOriginalHierarchyAndPose)
{
    sd::Scene scene;
    const auto root = scene.AddNode();
    ASSERT_TRUE(root);
    const auto child = scene.AddNode(root.value());
    ASSERT_TRUE(child);
    child.value()->m_localTransform(0, 3) = 1.0f;

    const auto cycle = scene.ReparentNode(root.value(), child.value());
    ASSERT_FALSE(cycle);
    EXPECT_EQ(cycle.error().m_code, sd::SceneErrorCode::HierarchyCycle);
    EXPECT_FALSE(root.value()->GetParent());

    const auto singularParent = sd::SceneNode::Create();
    singularParent->m_localTransform(0, 0) = 0.0f;
    ASSERT_TRUE(scene.AttachNode(singularParent));
    const auto distantParent = sd::SceneNode::Create();
    distantParent->m_localTransform(0, 3) = 1.0e10f;
    ASSERT_TRUE(scene.AttachNode(distantParent));

    for (const auto& parent : {singularParent, distantParent})
    {
        const auto result = scene.ReparentNode(child.value(), parent, sd::Scene::ReparentMode::KeepWorld);
        ASSERT_FALSE(result);
        EXPECT_EQ(result.error().m_code, sd::SceneErrorCode::InvalidTransform);
        EXPECT_EQ(child.value()->GetParent(), root.value().get());
        ASSERT_EQ(root.value()->GetChildren().size(), 1u);
        EXPECT_EQ(root.value()->GetChildren().front(), child.value());
        EXPECT_TRUE(parent->GetChildren().empty());
        EXPECT_FLOAT_EQ(child.value()->m_localTransform(0, 3), 1.0f);
    }
}

TEST(Scene, ValidatesProjectionAfterAnEditorSwitchesCameraType)
{
    sd::Scene scene;
    const auto node = sd::SceneNode::Create();
    auto& camera = node->m_camera.emplace();
    camera.m_farPlane = std::numeric_limits<float>::infinity();
    camera.m_nearPlane = 0.25f;
    camera.m_aspectRatio = 1.5f;
    camera.m_orthographicHeight = 0.0f; // Ignored for perspective.
    ASSERT_TRUE(scene.AttachNode(node));

    camera.m_type = sd::CameraType::Orthographic;
    camera.m_orthographicHeight = 4.0f;
    const auto infiniteOrtho = scene.Validate();
    ASSERT_FALSE(infiniteOrtho);
    EXPECT_EQ(infiniteOrtho.error().m_code, sd::SceneErrorCode::InvalidCamera);
    camera.m_farPlane = 200.0f;
    camera.m_verticalFov = std::numeric_limits<float>::quiet_NaN(); // Ignored for orthographic.
    camera.m_aspectRatio = 0.0f;
    const auto invalidAspect = scene.Validate();
    ASSERT_FALSE(invalidAspect);
    EXPECT_EQ(invalidAspect.error().m_code, sd::SceneErrorCode::InvalidCamera);
    camera.m_aspectRatio = 1.5f;
    EXPECT_TRUE(scene.Validate());
}

TEST(Camera, ProjectsFiniteAndInfinitePerspectiveDepthRanges)
{
    sd::Camera camera;
    camera.m_verticalFov = std::numbers::pi_v<float> / 2.0f;
    camera.m_aspectRatio = 2.0f;
    camera.m_nearPlane = 1.0f;
    for (const auto depth : {rad::ClipDepth::ZeroToOne, rad::ClipDepth::NegativeOneToOne})
    {
        const float nearDepth = depth == rad::ClipDepth::ZeroToOne ? 0.0f : -1.0f;
        camera.m_farPlane = 100.0f;
        const auto finite = camera.ComputeProjection(depth);
        ASSERT_TRUE(finite);
        const auto nearCorner = rad::ProjectToNdc(finite.value(), rad::Vector3f{2.0f, 1.0f, -1.0f});
        EXPECT_TRUE(nearCorner.isApprox(rad::Vector3f{1.0f, 1.0f, nearDepth}));
        const auto far = rad::ProjectToNdc(finite.value(), rad::Vector3f{0.0f, 0.0f, -100.0f});
        EXPECT_NEAR(far.z(), 1.0f, 1e-6f);

        camera.m_farPlane = std::numeric_limits<float>::infinity();
        const auto infinite = camera.ComputeProjection(depth);
        ASSERT_TRUE(infinite);
        const auto near = rad::ProjectToNdc(infinite.value(), rad::Vector3f{0.0f, 0.0f, -1.0f});
        const auto distant = rad::ProjectToNdc(infinite.value(), rad::Vector3f{0.0f, 0.0f, -100000.0f});
        EXPECT_NEAR(near.z(), nearDepth, 1e-6f);
        EXPECT_LT(distant.z(), 1.0f);
        EXPECT_GT(distant.z(), 0.9999f);
    }
}

TEST(Camera, ProjectsOrthographicExtentsAndRejectsUnrepresentableMatrices)
{
    sd::Camera camera;
    camera.m_type = sd::CameraType::Orthographic;
    camera.m_aspectRatio = 2.0f;
    camera.m_orthographicHeight = 4.0f;
    camera.m_nearPlane = 0.0f;
    camera.m_farPlane = 10.0f;
    for (const auto depth : {rad::ClipDepth::ZeroToOne, rad::ClipDepth::NegativeOneToOne})
    {
        const auto projection = camera.ComputeProjection(depth);
        ASSERT_TRUE(projection);
        const float nearDepth = depth == rad::ClipDepth::ZeroToOne ? 0.0f : -1.0f;
        const auto lower = rad::ProjectToNdc(projection.value(), rad::Vector3f{-4.0f, -2.0f, 0.0f});
        const auto upper = rad::ProjectToNdc(projection.value(), rad::Vector3f{4.0f, 2.0f, -10.0f});
        EXPECT_TRUE(lower.isApprox(rad::Vector3f{-1.0f, -1.0f, nearDepth}));
        EXPECT_TRUE(upper.isApprox(rad::Vector3f::Ones()));
    }

    camera.m_orthographicHeight = std::numeric_limits<float>::min() / 4.0f;
    const auto projection = camera.ComputeProjection(rad::ClipDepth::ZeroToOne);
    ASSERT_FALSE(projection);
    EXPECT_EQ(projection.error(), std::errc::result_out_of_range);
}

TEST(Scene, ValidatesRangeAndConeAsLightTypeChanges)
{
    sd::Scene scene;
    const auto node = sd::SceneNode::Create();
    auto& light = node->m_light.emplace();
    light.m_range = 0.0f; // Ignored for directional lights.
    light.m_innerConeAngle = 1.0f; // Ignored for directional and point lights.
    ASSERT_TRUE(scene.AttachNode(node));

    light.m_type = sd::LightType::Point;
    const auto invalidRange = scene.Validate();
    ASSERT_FALSE(invalidRange);
    EXPECT_EQ(invalidRange.error().m_code, sd::SceneErrorCode::InvalidLight);
    light.m_range = std::numeric_limits<float>::infinity();
    ASSERT_TRUE(scene.Validate());

    light.m_type = sd::LightType::Spot;
    const auto invalidCone = scene.Validate();
    ASSERT_FALSE(invalidCone);
    EXPECT_EQ(invalidCone.error().m_code, sd::SceneErrorCode::InvalidLight);
    light.m_innerConeAngle = 0.25f;
    EXPECT_TRUE(scene.Validate());
}

TEST(Scene, DetachingSubtreeUpdatesMembershipAndAllowsReattachment)
{
    sd::Scene source;
    sd::Scene destination;
    const auto root = source.AddNode();
    ASSERT_TRUE(root);
    const auto child = source.AddNode(root.value());
    ASSERT_TRUE(child);
    const auto grandchild = source.AddNode(child.value());
    ASSERT_TRUE(grandchild);
    const auto newRoot = destination.AddNode();
    ASSERT_TRUE(newRoot);

    const auto alreadyAttached = destination.AttachNode(child.value(), newRoot.value());
    ASSERT_FALSE(alreadyAttached);
    EXPECT_EQ(alreadyAttached.error().m_code, sd::SceneErrorCode::InvalidReference);
    EXPECT_FALSE(source.ReparentNode(child.value(), newRoot.value()));

    ASSERT_TRUE(source.DetachNode(root.value()->GetChildren().front()));
    EXPECT_TRUE(root.value()->GetChildren().empty());
    EXPECT_EQ(child.value()->GetParent(), nullptr);
    EXPECT_EQ(grandchild.value()->GetParent(), child.value().get());
    EXPECT_FALSE(source.GetWorldTransform(grandchild.value()));

    ASSERT_TRUE(destination.AttachNode(child.value(), newRoot.value()));
    EXPECT_EQ(child.value()->GetParent(), newRoot.value().get());
    EXPECT_TRUE(destination.GetWorldTransform(grandchild.value()));
}

TEST(Scene, RetainedChildOutlivesParentAndKeepsAssetChain)
{
    rad::Ref<sd::SceneNode> child;
    {
        const auto scene = sd::Scene::Create();
        const auto root = scene->AddNode();
        ASSERT_TRUE(root);
        auto mesh = MakeTriangle();
        mesh->m_texCoords = {{{0.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, 1.0f}}};
        auto material = sd::Material::Create();
        auto texture = sd::Texture::Create();
        texture->m_path = "checker.png";
        material->m_baseColorTexture = sd::TextureBinding{std::move(texture)};
        mesh->m_primitives.front().m_material = std::move(material);
        child = sd::SceneNode::Create();
        child->m_meshes.push_back(std::move(mesh));
        ASSERT_TRUE(scene->AttachNode(child, root.value()));
        EXPECT_EQ(child->GetParent(), root.value().get());
    }

    ASSERT_TRUE(child);
    EXPECT_EQ(child->GetParent(), nullptr);
    const auto mesh = child->m_meshes.front();
    child.reset();
    const auto& binding = mesh->m_primitives.front().m_material->m_baseColorTexture;
    ASSERT_TRUE(binding);
    ASSERT_TRUE(binding->m_texture);
    EXPECT_EQ(binding->m_texture->m_path, rad::FilePath{"checker.png"});
}

TEST(Scene, RetainedRootKeepsItsSubtreeAndCanJoinANewScene)
{
    rad::Ref<sd::SceneNode> root;
    {
        sd::Scene scene;
        const auto result = scene.AddNode();
        ASSERT_TRUE(result);
        root = result.value();
        ASSERT_TRUE(scene.AddNode(root));
    }
    ASSERT_EQ(root->GetChildren().size(), 1u);
    const auto child = root->GetChildren().front();
    EXPECT_EQ(child->GetParent(), root.get());

    sd::Scene scene;
    ASSERT_TRUE(scene.AttachNode(root));
    EXPECT_TRUE(scene.GetWorldTransform(child));
}

TEST(Scene, ReleasesADeepTreeWithoutDestroyingAnExternallyRetainedLeaf)
{
    constexpr int depth = 8192;
    rad::Ref<sd::SceneNode> leaf;
    {
        sd::Scene scene;
        for (int i = 0; i < depth; ++i)
        {
            auto node = scene.AddNode(leaf);
            ASSERT_TRUE(node);
            leaf = std::move(node).value();
        }
        ASSERT_NE(leaf->GetParent(), nullptr);
    }
    EXPECT_EQ(leaf->GetParent(), nullptr);
}

} // namespace
