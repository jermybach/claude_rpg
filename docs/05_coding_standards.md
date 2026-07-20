# 05 — Coding Standards

C++17. 64-bit only. Exceptions OFF (`/EHs-c-`, no throw/try/catch anywhere). RTTI OFF (`/GR-`, no dynamic_cast/typeid — use `EActorKind`/`ERecordType` + checked casts).

## 1. Naming & Hungarian (hybrid policy)

**Apps Hungarian first** — the prefix encodes *what the value means*, not just its machine type. **Systems Hungarian fallback** when no meaningful app-prefix exists.

### Apps Hungarian prefixes (preferred where meaningful)
| Prefix | Meaning | Example |
|---|---|---|
| `c` | count of something | `cEnemies`, `cbBuffer` (count of bytes) |
| `i` | index into a collection | `iCell`, `iStack` |
| `id` | stable identifier | `idForm`, `idRef`, `idAsset` |
| `h` | handle (opaque) | `hMesh`, `hVoice` |
| `sec`/`ms` | time in seconds / milliseconds | `secElapsed`, `msTimeout` |
| `pct` | normalized 0..1 | `pctHealth` |
| `deg`/`rad` | angle units | `radYaw` |
| `str` | owned string | `strEditorId` |
| `sv` | string view (non-owning) | `svLine` |

### Systems Hungarian fallback
| Prefix | Meaning | Example |
|---|---|---|
| `b` | boolean | `bDead`, `bPersistent` |
| `p` | raw pointer | `pRender`, `ppOut` |
| `n` | generic integer quantity when `c`/`i` don't apply | `nSeed` |
| `f` | float when no unit prefix applies | `fScale` |
| `e` | enum value | `eKind` |
| `fn` | function pointer/callable | `fnCallback` |

### Scope prefixes
- Members: `m_` (`m_cItems`, `m_pWorld`). Globals: `g_`. File-statics: `s_`. Constants: `k` (`kMaxCells`) or enum.
- Locals/params: bare Hungarian (`cbSize`, `pActor`). No `a`/`the` articles, no underscores mid-name.

### Types
- Plain descriptive names, **no namespace**: `Actor`, `WorldDB`, `CharacterMover`, `RenderFrame`.
- Templates: `T` prefix (`TArray`, `THashMap`). Interfaces (pure-ish virtual): `I` prefix (`IRenderDevice`). Enums: `E` prefix, `enum class EActorKind : u8`. POD math/util types: no prefix (`Vec3`, `Transform`).
- Functions: `PascalCase` verbs (`SpawnActor`, `FlushCellDiffs`). Accessors: `Pos()`, `SetPos()`.
- Files: one major type per header, file named after it (`Actor.h/.cpp`).

## 2. Namespace policy
- **Core engine/gameplay types: global scope. No namespaces.**
- Allowed: single-depth utility namespaces for narrow helper groups only — `Hash::Fnv1a64()`, `Path::Join()`, `Json::…` internals. Never nested, never for types that appear in gameplay code signatures.
- `using namespace` is banned in headers; allowed in a `.cpp` for the narrow helpers only.

## 3. STL boundary policy
- Public engine API (any header under `Source/`): **engine types only** — `TArray`, `THashMap`, `String`, `StringView`, `TSpan`, engine math. No `std::` tokens in public headers except: `<cstdint>` fixed types via our `u8/u16/u32/u64/i8..i64/f32/f64` aliases, `<type_traits>` inside template metaprogramming, `std::move`/`std::forward` (blessed), placement new via `<new>`.
- Private module `.cpp` files: STL **algorithms** allowed (`<algorithm>`, `<numeric>`), STL containers discouraged but tolerated as noted escape hatches (e.g., R10 fallback) — never leaking into a signature.
- Banned everywhere: `std::string`, `std::vector` in signatures, iostreams, `std::function` in hot paths (use function pointers + void* or small-buffer `TFunction` later), `<regex>`, exceptions, RTTI.

## 4. Assertions & error handling
- `FATAL_ASSERT(expr, "msg %d", v)` — **enabled in all builds including Ship** (policy). Logs, writes minidump, message box, exits. For invariants that must never be false.
- `DEV_ASSERT(expr, ...)` — Debug/Dev only. For expensive checks in hot paths.
- `VERIFY(expr)` — evaluates always, asserts in Dev, returns bool for flow: `if (!VERIFY(pMesh)) return;`
- No exceptions ⇒ fallible operations return `bool`/`TResult<T>`-style or a null/placeholder handle + logged error. **Data errors never assert** — bad JSON logs `[DATA] file:line reason` and skips the record (mods must not crash the game). Programmer errors assert.
- Every subsystem logs through `Log(ELogCat::Render, ELogLevel::Warn, ...)`; console `log.filter` cvar.

## 5. Misc rules
- Headers: `#pragma once`. Include order: own header, module headers, engine headers, Core, third-party (in wrap modules only), system. IWYU-ish: forward declare over include.
- No naked `new`/`delete` outside allocators/factories — use `MemNew<T>(tag)` / `MemDelete`, containers own memory.
- Struct-of-data first; virtual only at the granularity documented (behaviors, IRenderDevice). No deep inheritance (max 1 level under a behavior interface).
- `const` correctness on APIs; pass big things by `const&` or `TSpan`; math by value.
- Comments: constraint/why-only (matches repo-wide policy); every subsystem header opens with a `// TODO ROADMAP:` block until feature-complete.
- Warnings: `/W4`, treat-new-warnings-seriously; third-party compiled with `/W0` via SYSTEM includes.
