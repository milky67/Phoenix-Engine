# Phoenix Engine - Feature Registry

Generated from `phx::FeatureRegistry` (87 features). Status meanings: PLANNED (specified, not started), PROTOTYPE (partial), IMPLEMENTED (works, not fully tested), TESTED (automated tests), PRODUCTION_READY (tested + runtime verified).

Summary: **PRODUCTION_READY** 0  **TESTED** 31  **IMPLEMENTED** 11  **PROTOTYPE** 8  **PLANNED** 37  

## AI

| Feature | Status | Tests | Runtime | Editor | Notes |
|---|---|---|---|---|---|
| Navigation mesh + A* | PROTOTYPE | yes | yes | - | grid A* with octile heuristic tested; navmesh baking pending |
| Behavior trees | TESTED | yes | yes | - | sequence/selector/inverter/condition/action/repeat |

## Animation

| Feature | Status | Tests | Runtime | Editor | Notes |
|---|---|---|---|---|---|
| Skeleton/bone hierarchy | TESTED | yes | yes | - | world + skin matrices |
| Animation clips + sampling | TESTED | yes | yes | - | lerp/slerp keyframes |
| Animation state machine | TESTED | yes | yes | - | bool/float/trigger transitions |
| Blend trees / blend spaces | PLANNED | - | - | - |  |
| IK solvers | TESTED | yes | yes | - | two-bone, FABRIK, CCD, look-at |
| Root motion | PLANNED | - | - | - |  |
| Morph targets / blend shapes | PLANNED | - | - | - |  |
| Facial animation | PLANNED | - | - | - |  |
| Motion matching | PLANNED | - | - | - |  |
| Animation compression | PLANNED | - | - | - |  |

## Assets

| Feature | Status | Tests | Runtime | Editor | Notes |
|---|---|---|---|---|---|
| glTF/GLB import | TESTED | yes | yes | - | via Assimp, node transforms baked |
| OBJ import | TESTED | yes | yes | - | via Assimp |
| Texture import (stb) | TESTED | yes | yes | - | PNG/JPG/TGA/PPM to RGBA8 |
| Asset cache + async load | TESTED | yes | yes | - | weak-ownership cache on the job system |
| Mesh optimization | PROTOTYPE | - | yes | - | Assimp join/cache-locality postprocess only |
| Skeletal animation import | PLANNED | - | - | - | bones not yet extracted from Assimp |

## Audio

| Feature | Status | Tests | Runtime | Editor | Notes |
|---|---|---|---|---|---|
| WAV decoding | TESTED | yes | yes | - | PCM 8/16 + float32 |
| OpenAL playback backend | IMPLEMENTED | - | - | - | needs an audio device to verify |
| 3D positional audio / occlusion / reverb | PLANNED | - | - | - | listener API exists |
| Audio streaming | PLANNED | - | - | - |  |

## Cinematics

| Feature | Status | Tests | Runtime | Editor | Notes |
|---|---|---|---|---|---|
| Timeline / sequencer | PROTOTYPE | yes | yes | - | tracks, sampling, events, camera cuts tested; editor UI pending |

## Core

| Feature | Status | Tests | Runtime | Editor | Notes |
|---|---|---|---|---|---|
| Logging | TESTED | - | yes | yes | levels, file sink, history, editor console sink |
| Math library | TESTED | yes | yes | - | column-major, Vulkan depth range |
| ECS (sparse set) | TESTED | yes | yes | yes | generational entities, multi-component views |
| Scene graph + transforms | TESTED | yes | yes | yes | hierarchy, world matrices |
| Scene JSON serialization | TESTED | yes | yes | yes | extensible component serializers |
| Event bus | TESTED | yes | yes | - | typed events with consumption |
| Job system | TESTED | yes | yes | - | thread pool with futures |
| Frame scheduler | TESTED | yes | yes | - | fixed timestep phases |
| Generational handle pool | TESTED | yes | yes | - | resource handles |
| Node/component registry | IMPLEMENTED | yes | yes | yes | node types + component serializers |
| Feature registry | TESTED | yes | yes | yes | this table |

## Editor

| Feature | Status | Tests | Runtime | Editor | Notes |
|---|---|---|---|---|---|
| ImGui editor shell | PLANNED | - | - | - | panels specified; not yet built |
| Editor core (selection, undo/redo, play mode, inspector, scene I/O) | TESTED | yes | yes | yes | shared by terminal and future ImGui frontends |
| Undo/redo system | TESTED | yes | yes | yes | command stack with scene-snapshot and fine-grained commands |
| Terminal editor | IMPLEMENTED | - | yes | - | working REPL editor: nodes, inspect, transforms, save/load, Lua |
| Prefabs | PLANNED | - | - | - |  |
| Asset browser | PLANNED | - | - | - |  |
| Console panel | PLANNED | - | - | yes | logger ring buffer already available |

## Materials

| Feature | Status | Tests | Runtime | Editor | Notes |
|---|---|---|---|---|---|
| PBR material model | IMPLEMENTED | - | yes | - | base color/metallic/roughness |
| Shader graph editor + compiler | PLANNED | - | - | - |  |
| Material instances / presets | PLANNED | - | - | - |  |
| Shader hot reload | PLANNED | - | - | - |  |

## Physics

| Feature | Status | Tests | Runtime | Editor | Notes |
|---|---|---|---|---|---|
| Rigid bodies (box/sphere) | TESTED | yes | yes | - | impulse solver, ground plane |
| Character controller | TESTED | yes | yes | - | gravity, jump, basic slide |
| Collision queries | TESTED | yes | yes | - | AABB/sphere intersections |
| Collision layers/masks | PLANNED | - | - | - |  |
| Joints (fixed/hinge/slider/spring/6DOF) | PLANNED | - | - | - |  |
| Continuous collision detection | PLANNED | - | - | - |  |
| Soft body / rope / cable | PLANNED | - | - | - |  |
| Vehicle physics | PLANNED | - | - | - |  |
| Buoyancy | PLANNED | - | - | - |  |
| Deterministic simulation | PROTOTYPE | - | yes | - | fixed step + no broadphase randomization; not formally verified |

## Platform

| Feature | Status | Tests | Runtime | Editor | Notes |
|---|---|---|---|---|---|
| Linux desktop build | TESTED | yes | yes | - | CI: build + tests + headless render |
| Android APK build | IMPLEMENTED | - | - | - | NativeActivity + Vulkan; verified in CI only |
| Windows export | PLANNED | - | - | - |  |
| macOS export | PLANNED | - | - | - |  |

## Renderer

| Feature | Status | Tests | Runtime | Editor | Notes |
|---|---|---|---|---|---|
| Vulkan instance/device | IMPLEMENTED | - | yes | - | validated with lavapipe (headless) |
| Swapchain + resize | IMPLEMENTED | - | - | - | windowed path needs a display |
| Headless offscreen rendering | TESTED | yes | yes | - | PNG readback verified in sandbox |
| PBR forward shading | IMPLEMENTED | - | yes | - | Cook-Torrance GGX, one directional light |
| Infinite-style grid + axes | IMPLEMENTED | - | yes | yes | camera-centered line grid |
| Transform gizmos | IMPLEMENTED | - | yes | yes | translate/rotate/scale, overlay |
| Object selection (ray pick) | IMPLEMENTED | yes | yes | yes | ray vs world AABB |
| Dynamic GPU meshes | TESTED | yes | yes | - | create/draw/destroy mesh ids |
| Shadow mapping | PLANNED | - | - | - | cascaded shadow maps specified |
| Image-based lighting | PLANNED | - | - | - |  |
| Bloom + tone mapping | PROTOTYPE | - | yes | - | Reinhard tone mapping only; no bloom pass yet |
| Anti-aliasing (MSAA/TAA) | PLANNED | - | - | - |  |
| Deferred / Forward+ | PLANNED | - | - | - | currently a simple forward pass |
| Frustum culling | PLANNED | - | - | - |  |
| GPU profiler | PLANNED | - | - | - |  |

## Scripting

| Feature | Status | Tests | Runtime | Editor | Notes |
|---|---|---|---|---|---|
| Lua scripting | TESTED | yes | yes | yes | sandboxed environments, entity API |
| Visual scripting graph | PLANNED | - | - | - |  |
| Script hot reload | PLANNED | - | - | - |  |

## Simulation

| Feature | Status | Tests | Runtime | Editor | Notes |
|---|---|---|---|---|---|
| Cloth simulation | TESTED | yes | yes | - | CPU Verlet cloth: stretch/shear/bend, pins, colliders, wind |
| Hair strands / groom | PROTOTYPE | yes | yes | - | Verlet strand simulation with LOD tested; groom import and rendering pending |
| GPU cloth / hair | PLANNED | - | - | - |  |

## VFX

| Feature | Status | Tests | Runtime | Editor | Notes |
|---|---|---|---|---|---|
| CPU particle system | TESTED | yes | yes | - | emitter, gravity, attractors, turbulence, over-life color/size |
| GPU particles | PLANNED | - | - | - |  |
| Trails / ribbons / beams | PLANNED | - | - | - |  |

## World

| Feature | Status | Tests | Runtime | Editor | Notes |
|---|---|---|---|---|---|
| Terrain heightmap | PROTOTYPE | yes | yes | - | data, bilinear sampling, normals, fBm generation, LOD factor; rendering pending |
| Water (Gerstner waves) | PROTOTYPE | yes | yes | - | Gerstner simulation, normals, buoyancy tested; rendering pending |
| Sky / atmosphere | PLANNED | - | - | - |  |
| Volumetric clouds/fog | PLANNED | - | - | - |  |

