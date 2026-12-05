#include <SweetDream/Scene/Import/SceneImporter.h>

#include <SweetDream/Core/IO/Logging.h>

#include <assimp/GltfMaterial.h>
#include <assimp/Importer.hpp>
#include <assimp/commonMetaData.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <filesystem>
#include <iterator>
#include <numbers>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <utility>

namespace sd
{
namespace
{

using Error = SceneErrorCode;

constexpr std::string_view gltfImporter = "glTF2 Importer";

[[nodiscard]] auto Fail(Error code, std::string message)
{
    return rad::Failure(SceneError{code, std::move(message)});
}

template <typename... Args>
void Warn(spdlog::format_string_t<Args...> message, Args&&... args)
{
    // Import also works in standalone callers that have not initialized framework logging.
    auto* logger =
        rad::LogManager::Instance().IsInitialized() ? GetLogger() : spdlog::default_logger_raw();
    if (logger)
    {
        SPDLOG_LOGGER_WARN(logger, message, std::forward<Args>(args)...);
    }
}

[[nodiscard]] rad::Vector3f ToVector(const aiVector3D& vector)
{
    return {vector.x, vector.y, vector.z};
}

[[nodiscard]] rad::Matrix4f ToMatrix(const aiMatrix4x4& matrix, float scale)
{
    rad::Matrix4f local;
    local << matrix.a1, matrix.a2, matrix.a3, matrix.a4 * scale, matrix.b1, matrix.b2, matrix.b3,
        matrix.b4 * scale, matrix.c1, matrix.c2, matrix.c3, matrix.c4 * scale, matrix.d1, matrix.d2,
        matrix.d3, matrix.d4;
    return local;
}

[[nodiscard]] SceneResult<rad::Ref<ImageAsset>> CopyImage(const aiTexture& source)
{
    auto image = ImageAsset::Create();
    image->m_name = source.mFilename.C_Str();
    if (source.mWidth == 0 || !source.pcData)
    {
        return Fail(Error::InvalidTexture, "Embedded texture has no image data");
    }
    if (source.mHeight == 0)
    {
        image->m_sourceType = ImageSourceType::Encoded;
        const auto* bytes = reinterpret_cast<const std::byte*>(source.pcData);
        image->m_bytes.assign(bytes, bytes + source.mWidth);
        const std::string_view hint(
            source.achFormatHint,
            std::find(std::begin(source.achFormatHint), std::end(source.achFormatHint), '\0'));
        if (hint == "jpg" || hint == "jpeg")
        {
            image->m_mimeType = "image/jpeg";
        }
        else if (hint == "png" || hint == "webp")
        {
            image->m_mimeType = "image/" + std::string(hint);
        }
    }
    else
    {
        if (source.mWidth > image->m_bytes.max_size() / 4 / source.mHeight)
        {
            return Fail(Error::InvalidTexture, "Embedded texture dimensions are too large");
        }
        image->m_sourceType = ImageSourceType::Rgba8;
        image->m_width = source.mWidth;
        image->m_height = source.mHeight;
        const auto count = static_cast<std::size_t>(source.mWidth) * source.mHeight;
        image->m_bytes.reserve(count * 4);
        for (std::size_t i = 0; i < count; ++i)
        {
            const auto& pixel = source.pcData[i];
            image->m_bytes.insert(
                image->m_bytes.end(),
                {std::byte{pixel.r}, std::byte{pixel.g}, std::byte{pixel.b}, std::byte{pixel.a}});
        }
    }
    return rad::Success(std::move(image));
}

[[nodiscard]] std::optional<TextureWrap> ToWrap(aiTextureMapMode mode)
{
    switch (mode)
    {
    case aiTextureMapMode_Wrap:
        return TextureWrap::Repeat;
    case aiTextureMapMode_Clamp:
        return TextureWrap::ClampToEdge;
    case aiTextureMapMode_Mirror:
        return TextureWrap::MirroredRepeat;
    default:
        return std::nullopt;
    }
}

void ReadTextureFilters(const aiMaterial& source, aiTextureType type, SamplerDesc& sampler)
{
    int filter = 0;
    if (source.Get(AI_MATKEY_GLTF_MAPPINGFILTER_MAG(type, 0), filter) == AI_SUCCESS)
    {
        sampler.m_magFilter = filter == 9728 ? TextureFilter::Nearest : TextureFilter::Linear;
    }
    if (source.Get(AI_MATKEY_GLTF_MAPPINGFILTER_MIN(type, 0), filter) == AI_SUCCESS)
    {
        // glTF sampler values mirror the OpenGL filter enums.
        sampler.m_minFilter = filter == 9728 || filter == 9984 || filter == 9986
                                  ? TextureFilter::Nearest
                                  : TextureFilter::Linear;
        sampler.m_mipFilter = filter == 9728 || filter == 9729
                                  ? TextureMipFilter::None
                                  : (filter == 9984 || filter == 9985 ? TextureMipFilter::Nearest
                                                                      : TextureMipFilter::Linear);
    }
}

class MaterialReader
{
public:
    MaterialReader(const aiScene& source, const rad::FilePath& modelPath, bool gltf) :
        m_source(source),
        m_modelPath(modelPath),
        m_directory(modelPath.parent_path()),
        m_gltf(gltf)
    {
    }

    [[nodiscard]] SceneResult<rad::Ref<Material>> Read(const aiMaterial& source)
    {
        auto material = Material::Create();
        material->m_name = source.GetName().C_Str();
        aiColor4D baseColor;
        if (source.Get(AI_MATKEY_BASE_COLOR, baseColor) == AI_SUCCESS ||
            source.Get(AI_MATKEY_COLOR_DIFFUSE, baseColor) == AI_SUCCESS)
        {
            material->m_baseColor = {baseColor.r, baseColor.g, baseColor.b, baseColor.a};
        }
        aiColor3D emissive;
        if (source.Get(AI_MATKEY_COLOR_EMISSIVE, emissive) == AI_SUCCESS)
        {
            float strength = 1.0f;
            source.Get(AI_MATKEY_EMISSIVE_INTENSITY, strength);
            material->m_emissive = rad::Vector3f{emissive.r, emissive.g, emissive.b} * strength;
        }
        source.Get(AI_MATKEY_METALLIC_FACTOR, material->m_metallic);
        source.Get(AI_MATKEY_ROUGHNESS_FACTOR, material->m_roughness);
        source.Get(AI_MATKEY_GLTF_ALPHACUTOFF, material->m_alphaCutoff);
        int doubleSided = 0;
        source.Get(AI_MATKEY_TWOSIDED, doubleSided);
        material->m_doubleSided = doubleSided != 0;

        aiString alphaMode;
        if (source.Get(AI_MATKEY_GLTF_ALPHAMODE, alphaMode) == AI_SUCCESS)
        {
            const std::string_view mode(alphaMode.C_Str());
            if (mode == "MASK")
            {
                material->m_alphaMode = AlphaMode::Mask;
            }
            else if (mode == "BLEND")
            {
                material->m_alphaMode = AlphaMode::Blend;
            }
            else if (mode != "OPAQUE")
            {
                return Fail(Error::InvalidMaterial, "Unknown alpha mode: " + std::string(mode));
            }
        }
        else
        {
            source.Get(AI_MATKEY_OPACITY, material->m_baseColor.w());
            if (material->m_baseColor.w() < 1.0f)
            {
                material->m_alphaMode = AlphaMode::Blend;
            }
        }

        const auto select = [&source](aiTextureType preferred, aiTextureType fallback)
        { return source.GetTextureCount(preferred) != 0 ? preferred : fallback; };
        const auto normal = select(aiTextureType_NORMAL_CAMERA, aiTextureType_NORMALS);
        const auto occlusion = m_gltf
                                   ? select(aiTextureType_AMBIENT_OCCLUSION, aiTextureType_LIGHTMAP)
                                   : aiTextureType_AMBIENT_OCCLUSION;
        // Older Assimp versions use the generic UNKNOWN slot for glTF's packed map.
        constexpr auto packed =
            std::pair{AI_MATKEY_GLTF_PBRMETALLICROUGHNESS_METALLICROUGHNESS_TEXTURE}.first;
        const std::array slots{
            std::pair{
                select(aiTextureType_BASE_COLOR, aiTextureType_DIFFUSE),
                &material->m_baseColorTexture},
            std::pair{packed, &material->m_metallicRoughnessTexture},
            std::pair{normal, &material->m_normalTexture},
            std::pair{occlusion, &material->m_occlusionTexture},
            std::pair{
                select(aiTextureType_EMISSION_COLOR, aiTextureType_EMISSIVE),
                &material->m_emissiveTexture},
        };
        for (const auto& [type, slot] : slots)
        {
            if ((type != aiTextureType_UNKNOWN || m_gltf) && source.GetTextureCount(type) != 0)
            {
                auto binding = ReadBinding(source, type);
                if (!binding)
                {
                    return rad::Failure(std::move(binding).error());
                }
                *slot = std::move(binding).value();
            }
        }
        source.Get(AI_MATKEY_GLTF_TEXTURE_SCALE(normal, 0), material->m_normalScale);
        source.Get(AI_MATKEY_GLTF_TEXTURE_STRENGTH(occlusion, 0), material->m_occlusionStrength);
        return rad::Success(std::move(material));
    }

private:
    [[nodiscard]] SceneResult<TextureBinding> ReadBinding(
        const aiMaterial& source, aiTextureType type)
    {
        aiString path;
        aiTextureMapping mapping = aiTextureMapping_UV;
        unsigned int uv = 0;
        aiTextureMapMode wrap[3] = {
            aiTextureMapMode_Wrap, aiTextureMapMode_Wrap, aiTextureMapMode_Wrap};
        if (source.GetTexture(type, 0, &path, &mapping, &uv, nullptr, nullptr, wrap) !=
                AI_SUCCESS ||
            path.length == 0)
        {
            return Fail(Error::InvalidTexture, "Texture slot has no image reference");
        }
        const auto wrapU = ToWrap(wrap[0]);
        const auto wrapV = ToWrap(wrap[1]);
        if (mapping != aiTextureMapping_UV || !wrapU || !wrapV)
        {
            return Fail(
                Error::InvalidTexture,
                "Unsupported texture mapping or wrap mode: " + std::string(path.C_Str()));
        }
        aiUVTransform transform;
        if (source.Get(AI_MATKEY_UVTRANSFORM(type, 0), transform) == AI_SUCCESS &&
            (transform.mTranslation.x != 0 || transform.mTranslation.y != 0 ||
             transform.mScaling.x != 1 || transform.mScaling.y != 1 || transform.mRotation != 0))
        {
            Warn(
                "Ignoring unsupported UV transform on {} texture '{}' in material '{}' from '{}'",
                aiTextureTypeToString(type), path.C_Str(), source.GetName().C_Str(),
                rad::ToUtf8(m_modelPath));
        }
        auto image = ReadImage(path.C_Str());
        if (!image)
        {
            return rad::Failure(std::move(image).error());
        }
        TextureBinding binding{{std::move(image).value(), {*wrapU, *wrapV}}, uv};
        ReadTextureFilters(source, type, binding.m_texture.m_sampler);
        return rad::Success(std::move(binding));
    }

    [[nodiscard]] SceneResult<rad::Ref<ImageAsset>> ReadImage(const std::string& reference)
    {
        const aiTexture* image = nullptr;
        if (reference.front() == '*')
        {
            unsigned int index = 0;
            const auto* end = reference.data() + reference.size();
            const auto [ptr, error] = std::from_chars(reference.data() + 1, end, index);
            if (error != std::errc{} || ptr != end || index >= m_source.mNumTextures)
            {
                return Fail(
                    Error::InvalidTexture, "Invalid embedded texture reference: " + reference);
            }
            image = m_source.mTextures[index];
        }
        else
        {
            if (m_gltf &&
                (reference.find("://") != std::string::npos || reference.starts_with("//")))
            {
                return Fail(
                    Error::InvalidTexture,
                    "Only local external texture paths are supported: " + reference);
            }
            // Some Assimp importers reference embedded images by filename instead of *index.
            image = m_source.GetEmbeddedTexture(reference.c_str());
            if (image && reference != image->mFilename.C_Str())
            {
                Warn(
                    "Texture '{}' in '{}' matched embedded image '{}' by filename only", reference,
                    rad::ToUtf8(m_modelPath), image->mFilename.C_Str());
            }
        }
        if (image)
        {
            if (const auto it = m_embedded.find(image); it != m_embedded.end())
            {
                return rad::Success(it->second);
            }
            auto asset = CopyImage(*image);
            if (asset)
            {
                m_embedded.emplace(image, asset.value());
            }
            return asset;
        }

        std::string portablePath = reference;
        std::ranges::replace(portablePath, '\\', '/');
        const auto path = (m_directory / rad::MakeFilePath(portablePath)).lexically_normal();
        if (const auto it = m_external.find(path); it != m_external.end())
        {
            return rad::Success(it->second);
        }
        if (m_gltf && reference.find('%') != std::string::npos)
        {
            Warn(
                "External texture URI '{}' in '{}' is used as a local path without percent decoding",
                reference, rad::ToUtf8(m_modelPath));
        }
        auto asset = ImageAsset::Create();
        asset->m_name = rad::ToUtf8(path.filename());
        asset->m_path = path;
        m_external.emplace(path, asset);
        return rad::Success(std::move(asset));
    }

    const aiScene& m_source;
    const rad::FilePath& m_modelPath;
    rad::FilePath m_directory;
    bool m_gltf;
    std::unordered_map<const aiTexture*, rad::Ref<ImageAsset>> m_embedded;
    std::unordered_map<rad::FilePath, rad::Ref<ImageAsset>> m_external;
}; // class MaterialReader

[[nodiscard]] SceneResult<rad::Ref<Mesh>> ReadMesh(
    const aiMesh& source, float scale, const std::vector<rad::Ref<Material>>& materials)
{
    if (!source.HasPositions() || !source.HasFaces())
    {
        return Fail(Error::InvalidMesh, "Mesh has no positions or faces");
    }
    if (source.mMaterialIndex >= materials.size())
    {
        return Fail(Error::InvalidReference, "Mesh references an invalid material index");
    }
    auto mesh = Mesh::Create();
    mesh->m_name = source.mName.C_Str();
    const auto count = source.mNumVertices;
    mesh->m_positions.reserve(count);
    if (source.HasNormals())
    {
        mesh->m_normals.reserve(count);
    }
    if (source.HasNormals() && source.HasTangentsAndBitangents())
    {
        mesh->m_tangents.reserve(count);
    }
    if (source.HasVertexColors(0))
    {
        mesh->m_colors.reserve(count);
    }
    for (unsigned int i = 0; i < count; ++i)
    {
        mesh->m_positions.push_back(ToVector(source.mVertices[i]) * scale);
        if (source.HasNormals())
        {
            mesh->m_normals.push_back(ToVector(source.mNormals[i]));
            if (source.HasTangentsAndBitangents())
            {
                const auto tangent = ToVector(source.mTangents[i]);
                const auto bitangent = ToVector(source.mBitangents[i]);
                const auto sign = mesh->m_normals.back().cross(tangent).dot(bitangent);
                mesh->m_tangents.emplace_back(
                    tangent.x(), tangent.y(), tangent.z(),
                    std::isfinite(sign) ? (sign < 0.0f ? -1.0f : 1.0f) : sign);
            }
        }
        if (source.HasVertexColors(0))
        {
            const auto& color = source.mColors[0][i];
            mesh->m_colors.emplace_back(color.r, color.g, color.b, color.a);
        }
    }
    for (unsigned int uv = 0; uv < AI_MAX_NUMBER_OF_TEXTURECOORDS; ++uv)
    {
        if (source.HasTextureCoords(uv))
        {
            mesh->m_texCoords.resize(uv + 1);
            auto& stream = mesh->m_texCoords[uv];
            stream.reserve(count);
            for (unsigned int i = 0; i < count; ++i)
            {
                const auto& value = source.mTextureCoords[uv][i];
                stream.emplace_back(value.x, value.y);
            }
        }
    }
    if (!mesh->UpdateBounds())
    {
        return Fail(Error::InvalidMesh, "Mesh positions are not finite after unit conversion");
    }

    const bool polygons = std::any_of(
        source.mFaces, source.mFaces + source.mNumFaces,
        [](const aiFace& face) { return face.mNumIndices > 3; });
    std::array<MeshPrimitive, 3> primitives;
    primitives[0].m_topology = MeshTopology::PointList;
    primitives[1].m_topology = MeshTopology::LineList;
    primitives[2].m_topology = polygons ? MeshTopology::PolygonList : MeshTopology::TriangleList;
    for (unsigned int i = 0; i < source.mNumFaces; ++i)
    {
        const auto& face = source.mFaces[i];
        if (face.mNumIndices == 0 || !face.mIndices)
        {
            return Fail(Error::InvalidMesh, "Mesh contains an empty face");
        }
        auto& primitive = primitives[std::min(face.mNumIndices, 3u) - 1];
        primitive.m_indices.insert(
            primitive.m_indices.end(), face.mIndices, face.mIndices + face.mNumIndices);
        if (polygons && face.mNumIndices >= 3)
        {
            primitive.m_faceVertexCounts.push_back(face.mNumIndices);
        }
    }
    for (auto& primitive : primitives)
    {
        if (!primitive.m_indices.empty())
        {
            primitive.m_material = materials[source.mMaterialIndex];
            mesh->m_primitives.push_back(std::move(primitive));
        }
    }
    return rad::Success(std::move(mesh));
}

[[nodiscard]] SceneResult<rad::Matrix4f> MakeComponentPose(
    const aiVector3D& position, float scale, const aiVector3D* direction, const aiVector3D* up,
    Error error)
{
    rad::Matrix4f pose = rad::Matrix4f::Identity();
    pose.topRightCorner<3, 1>() = ToVector(position) * scale;
    if (direction)
    {
        const auto forward = ToVector(*direction).stableNormalized();
        if (!forward.allFinite() || forward.isZero())
        {
            return Fail(error, "Invalid component forward direction");
        }
        const rad::Vector3f right =
            up ? forward.cross(ToVector(*up)).stableNormalized() : forward.unitOrthogonal();
        if (!right.allFinite() || right.isZero())
        {
            return Fail(error, "Invalid component up direction");
        }
        pose.col(0).head<3>() = right;
        pose.col(1).head<3>() = right.cross(forward);
        pose.col(2).head<3>() = -forward;
    }
    return rad::Success(std::move(pose));
}

template <typename T>
SceneResult<void> AttachComponent(
    Scene& scene, const rad::Ref<SceneNode>& node, T component,
    std::optional<T> SceneNode::* member, const rad::Matrix4f& pose)
{
    if (pose == rad::Matrix4f::Identity() && !(node.get()->*member))
    {
        node.get()->*member = component;
        return rad::Success();
    }
    auto child = scene.AddNode(node);
    if (!child)
    {
        return rad::Failure(std::move(child).error());
    }
    child.value()->m_name = node->m_name + (std::is_same_v<T, Camera> ? " (Camera)" : " (Light)");
    child.value()->m_localTransform = pose;
    child.value().get()->*member = component;
    return rad::Success();
}

[[nodiscard]] SceneResult<Camera> ReadCamera(
    const aiCamera& source, std::string_view format, float metersPerUnit)
{
    Camera camera;
    if (source.mAspect != 0.0f)
    {
        camera.m_aspectRatio = source.mAspect;
    }
    camera.m_nearPlane = source.mClipPlaneNear * metersPerUnit;
    // Assimp can replace an omitted glTF zfar with 100. An authored 100 is indistinguishable here.
    camera.m_farPlane = source.mClipPlaneFar * metersPerUnit;
    if (std::isfinite(source.mClipPlaneFar) && !std::isfinite(camera.m_farPlane))
    {
        return Fail(Error::InvalidCamera, "Far plane is not representable after unit conversion");
    }
    if (source.mOrthographicWidth != 0.0f)
    {
        camera.m_type = CameraType::Orthographic;
        camera.m_orthographicHeight =
            2.0f * source.mOrthographicWidth * metersPerUnit / camera.m_aspectRatio;
    }
    else
    {
        const bool gltf = format == gltfImporter;
        // Assimp documents a half-angle, but glTF 2 and Collada return a full angle.
        const bool fullAngle = gltf || format == "Collada Importer";
        const float halfFov = source.mHorizontalFOV * (fullAngle ? 0.5f : 1.0f);
        if (!(halfFov > 0.0f && halfFov < std::numbers::pi_v<float> / 2.0f))
        {
            return Fail(Error::InvalidCamera, "Invalid horizontal field of view");
        }
        // For unspecified glTF aspect, Assimp computes its horizontal FOV with aspect 1.
        const float sourceAspect = gltf && source.mAspect == 0.0f ? 1.0f : camera.m_aspectRatio;
        camera.m_verticalFov = 2.0f * std::atan(std::tan(halfFov) / sourceAspect);
    }
    if (!camera.ComputeProjection(rad::ClipDepth::ZeroToOne))
    {
        return Fail(Error::InvalidCamera, "Invalid or unrepresentable camera projection");
    }
    return rad::Success(camera);
}

[[nodiscard]] SceneResult<rad::Ref<Scene>> Convert(
    const aiScene& source, const rad::FilePath& path, const SceneImporter::Options& options)
{
    auto scene = Scene::Create();
    aiString format;
    if (source.mMetaData)
    {
        source.mMetaData->Get(AI_METADATA_SOURCE_FORMAT, format);
    }
    const std::string_view importerFormat(format.C_Str());
    MaterialReader reader(source, path, importerFormat == gltfImporter);
    std::vector<rad::Ref<Material>> materials;
    materials.reserve(source.mNumMaterials);
    for (unsigned int i = 0; i < source.mNumMaterials; ++i)
    {
        auto material = reader.Read(*source.mMaterials[i]);
        if (!material)
        {
            return Fail(
                material.error().m_code, "Material '" +
                                             std::string(source.mMaterials[i]->GetName().C_Str()) +
                                             "': " + material.error().m_message);
        }
        materials.push_back(std::move(material).value());
    }
    std::vector<rad::Ref<Mesh>> meshes;
    meshes.reserve(source.mNumMeshes);
    for (unsigned int i = 0; i < source.mNumMeshes; ++i)
    {
        auto mesh = ReadMesh(*source.mMeshes[i], options.metersPerUnit, materials);
        if (!mesh)
        {
            return Fail(
                mesh.error().m_code, "Mesh " + std::to_string(i) + ": " + mesh.error().m_message);
        }
        meshes.push_back(std::move(mesh).value());
    }

    // Assimp links cameras and lights by name. Its glTF importer can retain only the last node
    // that references a shared definition; the missing references cannot be recovered here.
    std::unordered_map<std::string, std::pair<const aiNode*, rad::Ref<SceneNode>>> componentNodes;
    std::vector<std::pair<const aiNode*, rad::Ref<SceneNode>>> pending{{source.mRootNode, {}}};
    while (!pending.empty())
    {
        auto [input, parent] = std::move(pending.back());
        pending.pop_back();
        auto created = scene->AddNode(parent);
        if (!created)
        {
            return rad::Failure(std::move(created).error());
        }
        const auto& node = created.value();
        node->m_name = input->mName.C_Str();
        auto transform =
            scene->SetLocalTransform(node, ToMatrix(input->mTransformation, options.metersPerUnit));
        if (!transform)
        {
            return Fail(
                transform.error().m_code,
                "Node '" + node->m_name + "': " + transform.error().m_message);
        }
        node->m_meshes.reserve(input->mNumMeshes);
        for (unsigned int i = 0; i < input->mNumMeshes; ++i)
        {
            if (const auto index = input->mMeshes[i]; index < meshes.size())
            {
                node->m_meshes.push_back(meshes[index]);
            }
            else
            {
                return Fail(
                    Error::InvalidReference,
                    "Node '" + node->m_name + "' references an invalid mesh");
            }
        }
        if (source.mNumCameras || source.mNumLights)
        {
            auto [entry, inserted] = componentNodes.try_emplace(node->m_name, input, node);
            if (!inserted)
            {
                entry->second = {}; // Assimp binds cameras and lights by node name.
            }
        }
        for (auto i = input->mNumChildren; i > 0; --i)
        {
            pending.emplace_back(input->mChildren[i - 1], node);
        }
    }

    for (unsigned int i = 0; i < source.mNumCameras; ++i)
    {
        const auto& input = *source.mCameras[i];
        const std::string name(input.mName.C_Str());
        const auto node = componentNodes.find(name);
        if (node == componentNodes.end() || !node->second.second)
        {
            return Fail(Error::InvalidCamera, "Camera '" + name + "' has no unique node");
        }
        auto camera = ReadCamera(input, importerFormat, options.metersPerUnit);
        if (!camera)
        {
            Warn(
                "Skipping camera '{}' in '{}': {} (source near={}, far={})", name,
                rad::ToUtf8(path), camera.error().m_message, input.mClipPlaneNear,
                input.mClipPlaneFar);
            continue;
        }
        auto pose = MakeComponentPose(
            input.mPosition, options.metersPerUnit, &input.mLookAt, &input.mUp,
            Error::InvalidCamera);
        if (!pose)
        {
            return Fail(Error::InvalidCamera, "Camera '" + name + "': " + pose.error().m_message);
        }
        if (auto result = AttachComponent(
                *scene, node->second.second, camera.value(), &SceneNode::m_camera, pose.value());
            !result)
        {
            return rad::Failure(std::move(result).error());
        }
    }
    for (unsigned int i = 0; i < source.mNumLights; ++i)
    {
        const auto& input = *source.mLights[i];
        Light light;
        switch (input.mType)
        {
        case aiLightSource_DIRECTIONAL:
            light.m_type = LightType::Directional;
            break;
        case aiLightSource_POINT:
            light.m_type = LightType::Point;
            break;
        case aiLightSource_SPOT:
            light.m_type = LightType::Spot;
            break;
        default:
            Warn("Skipping unsupported light '{}' in '{}'", input.mName.C_Str(), rad::ToUtf8(path));
            continue;
        }
        const std::string name(input.mName.C_Str());
        const auto node = componentNodes.find(name);
        if (node == componentNodes.end() || !node->second.second)
        {
            return Fail(Error::InvalidLight, "Light '" + name + "' has no unique node");
        }
        const auto& [original, parent] = node->second;
        // Assimp may already multiply the source color by its intensity.
        light.m_color = {input.mColorDiffuse.r, input.mColorDiffuse.g, input.mColorDiffuse.b};
        if (light.m_type == LightType::Spot)
        {
            light.m_innerConeAngle = input.mAngleInnerCone;
            light.m_outerConeAngle = input.mAngleOuterCone;
        }
        float range = 0.0f;
        if (light.m_type != LightType::Directional && original->mMetaData &&
            original->mMetaData->Get("PBR_LightRange", range))
        {
            light.m_range = range * options.metersPerUnit;
            if (!std::isfinite(light.m_range))
            {
                return Fail(
                    Error::InvalidLight,
                    "Light '" + name + "' range is not representable after unit conversion");
            }
        }
        const bool oriented = light.m_type != LightType::Point;
        const auto up = ToVector(input.mUp);
        const auto pose = MakeComponentPose(
            light.m_type == LightType::Directional ? aiVector3D{} : input.mPosition,
            options.metersPerUnit, oriented ? &input.mDirection : nullptr,
            oriented && !ToVector(input.mDirection).cross(up).isZero() ? &input.mUp : nullptr,
            Error::InvalidLight);
        if (!pose)
        {
            return Fail(Error::InvalidLight, "Light '" + name + "': " + pose.error().m_message);
        }
        if (auto result = AttachComponent(*scene, parent, light, &SceneNode::m_light, pose.value());
            !result)
        {
            return rad::Failure(std::move(result).error());
        }
    }
    if (auto result = scene->Validate(); !result)
    {
        return rad::Failure(std::move(result).error());
    }
    if (auto result = scene->UpdateWorldTransforms(); !result)
    {
        return rad::Failure(std::move(result).error());
    }
    return rad::Success(std::move(scene));
}

} // namespace

SceneResult<rad::Ref<Scene>> SceneImporter::Import(
    const rad::FilePath& path, const Options& options)
{
    if (path.empty())
    {
        return Fail(Error::ImportFailed, "Scene file path is empty");
    }
    if (!std::isfinite(options.metersPerUnit) || options.metersPerUnit <= 0.0f)
    {
        return Fail(Error::ImportFailed, "Unit scale must be finite and positive");
    }
    std::error_code error;
    const auto absolutePath = std::filesystem::absolute(path, error);
    if (error)
    {
        return Fail(Error::ImportFailed, "Cannot resolve scene file path: " + error.message());
    }
    const std::string filename = rad::ToUtf8(absolutePath);
    Assimp::Importer importer;
    unsigned int flags = aiProcess_ValidateDataStructure;
    if (options.triangulate)
    {
        flags |= aiProcess_Triangulate;
    }
    const aiScene* source = importer.ReadFile(filename, flags);
    if (!source)
    {
        if (std::filesystem::status(absolutePath, error).type() ==
            std::filesystem::file_type::not_found)
        {
            return Fail(Error::ImportFailed, "File not found");
        }
        const char* reason = importer.GetErrorString();
        return Fail(Error::ImportFailed, *reason ? reason : "Assimp returned no scene");
    }
    if (!source->mRootNode)
    {
        return Fail(Error::ImportFailed, "Imported scene has no root node");
    }
    return Convert(*source, absolutePath, options);
}

SceneResult<rad::Ref<Scene>> SceneImporter::Import(const rad::FilePath& path)
{
    return Import(path, Options{});
}

} // namespace sd
