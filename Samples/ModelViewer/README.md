# ModelViewer

A command-line sample for checking static scene imports without opening a window or rendering.

## Design

ModelViewer passes one model file to `sd::SceneImporter::Import` and inspects the resulting CPU
scene. It prints the node hierarchy with world-space positions and summarizes geometry,
materials, external and embedded texture references, cameras, and lights. Geometry totals count
each unique mesh once; mesh references show how many times those meshes are used. Texture
counts do not verify that external image files exist or can be decoded.

## Usage

From the repository root, build with GUI and samples enabled. For a multi-config Debug build
(Bash):

```bash
cmake -S . -B build -DSD_BUILD_GUI=ON -DSD_BUILD_SAMPLES=ON
cmake --build build --config Debug --target ModelViewer
cd build/bin/Debug
./ModelViewer '/path/to/model.gltf'
```

For a single-config build, configure with `-DCMAKE_BUILD_TYPE=Debug`, omit `--config Debug`,
and run from `build/bin` instead. See the [project build instructions](../../README.md#build)
for dependencies.

- `--summary`: print counts without the node tree.
- `--triangulate`: convert polygon faces to triangles; by default, polygons are preserved.
- `--help`: print usage. Invalid arguments or import failures return a nonzero exit code.

Try `SimpleMeshes` from the [Khronos glTF Sample Assets](https://github.com/KhronosGroup/glTF-Sample-Assets).
Its two nodes reference the same mesh, so the summary reports **1 unique mesh and 2 mesh references**.
