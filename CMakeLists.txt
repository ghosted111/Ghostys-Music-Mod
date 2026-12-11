cmake_minimum_required(VERSION 3.20)

file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" GMM_VERSION_RAW)
string(STRIP "${GMM_VERSION_RAW}" GMM_VERSION)
string(REGEX MATCH "^[0-9]+\\.[0-9]+\\.[0-9]+" GMM_VERSION_NUMERIC "${GMM_VERSION}")

project(GhostysMusicMod VERSION ${GMM_VERSION_NUMERIC} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(GMM_BUILD_TESTS "Build the host-side unit and integration tests" ON)

# ---------------------------------------------------------------------------
# Feature flags (compile time). Runtime flags live in ghostys-music.ini.
# V2 (phone app) is not implemented yet: the flag exists so the module
# boundary is reserved, and it must stay OFF until V2 is authorised.
# ---------------------------------------------------------------------------
option(GMM_FEATURE_PORTABLE_RADIO "V1: portable radio (native radio outside vehicles)" ON)
option(GMM_FEATURE_YOUTUBE_STATION "V1: YouTube playlist station on the native radio wheel" ON)
option(GMM_FEATURE_PHONE_APP "V2: cellphone music app (NOT IMPLEMENTED)" OFF)
if(GMM_FEATURE_PHONE_APP)
    message(FATAL_ERROR "GMM_FEATURE_PHONE_APP is reserved for V2 and is not implemented in this milestone.")
endif()

# Vendored VISE SDK headers (MIT, see third_party/vise-sdk/LICENSE).
add_library(gmm_vise_sdk INTERFACE)
target_include_directories(gmm_vise_sdk SYSTEM INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/third_party/vise-sdk/include")

# ---------------------------------------------------------------------------
# Platform-independent mod logic. Everything here builds and is unit tested on
# Linux; Windows-only pieces (audio device, processes, keyboard/XInput) sit
# behind interfaces in src/platform.
# ---------------------------------------------------------------------------
set(GMM_CORE_SOURCES
    src/core/ini.cpp
    src/core/config.cpp
    src/core/log.cpp
    src/core/text.cpp
    src/core/handshake.cpp
    src/radio/radio_observer.cpp
    src/radio/portable_radio.cpp
    src/radio/custom_station.cpp
    src/audio/audio_arbiter.cpp
    src/audio/mixer.cpp
    src/youtube/playlist_file.cpp
    src/youtube/yt_commands.cpp
    src/youtube/yt_catalog.cpp
    src/youtube/broadcast_clock.cpp
    src/youtube/yt_station.cpp
    src/input/bindings.cpp
    src/input/input_router.cpp
    src/app/app.cpp
    src/game/vise_game.cpp
    src/game/diagnostics.cpp
)

if(WIN32)
    list(APPEND GMM_CORE_SOURCES
        src/platform/win/audio_output_waveout.cpp
        src/platform/win/process_win.cpp
        src/platform/win/input_device_win.cpp
        src/platform/win/files_win.cpp
        src/platform/win/tool_installer_win.cpp)
else()
    list(APPEND GMM_CORE_SOURCES
        src/platform/posix/audio_output_null.cpp
        src/platform/posix/process_posix.cpp
        src/platform/posix/input_device_null.cpp
        src/platform/posix/files_posix.cpp
        src/platform/posix/tool_installer_posix.cpp)
endif()

add_library(gmm_core STATIC ${GMM_CORE_SOURCES})
target_include_directories(gmm_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(gmm_core PUBLIC gmm_vise_sdk)
target_compile_definitions(gmm_core PUBLIC
    GMM_VERSION_STRING="${GMM_VERSION}"
    GMM_FEATURE_PORTABLE_RADIO=$<BOOL:${GMM_FEATURE_PORTABLE_RADIO}>
    GMM_FEATURE_YOUTUBE_STATION=$<BOOL:${GMM_FEATURE_YOUTUBE_STATION}>
    GMM_FEATURE_PHONE_APP=0)
set_target_properties(gmm_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

if(WIN32)
    target_compile_definitions(gmm_core PUBLIC WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
    target_link_libraries(gmm_core PUBLIC winmm urlmon shell32)
    if(MINGW)
        # C99 printf (%zu, %lld) instead of msvcrt's.
        target_compile_definitions(gmm_core PUBLIC __USE_MINGW_ANSI_STDIO=1)
    endif()
else()
    find_package(Threads REQUIRED)
    target_link_libraries(gmm_core PUBLIC Threads::Threads)
endif()

if(MSVC)
    target_compile_options(gmm_core PRIVATE /W4 /permissive- /utf-8)
else()
    target_compile_options(gmm_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

# ---------------------------------------------------------------------------
# The VISE plugin: plugins/ghostys-music.asi (Windows) / .so (Linux test host)
# ---------------------------------------------------------------------------
add_library(ghostys_music MODULE src/plugin/plugin_main.cpp)
target_link_libraries(ghostys_music PRIVATE gmm_core)
if(WIN32)
    set(_gmm_suffix ".asi")
else()
    set(_gmm_suffix ".so")
endif()
set_target_properties(ghostys_music PROPERTIES
    OUTPUT_NAME "ghostys-music"
    PREFIX ""
    SUFFIX "${_gmm_suffix}"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/modules"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/modules")

if(MINGW)
    # One self-contained .asi: no libstdc++/libgcc/winpthread DLLs next to the game.
    target_link_options(ghostys_music PRIVATE -static -static-libgcc -static-libstdc++ -Wl,--exclude-all-symbols
        $<$<CONFIG:Release,MinSizeRel>:-s>)
endif()
if(MSVC)
    set_property(TARGET gmm_core ghostys_music PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")
endif()

# Host tool for packaging: writes the default settings files.
if(NOT CMAKE_CROSSCOMPILING)
    add_executable(gmm_defaults tools/gmm_defaults.cpp)
    target_link_libraries(gmm_defaults PRIVATE gmm_core)
endif()

if(GMM_BUILD_TESTS AND (NOT CMAKE_CROSSCOMPILING OR WIN32))
    enable_testing()
    add_subdirectory(tests)
endif()
