function(sd_find_vulkan)
    find_package(VulkanHeaders CONFIG REQUIRED)
    find_package(VulkanMemoryAllocator CONFIG REQUIRED)
    find_package(unofficial-shaderc CONFIG REQUIRED)
    find_package(SPIRV-Tools CONFIG REQUIRED)

    set(GLSLC_EXECUTABLE "" CACHE FILEPATH "Path to a host-runnable glslc executable")
    if(GLSLC_EXECUTABLE)
        set(glslc_executable "${GLSLC_EXECUTABLE}")
    else()
        find_program(glslc_executable NAMES glslc
            PATHS ENV PATH
            NO_DEFAULT_PATH
            NO_CMAKE_FIND_ROOT_PATH
            NO_CACHE
        )
    endif()
    if(NOT glslc_executable)
        message(FATAL_ERROR
            "glslc was not found; add it to PATH or set GLSLC_EXECUTABLE")
    endif()
    execute_process(
        COMMAND "${glslc_executable}" --version
        RESULT_VARIABLE glslc_result
        OUTPUT_QUIET
        ERROR_VARIABLE glslc_error
    )
    if(NOT glslc_result STREQUAL "0")
        message(FATAL_ERROR
            "Cannot run glslc '${glslc_executable}': ${glslc_result} ${glslc_error}")
    endif()
    message(STATUS "Using glslc: ${glslc_executable}")
    set(Vulkan_GLSLC_EXECUTABLE "${glslc_executable}" PARENT_SCOPE)

    add_executable(SweetDream::glslc IMPORTED GLOBAL)
    set_target_properties(SweetDream::glslc PROPERTIES
        IMPORTED_LOCATION "${glslc_executable}"
    )
endfunction()
