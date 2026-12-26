# Provides SDL3_mixer::SDL3_mixer, built against the SDL3 found by sd_find_sdl3().
function(sd_find_sdl3_mixer)
    if(TARGET SDL3_mixer::SDL3_mixer)
        return()
    endif()
    if(NOT TARGET SDL3::SDL3)
        message(FATAL_ERROR "SDL3_mixer requires SDL3; call sd_find_sdl3() first")
    endif()

    set(sdl3_mixer_version 3.2.6)
    if(NOT SDL3_mixer_DIR AND NOT "$ENV{SDL3_mixer_DIR}" STREQUAL "")
        set(SDL3_mixer_DIR "$ENV{SDL3_mixer_DIR}")
    endif()

    if(SDL3_mixer_DIR)
        find_package(SDL3_mixer ${sdl3_mixer_version} CONFIG REQUIRED NO_DEFAULT_PATH)
        message(STATUS "Using SDL3_mixer ${SDL3_mixer_VERSION}: ${SDL3_mixer_DIR}")
    elseif(WIN32 AND MSVC)
        message(STATUS "Using prebuilt SDL3_mixer ${sdl3_mixer_version}")
        include(FetchContent)
        FetchContent_Declare(SDL3_mixer
            URL "https://github.com/libsdl-org/SDL_mixer/releases/download/release-3.2.6/SDL3_mixer-devel-3.2.6-VC.zip"
            URL_HASH SHA256=d8cbb2326e21ef06659bf4966b5d5b10630680ffb2fe50ca87a92a4e1412fdb6
            TLS_VERIFY TRUE
            SOURCE_SUBDIR do-not-add
        )
        FetchContent_MakeAvailable(SDL3_mixer)
        find_package(SDL3_mixer ${sdl3_mixer_version} CONFIG REQUIRED
            PATHS "${sdl3_mixer_SOURCE_DIR}/cmake"
            NO_DEFAULT_PATH
        )
    else()
        message(STATUS "Building SDL3_mixer ${sdl3_mixer_version} from source")
        include(FetchContent)
        find_package(Git REQUIRED)
        set(FETCHCONTENT_TRY_FIND_PACKAGE_MODE NEVER)

        # SDL3_mixer links the SDL3 targets that sd_find_sdl3() provided, and must use the
        # same linkage as SDL3.
        if(TARGET SDL3::SDL3-shared)
            set(BUILD_SHARED_LIBS ON)
        else()
            set(BUILD_SHARED_LIBS OFF)
        endif()

        # Match the prebuilt Windows package: Opus, MOD, WavPack, and game music come from
        # the vendored codec submodules; FLAC, MP3, and Ogg Vorbis use the decoders bundled
        # in the SDL3_mixer sources. Codecs are linked into SDL3_mixer rather than loaded at
        # run time, so no separate codec libraries need to be found beside the executable.
        set(SDLMIXER_VENDORED ON)
        set(SDLMIXER_DEPS_SHARED OFF)
        set(SDLMIXER_FLAC_LIBFLAC OFF)
        set(SDLMIXER_MP3_MPG123 OFF)
        set(SDLMIXER_VORBIS_VORBISFILE OFF)
        set(SDLMIXER_VORBIS_TREMOR OFF)
        set(sdl3_mixer_submodules
            external/ogg
            external/opus
            external/opusfile
            external/libxmp
            external/wavpack
            external/libgme
        )

        # SDL3_mixer and its codecs declare cache options with generic names; keep them from
        # changing how the rest of the build is configured.
        set(leaked_cache_variables)
        foreach(cache_variable IN ITEMS BUILD_SHARED_LIBS CMAKE_POSITION_INDEPENDENT_CODE)
            if(NOT DEFINED CACHE{${cache_variable}})
                list(APPEND leaked_cache_variables ${cache_variable})
            endif()
        endforeach()

        # GIT_SHALLOW only applies to SDL3_mixer itself, so the submodules are fetched by the
        # patch step, which can limit their history as well.
        FetchContent_Declare(SDL3_mixer
            GIT_REPOSITORY "https://github.com/libsdl-org/SDL_mixer.git"
            GIT_TAG release-${sdl3_mixer_version}
            GIT_SHALLOW TRUE
            GIT_SUBMODULES ""
            PATCH_COMMAND "${GIT_EXECUTABLE}" submodule update --init --recursive --depth 1
                -- ${sdl3_mixer_submodules}
            SYSTEM
        )
        FetchContent_MakeAvailable(SDL3_mixer)

        if(ANDROID AND TARGET xmp_static)
            # libxmp links Android's log library only for its shared target.
            target_link_libraries(xmp_static PRIVATE log)
        endif()

        foreach(cache_variable IN LISTS leaked_cache_variables)
            unset(${cache_variable} CACHE)
        endforeach()
    endif()

    if(NOT TARGET SDL3_mixer::SDL3_mixer)
        message(FATAL_ERROR
            "SDL3_mixer did not provide the required SDL3_mixer::SDL3_mixer target")
    endif()

    # Prebuilt Windows packages keep the codec libraries SDL3_mixer loads at run time in an
    # "optional" directory beside SDL3_mixer.dll.
    set(optional_runtimes)
    if(WIN32)
        get_target_property(sdl3_mixer_target SDL3_mixer::SDL3_mixer ALIASED_TARGET)
        if(NOT sdl3_mixer_target)
            set(sdl3_mixer_target SDL3_mixer::SDL3_mixer)
        endif()
        get_target_property(sdl3_mixer_imported ${sdl3_mixer_target} IMPORTED)
        if(sdl3_mixer_imported)
            get_target_property(sdl3_mixer_location ${sdl3_mixer_target} IMPORTED_LOCATION)
            if(sdl3_mixer_location)
                cmake_path(GET sdl3_mixer_location PARENT_PATH sdl3_mixer_runtime_dir)
                file(GLOB optional_runtimes "${sdl3_mixer_runtime_dir}/optional/*.dll")
            endif()
        endif()
    endif()
    set_property(GLOBAL PROPERTY SD_SDL3_MIXER_OPTIONAL_RUNTIMES "${optional_runtimes}")
endfunction()

# Copies SDL3_mixer and its optional codec libraries beside a Windows executable.
function(sd_copy_sdl3_mixer_runtimes target)
    if(NOT WIN32 OR NOT TARGET SDL3_mixer::SDL3_mixer)
        return()
    endif()
    get_property(optional_runtimes GLOBAL PROPERTY SD_SDL3_MIXER_OPTIONAL_RUNTIMES)
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<TARGET_FILE:SDL3_mixer::SDL3_mixer>"
            ${optional_runtimes}
            "$<TARGET_FILE_DIR:${target}>"
        COMMENT "Copying ${target} SDL3_mixer runtimes"
        VERBATIM
    )
endfunction()
