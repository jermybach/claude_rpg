#pragma once
#include "Core/CoreTypes.h"
#include "Core/Math/Math.h"
#include "Core/String/String.h"
#include "Core/Containers/TArray.h"
#include "Core/Containers/THashMap.h"
#include "Engine/Actor/Actor.h"
#include "Engine/Actor/ActorFactory.h"
#include "Engine/Render/RenderDevice.h"
#include "Engine/Save/Save.h"

// Worldspaces + cell streaming (docs/03 §6). Exteriors are cell grids (cell
// size from the Worldspace record); interiors are single-cell worldspaces.
// Doors teleport between worldspaces with a fade for the seamless feel. Each
// worldspace owns its physics world.
//
// TODO ROADMAP (World):
//  - [D8]  records -> worldspaces/cells/refs; streaming ring; coc     (done)
//  - [D9]  per-worldspace PhysicsWorld; static bodies on cell load    (done)
//  - [D10] Door usables -> BeginTransition(worldspace, pos, rot) + fade
//  - [D11] OnCellUnload -> WorldState.RecordDiff for non-default actors
//  - [D12] tombstone honoring on load (docs/03 §7.4 pseudocode is the spec)
//  - [ ]   async cell load (records are RAM-resident; assets already async)
//  - [ ]   world.audit / world.soak diagnostics (docs/08 §B)

class PhysicsWorld;
class RenderSystem;

struct CellCoord {
    i32 x = 0, y = 0;
    bool operator==(CellCoord rhs) const { return x == rhs.x && y == rhs.y; }
};
inline u64 HashOf(CellCoord c) { return Hash::Combine(HashOf(u32(c.x)), HashOf(u32(c.y))); }

struct Cell {
    CellCoord coord;
    FormID    idRecord;
    Name      editorId;
    bool      bLoaded = false;
    TArray<RefSpawn> refs;
    TArray<Actor*>   actors;
};

class Worldspace {
public:
    Name m_name;
    bool m_bInterior = false;
    f32  m_fCellSize = 160.0f;
    TArray<Cell> m_cells;
    THashMap<CellCoord, u32> m_cellLookup;    // coord -> index into m_cells
    PhysicsWorld* m_pPhysics = nullptr;       // created on activation (D9)
    // Persistent actors survive their cell unloading (quest NPCs, vendors —
    // docs/03 §6). Parked here parts-intact but physicsless ("off" AI mode);
    // reclaimed by home cell (Actor::iCell) on reload.
    TArray<Actor*> m_persistent;

    Cell* FindCell(CellCoord coord);
    CellCoord CoordFromPos(Vec3 pos) const;
};

class WorldDB {
public:
    static WorldDB& Get();

    bool LoadFromRecords();                   // ModDB must be loaded; rebuilds everything
    bool Coc(Name cellEditorId);              // center-on-cell: switch worldspace + queue teleport
    bool ConsumeTeleport(Vec3& outPos, f32* pOutRadYaw = nullptr);   // client applies to player

    // Player pressed E on an interactable. Doors begin a fade transition:
    // fade to black -> swap worldspace + queue teleport -> fade back in.
    void Activate(Actor& actor);
    void UpdateTransition(f32 secDt);         // client ticks this every frame
    f32  FadeAlpha() const { return m_fFade; }
    bool IsTransitioning() const { return m_eTransition != ETransition::None; }

    void UpdateStreaming(Vec3 focusPos);      // load ring around focus, unload outside
    void SubmitDraws(RenderSystem& render, PipelineHandle hPipe);
    PhysicsWorld* ActivePhysics() { return m_pActive ? m_pActive->m_pPhysics : nullptr; }

    Worldspace* Active() { return m_pActive; }
    WorldState& State() { return m_worldState; }
    u32 LoadedCellCount() const;
    u32 LoadedActorCount() const;
    u32 WorldspaceCount() const { return m_worldspaces.Count(); }

private:
    void LoadCell(Cell& cell);
    void UnloadCell(Cell& cell);
    void AttachPhysicsBodies();               // polls Ready meshes on loaded actors
    void SetActive(Worldspace* pWorldspace);
    bool TeleportToCell(Name cellEditorId, Vec3 pos, f32 radYaw);

    // FEEL: door fade timing (docs/03 §6 "seamless" transitions). Assets for
    // small interiors are usually resident, so short fades read as seamless.
    static constexpr f32 kSecFadeOut = 0.28f;   // FEEL: fade-to-black duration
    static constexpr f32 kSecFadeIn  = 0.30f;   // FEEL: fade-back duration after the swap

    enum class ETransition : u8 { None, FadeOut, FadeIn };

    TArray<Worldspace*> m_worldspaces;
    Worldspace* m_pActive = nullptr;
    bool m_bTeleportPending = false;
    Vec3 m_teleportPos;
    f32  m_radTeleportYaw = 0;

    ETransition m_eTransition = ETransition::None;
    f32  m_fFade = 0;                          // 0 = clear, 1 = black
    Name m_transitionCell;
    Vec3 m_transitionPos;
    f32  m_degTransitionYaw = 0;

    WorldState m_worldState;                   // live diff layer; serialized at D12
};
