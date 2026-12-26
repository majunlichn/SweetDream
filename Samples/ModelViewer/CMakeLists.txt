find_package(boost_nowide CONFIG REQUIRED)

set(MODELVIEWER_SOURCES
    main.cpp
    ModelViewer.cpp
    ModelViewer.h
    CameraController.h
    CameraController.cpp
    PbrForward.vert
    PbrForward.frag
    DisplayEncode.vert
    DisplayEncode.frag
    PbrForwardRenderer.h
    PbrForwardRenderer.cpp
    PreparedModel.h
    PreparedModel.cpp
    SceneInspector.h
    SceneInspector.cpp
    TextureSlots.h
)
add_executable(ModelViewer ${MODELVIEWER_SOURCES})
source_group(
    TREE "${CMAKE_CURRENT_SOURCE_DIR}"
    FILES ${MODELVIEWER_SOURCES}
)
set_source_files_properties(main.cpp PROPERTIES COMPILE_DEFINITIONS SDL_MAIN_HANDLED)
set_source_files_properties(PbrForward.vert PbrForward.frag DisplayEncode.vert DisplayEncode.frag
    PROPERTIES HEADER_FILE_ONLY TRUE)
set(MODELVIEWER_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/Generated")
file(MAKE_DIRECTORY "${MODELVIEWER_GENERATED_DIR}")
foreach(NAME IN ITEMS PbrForward DisplayEncode)
    foreach(STAGE IN ITEMS Vert Frag)
        string(TOLOWER "${STAGE}" EXTENSION)
        set(SHADER "${CMAKE_CURRENT_SOURCE_DIR}/${NAME}.${EXTENSION}")
        set(OUTPUT "${MODELVIEWER_GENERATED_DIR}/${NAME}${STAGE}.inc")
        add_custom_command(
            OUTPUT "${OUTPUT}"
            COMMAND "$<TARGET_FILE:SweetDream::glslc>" --target-env=vulkan1.1 -O -mfmt=c "${SHADER}" -o "${OUTPUT}"
            DEPENDS "${SHADER}"
            COMMENT "Compiling ModelViewer ${NAME}.${EXTENSION}"
            VERBATIM
        )
        target_sources(ModelViewer PRIVATE "${OUTPUT}")
        source_group("Generated" FILES "${OUTPUT}")
    endforeach()
endforeach()
target_include_directories(ModelViewer PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(ModelViewer PRIVATE SweetDream::SweetDream Boost::nowide)
set_target_properties(ModelViewer PROPERTIES
    FOLDER Samples
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}"
)

if(WIN32)
    add_custom_command(TARGET ModelViewer POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<TARGET_FILE:SDL3::SDL3>"
            "$<TARGET_FILE_DIR:ModelViewer>"
        VERBATIM
    )
endif()
