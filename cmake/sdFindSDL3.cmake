function(sd_find_sdl3)
    if(TARGET SDL3::SDL3)
        return()
    endif()

    set(sdl3_version 3.4.22)
    if(NOT SDL3_DIR AND NOT "$ENV{SDL3_DIR}" STREQUAL "")
        set(SDL3_DIR "$ENV{SDL3_DIR}")
    endif()

    if(SDL3_DIR)
        find_package(SDL3 ${sdl3_version} CONFIG REQUIRED NO_DEFAULT_PATH)
        message(STATUS "Using SDL3 ${SDL3_VERSION}: ${SDL3_DIR}")
    elseif(ANDROID)
        find_package(SDL3 CONFIG REQUIRED)
        message(STATUS "Using SDL3 ${SDL3_VERSION} from the Android Prefab package")
    elseif(WIN32 AND MSVC)
        message(STATUS "Using prebuilt SDL3 ${sdl3_version}")
        include(FetchContent)
        FetchContent_Declare(SDL3
            URL "https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-devel-3.4.22-VC.zip"
            URL_HASH SHA256=8e2abf2c6a0d91593b1cc9af6da5368f916da7fc8defae1bb1921247ba30954b
            TLS_VERIFY TRUE
            SOURCE_SUBDIR do-not-add
        )
        FetchContent_MakeAvailable(SDL3)
        find_package(SDL3 ${sdl3_version} CONFIG REQUIRED
            PATHS "${sdl3_SOURCE_DIR}/cmake"
            NO_DEFAULT_PATH
        )
    else()
        message(STATUS "Building SDL3 ${sdl3_version} from source")
        include(FetchContent)
        set(FETCHCONTENT_TRY_FIND_PACKAGE_MODE NEVER)
        set(SDL_TEST_LIBRARY OFF)
        FetchContent_Declare(SDL3
            URL "https://www.libsdl.org/release/SDL3-${sdl3_version}.tar.gz"
            URL_HASH SHA256=60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427
            TLS_VERIFY TRUE
            SYSTEM
        )
        FetchContent_MakeAvailable(SDL3)
    endif()

    if(NOT TARGET SDL3::SDL3)
        message(FATAL_ERROR "SDL3 did not provide the required SDL3::SDL3 target")
    endif()
endfunction()
