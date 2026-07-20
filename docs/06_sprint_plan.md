# 06 — 4-Week Sprint Plan (day-level)

Cadence: 6 working days/week (D1–D6), Sunday off. Every week ends **playable** (never mid-refactor). "AC" = acceptance criteria. Day numbering continues across weeks (D1–D24).

## Week 1 — Skeleton that draws, plays sound, and obeys the console

| Day | Work | AC |
|---|---|---|
| D1 | Repo + CMake presets + Core lib: types, MemAlloc/tags, DefaultAllocator, ArenaAllocator, Log, FATAL_ASSERT, TArray, TSpan | CoreTests green: TArray push/insert/remove/grow, arena reset |
| D2 | THashMap, TLinkedList (intrusive), TAtomic, String/StringView/Name, Hash, JsonDoc (yyjson vendored), math (Vec/Quat/Mat44/Transform) | CoreTests green incl. hashmap collision/erase churn, json round-trip |
| D3 | SDL3 window + main loop + Input pump (raw stage) + Console core (ConVar/ConCommand registry, exec, user.cfg) + in-game console UI stub (line + log dump via debug text) | `Client.exe` opens window; `~` toggles console; `quit`, `fov 90` work |
| D4 | D3D11 device/swapchain/backbuffer via SDL3 HWND; IRenderDevice boundary; clear + debug-line pass; render thread + RenderFrame double buffer | Spinning wireframe cube @ vsync; resize works |
| D5 | Slang toolchain spike: slangc→DXBC at "import", mesh vb/ib, ShaderInterop.h, textured lit cube (blinn-phong, 1 light, fog cvars) | Textured cube w/ `r_fog*` cvars live; shader edit→rerun script→new look |
| D6 | Asset thread + AssetDB handles + stb_image textures + Assimp static mesh import (editor-less CLI cook for now); miniaudio init + Play2D; FPS fly camera | Load kitbash gltf scene; click = `ui_click.wav`; **checkpoint: walk-through-walls explorable scene** |

**Week-1 DoD:** cvar-driven renderer drawing imported meshes, console functional, tests green, no D3D leaks on exit (debug layer clean).

## Week 2 — Data spine, world, physics body, actors, saves

| Day | Work | AC |
|---|---|---|
| D7 | FormID/RefID + LoadOrder + ModDB layering (last-write-wins, tombstones, `data.conflicts`) + record schemas (Item/Static/Actor/Door/Cell/Worldspace) | Unit tests: 3-file layering, override, delete, canonical↔packed remap with reordered files |
| D8 | WorldDB + worldspaces + cell grid + streaming ring + ref instantiation (render-only actors); `coc` command | `coc TestCell` loads cell ring; crossing boundary streams neighbors (log proof) |
| D9 | Box3D integration: world per worldspace, cooked static tri-mesh per cell, debug draw; raycast query wrapper | Debug-draw collision matches visuals; `phys_debug 1` overlay |
| D10 | CharacterMover (capsule shape-cast slide + step + ground snap) + player controller v1 (walk/run/jump/crouch) + interact raycast + Usable part (doors/containers stub) | Feels-pass: stairs, 45° slopes, no wall-catch; door activate teleports worldspace w/ fade |
| D11 | Actor parts fleshed out (Stats, Inventory data, Usable) + ActorFactory from records + persistent actors; WorldState diff layer (cell unload flush) | Spawn NPC record; leave/return cell → moved crate position persists in-session |
| D12 | Save/Load v1: full split-file write/read, header, atomic swap, quicksave F5/F9, `save.validate`; template coc save | **Checkpoint:** save → quit → relaunch → continue = identical world (crate, door open state, player pos) |

**Week-2 DoD:** data-driven world with physics walking + persistence round-trip test in CoreTests (headless world).

## Week 3 — Combat, AI, animation, quests, dialogue, inventory

| Day | Work | AC |
|---|---|---|
| D13 | Ozz pipeline (skeleton/clips cook) + AnimPart playback + locomotion 1D blend + skinning path | Rigged placeholder NPC walks a waypoint loop, blends idle↔walk |
| D14 | Recast bake (CLI/editor fn) + Detour runtime + AI Patrol/Idle states + perception (sight/damage) | NPC patrols navmesh, spots player crossing cone (`ai_debug` overlay shows states) |
| D15 | Combat: health/damage types, hitscan weapon fire (muzzle flash billboard, tracer line, hit fx), unarmed punch + bash, death → corpse container, stagger event emitted | Kill patrolling NPC; corpse lootable; damage numbers in `combat_debug` |
| D16 | AI Combat/Flee states + factions/reputation (aggro tiers) + friendly-fire aggro | Raider attacks on sight; townsfolk neutral until hit; rep < -50 town turns hostile |
| D17 | Retained UI core (widgets/font/screens) + HUD + inventory screen + container/loot UI + equip slots + hotkeys 1–9 (if green) | Loot corpse → equip pistol via inventory → HUD ammo/health live |
| D18 | Quest engine (stages/objectives/events) + journal UI + dialogue runtime + dialogue UI; XP/level/perk picker | **Checkpoint:** talk → accept fetch quest → kill → loot quest item → return → complete → level → pick perk |

**Week-3 DoD:** the 10-step loop is completable end-to-end with placeholder content (vendor via console-give money).

## Week 4 — Vendor, editor tools, content build, polish, ship the slice

| Day | Work | AC |
|---|---|---|
| D19 | Vendor/barter UI + pricing (barter skill, rep tiers) + restock timer; buy/sell round-trips inventory+gold | Sell loot, buy armor, prices shift with rep cvar override |
| D20 | Editor shell (ImGui, EngineEditor lib) + viewport render-to-texture + world placement tool (pick/translate/rotate/snap/save cell JSON) + file-watch auto reimport | Place crate in town, save, run game via toolbar `coc` — crate present; edit png → auto reimport hot-swaps |
| D21 | Editor: item DB editor + quest editor + dialogue editor (record grid + detail forms + link pickers); navmesh bake button + preview | Author a new item + attach to vendor without touching raw JSON; rebake dungeon navmesh in-editor |
| D22 | **Content day:** build outdoor region, town, shop interior, dungeon from kitbash; place NPCs/patrols/loot/doors; author quest chain + dialogue (per doc 07) | Full slice playable start→finish per doc 02 §C item 2 |
| D23 | Demo mod + mod conflict diagnostics pass; save-compat pass (mod removed mid-save); audio pass (ambients, footsteps, combat); loading screens/main menu art | Doc 02 §C items 3–4 pass; DemoMod visibly works |
| D24 | Buffer/polish: bug triage, feel tuning (mover, gun feedback), shadow map **only if all green**; tag `v0.1-slice`; record capture video | Full DoD below |

**Slice Definition of Done:** all 7 exit criteria in doc 02 §C pass on a clean machine profile (fresh clone, no dev cruft), 30-min play session crash-free, `save.validate` clean, `data.conflicts` clean on base+demo mod.

## Standing daily rules
- First 30 min: play yesterday's build (`coc` straight in). File bugs as `// TODO(bug):` + list in docs/BUGS.md.
- Push compiling code daily; CoreTests must pass before any push.
- Any Box3D blocker: 2-day budget → escalate to Jolt fallback (R1).
- Scope pressure → consult cut order (doc 02 §B) — no improvising cuts.
