cmake_minimum_required(VERSION 3.22)
project(hyperviper-menu VERSION 0.1.0 LANGUAGES CXX)

option(HV_FORCE_ALLOW_ALL_LOBBIES "Explicit development override for lobby restrictions" ON)

if(NOT ANDROID OR NOT ANDROID_ABI STREQUAL "arm64-v8a")
    message(FATAL_ERROR "Build with scripts/build.ps1, which sets up the Android NDK.")
endif()

add_library(mod-common OBJECT src/mod.cpp src/mods.cpp src/rig.cpp src/visual.cpp src/effects.cpp src/others.cpp src/projectiles.cpp src/bot.cpp src/bot_link.cpp src/sound.cpp src/game.cpp src/il2cpp.cpp src/imgui_menu.cpp src/about.cpp
    src/imgui/imgui.cpp src/imgui/imgui_draw.cpp src/imgui/imgui_tables.cpp src/imgui/imgui_widgets.cpp)
set_source_files_properties(src/imgui/imgui.cpp src/imgui/imgui_draw.cpp src/imgui/imgui_tables.cpp src/imgui/imgui_widgets.cpp
    PROPERTIES COMPILE_OPTIONS "-w")
# A menu must never close the game, so ImGui's own checks are left out
target_compile_definitions(mod-common PRIVATE NDEBUG IMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS)
# For a game patched with scotland2.
add_library(hyperviper-menu-scotland2 SHARED src/entry_scotland2.cpp)
# Starts by itself, for any other way of loading a .so into the game.
add_library(hyperviper-menu SHARED src/entry_standalone.cpp)

foreach(target mod-common hyperviper-menu-scotland2 hyperviper-menu)
    target_compile_features(${target} PRIVATE cxx_std_20)
    target_compile_options(${target} PRIVATE -Wall -Wextra -fvisibility=hidden)
    target_compile_definitions(${target} PRIVATE
        MOD_ID="${PROJECT_NAME}" MOD_VERSION="${PROJECT_VERSION}")
    if(HV_FORCE_ALLOW_ALL_LOBBIES)
        target_compile_definitions(${target} PRIVATE HV_FORCE_ALLOW_ALL_LOBBIES=1)
    endif()
endforeach()
set_target_properties(mod-common PROPERTIES POSITION_INDEPENDENT_CODE ON)

foreach(target hyperviper-menu-scotland2 hyperviper-menu)
    target_link_options(${target} PRIVATE
        -s  # strip debug info, which contains paths from this PC
        -Wl,--no-undefined -Wl,-z,max-page-size=16384 -Wl,--exclude-libs,ALL -Wl,--gc-sections)
    target_link_libraries(${target} PRIVATE mod-common log)
endforeach()

# Linked by name, so no path from this PC ends up inside the .so.
target_link_directories(hyperviper-menu-scotland2 PRIVATE ${CMAKE_SOURCE_DIR}/extern)
target_link_libraries(hyperviper-menu-scotland2 PRIVATE flamingo sl2)
