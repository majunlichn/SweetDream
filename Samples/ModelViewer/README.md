# ModelViewer

A Vulkan viewer for static glTF models (`.gltf`, `.glb`) with metallic-roughness PBR,
a scene inspector, and orbit and free-fly cameras. It does not support animation,
skinning, or HDR environments.

## Build and run

Install the [project dependencies](../../README.md#build), then build from the
repository root. For a multi-config Debug build:

```bash
cmake -S . -B build -DSD_BUILD_GUI=ON -DSD_BUILD_SAMPLES=ON
cmake --build build --config Debug --target ModelViewer
cd build/bin/Debug
./ModelViewer '/path/to/model.glb'
```

For a single-config build, follow the project build instructions and run from `build/bin/`.

You can also start without a path and drag in a model or use **Scene > Open**
(`Ctrl`/`Cmd`+`O`). Keep external buffers and textures in their original locations
relative to the `.gltf`. **Reload** (`F5`) rereads the current model without moving
the camera. Failed loads show the logged error at the top for up to five seconds
without blocking input or replacing the current model.

For smoke tests, `--frames N` exits after `N` frames submitted outside model loads.
It logs load errors without showing them in the viewport and exits with an error if loading
failed and no model is visible.

## Controls and features

Press `F1` to collapse or expand the panel.

- **Scene:** Browse the node tree. Double-click a mesh primitive to inspect geometry,
  materials, and texture UV sets, or a light to inspect its properties. The inspector
  opens beside the tree if space allows. Hover over a texture image name to see its
  full file path.
- **Camera:** Choose perspective or orthographic projection, set a fixed aspect ratio,
  or use **Look At** to view the model along a world axis.
- **Rendering:** Adjust exposure, background brightness, studio lighting, and texture
  anisotropy (if supported). Imported lights are inspectable but do not light the preview.

| Mode | Controls |
| --- | --- |
| **Orbit** | Left drag: orbit. Right drag: pan. Middle drag or wheel: zoom. |
| **FreeFly** | Right drag: look. `WASD`: move. `Q`/`E`: down/up. `Shift`: boost. Wheel: adjust speed. |
| **Both** | `Tab`: switch modes without moving the camera. `F`: frame the model. |

In FreeFly, double-click the viewport to toggle continuous mouse look. Press `Esc`
to release the mouse.

## Implementation

- [Model preparation](PreparedModel.cpp) runs Assimp import, mesh packing, and texture
  decoding in the background. It fits the render geometry into a unit sphere for camera
  framing. The render thread uploads the newest result before replacing the visible scene.
- The [forward renderer](PbrForwardRenderer.cpp) blends transparent geometry into a linear
  RGBA16F target before clipping highlights for SDR output. ModelViewer prefers an sRGB
  swapchain and encodes sRGB in the shader if the swapchain format is not sRGB. ImGui is
  drawn after display encoding in the same pass, so scene exposure does not affect the UI.
- The [PBR shader](PbrForward.frag) uses authored tangents for normal maps when available
  and derives a tangent basis from the normal map's UVs otherwise.
