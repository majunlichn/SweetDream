#include "SceneInspector.h"
#include "TextureSlots.h"

#include <SweetDream/Scene/Scene.h>

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <format>
#include <numbers>
#include <string_view>
#include <type_traits>
#include <utility>

namespace
{

using namespace sd;

constexpr auto LeafFlags = ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
constexpr auto SceneTreeFlags =
    ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_DrawLinesToNodes;
constexpr auto ResourceFlags = SceneTreeFlags | LeafFlags;
constexpr auto DetailTableFlags = ImGuiTableFlags_BordersInnerH;
constexpr float DegreesPerRadian = 180.0f / std::numbers::pi_v<float>;

bool IsCameraOnlyNode(const SceneNode& node)
{
    if (!node.m_meshes.empty() || node.m_light)
    {
        return false;
    }

    const auto children = node.GetChildren();
    if (children.empty())
    {
        return node.m_camera.has_value();
    }
    // The importer can put a camera in a child node to represent its local pose.
    return std::ranges::all_of(
        children,
        [](const auto& child)
        {
            return child->m_camera && child->m_meshes.empty() && !child->m_light &&
                   child->GetChildren().empty();
        });
}

const char* NameOr(const std::string& name, const char* fallback)
{
    return name.empty() ? fallback : name.c_str();
}

void InspectOnDoubleClick(
    SceneResource& selection, SceneResource::Item item, const char* type, std::string_view name,
    std::size_t number = 0)
{
    if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) &&
        !ImGui::IsItemToggledOpen())
    {
        selection.m_item = item;
        selection.m_rowId = ImGui::GetItemID();
        selection.m_title = std::string(type) + ": ";
        if (number != 0)
        {
            selection.m_title += std::format("#{} (", number);
        }
        for (const char ch : name)
        {
            // ImGui interprets consecutive hashes as the end of the visible title.
            if (ch == '#' && selection.m_title.back() == '#')
            {
                selection.m_title += ' ';
            }
            selection.m_title += ch == '\r' || ch == '\n' ? ' ' : ch;
        }
        if (number != 0)
        {
            selection.m_title += ')';
        }
        selection.m_title += std::holds_alternative<const MeshPrimitive*>(item)
                                 ? " ###PrimitiveInfo"
                                 : " ###ResourceInfo";
    }
    else
    {
        ImGui::SetItemTooltip("Double-click to inspect");
    }
}

ImGuiTreeNodeFlags InspectableFlags(
    const void* row, ImGuiID inspectedRow, ImGuiTreeNodeFlags flags = ResourceFlags)
{
    return inspectedRow != 0 && ImGui::GetID(row) == inspectedRow
               ? flags | ImGuiTreeNodeFlags_Selected
               : flags;
}

const char* LightTypeName(LightType type)
{
    return type == LightType::Directional ? "Directional"
           : type == LightType::Point     ? "Point"
                                          : "Spot";
}

bool BeginProperties(const char* id = "Properties")
{
    if (!ImGui::BeginTable(id, 2, DetailTableFlags))
    {
        return false;
    }
    const float labelWidth = std::max(
        ImGui::CalcTextSize("Base color (RGBA)").x, ImGui::CalcTextSize("Inner / outer cone").x);
    ImGui::TableSetupColumn(
        "Property", ImGuiTableColumnFlags_WidthFixed,
        std::min(labelWidth, ImGui::GetContentRegionAvail().x * 0.4f));
    ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableHeadersRow();
    return true;
}

std::string_view FitTextPrefix(std::string_view text, float width)
{
    if (width <= 0.0f || text.empty())
    {
        return text.substr(0, 0);
    }
    const char* end = text.data();
    ImGui::GetFont()->CalcTextSizeA(
        ImGui::GetFontSize(), width, 0.0f, text.data(), text.data() + text.size(), &end);
    return {text.data(), end};
}

void DrawTableCell(std::string_view text, std::string_view tooltip = {})
{
    if (tooltip.empty())
    {
        tooltip = text;
    }

    std::string shortened;
    const auto firstLine = text.substr(0, text.find_first_of("\r\n"));
    const float width = ImGui::GetContentRegionAvail().x;
    if (!text.empty() && (firstLine.size() != text.size() ||
                          ImGui::CalcTextSize(text.data(), text.data() + text.size()).x > width))
    {
        constexpr char ellipsis[] = "...";
        shortened = FitTextPrefix(firstLine, width - ImGui::CalcTextSize(ellipsis).x);
        shortened += ellipsis;
        text = shortened;
    }
    ImGui::TextUnformatted(
        text.empty() ? "" : text.data(), text.empty() ? nullptr : text.data() + text.size());
    if (text != tooltip && ImGui::BeginItemTooltip())
    {
        ImGui::PushTextWrapPos(32.0f * ImGui::GetFontSize());
        ImGui::TextUnformatted(tooltip.data(), tooltip.data() + tooltip.size());
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
}

void DrawProperty(const char* label, const char* value)
{
    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    DrawTableCell(label);
    ImGui::TableSetColumnIndex(1);
    DrawTableCell(value);
}

template <typename... Args>
void DrawProperty(const char* label, std::format_string<Args...> format, Args&&... args)
{
    DrawProperty(label, std::format(format, std::forward<Args>(args)...).c_str());
}

void DrawPrimitiveProperties(const MeshPrimitive& primitive)
{
    ImGui::SeparatorText("Geometry");
    if (!BeginProperties("Geometry"))
    {
        return;
    }
    switch (primitive.m_topology)
    {
    case MeshTopology::PointList:
        DrawProperty("Topology", "Point list");
        DrawProperty("Points", "{}", primitive.m_indices.size());
        break;
    case MeshTopology::LineList:
        DrawProperty("Topology", "Line list");
        DrawProperty("Lines", "{}", primitive.m_indices.size() / 2);
        break;
    case MeshTopology::TriangleList:
        DrawProperty("Topology", "Triangle list");
        DrawProperty("Triangles", "{}", primitive.m_indices.size() / 3);
        break;
    case MeshTopology::PolygonList:
        DrawProperty("Topology", "Polygon list");
        DrawProperty("Polygons", "{}", primitive.m_faceVertexCounts.size());
        break;
    }
    DrawProperty("Indices", "{}", primitive.m_indices.size());
    ImGui::EndTable();
}

std::string ShortenTexturePath(std::string path, const rad::FilePath& filename, float width)
{
    if (path.find_first_of("\r\n") != std::string::npos ||
        ImGui::CalcTextSize(path.c_str()).x <= width)
    {
        return path;
    }

    auto name = rad::ToUtf8(filename);
    if (path.size() > name.size() && path.ends_with(name))
    {
        const auto directory = std::string_view(path).substr(0, path.size() - name.size());
        const auto suffix = "..." + std::string(1, directory.back()) + name;
        const float suffixWidth = ImGui::CalcTextSize(suffix.c_str()).x;
        if (suffixWidth <= width)
        {
            const auto prefix = FitTextPrefix(directory, width - suffixWidth);
            const auto separator = prefix.find_last_of("/\\");
            return separator == std::string_view::npos
                       ? suffix
                       : std::string(prefix.substr(0, separator + 1)) + suffix;
        }
    }
    if (ImGui::CalcTextSize(name.c_str()).x > width)
    {
        const auto extension = rad::ToUtf8(filename.extension());
        const auto suffix = "..." + extension;
        const float suffixWidth = ImGui::CalcTextSize(suffix.c_str()).x;
        if (suffixWidth <= width)
        {
            const auto stem = std::string_view(name).substr(0, name.size() - extension.size());
            return std::string(FitTextPrefix(stem, width - suffixWidth)) + suffix;
        }
    }
    return name;
}

void DrawTextureRow(
    const char* role, const TextureBinding& binding, const rad::FilePath& modelDirectory)
{
    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    DrawTableCell(role);
    ImGui::TableSetColumnIndex(1);
    const auto uv = std::to_string(binding.m_texCoord);
    const float uvWidth = ImGui::CalcTextSize(uv.c_str()).x;
    const float offset = std::max(0.0f, (ImGui::GetContentRegionAvail().x - uvWidth) / 2.0f);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + offset);
    ImGui::TextUnformatted(uv.c_str());
    ImGui::TableSetColumnIndex(2);
    const auto& image = *binding.m_texture.m_image;
    if (image.m_sourceType == ImageSourceType::ExternalFile)
    {
        const auto relative = image.m_path.lexically_relative(modelDirectory);
        const auto filename = image.m_path.filename();
        const auto path = ShortenTexturePath(
            rad::ToUtf8(relative.empty() ? filename : relative), filename,
            ImGui::GetContentRegionAvail().x);
        DrawTableCell(path, rad::ToUtf8(image.m_path));
    }
    else
    {
        DrawTableCell(NameOr(image.m_name, "Embedded image"));
    }
}

void DrawMaterialDetails(const Material& material, const rad::FilePath& modelDirectory)
{
    if (BeginProperties("MaterialProperties"))
    {
        DrawProperty("Name", NameOr(material.m_name, "Unnamed"));
        const auto& color = material.m_baseColor;
        const char* alpha = material.m_alphaMode == AlphaMode::Blend  ? "Blend"
                            : material.m_alphaMode == AlphaMode::Mask ? "Mask"
                                                                      : "Opaque";
        DrawProperty(
            "Base color (RGBA)", "{:.3g}, {:.3g}, {:.3g}, {:.3g}", color.x(), color.y(), color.z(),
            color.w());
        DrawProperty("Metallic", "{:.3g}", material.m_metallic);
        DrawProperty("Roughness", "{:.3g}", material.m_roughness);
        DrawProperty("Alpha mode", alpha);
        if (material.m_alphaMode == AlphaMode::Mask)
        {
            DrawProperty("Alpha cutoff", "{:.3g}", material.m_alphaCutoff);
        }
        DrawProperty("Double-sided", material.m_doubleSided ? "Yes" : "No");
        ImGui::EndTable();
    }

    float slotWidth = 0.0f;
    float uvWidth = ImGui::CalcTextSize("UV").x;
    for (const auto& slot : TextureSlots)
    {
        if (const auto& binding = material.*slot.binding)
        {
            slotWidth = std::max(slotWidth, ImGui::CalcTextSize(slot.label).x);
            uvWidth = std::max(
                uvWidth, ImGui::CalcTextSize(std::to_string(binding->m_texCoord).c_str()).x);
        }
    }
    if (slotWidth == 0.0f)
    {
        return;
    }
    ImGui::SeparatorText("Textures");
    const float tableWidth = ImGui::GetContentRegionAvail().x;
    if (ImGui::BeginTable("Textures", 3, DetailTableFlags))
    {
        ImGui::TableSetupColumn(
            "Slot", ImGuiTableColumnFlags_WidthFixed, std::min(slotWidth, tableWidth / 3.0f));
        ImGui::TableSetupColumn("UV", ImGuiTableColumnFlags_WidthFixed, uvWidth);
        ImGui::TableSetupColumn("Image", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableHeadersRow();
        for (const auto& slot : TextureSlots)
        {
            if (const auto& binding = material.*slot.binding)
            {
                DrawTextureRow(slot.label, *binding, modelDirectory);
            }
        }
        ImGui::EndTable();
    }
}

void DrawDetails(const MeshPrimitive& primitive, const rad::FilePath& modelDirectory)
{
    DrawPrimitiveProperties(primitive);
    ImGui::SeparatorText("Material");
    if (primitive.m_material)
    {
        DrawMaterialDetails(*primitive.m_material, modelDirectory);
    }
    else
    {
        ImGui::TextUnformatted("None");
    }
}

void DrawDetails(const Light& light)
{
    if (!BeginProperties())
    {
        return;
    }
    DrawProperty("Type", LightTypeName(light.m_type));
    const bool directional = light.m_type == LightType::Directional;
    DrawProperty(
        "Color (RGB)", "{:.3g}, {:.3g}, {:.3g}", light.m_color.x(), light.m_color.y(),
        light.m_color.z());
    DrawProperty("Intensity", "{:.3g} {}", light.m_intensity, directional ? "lx" : "cd");
    if (!directional && std::isfinite(light.m_range))
    {
        DrawProperty("Range", "{:.3g} m", light.m_range);
    }
    if (light.m_type == LightType::Spot)
    {
        DrawProperty(
            "Inner / outer cone", "{:.3g} / {:.3g} deg", light.m_innerConeAngle * DegreesPerRadian,
            light.m_outerConeAngle * DegreesPerRadian);
    }
    ImGui::EndTable();
}

} // namespace

SceneResource DrawSceneTree(const sd::Scene& scene, ImGuiID inspectedRow, SceneTreeAction action)
{
    if (action == SceneTreeAction::CollapseAll)
    {
        // The SceneTree child window's storage holds the open state of all its rows.
        ImGui::GetStateStorage()->Clear();
    }

    SceneResource selection;
    struct Level
    {
        std::span<const rad::Ref<SceneNode>> siblings;
        std::size_t next = 0;
    };
    std::vector<Level> stack{{scene.GetRoots()}};
    while (!stack.empty())
    {
        auto& level = stack.back();
        if (level.next == level.siblings.size())
        {
            stack.pop_back();
            if (!stack.empty())
            {
                ImGui::TreePop();
            }
            continue;
        }
        const auto& node = *level.siblings[level.next++];
        if (IsCameraOnlyNode(node))
        {
            continue;
        }
        const auto children = node.GetChildren();
        const bool leaf = node.m_meshes.empty() && !node.m_light &&
                          std::ranges::all_of(
                              children, [](const auto& child) { return IsCameraOnlyNode(*child); });
        if (!leaf && action == SceneTreeAction::ExpandAll)
        {
            ImGui::SetNextItemOpen(true);
        }
        if (ImGui::TreeNodeEx(
                &node, SceneTreeFlags | (leaf ? LeafFlags : 0), "%s",
                NameOr(node.m_name, "Unnamed node")) &&
            !leaf)
        {
            for (const auto& mesh : node.m_meshes)
            {
                // Identify the reference so two occurrences of the same mesh get distinct rows.
                const char* name = NameOr(mesh->m_name, "Unnamed");
                const bool hasPrimitives = !mesh->m_primitives.empty();
                const auto flags = hasPrimitives ? SceneTreeFlags | ImGuiTreeNodeFlags_OpenOnArrow |
                                                       ImGuiTreeNodeFlags_OpenOnDoubleClick
                                                 : ResourceFlags;
                if (hasPrimitives && action == SceneTreeAction::ExpandAll)
                {
                    ImGui::SetNextItemOpen(true);
                }
                const bool expanded = ImGui::TreeNodeEx(&mesh, flags, "Mesh: %s", name);
                if (expanded && hasPrimitives)
                {
                    for (std::size_t i = 0; i < mesh->m_primitives.size(); ++i)
                    {
                        const auto& primitive = mesh->m_primitives[i];
                        ImGui::TreeNodeEx(
                            &primitive, InspectableFlags(&primitive, inspectedRow), "Primitive %zu",
                            i + 1);
                        InspectOnDoubleClick(selection, &primitive, "Primitive", name, i + 1);
                    }
                    ImGui::TreePop();
                }
            }
            if (node.m_light)
            {
                ImGui::TreeNodeEx(
                    &*node.m_light, InspectableFlags(&*node.m_light, inspectedRow), "Light: %s",
                    LightTypeName(node.m_light->m_type));
                InspectOnDoubleClick(
                    selection, &*node.m_light, "Light",
                    NameOr(node.m_name, LightTypeName(node.m_light->m_type)));
            }
            stack.push_back({children});
        }
    }
    return selection;
}

void DrawResourceInfo(
    SceneResource& resource, const rad::FilePath& modelDirectory, bool focus,
    std::optional<ImVec2> panelTopRight)
{
    if (std::holds_alternative<std::monostate>(resource.m_item))
    {
        return;
    }

    const auto* viewport = ImGui::GetMainViewport();
    const bool isPrimitive = std::holds_alternative<const MeshPrimitive*>(resource.m_item);
    ImVec2 size{
        std::min(isPrimitive ? 720.0f : 460.0f, viewport->WorkSize.x),
        std::min(isPrimitive ? 480.0f : 320.0f, viewport->WorkSize.y)};
    const float gap = ImGui::GetStyle().ItemSpacing.x;
    const float sideX = panelTopRight ? panelTopRight->x + gap : viewport->WorkPos.x;
    const float sideWidth = viewport->WorkPos.x + viewport->WorkSize.x - sideX - gap;
    const float minSideWidth =
        isPrimitive ? std::min(size.x, 28.0f * ImGui::GetFontSize()) : size.x;
    if (panelTopRight && sideWidth >= minSideWidth)
    {
        size.x = std::min(size.x, sideWidth);
        const float y = std::clamp(
            panelTopRight->y, viewport->WorkPos.y,
            viewport->WorkPos.y + viewport->WorkSize.y - size.y);
        ImGui::SetNextWindowPos({sideX, y}, ImGuiCond_FirstUseEver);
    }
    else
    {
        ImGui::SetNextWindowPos(viewport->GetWorkCenter(), ImGuiCond_FirstUseEver, {0.5f, 0.5f});
    }
    ImGui::SetNextWindowSize(size, ImGuiCond_FirstUseEver);
    if (isPrimitive)
    {
        ImGui::SetNextWindowBgAlpha(0.75f);
    }
    if (focus)
    {
        ImGui::SetNextWindowFocus();
        ImGui::SetNextWindowCollapsed(false);
        ImGui::SetNextWindowScroll({0.0f, 0.0f});
    }
    bool open = true;
    if (ImGui::Begin(resource.m_title.c_str(), &open, ImGuiWindowFlags_NoSavedSettings))
    {
        std::visit(
            [&](auto item)
            {
                using Item = decltype(item);
                if constexpr (std::is_same_v<Item, const MeshPrimitive*>)
                {
                    DrawDetails(*item, modelDirectory);
                }
                else if constexpr (!std::is_same_v<Item, std::monostate>)
                {
                    DrawDetails(*item);
                }
            },
            resource.m_item);
    }
    ImGui::End();
    if (!open)
    {
        resource = {};
    }
}
