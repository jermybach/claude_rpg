#pragma once
#include "Core/CoreTypes.h"
#include "Core/Math/Math.h"
#include "Core/String/String.h"
#include "Core/Containers/TArray.h"
#include "Core/Containers/THashMap.h"
#include "Engine/Actor/Actor.h"
#include "Engine/Actor/ActorFactory.h"
#include "Engine/Render/RenderDevice.h"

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

    Cell* FindCell(CellCoord coord);
    CellCoord CoordFromPos(Vec3 pos) const;
};

class WorldDB {
public:
    static WorldDB& Get();

    bool LoadFromRecords();                   // ModDB must be loaded; rebuilds everything
    bool Coc(Name cellEditorId);              // center-on-cell: switch worldspace + queue teleport
    bool ConsumeTeleport(Vec3& outPos);       // client applies to camera/player

    void UpdateStreaming(Vec3 focusPos);      // load ring around focus, unload outside
    void SubmitDraws(RenderSystem& render, PipelineHandle hPipe);
    PhysicsWorld* ActivePhysics() { return m_pActive ? m_pActive->m_pPhysics : nullptr; }

    Worldspace* Active() { return m_pActive; }
    u32 LoadedCellCount() const;
    u32 LoadedActorCount() const;
    u32 WorldspaceCount() const { return m_worldspaces.Count(); }

private:
    void LoadCell(Cell& cell);
    void UnloadCell(Cell& cell);
    void AttachPhysicsBodies();               // polls Ready meshes on loaded actors
    void SetActive(Worldspace* pWorldspace);

    TArray<Worldspace*> m_worldspaces;
    Worldspace* m_pActive = nullptr;
    bool m_bTeleportPending = false;
    Vec3 m_teleportPos;
};
