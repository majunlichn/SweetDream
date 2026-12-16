cmake_minimum_required(VERSION 3.25)

# Setup vcpkg toolchain file automatically.
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE AND DEFINED ENV{VCPKG_ROOT})
    set(CMAKE_TOOLCHAIN_FILE "$ENV{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake"
        CACHE FILEPATH "vcpkg toolchain file" FORCE)
endif()
if(DEFINED CMAKE_TOOLCHAIN_FILE)
    cmake_path(NORMAL_PATH CMAKE_TOOLCHAIN_FILE)
endif()
message(STATUS "CMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}")

project(SweetDream VERSION 0.0.0 LANGUAGES CXX)

set(SD_PROJECT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}")
file(TO_CMAKE_PATH "$ENV{VULKAN_SDK}" SD_VULKAN_SDK_ROOT)

option(SD_BUILD_SAMPLES "Build SweetDream samples" ON)
option(SD_BUILD_GUI "Build SweetDream GUI support using SDL3" ON)
option(SD_BUILD_MEDIA "Build SweetDream media support using SDL3 and SDL3_mixer" ON)
option(SD_BUILD_TESTS "Build SweetDream unit tests" OFF)
set(SD_LLAMA_CPP_SOURCE_DIR "" CACHE PATH "Path to the llama.cpp source directory")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

get_property(IS_MULTICONFIG_GENERATOR GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)

if(IS_MULTICONFIG_GENERATOR)
    set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib/$<CONFIG>")
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib/$<CONFIG>")
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<CONFIG>")
else()
    set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
endif()

set(SWEETDREAM_SOURCES
    Source/SweetDream/Core/Common/String.h
    Source/SweetDream/Core/IO/Logging.h
    Source/SweetDream/Core/IO/Logging.cpp
    Source/SweetDream/GPU/Vulkan/VulkanCommon.h
    Source/SweetDream/GPU/Vulkan/VulkanCommon.cpp
    Source/SweetDream/GPU/Vulkan/VulkanInstance.h
    Source/SweetDream/GPU/Vulkan/VulkanInstance.cpp
    Source/SweetDream/GPU/Vulkan/VulkanSurface.h
    Source/SweetDream/GPU/Vulkan/VulkanSurface.cpp
    Source/SweetDream/GPU/Vulkan/VulkanSwapchain.h
    Source/SweetDream/GPU/Vulkan/VulkanSwapchain.cpp
    Source/SweetDream/GPU/Vulkan/VulkanDevice.h
    Source/SweetDream/GPU/Vulkan/VulkanDevice.cpp
    Source/SweetDream/GPU/Vulkan/VulkanQueue.h
    Source/SweetDream/GPU/Vulkan/VulkanQueue.cpp
    Source/SweetDream/GPU/Vulkan/VulkanBuffer.h
    Source/SweetDream/GPU/Vulkan/VulkanBuffer.cpp
    Source/SweetDream/GPU/Vulkan/VulkanImage.h
    Source/SweetDream/GPU/Vulkan/VulkanImage.cpp
    Source/SweetDream/GPU/Vulkan/VulkanImageReadback.h
    Source/SweetDream/GPU/Vulkan/VulkanImageReadback.cpp
    Source/SweetDream/GPU/Vulkan/VulkanMipmap.h
    Source/SweetDream/GPU/Vulkan/VulkanMipmap.cpp
    Source/SweetDream/GPU/Vulkan/Shaders/Mipmap.comp
    Source/SweetDream/GPU/Vulkan/VulkanSampler.h
    Source/SweetDream/GPU/Vulkan/VulkanSampler.cpp
    Source/SweetDream/GPU/Vulkan/VulkanCommand.h
    Source/SweetDream/GPU/Vulkan/VulkanCommand.cpp
    Source/SweetDream/GPU/Vulkan/VulkanUploader.h
    Source/SweetDream/GPU/Vulkan/VulkanUploader.cpp
    Source/SweetDream/GPU/Vulkan/VulkanFence.h
    Source/SweetDream/GPU/Vulkan/VulkanFence.cpp
    Source/SweetDream/GPU/Vulkan/VulkanSemaphore.h
    Source/SweetDream/GPU/Vulkan/VulkanSemaphore.cpp
    Source/SweetDream/GPU/Vulkan/VulkanEvent.h
    Source/SweetDream/GPU/Vulkan/VulkanEvent.cpp
    Source/SweetDream/GPU/Vulkan/VulkanQuery.h
    Source/SweetDream/GPU/Vulkan/VulkanQuery.cpp
    Source/SweetDream/GPU/Vulkan/VulkanRenderPass.h
    Source/SweetDream/GPU/Vulkan/VulkanRenderPass.cpp
    Source/SweetDream/GPU/Vulkan/VulkanFramebuffer.h
    Source/SweetDream/GPU/Vulkan/VulkanFramebuffer.cpp
    Source/SweetDream/GPU/Vulkan/VulkanPipeline.h
    Source/SweetDream/GPU/Vulkan/VulkanPipeline.cpp
    Source/SweetDream/GPU/Vulkan/VulkanDescriptor.h
    Source/SweetDream/GPU/Vulkan/VulkanDescriptor.cpp
    Source/SweetDream/Scene/Camera.h
    Source/SweetDream/Scene/Camera.cpp
    Source/SweetDream/Scene/Light.h
    Source/SweetDream/Scene/Material.h
    Source/SweetDream/Scene/Mesh.h
    Source/SweetDream/Scene/Mesh.cpp
    Source/SweetDream/Scene/Scene.h
    Source/SweetDream/Scene/Scene.cpp
    Source/SweetDream/Scene/Import/SceneImporter.h
    Source/SweetDream/Scene/Import/SceneImporter.cpp
    Source/SweetDream/Shader/GLSLCompiler.h
    Source/SweetDream/Shader/GLSLCompiler.cpp
    Source/SweetDream/Shader/SpvContext.h
    Source/SweetDream/Shader/SpvContext.cpp
)

set(RAD_BUILD_TESTS OFF CACHE BOOL "Build radcpp tests" FORCE)
set(RAD_ENABLE_INSTALL OFF CACHE BOOL "Enable radcpp installation rules" FORCE)
add_subdirectory(ThirdParty/radcpp)
set_target_properties(rad PROPERTIES FOLDER ThirdParty)

add_library(SweetDream STATIC)
add_library(SweetDream::SweetDream ALIAS SweetDream)

target_sources(SweetDream PRIVATE ${SWEETDREAM_SOURCES})
source_group(
    TREE "${CMAKE_CURRENT_SOURCE_DIR}/Source/SweetDream"
    FILES ${SWEETDREAM_SOURCES}
)

find_package(Vulkan REQUIRED COMPONENTS glslc)
set(SD_MIPMAP_SHADER "${SD_PROJECT_ROOT}/Source/SweetDream/GPU/Vulkan/Shaders/Mipmap.comp")
set(SD_NVPRO_PYRAMID_DIR "${SD_PROJECT_ROOT}/ThirdParty/nvpro_pyramid")
# Generated files mirror the layout of Source and are included as "Generated/SweetDream/...".
set(SD_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/Generated")
set(SD_MIPMAP_GENERATED_DIR "${SD_GENERATED_DIR}/SweetDream/GPU/Vulkan/Shaders")
file(MAKE_DIRECTORY "${SD_MIPMAP_GENERATED_DIR}")
set_source_files_properties("${SD_MIPMAP_SHADER}" PROPERTIES HEADER_FILE_ONLY TRUE)
foreach(FORMAT IN ITEMS RGBA8 RGBA32F)
    if(FORMAT STREQUAL "RGBA8")
        set(IS_RGBA8 1)
    else()
        set(IS_RGBA8 0)
    endif()
    foreach(MODE IN ITEMS General Fast)
        if(MODE STREQUAL "Fast")
            set(IS_FAST 1)
        else()
            set(IS_FAST 0)
        endif()
        set(OUTPUT "${SD_MIPMAP_GENERATED_DIR}/VulkanMipmap${MODE}${FORMAT}.inc")
        add_custom_command(
            OUTPUT "${OUTPUT}"
            COMMAND Vulkan::glslc --target-env=vulkan1.1 -O -mfmt=c
                "-DSD_MIPMAP_RGBA8=${IS_RGBA8}" "-DSD_MIPMAP_FAST=${IS_FAST}"
                "-I${SD_NVPRO_PYRAMID_DIR}" "${SD_MIPMAP_SHADER}" -o "${OUTPUT}"
            DEPENDS "${SD_MIPMAP_SHADER}" "${SD_NVPRO_PYRAMID_DIR}/nvpro_pyramid.glsl"
            COMMENT "Compiling VulkanMipmap ${MODE} ${FORMAT} shader"
            VERBATIM
        )
        target_sources(SweetDream PRIVATE "${OUTPUT}")
        source_group(
            TREE "${SD_GENERATED_DIR}/SweetDream"
            PREFIX "Generated"
            FILES "${OUTPUT}"
        )
    endforeach()
endforeach()
target_include_directories(SweetDream PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")

find_library(SHADERC_SHARED_LIBRARY
    NAMES shaderc_shared
    HINTS "${SD_VULKAN_SDK_ROOT}/Lib" "${SD_VULKAN_SDK_ROOT}/lib"
    REQUIRED
)
add_library(shaderc::shaderc SHARED IMPORTED)

if(WIN32)
    find_file(SHADERC_SHARED_RUNTIME
        NAMES shaderc_shared.dll
        HINTS "${SD_VULKAN_SDK_ROOT}/Bin" "${SD_VULKAN_SDK_ROOT}/bin"
        REQUIRED
    )
    set_target_properties(shaderc::shaderc PROPERTIES
        IMPORTED_IMPLIB "${SHADERC_SHARED_LIBRARY}"
        IMPORTED_LOCATION "${SHADERC_SHARED_RUNTIME}"
    )
else()
    set_target_properties(shaderc::shaderc PROPERTIES
        IMPORTED_LOCATION "${SHADERC_SHARED_LIBRARY}"
    )
endif()
find_path(SPIRV_TOOLS_INCLUDE_DIR
    NAMES spirv-tools/libspirv.h
    HINTS "${SD_VULKAN_SDK_ROOT}/Include" "${SD_VULKAN_SDK_ROOT}/include"
    REQUIRED
)
find_library(SPIRV_TOOLS_SHARED_LIBRARY
    NAMES SPIRV-Tools-shared
    HINTS "${SD_VULKAN_SDK_ROOT}/Lib" "${SD_VULKAN_SDK_ROOT}/lib"
    REQUIRED
)
add_library(spirv-tools::spirv-tools SHARED IMPORTED)
set_target_properties(spirv-tools::spirv-tools PROPERTIES
    INTERFACE_COMPILE_DEFINITIONS SPIRV_TOOLS_SHAREDLIB
    INTERFACE_INCLUDE_DIRECTORIES "${SPIRV_TOOLS_INCLUDE_DIR}"
)
if(WIN32)
    find_file(SPIRV_TOOLS_SHARED_RUNTIME
        NAMES SPIRV-Tools-shared.dll
        HINTS "${SD_VULKAN_SDK_ROOT}/Bin" "${SD_VULKAN_SDK_ROOT}/bin"
        REQUIRED
    )
    set_target_properties(spirv-tools::spirv-tools PROPERTIES
        IMPORTED_IMPLIB "${SPIRV_TOOLS_SHARED_LIBRARY}"
        IMPORTED_LOCATION "${SPIRV_TOOLS_SHARED_RUNTIME}"
    )
else()
    set_target_properties(spirv-tools::spirv-tools PROPERTIES
        IMPORTED_LOCATION "${SPIRV_TOOLS_SHARED_LIBRARY}"
    )
endif()
find_package(VulkanMemoryAllocator CONFIG REQUIRED)
find_package(assimp CONFIG REQUIRED)

target_include_directories(SweetDream
    PUBLIC
        "${SD_PROJECT_ROOT}/Source"
)

target_link_libraries(SweetDream
    PUBLIC Vulkan::Vulkan
    PUBLIC GPUOpen::VulkanMemoryAllocator
    PUBLIC rad::rad
    PUBLIC shaderc::shaderc
    PUBLIC spirv-tools::spirv-tools
    PRIVATE assimp::assimp
)

if(SD_LLAMA_CPP_SOURCE_DIR)
    if(NOT EXISTS "${SD_LLAMA_CPP_SOURCE_DIR}/CMakeLists.txt" OR
       NOT EXISTS "${SD_LLAMA_CPP_SOURCE_DIR}/ggml/include/ggml.h")
        message(FATAL_ERROR
            "SD_LLAMA_CPP_SOURCE_DIR must point to a complete llama.cpp source directory: "
            "${SD_LLAMA_CPP_SOURCE_DIR}"
        )
    endif()

    add_subdirectory("${SD_LLAMA_CPP_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/ThirdParty/llama.cpp" EXCLUDE_FROM_ALL)
    if(NOT TARGET ggml)
        message(FATAL_ERROR "llama.cpp did not provide the required ggml target")
    endif()

    function(sd_group_ggml_targets directory)
        get_property(targets DIRECTORY "${directory}" PROPERTY BUILDSYSTEM_TARGETS)
        foreach(target IN LISTS targets)
            if(target MATCHES "^ggml")
                set_target_properties(${target} PROPERTIES FOLDER ThirdParty)
            endif()
        endforeach()
        get_property(subdirectories DIRECTORY "${directory}" PROPERTY SUBDIRECTORIES)
        foreach(subdirectory IN LISTS subdirectories)
            sd_group_ggml_targets("${subdirectory}")
        endforeach()
    endfunction()
    sd_group_ggml_targets("${SD_LLAMA_CPP_SOURCE_DIR}")

    set(SWEETDREAM_AI_SOURCES
        Source/SweetDream/AI/GGMLBackend.h
        Source/SweetDream/AI/GGMLBackend.cpp
        Source/SweetDream/AI/GGMLBuffer.h
        Source/SweetDream/AI/GGMLBuffer.cpp
        Source/SweetDream/AI/GGMLCommon.h
        Source/SweetDream/AI/GGMLCommon.cpp
        Source/SweetDream/AI/GGMLContext.h
        Source/SweetDream/AI/GGMLContext.cpp
        Source/SweetDream/AI/GGMLDevice.h
        Source/SweetDream/AI/GGMLDevice.cpp
        Source/SweetDream/AI/GGMLGraph.h
        Source/SweetDream/AI/GGMLGraph.cpp
        Source/SweetDream/AI/GGMLTensor.h
        Source/SweetDream/AI/GGMLTensor.cpp
    )
    target_sources(SweetDream PRIVATE ${SWEETDREAM_AI_SOURCES})
    source_group(
        TREE "${CMAKE_CURRENT_SOURCE_DIR}/Source/SweetDream"
        FILES ${SWEETDREAM_AI_SOURCES}
    )
    target_link_libraries(SweetDream PUBLIC ggml)
endif()

if(SD_BUILD_GUI)
    set(IMGUI_SOURCES
        ThirdParty/imgui/imgui.cpp
        ThirdParty/imgui/imgui_draw.cpp
        ThirdParty/imgui/imgui_tables.cpp
        ThirdParty/imgui/imgui_widgets.cpp
        ThirdParty/imgui/backends/imgui_impl_sdl3.cpp
        ThirdParty/imgui/backends/imgui_impl_vulkan.cpp
    )
    set(IMPLOT_SOURCES
        ThirdParty/implot/implot.cpp
        ThirdParty/implot/implot_items.cpp
    )

    # Check the GUI submodules before downloading SDL3.
    set(SD_GUI_DEPENDENCIES_FOUND ON)
    foreach(IMGUI_SOURCE IN LISTS IMGUI_SOURCES)
        if(NOT EXISTS "${SD_PROJECT_ROOT}/${IMGUI_SOURCE}")
            set(SD_GUI_DEPENDENCIES_FOUND OFF)
        endif()
    endforeach()
    foreach(IMPLOT_SOURCE IN LISTS IMPLOT_SOURCES)
        if(NOT EXISTS "${SD_PROJECT_ROOT}/${IMPLOT_SOURCE}")
            set(SD_GUI_DEPENDENCIES_FOUND OFF)
        endif()
    endforeach()

    if(NOT SD_GUI_DEPENDENCIES_FOUND)
        message(WARNING
            "SD_BUILD_GUI is enabled, but Dear ImGui or ImPlot was not found; "
            "GUI support will be disabled for this configuration."
        )
        set(SD_BUILD_GUI OFF)
    endif()
endif()

# Platform owns the SDL3 lifecycle shared by Gui and Media.
if(SD_BUILD_GUI OR SD_BUILD_MEDIA)
    include(cmake/sdFindSDL3.cmake)
    sd_find_sdl3()

    set(SWEETDREAM_PLATFORM_SOURCES
        Source/SweetDream/Platform/EventHandler.h
        Source/SweetDream/Platform/EventHandler.cpp
        Source/SweetDream/Platform/Application.h
        Source/SweetDream/Platform/Application.cpp
    )
    target_sources(SweetDream PRIVATE ${SWEETDREAM_PLATFORM_SOURCES})
    source_group(
        TREE "${CMAKE_CURRENT_SOURCE_DIR}/Source/SweetDream"
        FILES ${SWEETDREAM_PLATFORM_SOURCES}
    )
    target_link_libraries(SweetDream PUBLIC SDL3::SDL3)
endif()

if(SD_BUILD_GUI)
    source_group(
        TREE "${SD_PROJECT_ROOT}/ThirdParty/imgui"
        FILES ${IMGUI_SOURCES}
    )
    add_library(imgui STATIC EXCLUDE_FROM_ALL ${IMGUI_SOURCES})
    add_library(imgui::imgui ALIAS imgui)
    target_include_directories(imgui SYSTEM
        PUBLIC
            "${SD_PROJECT_ROOT}/Source"
            "${SD_PROJECT_ROOT}/ThirdParty/imgui"
            "${SD_PROJECT_ROOT}/ThirdParty/imgui/backends"
    )
    target_compile_definitions(imgui PUBLIC
        IMGUI_USER_CONFIG=\"SweetDream/Gui/ImGuiConfig.h\"
    )
    target_link_libraries(imgui
        PUBLIC Vulkan::Vulkan
        PUBLIC SDL3::SDL3
    )
    set_target_properties(imgui PROPERTIES FOLDER ThirdParty)

    source_group(
        TREE "${SD_PROJECT_ROOT}/ThirdParty/implot"
        FILES ${IMPLOT_SOURCES}
    )
    add_library(implot STATIC EXCLUDE_FROM_ALL ${IMPLOT_SOURCES})
    add_library(implot::implot ALIAS implot)
    target_include_directories(implot SYSTEM
        PUBLIC "${SD_PROJECT_ROOT}/ThirdParty/implot"
    )
    target_link_libraries(implot PUBLIC imgui::imgui)
    set_target_properties(implot PROPERTIES FOLDER ThirdParty)

    set(SWEETDREAM_GUI_SOURCES
        Source/SweetDream/Gui/ImGuiConfig.h
        Source/SweetDream/Gui/Window.h
        Source/SweetDream/Gui/Window.cpp
        Source/SweetDream/Gui/VulkanWindow.h
        Source/SweetDream/Gui/VulkanWindow.cpp
        Source/SweetDream/Gui/VulkanGuiContext.h
        Source/SweetDream/Gui/VulkanGuiContext.cpp
        Source/SweetDream/Gui/GuiStyle.h
        Source/SweetDream/Gui/GuiStyle.cpp
        Source/SweetDream/Gui/Font.h
        Source/SweetDream/Gui/Font.cpp
        Source/SweetDream/Gui/SystemFonts.h
        Source/SweetDream/Gui/SystemFonts.cpp
        Source/SweetDream/Gui/ImGuiLinearOutput.frag
    )
    set(IMGUI_LINEAR_OUTPUT_SHADER "${CMAKE_CURRENT_SOURCE_DIR}/Source/SweetDream/Gui/ImGuiLinearOutput.frag")
    set(IMGUI_LINEAR_OUTPUT_SPIRV "${SD_GENERATED_DIR}/SweetDream/Gui/ImGuiLinearOutput.inc")
    file(MAKE_DIRECTORY "${SD_GENERATED_DIR}/SweetDream/Gui")
    set_source_files_properties("${IMGUI_LINEAR_OUTPUT_SHADER}" PROPERTIES HEADER_FILE_ONLY TRUE)
    add_custom_command(
        OUTPUT "${IMGUI_LINEAR_OUTPUT_SPIRV}"
        COMMAND Vulkan::glslc --target-env=vulkan1.1 -O -mfmt=c "${IMGUI_LINEAR_OUTPUT_SHADER}" -o "${IMGUI_LINEAR_OUTPUT_SPIRV}"
        DEPENDS "${IMGUI_LINEAR_OUTPUT_SHADER}"
        COMMENT "Compiling ImGui shader for sRGB targets"
        VERBATIM
    )
    target_sources(SweetDream PRIVATE
        ${SWEETDREAM_GUI_SOURCES}
        "${IMGUI_LINEAR_OUTPUT_SPIRV}"
    )
    source_group(
        TREE "${CMAKE_CURRENT_SOURCE_DIR}/Source/SweetDream"
        FILES ${SWEETDREAM_GUI_SOURCES}
    )
    source_group(
        TREE "${SD_GENERATED_DIR}/SweetDream"
        PREFIX "Generated"
        FILES "${IMGUI_LINEAR_OUTPUT_SPIRV}"
    )

    target_link_libraries(SweetDream
        PUBLIC imgui::imgui
        PUBLIC implot::implot
    )
    target_compile_definitions(SweetDream PUBLIC SD_BUILD_GUI=1)
endif()

if(SD_BUILD_MEDIA)
    include(cmake/sdFindSDL3_mixer.cmake)
    sd_find_sdl3_mixer()

    set(SWEETDREAM_MEDIA_SOURCES
        Source/SweetDream/Media/AudioSubsystem.h
        Source/SweetDream/Media/AudioSubsystem.cpp
        Source/SweetDream/Media/AudioBuffer.h
        Source/SweetDream/Media/AudioBuffer.cpp
        Source/SweetDream/Media/AudioStream.h
        Source/SweetDream/Media/AudioStream.cpp
        Source/SweetDream/Media/AudioMixer.h
        Source/SweetDream/Media/AudioMixer.cpp
        Source/SweetDream/Media/AudioData.h
        Source/SweetDream/Media/AudioData.cpp
        Source/SweetDream/Media/AudioTrack.h
        Source/SweetDream/Media/AudioTrack.cpp
        Source/SweetDream/Media/AudioGroup.h
        Source/SweetDream/Media/AudioGroup.cpp
        Source/SweetDream/Media/AudioDecoder.h
        Source/SweetDream/Media/AudioDecoder.cpp
        Source/SweetDream/Media/AudioMetadata.h
        Source/SweetDream/Media/AudioMetadata.cpp
        Source/SweetDream/Media/CameraSubsystem.h
        Source/SweetDream/Media/CameraSubsystem.cpp
        Source/SweetDream/Media/CameraDevice.h
        Source/SweetDream/Media/CameraDevice.cpp
    )
    target_sources(SweetDream PRIVATE ${SWEETDREAM_MEDIA_SOURCES})
    source_group(
        TREE "${CMAKE_CURRENT_SOURCE_DIR}/Source/SweetDream"
        FILES ${SWEETDREAM_MEDIA_SOURCES}
    )
    target_link_libraries(SweetDream PUBLIC SDL3_mixer::SDL3_mixer)
    target_compile_definitions(SweetDream PUBLIC SD_BUILD_MEDIA=1)
endif()

if(WIN32)
    target_compile_definitions(SweetDream
        PUBLIC NOMINMAX=1
        PUBLIC WIN32_LEAN_AND_MEAN=1
    )
    target_compile_options(SweetDream
        PUBLIC "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>"
        PUBLIC "$<$<CXX_COMPILER_ID:MSVC>:/Zc:preprocessor>"
        PUBLIC "$<$<CXX_COMPILER_ID:MSVC>:/permissive->"
        PUBLIC "$<$<CXX_COMPILER_ID:MSVC>:/MP>"
    )
endif()

if(SD_BUILD_SAMPLES AND SD_BUILD_GUI)
    add_subdirectory(Samples/ShaderToy)
    add_subdirectory(Samples/ModelViewer)

    set(HELLOTRIANGLE_SOURCES
        Samples/HelloTriangle/HelloTriangle.cpp
        Samples/HelloTriangle/MainWindow.h
        Samples/HelloTriangle/MainWindow.cpp
    )
    set(HELLOTRIANGLE_THIRDPARTY_SOURCES
        ThirdParty/imgui/imgui_demo.cpp
        ThirdParty/implot/implot_demo.cpp
    )
    add_executable(HelloTriangle
        ${HELLOTRIANGLE_SOURCES}
        ${HELLOTRIANGLE_THIRDPARTY_SOURCES}
    )
    source_group(
        TREE "${CMAKE_CURRENT_SOURCE_DIR}/Samples/HelloTriangle"
        FILES ${HELLOTRIANGLE_SOURCES}
    )
    source_group("ThirdParty" FILES ${HELLOTRIANGLE_THIRDPARTY_SOURCES})
    target_link_libraries(HelloTriangle
        PRIVATE SweetDream::SweetDream
    )
    set_target_properties(HelloTriangle PROPERTIES
        FOLDER Samples
        VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}"
    )
    if(WIN32)
        add_custom_command(TARGET HelloTriangle POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "$<TARGET_FILE:shaderc::shaderc>"
                "$<TARGET_FILE_DIR:HelloTriangle>"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "$<TARGET_FILE:spirv-tools::spirv-tools>"
                "$<TARGET_FILE_DIR:HelloTriangle>"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "$<TARGET_FILE:SDL3::SDL3>"
                "$<TARGET_FILE_DIR:HelloTriangle>"
            COMMENT "Copying HelloTriangle shared runtimes"
        )
    endif()
endif()

if(SD_BUILD_TESTS)
    enable_testing()
    find_package(GTest CONFIG REQUIRED)
    set(SWEETDREAM_TEST_SOURCES
        Tests/TestMain.cpp
        Tests/SceneTests.cpp
    )
    add_executable(SweetDreamUnitTests)
    if(TARGET ModelViewer)
        list(APPEND SWEETDREAM_TEST_SOURCES Tests/CameraControllerTests.cpp)
        target_sources(SweetDreamUnitTests PRIVATE
            Samples/ModelViewer/CameraController.cpp
        )
        source_group("Samples\\ModelViewer" FILES Samples/ModelViewer/CameraController.cpp)
        target_include_directories(SweetDreamUnitTests PRIVATE Samples/ModelViewer)
    endif()
    if(SD_BUILD_GUI)
        list(APPEND SWEETDREAM_TEST_SOURCES Tests/FontTests.cpp Tests/GuiStyleTests.cpp)
    endif()
    if(SD_BUILD_MEDIA)
        list(APPEND SWEETDREAM_TEST_SOURCES Tests/AudioTests.cpp Tests/CameraTests.cpp)
    endif()
    if(SD_LLAMA_CPP_SOURCE_DIR)
        list(APPEND SWEETDREAM_TEST_SOURCES Tests/GGMLTests.cpp)
    endif()
    target_sources(SweetDreamUnitTests PRIVATE ${SWEETDREAM_TEST_SOURCES})
    source_group(
        TREE "${CMAKE_CURRENT_SOURCE_DIR}/Tests"
        FILES ${SWEETDREAM_TEST_SOURCES}
    )
    if(WIN32 AND TARGET SDL3::SDL3)
        add_custom_command(TARGET SweetDreamUnitTests POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "$<TARGET_FILE:SDL3::SDL3>"
                "$<TARGET_FILE_DIR:SweetDreamUnitTests>"
            COMMENT "Copying SweetDreamUnitTests shared runtimes"
        )
    endif()
    if(SD_BUILD_MEDIA)
        sd_copy_sdl3_mixer_runtimes(SweetDreamUnitTests)
    endif()
    target_link_libraries(SweetDreamUnitTests PRIVATE SweetDream::SweetDream GTest::gtest)
    add_test(NAME SweetDream.UnitTests COMMAND SweetDreamUnitTests
        WORKING_DIRECTORY "$<TARGET_FILE_DIR:SweetDreamUnitTests>")
endif()

set_property(GLOBAL PROPERTY USE_FOLDERS ON)
