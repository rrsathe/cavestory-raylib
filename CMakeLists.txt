cmake_minimum_required(VERSION 3.20)
project(cavestory_raylib VERSION 0.4.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(CAVESTORY_BUILD_TOOLS "Build optional Doukutsu.exe asset extractor tool" OFF)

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

# Mark raylib include directories as SYSTEM so strict project warnings do not fire on external headers.
get_target_property(_raylib_inc raylib INTERFACE_INCLUDE_DIRECTORIES)
if(_raylib_inc)
    set_target_properties(raylib PROPERTIES INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${_raylib_inc}")
endif()

add_library(cavestory_warnings INTERFACE)
if(MSVC)
    target_compile_options(cavestory_warnings INTERFACE /W4 /permissive-)
else()
    target_compile_options(cavestory_warnings INTERFACE
        -Wall
        -Wextra
        -Wpedantic
        -Wshadow
        -Wnon-virtual-dtor
        -Wold-style-cast
        -Woverloaded-virtual
    )
endif()

# Core simulation, formats, and audio synthesis library (zero raylib dependency).
add_library(cavestory_core STATIC
    src/core/config.cpp
    src/core/game_mode.cpp
    src/core/input.cpp
    src/core/paths.cpp
    src/core/timing.cpp
    src/formats/assets.cpp
    src/formats/pbm.cpp
    src/formats/profile.cpp
    src/formats/stage_data.cpp
    src/formats/stage_table_data.cpp
    src/formats/tsc.cpp
    src/sim/map_collision.cpp
    src/sim/npc.cpp
    src/sim/player.cpp
    src/sim/tsc_vm.cpp
    src/sim/weapons.cpp
    src/sim/world.cpp
    src/audio/organya.cpp
    src/audio/pixtone.cpp
    src/audio/pixtone_data.cpp
)
target_include_directories(cavestory_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_link_libraries(cavestory_core PRIVATE cavestory_warnings)

# Standalone game executable.
add_executable(cavestory-raylib
    src/main.cpp
    src/core/engine.cpp
    src/render/input_raylib.cpp
    src/render/renderer.cpp
    src/render/stage_scene.cpp
    src/audio/audio.cpp
)
target_link_libraries(cavestory-raylib PRIVATE
    cavestory_core
    raylib
    cavestory_warnings
)

# Stage assets/ next to cavestory-raylib.exe so zero-arg execution works out of the box.
add_custom_command(TARGET cavestory-raylib POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/assets"
        "$<TARGET_FILE_DIR:cavestory-raylib>/assets"
    COMMENT "Staging assets/ next to cavestory-raylib executable"
)

if(CMAKE_EXPORT_COMPILE_COMMANDS)
    add_custom_command(TARGET cavestory-raylib POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_BINARY_DIR}/compile_commands.json"
            "${CMAKE_SOURCE_DIR}/compile_commands.json"
        COMMAND ${CMAKE_COMMAND} -E make_directory
            "${CMAKE_SOURCE_DIR}/build"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_BINARY_DIR}/compile_commands.json"
            "${CMAKE_SOURCE_DIR}/build/compile_commands.json"
        COMMENT "Syncing compile_commands.json to repository root and build/"
    )
endif()

include(GNUInstallDirs)
install(TARGETS cavestory-raylib
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
)
install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/assets"
    DESTINATION "${CMAKE_INSTALL_BINDIR}"
)

if(CAVESTORY_BUILD_TOOLS)
    add_executable(cavestory-extract
        tools/extract_assets.cpp
        src/formats/pe_resources.cpp
    )
    target_include_directories(cavestory-extract PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    target_link_libraries(cavestory-extract PRIVATE cavestory_warnings)
endif()

include(CTest)
if(BUILD_TESTING)
    foreach(_test_name IN ITEMS test_formats test_sim test_audio)
        add_executable(${_test_name} "tests/${_test_name}.cpp")
        target_link_libraries(${_test_name} PRIVATE
            cavestory_core
            cavestory_warnings
        )
        target_compile_definitions(${_test_name} PRIVATE
            CAVESTORY_TEST_ASSETS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets"
        )
        add_test(NAME ${_test_name} COMMAND ${_test_name})
    endforeach()

    add_test(NAME headless_smoke_standalone
        COMMAND $<TARGET_FILE:cavestory-raylib> --headless-smoke
    )
endif()
