# 08 — Testing & Debugging Plan

## A. Unit tests (`CoreTests.exe`, no window, runs in CI-able mode)

Tiny in-repo harness (`TEST(name){...}` macro, no gtest — keeps deps zero):
- Containers: TArray growth/insert/erase/move-only types; THashMap churn (insert/erase 100k, tombstone reuse); TLinkedList intrusive add/remove; TAtomic ops; String small-buffer + append + format; Name interning identity.
- Memory: arena scope reset, tag counters balance to zero at shutdown.
- Json: parse/write round-trip, malformed-input rejection (no crash, error path).
- Math: quat/matrix identities, transform compose/invert.
- **FormID**: pack/unpack, canonical remap under reordered/missing load order, dynamic id allocation across save round-trip.
- **ModDB layering**: golden 3-file fixture — base, mod A, mod B: override wins, tombstone deletes, `data.conflicts` output matches golden text.
- **Save round-trip (headless)**: build tiny world in memory → mutate (move ref, kill actor, take item, set quest stage) → save → fresh load → assert identical WorldState diff set. This is the single most valuable test in the project (guards R5).
- Input map: JSON binding → synthetic SDL events → expected actions fired per context stack.
- Pricing: barter/rep tier table golden values.

Cadence: run on every push (D1 onward); save round-trip test extended every time a new persisted field is added.

## B. Integration / runtime self-checks

- `save.validate` ConCommand: after any load — every RefID resolves or is tombstoned; no world-file references into player files and vice versa; inventory counts ≥ 0; quest stages exist in records; dangling FormIDs logged with source file.
- `data.conflicts`: dump layering table (record, winning file, overridden files) — run after content day and after DemoMod work.
- `world.audit`: live actors vs cell ref lists — orphans/leaks after streaming soak (auto-run by `world.soak N` which teleports through all cells N times).
- Boot smoke: `Client.exe -smoke` → load menu, `coc TestCell`, quicksave, quickload, quit; exit code nonzero on assert/log-error. Run before every push from D12.

## C. Debug overlays (all cvar-gated, all cheap)

| Cvar | Shows |
|---|---|
| `r_stats` | fps, frame ms (sim/render), draw calls, tris |
| `mem_stats` | per-tag bytes/allocs |
| `phys_debug` | Box3D shapes, mover capsule, contacts, casts |
| `nav_debug` | navmesh tiles, active paths, steering targets |
| `ai_debug` | state name over head, perception cones, target lines |
| `combat_debug` | damage numbers, hit locations, aggro list |
| `stream_debug` | cell grid, loaded ring, pending loads |
| `ui_debug` | widget bounds, focus, hit-test |
| `anim_debug` | skeleton bones, active blend weights |
| `tdt` | master toggle: fps + pos + cell + worldspace one-liner |

Plus console commands: `tgm` (god), `tcl` (no-clip), `player.additem <id> <n>`, `player.setlevel`, `setstage <quest> <n>`, `getstage`, `player.placeatme <id>`, `kill`, `resurrect`, `coc <cell>`, `setrep <faction> <v>`, `save/load <name>`, `reload.data` (re-run ModDB layering live).

## D. Data patch / mod conflict diagnostics

- Loader logs one line per override: `[DATA] WpnPipePistol: DemoMod.json overrides Base.json`.
- Unknown fields in records: warn once per (type, field) — catches typos, tolerates forward-compat.
- Missing FormID target at reference time: placeholder item/actor ("MISSING" pink box) rather than skip — visible in-world, logged; `data.missing` lists all.
- Save loaded with absent mod: records from that slot dropped with per-record log; `save.validate` reports count; game continues (Bethesda behavior).

## E. Crash & assert handling

- FATAL_ASSERT (all builds): log flush → minidump via `MiniDumpWriteDump` → message box with assert text + dump path.
- D3D11 debug layer on in Debug/Dev; `dxgi` live-object report at shutdown must be clean (checked D4, re-checked weekly).
- Log file per run in `Saved Games/sdl_rpg/Logs/`, ring-buffer mirrored into in-game console.

## F. Play-feel checkpoints (manual, scheduled in sprint)

- D10 mover feel-pass checklist: stairs, slopes, edge slide, jump-grab-free, crouch under, no jitter vs walls.
- D15 gunfeel: fire rate, tracer, hit flash, kill feedback, corpse loot within 2 interactions.
- D22+: full loop timing (<20 min), difficulty (die ≤2 times expected path), economy sanity (loot from Q1 affords armor tier 1, not tier 2).
