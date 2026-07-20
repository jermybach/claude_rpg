#pragma once
#include "Core/CoreTypes.h"
#include "Core/Math/Math.h"
#include "Core/Containers/TArray.h"

// Recast/Detour boundary (docs/03 §11). Detour runtime here; Recast BAKE is
// editor-only (#if EDITOR, Engine/Nav/NavBake.*, D14/D21).
//
// TODO ROADMAP (Nav):
//  - [D14] SDLRPG_WITH_RECAST=ON; per-cell tile bake from static collision geo;
//          .navtile cook format; runtime tile add/remove on cell stream
//  - [D14] FindPath(from,to) -> straight-path waypoints + capsule steering;
//          repath at 1 Hz or on target cell change; nav_debug overlay
//  - [D21] editor bake button + preview mesh
//  - [ ]   off-mesh links / dynamic obstacles (explicit anti-scope for slice)

struct NavPath {
    TArray<Vec3> waypoints;
    u32 iNext = 0;
    bool IsDone() const { return iNext >= waypoints.Count(); }
};

class NavMesh {
public:
    // TODO(D14): dtNavMesh behind impl ptr; FindPath, NearestPoly, Raycast
    bool FindPath(Vec3 from, Vec3 to, NavPath& out);
private:
    void* m_pImpl = nullptr;
};
