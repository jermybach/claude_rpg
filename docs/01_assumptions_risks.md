# 01 — Assumptions & Risk Register

## A. Assumptions (explicit)

| # | Assumption | Basis | If wrong |
|---|------------|-------|----------|
| A1 | Box3D (erincatto/box3d, v0.1.0, MIT, C17) is stable enough for a slice with static level collision + character mover + ragdoll-free NPCs | Researched 2026-07-19: released June 2026, ships triangle mesh + heightfield + convex collision, CCD, **character mover**, ray/shape casts, sensors, joints, deterministic, CMake FetchContent with tag `v0.1.0` | Fall back to Jolt Physics (MIT) behind the same `Physics.h` boundary — the API surface we consume (world, static mesh, mover, casts) is deliberately small |
| A2 | Slang shader compiler is used **offline/at-import only** (Slang → DXBC via slangc), not linked into the runtime | Keeps runtime dependency surface small; slangc.exe distributed via releases (Apache-2.0 WITH LLVM-exception) | Link slang-llvm/slang runtime compilation into the editor only |
| A3 | Art is placeholder: kitbash/CC0 (Kenney, Quaternius, polyhaven) glTF2 + a few authored meshes. No character artist | Solo, 4 weeks | Slice still valid with capsules-with-guns; Ozz still exercised via Mixamo-style CC0 rigs |
| A4 | Single developer + Claude Code as implementer; ~6 productive h/day, 6 day/week → ~150 h total | Stated solo-first | Cutline doc (02) defines what drops first |
| A5 | D3D11 feature level 11_0, one window, no MSAA requirement, HL2-look = blinn-phong + lightmap-ish ambient + fog; forward renderer, single pass + shadow map later | Visual target statement | All renderer work stays behind `IRenderDevice` boundary anyway |
| A6 | JSON at runtime is acceptable perf-wise for slice-scale data (≤ a few thousand records) | Data-first requirement; records are small | Binary cache is an explicit *deferred* item, format already isolated behind `RecordStore` |
| A7 | "Seamless" indoor transition = door interaction → fade → target cell already streamed in background → teleport; not portal-visible continuity | Bethesda-style precedent; matches "separate instances/worldspaces" requirement | None — this is the design intent |
| A8 | SDL3 (zlib), ImGui (MIT), Ozz (MIT), Recast/Detour (zlib), miniaudio (MIT-0/PD), stb (MIT/PD), Assimp (BSD-3), Slang (Apache-2.0 w/ LLVM exc.), Box3D (MIT) — **all non-GPL, all compatible** | License files verified per repo | n/a — verified |
| A9 | Windows-only build in v1; Linux-awareness = no Win32 calls outside `Source/Core/Platform/`, SDL3 for everything platform-ish, D3D11 code isolated in one backend module | Constraint | n/a |
| A10 | JSON library: a vendored MIT single-header parser (rapidjson or yyjson; **yyjson chosen** — C, fast, MIT, no exceptions) wrapped behind engine `JsonDoc` API; exceptions stay disabled | Exceptions-off constraint rules out default nlohmann usage patterns | Swap behind wrapper |

## B. Risk register

Scored P (probability) / I (impact) 1–5. Mitigation is what we do **now**, contingency is the pre-planned fallback.

| # | Risk | P | I | Mitigation | Contingency |
|---|------|---|---|-----------|-------------|
| R1 | **Box3D alpha churn** — v0.1.0 is explicitly alpha; API may break, character mover is new, docs incomplete, PRs disabled (fixes land on Erin's schedule) | 3 | 4 | Pin exact tag `v0.1.0` (never track main); wrap 100% of usage in `Source/Engine/Physics/` (~1 file); consume only: world create/step, static tri-mesh shapes, capsule mover, raycast/shapecast/overlap, sensor events | Jolt Physics drop-in behind same header. Budget: 2 days max on any Box3D blocker before switching |
| R2 | **Box3D character mover insufficient** (stairs, slopes, ghost collisions — Erin lists ghost-collision mitigation as roadmap) | 3 | 3 | Own the controller: engine `CharacterMover` does its own shape-cast + slide loop (Quake-style) using Box3D casts only; use built-in mover only if it wins a 1-day bake-off | Custom mover is the plan of record, so this degrades to zero |
| R3 | **Slang → D3D11 toolchain friction** (slangc flags, cbuffer layout mismatches) | 2 | 3 | Week 1 spike: compile one vs/ps pair to DXBC, reflect, draw a triangle. Lock a shader interop header convention immediately | Author HLSL directly, keep `.slang` extension + syntax subset compatible; revisit post-slice |
| R4 | **Scope: 10-step loop is genuinely large** (quest+dialog+AI+vendor+save+streaming) | 4 | 5 | Ruthless cutline (doc 02); every system has a "floor" version defined; content plan uses ONE quest chain; weekly playable checkpoints | Cut order pre-agreed: shadows → audio polish → hotkeys → faction pricing tiers → second worldspace polish |
| R5 | **Streaming + persistence interaction bugs** (stable IDs vs spawned actors vs tombstones) | 3 | 4 | FormID + persistence designed first (doc 03 §8), save round-trip test harness from week 2, `SaveDiff` debug command | Reduce outdoor region to single always-loaded cell grid 3×3 |
| R6 | **Editor time sink** (5 tools required) | 4 | 3 | All tools are ImGui panels over the same JSON record store — one `RecordEditor` framework, 5 thin views. Quest/dialogue graphs = node list + links table first, pretty canvas second | Graph editors ship as structured-list editors (still fully functional, just not nodes-on-canvas) |
| R7 | **Ozz + Assimp skeleton mismatch** (bind pose/axis/units) | 3 | 3 | Use ozz's own gltf importer (ozz_gltf) for skeleton/clips instead of Assimp for *animated* meshes; Assimp only for static meshes | Bake via Blender export presets; document a required export profile |
| R8 | **Recast bake quality on kitbashed geo** | 2 | 2 | Bake from render meshes with walkable-only flag filter; editor rebake button + debug draw from day one | Hand-authored convex walkmesh volumes for the slice |
| R9 | **D3D11 + SDL3 interop gotchas** (swapchain resize, fullscreen) | 2 | 2 | SDL3 gives HWND via properties API; we own the swapchain. Handle resize week 1 | Fixed-size window for slice |
| R10 | **Custom containers eat week 1** | 3 | 3 | Implement only what's needed: TArray, THashMap (open addressing), TLinkedList (intrusive), TAtomic, String/StringView/Name. No allocator zoo: DefaultAllocator + ArenaAllocator only. Unit tests same day | Temporarily back THashMap with std::unordered_map privately (STL allowed in private code) — public API unchanged |
| R11 | Solo burnout / schedule slip | 3 | 4 | Weeks end in a *playable* state, never mid-refactor; Friday = integration+play day | 4-week plan has week-4 slack day + pre-agreed cut order (R4) |
| R12 | miniaudio + SDL3 device contention | 1 | 2 | miniaudio owns the device (WASAPI) directly; do NOT init SDL audio subsystem | miniaudio custom backend routed through SDL3 audio callbacks |

## C. Box3D research summary (required call-out)

**Findings (2026-07-19):**
- Repo: `github.com/erincatto/box3d` — by Erin Catto (Box2D author). Announced June 2026. **MIT license. Not GPL — approved.**
- Written in portable **C17, C API**, id/handle-based (`b3WorldDef` → `b3CreateWorld` → `b3WorldId`), zero external deps. Same design language as Box2D v3 — well suited to our no-exceptions, no-RTTI C++17 engine.
- Features confirmed in README/docs: convex hulls, capsules, spheres, **triangle meshes, height fields**, baked compounds, CCD, ray/shape casts, overlap queries, sensors, joints (revolute/prismatic/distance/spherical/weld/wheel/motor), **character mover**, contact/sensor events, multithreading hooks + optional internal scheduler, SIMD (SSE2/Neon), cross-platform determinism, recording/replay.
- Build: CMake, tag **v0.1.0**, documented FetchContent integration; `BOX3D_SAMPLES=OFF` for library-only. Requires C17 compiler (MSVC ok). Samples need C++20 — we don't build samples.
- Units: MKS, moving objects 0.1–10 m, world ≤ ~12 km — fine for our worldspace sizes (cells stream; physics world per worldspace instance).
- **Maturity: explicitly alpha.** Erin: "I still consider Box3D to be alpha software… tag v0.1 and build to v1.0." Docs are work-in-progress. PRs disabled (issues/discussions only).

**Verdict:** integrate now, pinned to `v0.1.0`, behind a hard engine boundary (`Physics.h` — no `b3*` type leaks outside `Source/Engine/Physics/`), with Jolt as the named contingency and a 2-day blocker budget (R1). What we consume is the most mature subset (static geometry + casts + mover + sensors); we do not depend on joints, vehicles, or determinism for the slice.

## D. Open questions parked (not blocking)

1. Post-slice: binary record cache format + pack files (deferred, see doc 02).
2. Post-slice: Linux backend choice (D3D11→? — likely keep Slang and add DXVK-native or a GL/Vulkan backend).
3. Post-slice: script layer (deferred by mandate).
