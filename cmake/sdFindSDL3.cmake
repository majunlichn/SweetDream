function(sd_find_sdl3)
    if(TARGET SDL3::SDL3)
        return()
    endif()

    set(sdl3_version 3.4.14)
    if(NOT SDL3_DIR AND NOT "$ENV{SDL3_DIR}" STREQUAL "")
        set(SDL3_DIR "$ENV{SDL3_DIR}")
    endif()

    if(SDL3_DIR)
        find_package(SDL3 ${sdl3_version} CONFIG REQUIRED NO_DEFAULT_PATH)
        message(STATUS "Using SDL3 ${SDL3_VERSION}: ${SDL3_DIR}")
    else()
        message(STATUS "Building SDL3 ${sdl3_version} from source")
        include(FetchContent)
        set(FETCHCONTENT_TRY_FIND_PACKAGE_MODE NEVER)
        set(SDL_TEST_LIBRARY OFF)
        FetchContent_Declare(SDL3
            URL "https://www.libsdl.org/release/SDL3-${sdl3_version}.tar.gz"
            URL_HASH SHA256=30d4aa2b3037718142b32dffd4e72f917ebb6cc5227150e7bb9c45efb2153aeb
            TLS_VERIFY TRUE
            SYSTEM
        )
        FetchContent_MakeAvailable(SDL3)
    endif()

    if(NOT TARGET SDL3::SDL3)
        message(FATAL_ERROR "SDL3 did not provide the required SDL3::SDL3 target")
    endif()
endfunction()
