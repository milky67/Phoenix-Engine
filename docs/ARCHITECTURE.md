# Architecture

This document records the important design decisions of Phoenix Engine.

## Goals

- A native, original engine (no engine-code forks): Vulkan rendering, ECS
  runtime, Lua scripting, editor tooling.
- Cross-platform from the start: Linux desktop in CI and Android as a
  first-class target (NativeActivity + Vulkan).
- Honest engineering: unsupported features degrade gracefully, failures are
  logged instead of hidden, and the feature registry distinguishes planned
  work from tested work.

## Layer overview

```
core (types, log, fs, json, time, scheduler, jobs, handles, events)
  |
  v
ecs -----> scene (hierarchy, transforms, serialization, node registry)
  |            |
  |            +--> assets (glTF/OBJ/textures, cache, async)
  |            +--> physics (rigid bodies, character, cloth, hair)
  |            +--> animation (skeleton, clips, state machine, IK)
  |            +--> audio / scripting / ai / vfx / world / cinematic
  |            |
  v            v
renderer (Vulkan context, frame target, pipelines, renderer API)
  |
  v
engine (Application lifecycle) --> editor core --> apps (sandbox, editor)
```

The engine library is a single static target (`phoenix`). Modules only depend
on layers below them; renderer code does not reach back into gameplay code.

## Key decisions

### Generational handles
Entities and resources are index+generation pairs (`HandlePool`, `Entity`).
Destroying bumps the generation so stale references fail safely instead of
aliasing a reused slot. Verified by unit tests.

### Sparse-set ECS
Components live in per-type sparse-set pools (`ComponentPool<T>`) behind a
type-erased interface (`IComponentPool`), giving O(1) add/get/remove and dense
iteration. Multi-component queries iterate the smallest pool and test the
others. Type ids come from a per-type static counter (`typeId<T>()`).

### Scene serialization
Scenes are JSON documents (`Json` parser/writer, no third-party dependency).
Core components (name, hierarchy, transform, visibility) are serialized by
`Scene`; everything else registers a `ComponentSerializer` through the
`NodeRegistry`, so new components persist without touching `Scene`.

### Node/component registry
`NodeRegistry` is the single source of truth for component display names,
serializers and creatable node types. The editor builds its inspector and
"Add Node" menu from it; scene serialization uses its serializers.

### Feature registry
`FeatureRegistry` records each feature with module, status, dependencies,
test/runtime/editor flags. Status levels are strictly ordered
(PLANNED < PROTOTYPE < IMPLEMENTED < TESTED < PRODUCTION_READY) and a unit test
enforces that nothing is marked PRODUCTION_READY without tests and runtime
verification. `docs/FEATURES.md` is generated from it.

### Vulkan renderer
- `VulkanContext` owns instance, physical/logical device, queues and the
  command pool. Device selection scores GPUs (discrete > integrated > virtual
  > CPU) and checks queue families, swapchain support and extensions.
- `VulkanSwapchain` is a *frame target*: a real swapchain when a surface
  exists, otherwise a single offscreen image. The same render pass, depth
  buffer, sync objects and readback path are used in both modes, which is what
  makes the headless CI render possible.
- Dynamic viewport/scissor state means window resizes never rebuild pipelines.
- Headless submits wait on the frame fence only (there is no acquired image to
  wait for) - a deadlock found and fixed during development.
- Shaders are GLSL compiled by glslangValidator at build time and embedded as
  C++ headers, so desktop and Android load identical SPIR-V without runtime
  file paths.

### Application lifecycle
`Application` owns window, renderer, scene, scheduler and clock. Frame phases
(Input, FixedUpdate, Update, LateUpdate, Render, Present) are dispatched by
`Scheduler`, which accumulates time for deterministic fixed steps. Subclasses
override lifecycle hooks instead of writing their own loop.

### Scripting
Each entity script runs in its own Lua environment table whose `__index` falls
back to the globals, so two entities sharing a script file do not share
globals. The environment exposes an `entity` table (closures over the scene
and the entity id) and the global `phx` API. Destroyed entities are detached
automatically.

### Platform abstraction
`Window` hides SDL2 on desktop and `android_native_app_glue` on Android behind
the same interface (`nativeHandle`, Vulkan extension/surface creation, input
state). The renderer never includes platform headers.

## Testing strategy

- Self-contained test harness (no external framework) run through CTest.
- Pure systems (math, ECS, JSON, scene, handles, events, scheduler, physics
  queries, animation sampling, IK, cloth/hair, particles, AI, terrain/water,
  timeline, editor commands, registries) are unit tested.
- Rendering is verified at runtime by rendering a frame headlessly and
  analysing the PNG pixels (`scripts/analyze_screenshot.py`), because pixel
  output is the only honest proof a Vulkan frame actually produced content.
- Android builds are verified in CI (no Android device in the dev
  environment); desktop windowed rendering requires a display.

## Known limitations

- No Vulkan driver in the development container: rendering is validated with
  lavapipe (software Vulkan) in headless mode. Windowed/present paths are
  compile-verified and implemented but not runtime-verified here.
- The renderer uses a single forward pass; shadows, IBL, bloom, AA,
  deferred/Forward+ and culling are planned.
- Physics uses AABB-only colliders without rotation-aware shapes, joints,
  CCD or layers (planned).
- Skeletal animation import from glTF is not wired to Assimp yet; the runtime
  skeleton/clip API is implemented and tested.
- The ImGui editor front-end is not built; the editor core and terminal
  editor are functional.
- Android APK builds are CI-only; the app lifecycle (surface loss on
  pause/resume) needs another pass.
