# 02 — MVP Cutline vs Anti-Scope

Rule: **every line item below is either in the slice or explicitly deferred.** If a new idea appears mid-sprint, it goes to the deferred list unless it replaces something of equal cost.

## A. MUST BUILD (the slice)

### Core loop (all 10 steps, no exceptions)
accept quest → traverse → reach destination → kill enemies → loot → obtain quest item → return → complete + XP + level + perk → vendor buy/sell → repeat (second radiant-ish quest re-uses same dungeon).

### Systems floor (the *minimum* version that ships)

| System | Floor version in slice |
|---|---|
| Renderer | D3D11 forward, blinn-phong, vertex-lit ambient + up to 4 dynamic point/spot lights per object, fog, skydome, simple shadow map for sun **only if week 3 is green** |
| Meshes | Static glTF2 via Assimp import → engine mesh JSON+bin; skinned via ozz_gltf pipeline |
| Animation | Ozz playback + 1D locomotion blend (idle/walk/run) + upper-body aim/attack layer + hit react; no IK |
| Physics | Box3D: static tri-mesh world collision, capsule character mover (custom slide loop), raycasts for guns/interact, sensor triggers for doors/quest volumes; dynamic props ≤ 20 (loot cans etc.) |
| AI | Patrol (waypoint loop), idle, combat (chase + attack in range + simple strafe), flee <15% hp for civilians; perception: sight cone + damage events; faction check on aggro |
| Nav | Recast solo-mesh bake per cell grid in editor; Detour crowd-less `findPath` + steering; no dynamic obstacles |
| Quests | Data-driven quest records: stages, objectives (kill/collect/talkto/goto), conditions on stage advance, XP reward; journal UI list |
| Dialogue | Node graph: NPC line → player choices → conditions/actions (start quest, advance stage, open barter, end); camera zoom-in, no lip sync, text + optional one-shot VO wav |
| Inventory | Gridless list w/ categories, equip slots (weapon, armor, 4 misc), item weight/value, key-value metadata; container transfer UI; corpse looting |
| Combat | Hitscan pistol + rifle (projectile *record* supports speed, hitscan flag true for slice), grenade-free; melee: unarmed punch + weapon bash; damage types physical/kinetic/energy as data; stagger **event emitted**, no stagger behavior |
| Factions | Reputation float per faction; thresholds: <-50 attack on sight, <-10 no trade, ≥+25 vendor discount tier; membership list per actor |
| Economy | Vendor buy/sell UI; price = base × barterSkill curve × repTier × buy/sell spread; vendor restock on 24h game-hour timer |
| Player | FPS-style controller (walk/run/jump/crouch), interact prompt, health, XP/level, perks: pick 1 of 3 per level (data-driven perk records w/ stat mods) |
| World | 1 outdoor region (~800×800 m, 5×5 cells of 160 m), 1 town hub inside it, 1 interior merchant shop, 1 interior dungeon; doors = seamless-style fade transitions; cell streaming ring radius 1 |
| Saves | Full split-file save/load per doc 03 §8; quicksave/quickload; `coc` templated test save |
| Mods | Load-order JSON layering, last-write-wins per record, override + delete tombstones, one demo mod that retextures + repositions + adds an item |
| UI | Retained-mode: main menu, loading screen, HUD (health/xp/crosshair/interact/quest tracker), inventory, barter, dialogue, journal, perk picker, console. stb_truetype font atlas |
| Input | Action/context remapping (Enhanced-Input-lite), rebind UI **deferred** — remap via JSON + console |
| Console | ConVar/ConCommand registry, `coc`, `tgm`, `player.additem`, `setstage`, `save/load`, `tdt` overlays, etc. |
| Editor | 5 tools: world placement (gizmo-lite: translate/rotate/snap), navmesh bake button + preview, quest editor, dialogue editor, item DB editor; file-watch auto reimport; launches game with `-console "coc TestCell"` |
| Audio | miniaudio: 2D UI sounds, 3D positional one-shots (gunfire, footsteps-lite, hits), looping ambient bed per cell, no music system (single looping track ok) |

## B. ANTI-SCOPE (deferred — do not build in the 4 weeks)

**Hard NO for the slice** (revisit post-slice):
- Scripting/VM of any kind (mandated deferral)
- Binary/pack runtime data format; JSON perf work beyond lazy-load
- PBR, deferred rendering, SSAO, decals, particles beyond a billboard muzzle-flash/blood-puff, skeletal ragdolls
- Cloth, vehicles, ladders, swimming, sprint-stamina, sneaking/detection meters
- Recast dynamic obstacles, Detour crowd, off-mesh links, jump links
- Dialogue camera cinematics, lip sync, voice pipeline beyond "play wav if present"
- Companion/follower AI, schedules/sandboxing (NPCs stand or patrol; merchant has 2 idle markers)
- Weapon mods/attachments, durability, crafting, ammo *types* (single ammo pool per weapon record)
- Radiant quest generation (2nd quest is hand-authored re-use)
- Persistent world-object physics state in saves (only inventories/actors/quest/doors persist; dropped physics props persist as position+item ref)
- Localization plumbing beyond "all strings come from records" discipline
- Rebinding UI, gamepad (keyboard/mouse only; input system *design* supports pads later)
- Settings menu beyond console-backed cvars + a minimal video/audio panel if time allows
- Multiplayer anything, determinism reliance
- LOD system (distance cull + fog only), imposters, occlusion culling (frustum cull only)
- Editor undo beyond single-level (full undo stack post-slice); multi-select; prefab system
- Asset versioning/migration tooling (schema `version` int written, migration code deferred)
- Achievements, photo mode, etc.

**Cut order if behind schedule** (pre-agreed, cut from top):
1. Sun shadow map (flat ambient look is acceptable HL2-era)
2. Audio beyond gunfire/UI clicks
3. Hotkeys 1–9
4. Faction *pricing* tiers (keep aggro tiers)
5. Second quest
6. Town fake-building exteriors count (5 → 2)

## C. Definition of "playable slice" (exit criteria)

1. Fresh clone → `cmake --preset windows` → build → `Client.exe` reaches main menu in <5 s debug.
2. New Game → intro cell → complete quest chain (both quests) → level up twice → buy armor from vendor — all without console use, in <20 min, zero crashes.
3. Quit to desktop at any point, relaunch, Continue → state identical (position, inventory, quest stage, corpses, opened doors, vendor stock).
4. Demo mod in `Data/Mods/DemoMod/` visibly overrides base records; removing it + loading save shows tombstone/absent-ref handling without crash.
5. Editor: place a crate in town, save, bake navmesh, relaunch game, crate is present and walkable-around; edit an item price, hot-reload shows in vendor.
6. All 5 editor tools function on the shipped data.
7. `coc DungeonCell` from main-menu console lands in dungeon with template save in <10 s.
