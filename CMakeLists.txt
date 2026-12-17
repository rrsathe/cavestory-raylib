cmake_minimum_required(VERSION 3.20)
project(cavestory_raylib VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

include(FetchContent)
FetchContent_Declare(
    raylib
    URL https://github.com/raysan5/raylib/archive/refs/tags/5.5.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(raylib)

add_executable(cavestory-raylib
    src/main.cpp
    src/core/config.cpp
    src/core/engine.cpp
    src/core/game_mode.cpp
    src/core/input.cpp
    src/core/timing.cpp
    src/formats/assets.cpp
    src/formats/pbm.cpp
    src/formats/pe_resources.cpp
    src/formats/profile.cpp
    src/formats/stage_data.cpp
    src/formats/tsc.cpp
    src/sim/map_collision.cpp
    src/sim/npc.cpp
    src/sim/player.cpp
    src/sim/tsc_vm.cpp
    src/sim/weapons.cpp
    src/sim/world.cpp
    src/render/renderer.cpp
    src/render/stage_scene.cpp
    src/audio/audio.cpp
    src/audio/organya.cpp
    src/audio/pixtone.cpp
)

target_include_directories(cavestory-raylib PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(cavestory-raylib PRIVATE raylib)

if(MSVC)
    target_compile_options(cavestory-raylib PRIVATE /W4 /permissive-)
else()
    target_compile_options(cavestory-raylib PRIVATE -Wall -Wextra -Wpedantic)
endif()
