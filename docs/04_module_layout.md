# 04 — Module / Folder Layout & Dependency Rules

## Repository layout

```
sdl_rpg/
├─ CMakeLists.txt              # root: options, toolchain flags (no-exceptions/no-RTTI), subdirs
├─ CMakePresets.json           # windows / windows-release presets
├─ cmake/
│   ├─ Deps.cmake              # all FetchContent declarations + pins (single place)
│   └─ CompilerFlags.cmake     # /W4 /WX-, /EHs-c-, /GR-, x64 checks
├─ docs/                       # these documents
├─ Source/
│   ├─ Core/                   # LIB Core  — depends on: nothing (libc, Win32 inside Platform only)
│   │   ├─ Platform/           # OS wrap: fs, time, threads, file-watch, dyn-lib, HWND bridge
│   │   ├─ Memory/             # MemAlloc, DefaultAllocator, ArenaAllocator, tags
│   │   ├─ Containers/         # TArray, THashMap, TLinkedList, TAtomic, TSpan
│   │   ├─ String/             # String, StringView, Name (interned), fmt-lite
│   │   ├─ Math/               # Vec2/3/4, Quat, Mat44, Transform, AABB, rng
│   │   ├─ Hash/               # Hash::Fnv1a64, Hash::Crc32 (allowed narrow namespace)
│   │   ├─ Json/               # JsonDoc wrapper over vendored yyjson (yyjson never in headers)
│   │   ├─ Reflect/            # PROP macros, PropInfo
│   │   ├─ Jobs/               # worker pool, JobHandle, parallel-for
│   │   └─ Debug/              # Log, FatalAssert (ships enabled), crash dump hook
│   ├─ Engine/                 # LIB EngineRuntime + LIB EngineEditor (same sources, EDITOR=0/1)
│   │   ├─ Assets/             # AssetDB, handles, async loader, hot reload
│   │   ├─ Import/             # #if EDITOR: Assimp, stb_image, slangc driver, ozz_gltf driver
│   │   ├─ Render/             # IRenderDevice, RenderFrame, passes, materials, debug draw
│   │   │   └─ D3D11/          # the ONLY dir including <d3d11.h>
│   │   ├─ Physics/            # the ONLY dir including <box3d/...>; CharacterMover
│   │   ├─ Nav/                # Detour runtime; NavBake #if EDITOR (Recast)
│   │   ├─ Anim/               # the ONLY dir including ozz headers
│   │   ├─ Audio/              # the ONLY dir including miniaudio.h
│   │   ├─ World/              # WorldDB, Worldspace, Cell, streaming, doors/transitions
│   │   ├─ Actor/              # Actor, parts, factory, tick lists, EActorKind
│   │   ├─ Data/               # ModDB, records, FormID/RefID, load-order layering
│   │   ├─ Save/               # split-file save/load, WorldState diff layers, tombstones
│   │   ├─ Input/              # actions, contexts, SDL event pump
│   │   ├─ Console/            # ConVar/ConCommand registry, console exec, cfg files
│   │   └─ UI/                 # retained widgets, font (stb_truetype), screen stack
│   ├─ Game/                   # LIB GameRuntime/GameEditor — Fallout-like gameplay
│   │   ├─ Player/             # controller, camera, interaction, progression/perks
│   │   ├─ AI/                 # states, perception, faction logic
│   │   ├─ Quests/             # quest engine, journal
│   │   ├─ Dialogue/           # runtime dialogue player
│   │   ├─ Items/              # inventory, equip, loot, containers
│   │   ├─ Economy/            # vendor, pricing
│   │   ├─ Combat/             # weapons, damage, projectiles/hitscan, melee
│   │   └─ Screens/            # HUD, menus, inventory/barter/dialogue/journal/perk UIs
│   ├─ Client/                 # EXE Client — main(), game state stack, cmdline
│   ├─ Editor/                 # EXE Editor — ImGui shell + 5 tools (only place including imgui)
│   └─ Tests/                  # EXE CoreTests — container/string/formid/save unit tests
├─ SourceAssets/               # authored sources (png/gltf/slang/wav/ttf) — watched by editor
├─ Data/
│   ├─ Base/                   # base game records: *.json (items, actors, quests, cells, ...)
│   ├─ Mods/DemoMod/           # demo override mod
│   ├─ Cooked/                 # import output (gitignored)
│   └─ LoadOrder.txt
└─ Shaders/                    # .slang sources (also watched)
```

## Dependency rules (enforced by CMake target_link + reviews)

1. `Core` depends on nothing in-repo. Win32/`<windows.h>` appears **only** under `Core/Platform/` (+ Render/D3D11 for D3D itself).
2. `Engine` → `Core` only. `Game` → `Engine`, `Core`. `Client`/`Editor` → `Game` and down. `Tests` → any.
3. Third-party includes are confined to the wrapping module dir (table in layout above). A `.cpp` outside `Engine/Render/D3D11/` including `<d3d11.h>` is a build-review failure.
4. No `#if EDITOR` in `Core`. `Engine`/`Game` may use it; editor-only *files* go in `Import/` or `Editor/` rather than ifdef-riddling shared files when possible.
5. Public headers: engine types only — no STL types, no third-party types, no `std::` tokens (doc 05 §STL boundary).
6. Records/data flow one way: `Data/` JSON → ModDB → systems. Systems never write `Data/` at runtime (saves go to `%USERPROFILE%\Saved Games\sdl_rpg\`). The **editor** writes `Data/Base/` (it is the authoring tool).
7. `Game` must not include from `Engine/*/D3D11|Physics internals` — only module public headers (each module has `Public.h`-style umbrella or top-level headers; internals live in `Private/` subfolders as they grow).

## Build targets

| Target | Type | Defines | Links |
|---|---|---|---|
| Core | static | — | (none) |
| EngineRuntime | static | `EDITOR=0` | Core, SDL3, box3d, ozz, recast(detour only), miniaudio |
| EngineEditor | static | `EDITOR=1` | Core, SDL3, + assimp, recast(full), imgui |
| GameRuntime / GameEditor | static | matches engine variant | Engine variant |
| Client | exe | `EDITOR=0` | GameRuntime |
| Editor | exe | `EDITOR=1` | GameEditor, imgui backends |
| CoreTests | exe | — | Core, EngineRuntime(Data/Save only usage) |

Configs: `Debug` (asserts+checks, /Od), `Dev` (default: /O2 + asserts), `Ship` (/O2, fatal asserts remain enabled per policy, logging minimal).
