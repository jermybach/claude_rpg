#pragma once
#include "Core/CoreTypes.h"
#include "Core/Math/Math.h"
#include "Core/String/String.h"
#include "Core/Containers/TArray.h"
#include "Core/Containers/TLinkedList.h"
#include "Engine/Actor/Actor.h"

// Worldspaces + cell streaming (docs/03 §6). Exteriors are cell grids (160 m),
// interiors are single-cell worldspaces; doors teleport between worldspaces
// with a fade for the seamless feel. Each worldspace owns its physics world
// and navmesh tile set.
//
// TODO ROADMAP (World):
//  - [D8]  WorldDB from records; streaming ring (radius cvar); ref instantiation;
//          `coc <cell>` command
//  - [D10] Door usable -> BeginTransition(worldspace, pos, rot) with fade + preload
//  - [D11] OnCellUnload -> WorldState.RecordDiff for non-default actors
//  - [D12] tombstone honoring on OnCellLoad (docs/03 §7.4 pseudocode is the spec)
//  - [ ]   world.audit / world.soak diagnostics (docs/08 §B)

inline constexpr f32 kCellSizeMeters = 160.0f;

struct CellCoord { i32 x = 0, y = 0; bool operator==(CellCoord rhs) const { return x == rhs.x && y == rhs.y; } };
inline u64 HashOf(CellCoord c) { return Hash::Combine(HashOf(u32(c.x)), HashOf(u32(c.y))); }

struct Cell {
    CellCoord coord;
    FormID    idRecord;                          // cell record (ref list source)
    bool      bLoaded = false;
    TLinkedList<Actor, &Actor::linkCell> actors;
};

class Worldspace {
public:
    Name       m_name;                  // "WsWasteland", "WsDungeon01"
    bool       m_bInterior = false;
    TArray<Cell> m_cells;
    // PhysicsWorld* m_pPhysics;        // TODO(D9): one per worldspace
    // NavMesh*      m_pNav;            // TODO(D14)
};

class WorldDB {
public:
    // TODO(D8): LoadFromRecords(ModDB), SetActiveWorldspace, UpdateStreaming(playerPos),
    //           SpawnRef/DespawnCell, FindActor(RefID)
    Worldspace* m_pActive = nullptr;
    TArray<Worldspace*> m_worldspaces;
};
