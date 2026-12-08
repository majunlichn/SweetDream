# Agent guide

SweetDream is a C++20 application development framework, exposed as `SweetDream::SweetDream`.
See [README.md](README.md) for project goals, features, and build requirements.

## Source layout

- `Source/SweetDream/`: framework code, grouped by module.
  - `Core/`: shared utilities; keep independent of GPU, platform, and GUI code.
  - `GPU/Vulkan/`: Vulkan resource and execution wrappers.
  - `Scene/`: CPU scene data and hierarchy; keep public types independent of import and GPU APIs.
  - `Shader/`: GLSL compilation and SPIR-V tools.
  - `Platform/`: application lifecycle and event dispatch.
  - `Gui/`: windows and UI integration, connecting platform and GPU code.
  - `Media/`: audio, video, and capture devices on SDL3; keep independent of Gui.
  - Keep public `Foo.h` and optional `Foo.cpp` together.
  - The public include root is `Source`, e.g. `<SweetDream/GPU/Vulkan/VulkanDevice.h>`.
- `Samples/`: applications demonstrating framework features; keep sample-specific logic here.
- `Tests/`: focused framework tests, enabled by `SD_BUILD_TESTS`.
- `cmake/`: build support, including SDL3 and SDL3_mixer discovery.
- `ThirdParty/`: submodules and dependency build helpers. Declare other dependencies in
  [vcpkg.json](vcpkg.json); avoid unrelated changes to vendored code.
- Register files explicitly in the corresponding source lists or targets in
  [CMakeLists.txt](CMakeLists.txt) and sample CMake files. Do not use source globbing; unlisted
  files are not built.
- Keep Gui sources and Dear ImGui/ImPlot conditional on `SD_BUILD_GUI`, Media sources and
  SDL3_mixer on `SD_BUILD_MEDIA`, and Platform and SDL3 on either option being enabled. Keep
  samples conditional on both `SD_BUILD_GUI` and `SD_BUILD_SAMPLES`.

## C++ style

- Follow adjacent code: Allman braces, four-space indentation, and existing include order.
- Use the `sd` namespace, PascalCase types/functions, `m_` members, `#pragma once`,
  `[[nodiscard]]` where appropriate, and closing namespace/class comments.
- Name variables, functions, and types for what they represent: concise, precise, and fitting.
  Avoid shortening names if it obscures their meaning. Review names when the code around
  them changes, and rename those that no longer fit or are easily confused with others.
- Preserve RAII and explicit ownership; follow existing `rad::Ref`/`rad::RefCounted` patterns
  for shared framework resources.
- Reuse radcpp utilities and existing Vulkan/shader helpers before adding new abstractions.
- Preserve error propagation and diagnostics; do not silently ignore failures.
- Keep compiler flags and platform defines in CMake rather than per-file workarounds.

## Implementation

- Simplify as the code evolves: when a change makes existing logic redundant or more complex
  than it needs to be, simplify it, and merge logic that has become duplicated.
- Keep implementations natural and direct. When one turns complicated or contorted because
  of an unreasonable requirement, conflicting conditions, or missing information, stop and
  discuss it instead of working around it in code.

## Documentation

- Keep the root [README.md](README.md) focused on helping users get started quickly: cover the
  project's design philosophy, key features, build instructions, and basic usage. Leave out
  implementation details.
- Use Bash syntax by default for command-line examples to support cross-platform use.

## Build and validation

- Follow the [README build instructions](README.md#build).
- Build affected targets and run focused validation for behavior changes. Update the related
  tests and run the affected suites. Use CTest with `SD_BUILD_TESTS=ON` for SweetDream tests;
  bundled radcpp tests remain disabled.
- Use ShaderToy's `--validate` for JSON and shader compilation checks. It does not validate
  texture loading or GPU capabilities; use `--frames N` for bounded rendering smoke tests.
- **When running samples, test executables, or validation commands, use the
  runtime output directory as the working directory, not the repository root, to keep logs,
  temporary files, and other test outputs out of the source tree.**
  - **Multi-config**: **`build/bin/<Config>/`**, matching the built configuration.
  - **Single-config**: **`build/bin/`**.
  - For a custom build tree, use its corresponding runtime output directory.
- Use the copied runtime assets beside the executable; do not write generated outputs into
  `Source/` or `Samples/`.

## Test conventions

- Keep unit tests in `Tests/`, built into `SweetDreamUnitTests`; do not add another entry point.
  `Tests/TestMain.cpp` owns `main` and the global `TestEnvironment`; put process-wide setup,
  such as logging, there.
- Add a test only when it guards behavior that matters in practice and could realistically
  break, such as a failure leaving state unchanged. Do not test for the sake of testing: skip
  trivial forwarding, assertions that merely repeat the implementation, and cases that add
  volume without catching real defects.
- Prefer a few behavior-focused tests; merge overlapping cases instead of adding near-duplicates.
- Within a `TEST`, use brace-delimited blocks to group related scenarios, with a short comment
  explaining each group's intent.
- Use `TEST(Suite, Name)`: `Suite` names the tested type/unit and `Name` describes the behavior,
  e.g. `Scene.RejectedReparentKeepsTheOriginalHierarchyAndPose`. Keep `Suite.Name` unique.

## Commit messages

- Start the subject with the affected area, e.g. `Scene: add static scene data model`.
- List the main changes in the commit message body as an unordered list (`-` bullets).
