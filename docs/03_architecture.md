# 03 — System Architecture

## 0. Big picture

```
+--------------------------------------------------------------------------+
| Client.exe / Editor.exe                                                  |
|  +---------------------------------------------------------------+      |
|  | Game (quests, dialogue, AI, factions, inventory, economy,     |      |
|  |       player controller, HUD screens)                         |      |
|  +---------------------------------------------------------------+      |
|  | Engine (world/streaming, actors, assets, renderer, physics,   |      |
|  |         nav, anim, audio, UI core, input, console, save/mods) |      |
|  +---------------------------------------------------------------+      |
|  | Core (platform, memory, containers, string, math, hash, json, |      |
|  |       log/assert, reflection, jobs, FormID primitives)        |      |
|  +---------------------------------------------------------------+      |
|  ThirdParty: SDL3 | D3D11 | Box3D | Ozz | Recast | miniaudio |          |
|              ImGui(editor) | Assimp(editor) | stb | yyjson | Slang(tool) |
+--------------------------------------------------------------------------+
```
Dependency direction is strictly downward (Game→Engine→Core). Third-party types never appear in public headers except in the module that wraps them.

### Threads

```
Main thread      : sim tick (input→game→physics→anim pose extract→UI), owns world state
Render thread    : consumes RenderFrame packets (double-buffered), owns D3D11 device ctx
Asset/IO thread  : file IO, JSON parse, mesh/texture upload staging, file-watch (editor)
Audio            : miniaudio's own device thread (callback pulls from lock-free voice list)
Worker pool (N-2): job system used by anim sampling, navmesh bake (editor), Box3D tasks
```
Rule: cross-thread traffic is via SPSC/MPSC queues of POD packets or ref-counted immutable assets. No locks in the frame path except queue internals.

## 1. Core runtime & frame loop

```
int GameMain() {
    CoreInit();                  // memory, log, console, config cvars from user.cfg
    PlatformCreateWindow();      // SDL3
    RenderDevice::Create(D3D11);
    Subsystems: Assets, Physics, Nav, Anim, Audio, UI, Input, World, Save, ModDB
    ParseCommandLine();          // -console "coc TestCell" executes after main menu load
    while (!quit) {
        Input.Pump();            // SDL events -> action contexts
        Console.RunQueued();
        GameState.Tick(dt);      // state stack: MainMenu / Loading / Playing / Paused
        World.UpdateStreaming();
        Physics.Step(fixed 60Hz accumulator);
        Anim.Update();           // jobs
        UI.Update();
        RenderFrame* f = BuildRenderFrame();  // visibility cull + draw packets
        RenderQueue.Push(f);     // render thread consumes
    }
}
```
- Fixed-step physics @60 Hz with interpolation for render transforms.
- `GameState` is a small state stack, not a framework. Loading state runs async streams and shows loading UI.

## 2. Memory & allocators

- `Source/Core/Memory/`: `MemAlloc/MemRealloc/MemFree` route to mimalloc-style plain `malloc` initially (swap later), with counters per tag.
- `DefaultAllocator` — stateless, forwards to MemAlloc. Template default for all containers.
- `ArenaAllocator` — bump arena w/ scope reset; used for per-frame (RenderFrame packets, JSON parse temp) and loader scratch.
- Tagged tracking: `MemTag::Renderer, Assets, World, ...` — cvar `mem_stats` dumps table.
- No per-system heaps in v1. No STL containers in public headers (see doc 05).

## 3. Asset pipeline

```
SourceAssets/ (png, gltf, slang, wav, ttf)      [editor-visible, watched]
      | import (editor or first-run cook)
Data/Cooked/  (mesh .mbin + .json meta, dds/raw tex, dxbc shaders, ozz skeletons/clips)
      | AssetDB: path-hash -> AssetId, refcounted, async load on Asset/IO thread
Runtime: Handle<Mesh>, Handle<Texture>, ... resolve or return placeholder (pink tex, error mesh)
```
- **File-watch reimport**: editor watches `SourceAssets/`; on change, re-import, bump version, broadcast `AssetReloaded(id)` — renderer swaps GPU resource, world keeps handles (hot reload).
- Importers (editor-only, `#if EDITOR`): Assimp (static mesh), ozz_gltf (skeleton/clips), stb_image (+ mips), slangc subprocess (shaders), copy-through (wav/ttf/json).
- Records (game data JSON) are *not* assets; they go through ModDB (§7).

## 4. Renderer (D3D11 + Slang)

**Boundary pseudocode** (the only interface Game/Engine sees):
```cpp
// Engine/Render/RenderDevice.h  — no d3d types here
struct IRenderDevice {
    virtual BufferHandle  CreateBuffer(const BufferDesc&, const void* pData) = 0;
    virtual TextureHandle CreateTexture(const TextureDesc&, const void* pTexels) = 0;
    virtual ShaderHandle  CreateShader(const ShaderBlob& vs, const ShaderBlob& ps) = 0;
    virtual PipelineHandle CreatePipeline(const PipelineDesc&) = 0;  // shader+layout+blend+depth+raster
    virtual void Submit(const RenderFrame&) = 0;   // render thread executes
    virtual void Resize(u32 w, u32 h) = 0;
};
// RenderFrame = arena-allocated POD: camera, light list, array<DrawPacket>
// DrawPacket = { PipelineHandle, mesh vb/ib, cbuffer data offset, TextureHandle[4], xform }
```
- Backend `D3D11Device` lives entirely in `Engine/Render/D3D11/`; creates swapchain from SDL3 HWND (`SDL_GetPointerProperty(SDL_PROP_WINDOW_WIN32_HWND_POINTER)`).
- **Slang**: `.slang` files with `[shader("vertex")]`/`[shader("fragment")]` entries compiled by `slangc -target dxbc` at import; cbuffer layouts mirrored in a shared `ShaderInterop.h` generated by hand (v1) with static_asserts on sizes.
- Passes v1: opaque (front-to-back state-sorted), alpha-test, transparent (back-to-front), UI overlay pass (retained UI submits its own draw packets), debug lines. Shadow pass behind cvar when built.
- HL2 look: albedo × (ambient cube-ish hemispheric term + N·L per light), spec highlight, exp fog, brightness-boosted skydome.

## 5. Actor model

```cpp
// No ECS. Actor = identity + transform + fixed-slot components ("parts").
struct Actor {
    FormID       idBase;      // record that spawned it (template)
    RefID        idRef;       // stable instance id (see §7) — save identity
    Transform    xform;
    CellId       cell;
    u32          flags;       // bDead, bPersistent, bQuestItem, ...
    // Parts are plain members, nullable by design, no component registry:
    RenderPart*    pRender;    AnimPart*     pAnim;
    PhysicsPart*   pPhysics;   AIPart*       pAI;      // AIPart holds BT-lite state
    InventoryPart* pInventory; StatsPart*    pStats;   // hp, skills, level
    DialoguePart*  pDialogue;  UsablePart*   pUsable;  // doors, containers, buttons
};
```
- Actors are created from **records** (`ActorRecord`, `ItemRecord`, `DoorRecord`, `StaticRecord`…) by `ActorFactory::Spawn(FormID base, RefID ref, Transform)`.
- Virtual dispatch: one `IActorBehavior* pBehavior` per actor class kind (Player, NPC, Creature, Door, Container, Static, Projectile, TriggerVolume) — a small custom-RTTI enum `EActorKind` + static casts, no dynamic_cast.
- Update: actors register into per-need tick lists (AI list, anim list, physics-sync list) — no mega-update over every static.

## 6. World, worldspaces, streaming

```
WorldDB
 └─ Worldspace "Wasteland"   (exterior grid, cell size 160m)
 │    └─ Cell (i,j): refs list (RefRecord: base FormID + xform + overrides)
 └─ Worldspace "MerchantShop" (interior, single cell)
 └─ Worldspace "Dungeon01"    (interior, single cell)
```
- Streaming: ring of 3×3 cells around player (cvar). Load = async (records already in RAM; assets stream) → instantiate refs → add physics statics → attach navmesh tile. Unload = persist diffs to WorldState (in-memory save layer), destroy actors.
- **Interior transition** ("seamless" feel): `Door` usable has `teleportTarget {worldspace, pos, rot}`. On activate: begin async load of target worldspace's cell(s) → fade out ≤0.5 s → swap active worldspace (each worldspace owns its Box3D world + navmesh set) → fade in. Player never sees a load screen if assets are resident; loading UI only as fallback timeout.
- Persistent actors (quest NPCs, doors, vendors) exist even when their cell is unloaded (no render/physics parts; AI in low-LOD "off" mode).

## 7. Data, mods, FormIDs (data-first spine)

### 7.1 FormID system (pseudocode)

```cpp
// FormID: 32-bit. Top 8 bits = load slot of owning file at *this runtime*, low 24 = local id.
// Slot 0x00..0xFD: data files in load order. 0xFE: save-created. 0xFF: runtime temp (never saved).
struct FormID { u32 v; };            // packed, runtime-only meaning
struct RefID  { u64 v; };            // stable ref instance id: (FormID of REF record) or dynamic (see below)

// AUTHORING/SAVE canonical form is the pair ("FileName.json", localId) — never the packed u32.
// LoadOrder.txt: ["Base.json", "DemoMod.json", ...]
u32 SlotOf(fileName);                 // index in current load order
FormID Pack(fileName, localId)  { return SlotOf(fileName)<<24 | localId; }
CanonicalID Unpack(FormID f)    { return { loadOrder[f>>24].name, f & 0xFFFFFF }; }
// Saves store CanonicalID strings ("Base.json|0004A7") → remapped through Pack() at load.
// => load order can change between sessions without breaking saves; missing file => tombstone-drop + warn.

// Dynamic refs (spawned at runtime, e.g. dropped item, spawned enemy):
// RefID = 0xFE slot + monotonically increasing counter persisted in save header.
```
- Every record has `"id": "Base.json auto"` — editor assigns next-free local id; `"editorId": "PistolRusty"` for humans; lookups in code go through `Forms::Find("PistolRusty")` in dev, FormID in data.

### 7.2 Record store + load-order layering (pseudocode)

```cpp
// Record = one JSON object with "id", "type", "version", fields. Files are arrays of records.
LoadAll(loadOrder):
    for file in loadOrder:                       // ascending priority
        for rec in parse(file):
            fid = Pack(file, rec.localId or resolveOverride(rec))
            if rec.deleted: store[fid].tombstone = true; continue
            if store.contains(fid): store[fid] = MergeOverride(store[fid], rec)  // LAST WRITE WINS per record
            else store[fid] = rec
    // MergeOverride v1 = whole-record replace (Creation-Engine style). Field-level patch = post-slice.
    // Override syntax in a mod file: {"override": "Base.json|0004A7", ...full new record body...}
ApplySavePatch(saveWorldState):                  // highest priority, after all mods
    same algorithm, slot 0xFE semantics, tombstones honored
Diagnostics: every override logs (file, editorId, winner) → console `data.conflicts` dumps table.
```

### 7.3 Save architecture — split files, merge flow (pseudocode)

```
SaveGame "MySave01/" (a folder, human-diffable JSON in v1)
 ├─ header.json         (version, timestamp, playtime, player worldspace+pos, dynamicIdCounter, load order snapshot)
 ├─ world_global.json   (global world state: game hour/day, weather seed, global vars, faction reps)
 ├─ ws_Wasteland.json   (per-worldspace: ref diffs, dynamic spawns, tombstones)
 ├─ ws_Dungeon01.json
 ├─ inv_player.json     (player inventory + equips)
 ├─ inv_actors.json     (per-RefID inventories: NPCs, chests, vendors w/ restock timestamps)
 ├─ player.json         (progression: level, xp, skills, perks, hp; NO position — that's header/worldstate)
 ├─ quests_world.json   (world-side quest effects: doors unlocked by quests, spawned quest actors)
 └─ quests_player.json  (per-quest: stage, objective counters, journal entries)

SAVE:  for each loaded cell: FlushCellDiffs()      // compare live actors vs record baseline
       WorldState (in-memory diff layers, already maintained on unload) → serialize each file
       Atomic: write to MySave01.tmp/ then folder-swap rename.
LOAD:  read header → validate load order (missing mods: warn, strip their records via tombstone-drop)
       ModDB.LoadAll() → ApplySavePatch(worldstate files) → spawn player from player.json+header
       → stream target worldspace → per-cell instantiate = records ⊕ save diffs ⊕ tombstones
```

### 7.4 Actor persistence, corpses, tombstones (pseudocode)

```cpp
OnActorDeath(a):
    a.flags |= bDead;  DropAIAndCollisionToRagdollFreeCorpse(a);   // corpse = usable container
    WorldState.RecordDiff(a.idRef, {bDead:true, xform, inventory});  // corpse persists forever in v1
OnCellUnload(cell):
    for a in cell.actors:
        if a.IsDefaultState(): continue                 // no diff = no save entry (keeps saves small)
        WorldState.RecordDiff(a.idRef, DiffVsBaseline(a))
OnActorPermanentlyRemoved(refId):                        // consumed quest item, scripted removal
    WorldState.Tombstone(refId)                          // {"ref":"...", "deleted":true}
OnCellLoad(cell):
    for refRec in cell.refs:
        if WorldState.IsTombstoned(refRec.id): continue
        a = Spawn(refRec);  if diff=WorldState.Find(a.idRef): ApplyDiff(a, diff)   // dead stays dead
    for dyn in WorldState.DynamicSpawnsIn(cell): SpawnDynamic(dyn)
```
- **PlayerState vs WorldState separation is structural**: `player.json`+`inv_player.json`+`quests_player.json` never contain RefIDs of world actors except as CanonicalID references; world files never contain player stats. Enforced by serializer ownership, tested by `save.validate`.

## 8. Quests & dialogue

- `QuestRecord`: stages[] each with objectives[] (`{type: kill|collect|talkto|goto, target: FormID|editorId, count}`), `onEnter` actions (give item, set global, move actor), conditions (`{quest, stageAtLeast}`, `{repAtLeast}`, `{hasItem}`).
- Quest engine = event-driven: gameplay raises `EventKill{base,ref}`, `EventItemAcquired`, `EventTalkedTo`, `EventEnterTrigger`; active objectives subscribe by type. No polling.
- `DialogueRecord`: nodes[] `{id, speakerLine, voice?, responses[]: {text, conditions[], actions[], next}}`. Actions reuse quest action structs. Barter/EndDialogue are actions.
- Both edited as graphs in editor; stored as flat arrays + next-links (graph canvas optional, R6).

## 9. AI & factions

- BT-lite: hand-rolled state machine per `EAIState {Idle, Patrol, Alert, Combat, Flee, Dead}` with per-state update fns — no behavior-tree framework in v1.
- Perception: 2 Hz tick — sight (distance + FOV cone + raycast LOS), damage events instant.
- Faction: `FactionRecord {editorId, relations: [{faction, disposition}]}`, actor has member list; player rep per faction stored in `world_global.json`. Aggro check: effective disposition = min(faction relation, playerRep tier). Thresholds per doc 02.
- Nav: Detour `findStraightPath` + capsule steering; repath at 1 Hz or on target cell change.

## 10. Inventory & economy

- `InventoryPart`: `TArray<ItemStack>`; `ItemStack {FormID item, count, TArray<KV> meta}` (meta: {"health": "0.9"}, {"modifier": "Legendary"}).
- Equip slots: enum-indexed fixed array; equipping swaps render attachment + stat mods.
- Vendor: `VendorRecord {container ref, buyCategories, restockHours, priceMult}`. Price fn in one file: `Price(item, bBuying) = value * spread(bBuying) * BarterCurve(skill) * RepTier(faction)`.

## 11. Animation (Ozz), Nav (Recast), Physics (Box3D), Audio (miniaudio)

- **Ozz**: skeleton+clips imported offline; runtime `AnimPart {playback ctx, blend tree: locomotion 1D + upper-body override layer}`; sampling jobs on workers; pose → matrix palette → skinning cbuffer.
- **Recast**: editor-only bake (`NavBake` module, `#if EDITOR`): gather cell static geo → rcBuild pipeline → save `.navtile` per cell; runtime Detour navmesh w/ per-cell tile add/remove on stream.
- **Box3D** (all usage inside `Engine/Physics/`): one `b3World` per active worldspace; static tri-mesh per cell (baked from render geo at import, cached); character = engine `CharacterMover` (capsule shape-cast slide, step offset, ground snap); guns = raycast; triggers = sensors; loot props = dynamic bodies. Fixed step 60 Hz, `b3World_Step` with internal scheduler v1 (hook our jobs later).
- **miniaudio**: high-level engine API `Audio::Play2D(sound)`, `Play3D(sound, pos)`, `SetListener(xform)`; miniaudio `ma_engine` w/ spatializer, WASAPI exclusive of SDL (SDL audio subsystem not initialized). Sounds are assets (wav). Cell ambient = looping handle swapped on worldspace change.

## 12. UI, input, console

- **Retained UI**: `Widget` tree (Panel, Image, Label, Button, List, Grid-less ItemList), styles from JSON, stb_truetype atlas (per-size baked), UI renders via same DrawPacket path with scissor. Screens are C++ classes owning widget subtrees; data-binding = explicit `Refresh()` calls, no reactive framework.
- **Input** (pseudocode):
```cpp
// InputAction "Fire", "Move" (vec2), "Interact"... InputContext = set of bindings.
// Contexts stack: Gameplay < Dialogue < Menu < Console (top consumes).
struct Binding { EKey key; EActionTrigger trig; float scale; };   // trig: Pressed/Released/Held/Axis
InputMap (JSON, user-overridable in user_input.json):
  { "context": "Gameplay", "action": "Fire", "key": "MouseLeft", "trigger": "Pressed" }
Pump(): for sdlEvent: for ctx in stack(top→bottom): if ctx.Consume(event, outActions) break;
Game code: if (Input.WasTriggered("Interact")) ...   or bind delegate at part init.
```
- **Console** (pseudocode):
```cpp
struct ConVar { const char* szName; const char* szHelp; f32/i32/string value; u32 flags; callback; };
struct ConCommand { const char* szName; fn(args); };
// Static registration: CONVAR(g_fov, "fov", 75.f, "Vertical FOV");  → linked list at static init
// (no dynamic init order issues: intrusive list head is a function-local static).
Console.Exec("fov 90"); Exec lines from: startup cfg, command line (-console "..."), UI, editor launch.
Cvar flags: Archive (saved to user.cfg), Cheat, ReadOnly.
```

## 13. Editor

- Same Engine compiled with `EDITOR=1` (separate static lib variant), ImGui docked shell.
- Panels: Viewport (render into texture + picking via raycast), Outliner/cell browser, Properties (reflection-driven: `PROP()` macro metadata), Record browsers (Item/Quest/Dialogue editors are filtered record views + custom detail panels), Navmesh panel, Import log.
- No PIE: toolbar "Run Game" → spawns `Client.exe -editor-pipe -console "coc <currentCell>"`.
- File watch: `ReadDirectoryChangesW` on Asset/IO thread (wrapped in Platform).

## 14. Reflection (minimal)

```cpp
#define PROPS(Type) static const PropInfo* Props();   // declared in type
#define PROP(field, flags)  { #field, offsetof(T, field), TypeOf(field), flags }
// Used for: editor property grids, record JSON <-> struct marshal, save diff of parts.
```
No codegen; tables are hand-maintained next to the struct. Custom RTTI = `EActorKind`/`ERecordType` enums + kind checks.
