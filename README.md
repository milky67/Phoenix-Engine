# Phoenix Engine

A native, original 3D game engine written in C++20 with a Vulkan renderer,
Lua scripting, an ECS, a node/component library, and editor tooling.

> **Status:** early-stage engine under active development. The
> [feature registry](docs/FEATURES.md) is the source of truth for what is
> actually implemented, tested or still planned - no feature is claimed
> complete without verification.

![Viewport](docs/screenshot.png)

*Headless Vulkan render of the sandbox scene (grid, axes, PBR-shaded primitives,
selection box and translate gizmo).*

## What works today

- **Core**: logging, math library, sparse-set ECS, scene graph with transform
  hierarchy and JSON serialization, typed event bus, frame scheduler with fixed
  timestep, thread-pool job system, generational resource handles.
- **Renderer**: Vulkan instance/device/queues, swapchain *and* headless
  offscreen rendering, depth buffer, PBR forward pipeline (Cook-Torrance GGX),
  line pipeline for the infinite-style grid, axes, selection boxes and
  translate/rotate/scale gizmos, dynamic GPU meshes, orbit camera and ray
  picking. Windowed and resized through dynamic viewport state.
- **Assets**: glTF/GLB/OBJ import through Assimp (node transforms baked, PBR
  materials), texture import through stb_image, path-keyed cache and
  asynchronous loading on the job system.
- **Gameplay**: rigid-body physics with box/sphere colliders and a character
  controller, skeletal animation with clips and a state machine, IK solvers
  (two-bone, FABRIK, CCD, look-at), cloth and hair strand simulation, CPU
  particles, navigation-grid A*, behavior trees, heightmap terrain, Gerstner
  water, a cinematic timeline, WAV audio with an OpenAL backend, and sandboxed
  per-entity Lua scripting.
- **Editor**: functional editor core (selection, undo/redo, play mode,
  inspector, scene I/O) with a working terminal editor. The ImGui front-end
  and its panel suite are planned (see the registry).
- **Platforms**: Linux desktop (CI: build + tests + headless render) and an
  Android APK project (NativeActivity + `VK_KHR_android_surface`, built in CI).

## Building (Linux)

Requirements: CMake >= 3.20, a C++20 compiler, Ninja or Make.

```bash
sudo apt install cmake ninja-build g++ \
    libvulkan-dev vulkan-tools mesa-vulkan-drivers glslang-tools \
    libsdl2-dev liblua5.4-dev libassimp-dev libstb-dev libopenal-dev
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Optional dependencies are discovered at configure time; missing ones disable
the corresponding subsystem instead of failing the build. Run CMake's
configure summary to see what was found.

## Running

```bash
# Interactive viewport (requires a display)
./build/sandbox/phoenix_sandbox

# Headless render + PNG screenshot (works without a display)
./build/sandbox/phoenix_sandbox --headless --screenshot viewport.png

# Load a glTF/GLB/OBJ model
./build/sandbox/phoenix_sandbox --headless --model model.glb --screenshot model.png

# Terminal editor
./build/editor/phoenix_editor

# Tests
ctest --test-dir build --output-on-failure

# Feature registry (markdown)
./build/sandbox/phoenix_sandbox --features
```

On machines without a Vulkan driver the engine logs the failure and keeps the
non-render systems usable. In this repository's CI a software Vulkan driver
(lavapipe) is used to validate the headless rendering path.

## Android

The `android/` directory contains a Gradle project that builds the engine demo
as an APK using NativeActivity and `android_native_app_glue` (no Java code).
The NDK build compiles the engine sources and embeds the shaders.

```bash
cd android
gradle :app:assembleDebug
```

The APK is built by the `Android APK` GitHub workflow; local builds require
the Android SDK, NDK 27 and JDK 17.

## Repository layout

```
engine/       engine library (include/phoenix, src)
  include/phoenix/core        logging, JSON, filesystem, scheduler, jobs, handles
  include/phoenix/math        vector/matrix/quaternion/transform/ray/AABB
  include/phoenix/ecs         sparse-set entity component system
  include/phoenix/scene       scene graph, node registry, components
  include/phoenix/renderer    Vulkan context/swapchain/resources/pipelines
  include/phoenix/assets      glTF/OBJ/texture import + cache
  include/phoenix/physics     rigid bodies, character controller, cloth, hair
  include/phoenix/animation   skeleton, clips, state machine, IK
  include/phoenix/audio       WAV decoding + OpenAL backend
  include/phoenix/scripting   Lua state + per-entity script engine
  include/phoenix/ai          navigation grid/A* and behavior trees
  include/phoenix/vfx         CPU particle system
  include/phoenix/world       terrain heightmap and Gerstner water
  include/phoenix/cinematic   timeline/sequencer
  include/phoenix/editor      editor core (selection/undo/play/inspector)
  include/phoenix/engine      Application lifecycle facade
shaders/      GLSL compiled to SPIR-V and embedded at build time
sandbox/      viewport demo application
editor/       terminal editor application
android/      Android APK project (Gradle + NDK)
tests/        unit tests (self-contained harness)
docs/         architecture notes and generated feature registry
```

See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for design decisions and
[docs/FEATURES.md](docs/FEATURES.md) for the status of every feature.
