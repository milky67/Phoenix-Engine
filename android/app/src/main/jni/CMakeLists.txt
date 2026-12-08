# Android NDK build of the Phoenix Engine demo (produces libmain.so, loaded
# by NativeActivity).
#
# Note: engine sources are globbed so new modules are picked up automatically.
# Dependencies that are not part of the NDK (Lua, Assimp, ImGui, SDL2) are not
# linked here; the Android target uses the engine's core + Vulkan renderer and
# a native window backend.

cmake_minimum_required(VERSION 3.18)
project(phoenix_android LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# android/app/src/main/jni -> repository root (5 levels up)
set(PHX_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../../..")
get_filename_component(PHX_ROOT "${PHX_ROOT}" ABSOLUTE)

set(PHX_EMBED_SCRIPT "${PHX_ROOT}/scripts/embed_spirv.py")
include("${PHX_ROOT}/cmake/Shaders.cmake")

file(GLOB_RECURSE PHX_ENGINE_SOURCES CONFIGURE_DEPENDS "${PHX_ROOT}/engine/src/*.cpp")
# The Android build uses the native window backend, not the SDL2 one.
list(FILTER PHX_ENGINE_SOURCES EXCLUDE REGEX "/platform/Window\\.cpp$")
# Lua is not linked into the NDK build yet (no Lua in the NDK).
list(FILTER PHX_ENGINE_SOURCES EXCLUDE REGEX "/scripting/.*\\.cpp$")

add_library(main SHARED
    main.cpp
    ${PHX_ENGINE_SOURCES}
    ${ANDROID_NDK}/sources/android/native_app_glue/android_native_app_glue.c
)

target_include_directories(main PRIVATE
    "${PHX_ROOT}/engine/include"
    "${ANDROID_NDK}/sources/android/native_app_glue"
)

target_compile_definitions(main PRIVATE PHX_HAS_VULKAN=1)
target_compile_options(main PRIVATE -Wall -Wextra)

target_link_libraries(main PRIVATE vulkan android log)

# Keep the NativeActivity entry point exported from the glue object.
target_link_options(main PRIVATE -u ANativeActivity_onCreate)

phx_add_shaders(main
    "${PHX_ROOT}/shaders/mesh.vert"
    "${PHX_ROOT}/shaders/mesh.frag"
    "${PHX_ROOT}/shaders/line.vert"
    "${PHX_ROOT}/shaders/line.frag"
)
