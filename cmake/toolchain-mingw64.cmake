# Cross-compile the Windows plugin (ghostys-music.asi) from Linux with MinGW-w64.
#   cmake -S . -B build-win -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-mingw64.cmake -DCMAKE_BUILD_TYPE=Release
# The posix thread model variant is required for std::thread.
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(_gmm_prefix x86_64-w64-mingw32)
find_program(CMAKE_C_COMPILER NAMES ${_gmm_prefix}-gcc-posix ${_gmm_prefix}-gcc REQUIRED)
find_program(CMAKE_CXX_COMPILER NAMES ${_gmm_prefix}-g++-posix ${_gmm_prefix}-g++ REQUIRED)
find_program(CMAKE_RC_COMPILER NAMES ${_gmm_prefix}-windres)
set(CMAKE_FIND_ROOT_PATH /usr/${_gmm_prefix})
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
# With Wine installed, `ctest` runs the Windows test binaries through it.
find_program(GMM_WINE NAMES wine wine64 HINTS /usr/lib/wine)
if(GMM_WINE)
    set(CMAKE_CROSSCOMPILING_EMULATOR ${GMM_WINE})
endif()
