# Dependency discovery for Phoenix Engine.
#
# Every dependency is optional at configure time: a missing package disables
# the feature that needs it instead of breaking the whole build. The final
# configure summary lists what was found.

include(CheckLanguage)
include(FindPackageHandleStandardArgs)

# --- Vulkan ---------------------------------------------------------------
set(PHX_HAVE_VULKAN OFF)
if(PHX_ENABLE_VULKAN)
    find_package(Vulkan QUIET)
    if(Vulkan_FOUND)
        set(PHX_HAVE_VULKAN ON)
    else()
        message(WARNING "Vulkan not found - renderer will be built as a stub")
    endif()
endif()

# --- SDL2 (windowing / input) ---------------------------------------------
set(PHX_HAVE_SDL2 OFF)
find_package(SDL2 QUIET)
if(NOT SDL2_FOUND)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(SDL2 QUIET sdl2)
    endif()
endif()
if(SDL2_FOUND OR SDL2_LIBRARIES)
    set(PHX_HAVE_SDL2 ON)
else()
    message(STATUS "SDL2 not found - windowing disabled (headless only)")
endif()

# --- Lua ------------------------------------------------------------------
set(PHX_HAVE_LUA OFF)
if(PHX_ENABLE_LUA)
    find_package(Lua QUIET)
    if(LUA_FOUND)
        set(PHX_HAVE_LUA ON)
    else()
        message(STATUS "Lua not found - scripting disabled")
    endif()
endif()

# --- Assimp (glTF/GLB/OBJ import) ------------------------------------------
set(PHX_HAVE_ASSIMP OFF)
find_package(assimp QUIET)
if(assimp_FOUND)
    set(PHX_HAVE_ASSIMP ON)
else()
    message(STATUS "Assimp not found - glTF/OBJ import disabled")
endif()

# --- ImGui (editor UI) ------------------------------------------------------
set(PHX_HAVE_IMGUI OFF)
find_path(IMGUI_INCLUDE_DIR imgui.h)
find_library(IMGUI_LIBRARY NAMES imgui)
if(IMGUI_INCLUDE_DIR AND IMGUI_LIBRARY)
    set(PHX_HAVE_IMGUI ON)
    add_library(imgui_prebuilt INTERFACE)
    target_include_directories(imgui_prebuilt INTERFACE ${IMGUI_INCLUDE_DIR})
    target_link_libraries(imgui_prebuilt INTERFACE ${IMGUI_LIBRARY})
else()
    message(STATUS "ImGui not found - editor UI disabled")
endif()

# --- OpenAL (audio) ---------------------------------------------------------
set(PHX_HAVE_OPENAL OFF)
if(PHX_ENABLE_AUDIO)
    find_package(OpenAL QUIET)
    if(OPENAL_FOUND)
        set(PHX_HAVE_OPENAL ON)
    endif()
endif()

# --- stb_image (textures) ----------------------------------------------------
find_path(STB_INCLUDE_DIR stb_image.h PATH_SUFFIXES stb)
if(NOT STB_INCLUDE_DIR)
    find_path(STB_INCLUDE_DIR stb_image.h)
endif()
