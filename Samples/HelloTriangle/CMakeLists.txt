set(HELLOTRIANGLE_SOURCES
    HelloTriangle.cpp
    MainWindow.h
    MainWindow.cpp
)
set(HELLOTRIANGLE_THIRDPARTY_SOURCES
    "${SD_PROJECT_ROOT}/ThirdParty/imgui/imgui_demo.cpp"
    "${SD_PROJECT_ROOT}/ThirdParty/implot/implot_demo.cpp"
)

if(ANDROID)
    add_library(HelloTriangle SHARED
        ${HELLOTRIANGLE_SOURCES}
        ${HELLOTRIANGLE_THIRDPARTY_SOURCES}
    )
    set_target_properties(HelloTriangle PROPERTIES OUTPUT_NAME main)
else()
    add_executable(HelloTriangle
        ${HELLOTRIANGLE_SOURCES}
        ${HELLOTRIANGLE_THIRDPARTY_SOURCES}
    )
endif()

source_group(
    TREE "${CMAKE_CURRENT_SOURCE_DIR}"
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
            "$<TARGET_FILE:SDL3::SDL3>"
            "$<TARGET_FILE_DIR:HelloTriangle>"
        COMMENT "Copying HelloTriangle shared runtimes"
    )
endif()
