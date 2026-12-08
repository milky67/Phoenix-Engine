cmake_minimum_required(VERSION 3.20)

project(PhoenixEngine
    VERSION 0.1.0
    DESCRIPTION "Phoenix Engine - a native Vulkan game engine"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

option(PHX_BUILD_TESTS   "Build unit tests" ON)
option(PHX_BUILD_SANDBOX "Build the sandbox application" ON)
option(PHX_BUILD_EDITOR  "Build the editor application" ON)
option(PHX_ENABLE_VULKAN "Enable the Vulkan renderer" ON)
option(PHX_ENABLE_LUA    "Enable Lua scripting" ON)
option(PHX_ENABLE_AUDIO  "Enable the OpenAL audio backend" ON)

# ---------------------------------------------------------------------------
# Warnings
# ---------------------------------------------------------------------------
add_library(phoenix_warnings INTERFACE)
if(MSVC)
    target_compile_options(phoenix_warnings INTERFACE /W4 /permissive-)
else()
    target_compile_options(phoenix_warnings INTERFACE
        -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-unused-parameter)
endif()

include(cmake/Dependencies.cmake)
include(cmake/Shaders.cmake)

add_subdirectory(engine)

if(PHX_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
if(PHX_BUILD_SANDBOX AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/sandbox/CMakeLists.txt)
    add_subdirectory(sandbox)
endif()
if(PHX_BUILD_EDITOR AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/editor/CMakeLists.txt)
    add_subdirectory(editor)
endif()

message(STATUS "-----------------------------------------------------------")
message(STATUS "Phoenix Engine ${PROJECT_VERSION}")
message(STATUS "  Build type : ${CMAKE_BUILD_TYPE}")
message(STATUS "  Vulkan     : ${PHX_HAVE_VULKAN}")
message(STATUS "  SDL2       : ${PHX_HAVE_SDL2}")
message(STATUS "  Lua        : ${PHX_HAVE_LUA}")
message(STATUS "  Assimp     : ${PHX_HAVE_ASSIMP}")
message(STATUS "  ImGui      : ${PHX_HAVE_IMGUI}")
message(STATUS "  OpenAL     : ${PHX_HAVE_OPENAL}")
message(STATUS "-----------------------------------------------------------")
