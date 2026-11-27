#pragma once

#include <rad/Core/FilePath.h>

#include <imgui.h>

#include <optional>
#include <string>
#include <variant>

namespace sd
{
class Light;
class MeshPrimitive;
class Scene;
} // namespace sd

// Borrows resources from the current scene. Clear before replacing that scene.
struct SceneResource
{
    using Item = std::variant<std::monostate, const sd::MeshPrimitive*, const sd::Light*>;

    Item m_item;
    std::string m_title;
    ImGuiID m_rowId = 0;
}; // struct SceneResource

enum class SceneTreeAction
{
    None,
    ExpandAll,
    CollapseAll
};

[[nodiscard]] SceneResource DrawSceneTree(const sd::Scene& scene, ImGuiID inspectedRow, SceneTreeAction action);
void DrawResourceInfo(SceneResource& resource, const rad::FilePath& modelDirectory, bool focus,
                      std::optional<ImVec2> panelTopRight);
