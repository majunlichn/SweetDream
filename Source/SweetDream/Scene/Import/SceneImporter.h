#pragma once

#include <SweetDream/Scene/Scene.h>

#include <rad/Core/FilePath.h>

namespace sd
{

class SceneImporter final
{
public:
    struct Options
    {
        bool triangulate = false;
        float metersPerUnit = 1.0f; // Scale of the units returned by Assimp.
    };

    // Imports static CPU data. External textures remain file references.
    // Cameras without an aspect ratio use the Camera default, which applications can override.
    // After Assimp validation, cameras with invalid projections are skipped with a warning.
    // Successful imports are validated and have up-to-date world transforms.
    // Error messages describe the cause; callers add the path being imported when reporting it.
    [[nodiscard]] static SceneResult<rad::Ref<Scene>> Import(const rad::FilePath& path);
    [[nodiscard]] static SceneResult<rad::Ref<Scene>> Import(const rad::FilePath& path,
                                                            const Options& options);
}; // class SceneImporter

} // namespace sd
