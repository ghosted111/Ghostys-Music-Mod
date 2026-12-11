if(WIN32)
    # Windows build: only the parts that exercise Windows code. They ship in the
    # release zip as selftest\ (run on a PC), and run under ctest on Windows or,
    # when cross-compiling, through CMAKE_CROSSCOMPILING_EMULATOR (Wine) if set.
    add_executable(gmm_win_platform_test win_platform_test.cpp)
    target_link_libraries(gmm_win_platform_test PRIVATE gmm_core)
    target_include_directories(gmm_win_platform_test PRIVATE "${PROJECT_SOURCE_DIR}/src")
    add_executable(gmm_plugin_host_test plugin_host_test.cpp)
    target_link_libraries(gmm_plugin_host_test PRIVATE gmm_vise_sdk)
    target_include_directories(gmm_plugin_host_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/src")
    add_dependencies(gmm_plugin_host_test ghostys_music)
    if(MINGW)
        target_link_options(gmm_win_platform_test PRIVATE -static)
        target_link_options(gmm_plugin_host_test PRIVATE -static)
    endif()
    if(NOT CMAKE_CROSSCOMPILING OR CMAKE_CROSSCOMPILING_EMULATOR)
        add_test(NAME gmm_win_platform_test COMMAND gmm_win_platform_test)
        add_test(NAME gmm_plugin_host_test COMMAND gmm_plugin_host_test $<TARGET_FILE:ghostys_music>)
    endif()
    return()
endif()

add_executable(gmm_tests
    test_main.cpp
    test_core.cpp
    test_youtube.cpp
    test_audio.cpp
    test_portable_radio.cpp
    test_app.cpp
    test_yt_pipeline.cpp
)
target_link_libraries(gmm_tests PRIVATE gmm_core)
target_include_directories(gmm_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(gmm_tests PRIVATE -Wall -Wextra)
add_test(NAME gmm_tests COMMAND gmm_tests)

# Loads the real plugin module through the VISE C ABI with a fake host.
add_executable(gmm_plugin_host_test plugin_host_test.cpp)
target_link_libraries(gmm_plugin_host_test PRIVATE gmm_vise_sdk ${CMAKE_DL_LIBS} Threads::Threads)
target_include_directories(gmm_plugin_host_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/src")
add_dependencies(gmm_plugin_host_test ghostys_music)
add_test(NAME gmm_plugin_host_test COMMAND gmm_plugin_host_test $<TARGET_FILE:ghostys_music>)
