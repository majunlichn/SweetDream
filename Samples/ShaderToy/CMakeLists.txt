set(SHADERTOY_SOURCES
    ShaderToy.cpp
    ShaderToyConfig.h
    ShaderToyConfig.cpp
    ShaderToyRenderer.h
    ShaderToyRenderer.cpp
    ShaderToyTexture.h
    ShaderToyTexture.cpp
    download_resources.py
    ShaderToy.vert
    ShaderToy.frag
)
add_executable(ShaderToy ${SHADERTOY_SOURCES})
source_group(
    TREE "${CMAKE_CURRENT_SOURCE_DIR}"
    FILES ${SHADERTOY_SOURCES}
)
set_source_files_properties(ShaderToy.vert ShaderToy.frag
    PROPERTIES HEADER_FILE_ONLY TRUE)
target_link_libraries(ShaderToy PRIVATE SweetDream::SweetDream)
set_target_properties(ShaderToy PROPERTIES
    FOLDER Samples
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}"
)

set(SHADERTOY_ASSET_SOURCES
    Shaders/MipmapTest/MipmapTest-1x1.json
    Shaders/MipmapTest/MipmapTest-1x115.json
    Shaders/MipmapTest/MipmapTest-133x73.json
    Shaders/MipmapTest/MipmapTest-255x257.json
    Shaders/MipmapTest/MipmapTest-256x128.json
    Shaders/MipmapTest/MipmapTest-257x1.json
    Shaders/MipmapTest/MipmapTest-BufferA.glsl
    Shaders/MipmapTest/MipmapTest.glsl
)
source_group(
    TREE "${CMAKE_CURRENT_SOURCE_DIR}/Shaders"
    FILES ${SHADERTOY_ASSET_SOURCES}
)
add_custom_target(ShaderToyAssets
    COMMAND ${CMAKE_COMMAND} -E make_directory
        "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/ShaderToy"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/download_resources.py"
        "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/ShaderToy"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/ShaderToy.vert"
        "${CMAKE_CURRENT_SOURCE_DIR}/ShaderToy.frag"
        "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/ShaderToy"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/Shaders"
        "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/ShaderToy/Shaders"
    COMMENT "Copying ShaderToy shaders and JSON configurations"
    SOURCES ${SHADERTOY_ASSET_SOURCES}
)
set_target_properties(ShaderToyAssets PROPERTIES FOLDER Samples)
add_dependencies(ShaderToy ShaderToyAssets)

if(WIN32)
    add_custom_command(TARGET ShaderToy POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<TARGET_FILE:shaderc::shaderc>"
            "$<TARGET_FILE_DIR:ShaderToy>"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<TARGET_FILE:spirv-tools::spirv-tools>"
            "$<TARGET_FILE_DIR:ShaderToy>"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<TARGET_FILE:SDL3::SDL3>"
            "$<TARGET_FILE_DIR:ShaderToy>"
    )
endif()
