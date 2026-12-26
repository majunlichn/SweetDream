# SweetDream

A C++20 application development framework, exposed as the CMake target
`SweetDream::SweetDream`.

## Goals

- Provide reusable building blocks for desktop applications and interactive tools.
- Integrate application lifecycle, windows, GPU resources, shaders, and user interfaces.
- Keep APIs clear and resource ownership explicit.

## Style

- C++20 APIs in the `sd` namespace, with PascalCase types and functions.
- RAII and reference-counted ownership for managed resources.
- Build on radcpp, Vulkan, SDL3, Dear ImGui, and ImPlot rather than duplicate their functionality.

## Features

- **Core**: shared strings and logging utilities, independent of GPU and GUI code.
- **GPU/Vulkan**: devices, memory allocation, resources, commands, pipelines, synchronization,
  mipmap generation, and image readback with PNG and Radiance HDR export.
- **Shader**: runtime GLSL compilation; SPIR-V validation, assembly, and disassembly.
- **Scene**: editable node hierarchies and transforms, shared point, line, and polygon meshes,
  PBR materials, textures, cameras, lights, and static scene import via Assimp.
- **Platform**: SDL3 application lifecycle, event dispatch, and frame processing.
- **Gui**: windows, Vulkan presentation, Dear ImGui/ImPlot integration, system UI fonts
  with optional Chinese, Japanese, and Korean coverage, and light and dark style presets
  following Fluent Design, Apple's Human Interface Guidelines, Material Design 3, and
  Adobe Spectrum.
- **Media**: SDL3 audio device listing, streams for playback, recording, and format
  conversion; SDL3_mixer audio file decoding and mixing with tracks, groups, and
  spatialization; camera device listing and frame capture.
- **AI**: optional ggml support using llama.cpp.

Modules live under [Source/SweetDream](Source/SweetDream) and belong to one static library.
The public include root is `Source`, e.g. `<SweetDream/GPU/Vulkan/VulkanDevice.h>`.

Use `sd::SceneImporter::Import(path)` to load a static model into an editable CPU scene.

## Build

- Requires CMake 3.25+, a C++20 compiler, and the dependencies in [vcpkg.json](vcpkg.json).
- Vulkan-Headers, VulkanMemoryAllocator, shaderc, and SPIRV-Tools are available from vcpkg.
- A host `glslc` must be available on `PATH` or specified with
  `-DGLSLC_EXECUTABLE=/path/to/glslc`; it is also used for ggml's Vulkan shaders.
  The Android NDK provides a host `glslc`.
- Set `VCPKG_ROOT` to use its toolchain automatically; the first configure installs dependencies.
- GUI and media support require SDL3 3.4.22 or newer; GUI support also requires the
  Dear ImGui/ImPlot submodules, and media support SDL3_mixer 3.2.6 or newer.

Command examples use Bash syntax.

From the repository root, with a **multi-config** generator
(Visual Studio or Ninja Multi-Config):

```bash
git submodule update --init --recursive
cmake -S . -B build
cmake --build build --config Debug
```

For a **single-config** generator (Ninja or Unix Makefiles), configure with
`-DCMAKE_BUILD_TYPE=Debug` and omit `--config Debug` when building.
Use the same configuration throughout.

- `SD_BUILD_GUI` defaults to `ON`; missing Dear ImGui or ImPlot submodules disable it
  with a warning. Set `-DSD_BUILD_GUI=OFF` to build without Gui, Dear ImGui, or ImPlot.
- `SD_BUILD_MEDIA` defaults to `ON` and does not require GUI support. Platform and SDL3 are
  built when either GUI or media support is enabled; SDL3_mixer only with media support.
- `SD_BUILD_SAMPLES` defaults to `ON`; samples require GUI support.
- `SD_BUILD_TESTS` defaults to `OFF`. Set it to `ON` to build `SweetDreamUnitTests`.
  After a Debug build, run `ctest --test-dir build -C Debug --output-on-failure`.
- `SD_LLAMA_CPP_SOURCE_DIR` enables AI support when set to a llama.cpp source directory.
  Leave it empty to build without llama.cpp and ggml.

### llama.cpp

To enable ggml with the Vulkan backend, provide a llama.cpp source tree:

```bash
cmake -S . -B build \
  -DSD_LLAMA_CPP_SOURCE_DIR=/path/to/llama.cpp \
  -DGGML_VULKAN=ON
```

This requires a C compiler and Python 3; see the
[llama.cpp build instructions](https://github.com/ggml-org/llama.cpp/blob/master/docs/build.md)
for backend dependencies.

### SDL3

On Windows with MSVC, CMake downloads and verifies the SDL3 3.4.22 prebuilt
development archive during configuration. Other platforms download and build SDL3
from source. The first download requires network access, and building from source
requires a C compiler.

To use an existing SDL3 installation instead, set `-DSDL3_DIR=/path/to/sdl3/cmake`
to the directory containing `SDL3Config.cmake` for SDL3 3.4.22 or newer. An invalid
override stops configuration. To clear a cached override and return to the default,
reconfigure with `cmake -S . -B build -U SDL3_DIR`.

### Android (HelloTriangle)

Requires Android SDK Platform 36+, NDK r30+, CMake 4.4.5, Android Studio's JBR, Git,
and vcpkg. The sample targets arm64 devices running Android 13/API 33+ with Vulkan 1.3.
Set `ANDROID_SDK_ROOT`, `ANDROID_NDK_HOME`, `JAVA_HOME`, and `VCPKG_ROOT`, then run:

```bash
git submodule update --init --recursive
cd Samples/HelloTriangle/Android
sh ./gradlew :app:assembleDebug
```

On Windows, run `.\gradlew.bat :app:assembleDebug` instead. The APK is written to
`app/build/outputs/apk/debug/HelloTriangle.apk`.

Android logcat uses SDL's application name as the log tag. Set
`SDL_PROP_APP_METADATA_NAME_STRING` before initializing the application to customize it;
otherwise SDL chooses a default name.

### SDL3_mixer

Media support provides SDL3_mixer 3.2.6 the same way: a verified prebuilt development
archive on Windows with MSVC, and a source build against the SDL3 above elsewhere. The
source build needs Git: it clones SDL3_mixer and the codec submodules it uses, without
history, and builds them into SDL3_mixer. Both provide the same decoders: WAV, AIFF, VOC,
AU, FLAC, MP3, Ogg Vorbis, Opus, WavPack, MOD, and game music formats. On Windows,
SDL3_mixer loads some of these codecs on demand from DLLs that must sit beside the
executable; call `sd_copy_sdl3_mixer_runtimes(<target>)` to copy them there.

To use an existing installation instead, set
`-DSDL3_mixer_DIR=/path/to/sdl3_mixer/cmake` to the directory containing
`SDL3_mixerConfig.cmake` for SDL3_mixer 3.2.6 or newer. It must be compatible with the
SDL3 in use. Clear a cached override with `cmake -S . -B build -U SDL3_mixer_DIR`.

## Samples

- [HelloTriangle](Samples/HelloTriangle): Vulkan triangle with Dear ImGui/ImPlot, system fonts,
  and a style preset picker.
- [ModelViewer](Samples/ModelViewer/README.md): interactive Vulkan viewer for static glTF models,
  with Orbit and Fly cameras and a scene inspector.
- [ShaderToy](Samples/ShaderToy/README.md): Shadertoy effects with JSON-configured passes,
  textures, and feedback.

**Run samples and tests from the runtime output directory, not the repository root**, to keep
logs, temporary files, and other test outputs out of the source tree:

- **Multi-config**: `build/bin/<Config>/`, matching the built configuration.
- **Single-config**: `build/bin/`.

For a multi-config Debug build:

```bash
cd build/bin/Debug
./HelloTriangle
./ShaderToy --frames 60
```
