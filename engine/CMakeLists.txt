add_library(phoenix STATIC
    src/ai/AI.cpp
    src/animation/Animation.cpp
    src/animation/IK.cpp
    src/assets/AssetLoader.cpp
    src/audio/Audio.cpp
    src/cinematic/Timeline.cpp
    src/core/FileSystem.cpp
    src/core/FeatureRegistry.cpp
    src/core/JobSystem.cpp
    src/core/Json.cpp
    src/core/Log.cpp
    src/core/Scheduler.cpp
    src/ecs/ECS.cpp
    src/editor/Editor.cpp
    src/engine/Application.cpp
    src/physics/Cloth.cpp
    src/physics/Physics.cpp
    src/scene/NodeRegistry.cpp
    src/scene/Scene.cpp
    src/platform/Window.cpp
    src/vfx/Particles.cpp
    src/world/World.cpp
)

target_include_directories(phoenix PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(phoenix PUBLIC phoenix_warnings)
target_compile_features(phoenix PUBLIC cxx_std_20)

find_package(Threads REQUIRED)
target_link_libraries(phoenix PUBLIC Threads::Threads)

# --- SDL2 -------------------------------------------------------------------
if(PHX_HAVE_SDL2)
    target_compile_definitions(phoenix PUBLIC PHX_HAS_SDL2=1)
    if(TARGET SDL2::SDL2)
        target_link_libraries(phoenix PUBLIC SDL2::SDL2)
    else()
        target_include_directories(phoenix PUBLIC ${SDL2_INCLUDE_DIRS})
        target_link_libraries(phoenix PUBLIC ${SDL2_LIBRARIES})
    endif()
endif()

# --- Vulkan renderer ---------------------------------------------------------
if(PHX_HAVE_VULKAN)
    target_sources(phoenix PRIVATE
        src/renderer/Camera.cpp
        src/renderer/Mesh.cpp
        src/renderer/Renderer.cpp
        src/renderer/VulkanContext.cpp
        src/renderer/VulkanResources.cpp
        src/renderer/VulkanSwapchain.cpp
    )
    target_compile_definitions(phoenix PUBLIC PHX_HAS_VULKAN=1)
    target_link_libraries(phoenix PUBLIC Vulkan::Vulkan)
    phx_add_shaders(phoenix
        ../shaders/mesh.vert
        ../shaders/mesh.frag
        ../shaders/line.vert
        ../shaders/line.frag
    )
else()
    message(WARNING "Vulkan unavailable: renderer sources are not compiled")
endif()

# --- Lua scripting -----------------------------------------------------------
if(PHX_HAVE_LUA)
    target_sources(phoenix PRIVATE
        src/scripting/LuaState.cpp
        src/scripting/ScriptEngine.cpp
    )
    target_link_libraries(phoenix PUBLIC ${LUA_LIBRARIES})
    target_include_directories(phoenix PUBLIC ${LUA_INCLUDE_DIR})
    target_compile_definitions(phoenix PUBLIC PHX_HAS_LUA=1)
endif()

# --- Assimp asset import -------------------------------------------------------
if(PHX_HAVE_ASSIMP)
    target_link_libraries(phoenix PUBLIC assimp::assimp)
    # Some distro builds of assimp omit transitive dependencies from the
    # exported target; link draco explicitly when present.
    find_library(DRACO_LIBRARY NAMES draco)
    if(DRACO_LIBRARY)
        target_link_libraries(phoenix PUBLIC ${DRACO_LIBRARY})
    endif()
    target_compile_definitions(phoenix PUBLIC PHX_HAS_ASSIMP=1)
endif()

# --- stb texture loading --------------------------------------------------------
if(STB_INCLUDE_DIR)
    target_include_directories(phoenix PUBLIC ${STB_INCLUDE_DIR})
    target_compile_definitions(phoenix PUBLIC PHX_HAS_STB=1)
endif()

# --- OpenAL audio ----------------------------------------------------------------
if(PHX_HAVE_OPENAL)
    target_link_libraries(phoenix PUBLIC OpenAL::OpenAL)
    target_compile_definitions(phoenix PUBLIC PHX_HAS_OPENAL=1)
endif()
