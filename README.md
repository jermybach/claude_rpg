# sdl_rpg

Custom C++17 engine + editor for a Fallout-like RPG vertical slice.
SDL3 · D3D11 · Slang · Box3D · Ozz · Recast/Detour · miniaudio · ImGui (editor only).

## Build (Windows, VS 2026 x64)

```
cmake --preset windows
cmake --build --preset windows-debug
build\windows\Debug\CoreTests.exe
build\windows\Debug\Client.exe        # SDL window; ~ console later; ESC quits
```

## Read first

| Doc | What |
|---|---|
| [docs/01_assumptions_risks.md](docs/01_assumptions_risks.md) | assumptions, risk register, Box3D research verdict |
| [docs/02_scope_mvp.md](docs/02_scope_mvp.md) | MVP cutline, anti-scope, slice exit criteria |
| [docs/03_architecture.md](docs/03_architecture.md) | system architecture + pseudocode specs (FormID, layering, saves, tombstones, renderer, input, console) |
| [docs/04_module_layout.md](docs/04_module_layout.md) | folder layout + dependency direction rules |
| [docs/05_coding_standards.md](docs/05_coding_standards.md) | Hungarian policy, namespaces, STL boundary, asserts |
| [docs/06_sprint_plan.md](docs/06_sprint_plan.md) | day-level 4-week plan (D1–D24) with acceptance criteria |
| [docs/07_content_plan.md](docs/07_content_plan.md) | slice content: world, NPCs, items, quest chain |
| [docs/08_testing_debugging.md](docs/08_testing_debugging.md) | tests, overlays, save validation, mod conflict diagnostics |

Every subsystem header carries a `TODO ROADMAP` block keyed to sprint days (D1–D24).
Third-party deps are pinned + license-checked in [cmake/Deps.cmake](cmake/Deps.cmake); heavy ones are
gated behind `SDLRPG_WITH_*` options that switch ON at their sprint day.
