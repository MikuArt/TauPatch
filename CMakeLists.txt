cmake_minimum_required(VERSION 3.24)
project(TauPatch VERSION 0.1.1 LANGUAGES CXX RC)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "TauPatch must be built for Win32 (x86): cmake -A Win32")
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
add_compile_definitions(WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
add_compile_options(/utf-8 /W4 /permissive-)

include(cmake/deps.cmake)

# Core: pure logic, no Direct3D / ImGui. Linked by the DLL and the tests.
add_library(taupatch_core STATIC
    src/core/log.cpp
    src/core/paths.cpp
    src/core/pattern.cpp
    src/core/game_module.cpp
    src/core/settings.cpp
    src/core/plugins.cpp
    src/core/input_block.cpp
    src/core/iat.cpp
    src/fixes/fix.cpp
    src/fixes/logic.cpp
    src/core/mem.cpp
    src/core/fps_meter.cpp
    src/core/exe_patch.cpp)
target_include_directories(taupatch_core PUBLIC src)
target_link_libraries(taupatch_core PUBLIC mini)

add_library(taupatch SHARED
    src/dllmain.cpp
    src/proxy/dinput8_proxy.cpp
    src/render/d3d9_hooks.cpp
    src/render/anisotropy.cpp
    src/ui/menu.cpp
    src/ui/theme.cpp
    src/fixes/fov.cpp
    src/fixes/movies.cpp
    src/fixes/intro_logos.cpp
    src/fixes/vsync.cpp
    src/fixes/raw_mouse.cpp
    src/fixes/physics_rate.cpp
    src/fixes/main_menu.cpp
    src/fixes/subtitles.cpp
    src/fixes/camera_shake.cpp
    src/fixes/door_buzz.cpp
    src/fixes/frame_time.cpp
    src/render/frame_limiter.cpp
    src/version.rc
    src/dinput8.def)
set_target_properties(taupatch PROPERTIES OUTPUT_NAME dinput8)
target_link_options(taupatch PRIVATE /MAP)
target_link_libraries(taupatch PRIVATE taupatch_core safetyhook imgui mini d3d9)

add_executable(taupatch_tests
    tests/test_main.cpp
    tests/test_pattern.cpp
    tests/test_settings.cpp
    tests/test_input.cpp
    tests/test_hook.cpp
    tests/test_fixes.cpp
    tests/test_logic.cpp
    tests/test_fps.cpp
    tests/test_exe_patch.cpp)
target_link_libraries(taupatch_tests PRIVATE taupatch_core safetyhook imagehlp)

enable_testing()
add_test(NAME unit COMMAND taupatch_tests)
