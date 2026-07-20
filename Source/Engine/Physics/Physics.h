#pragma once
#include "Core/CoreTypes.h"
#include "Core/Math/Math.h"
#include "Core/Containers/TSpan.h"

// Box3D boundary (docs/03 §11, risk R1). ONLY Physics.cpp includes <box3d/...>;
// b3* types never appear here, keeping the Jolt contingency a 2-day swap.
// Consumed subset: world create/step, static tri-mesh bodies, closest raycast.
// Pinned to box3d v0.1.0 (ALPHA) — never bump without the R1 escalation.
//
// TODO ROADMAP (Physics):
//  - [D9]  world/step/static-mesh/raycast/debug wireframe            (done)
//  - [D10] CharacterMover: capsule shape-cast slide loop + step offset +
//          ground snap (bake-off vs box3d's built-in mover, keep winner)
//  - [D11] sensor triggers -> Usable/quest volume events
//  - [D15] dynamic loot props (<=20); switch debug draw to b3World_Draw
//          (createDebugShape callback) once transforms can change per frame
//  - [ ]   shape casts (mover), overlap queries (AI perception assists)

class RenderSystem;

struct PhysBodyHandle {
    u64 v = 0;
    bool IsValid() const { return v != 0; }
};

struct RayHit {
    bool bHit = false;
    Vec3 pos;
    Vec3 normal;
    f32  fFraction = 1.0f;
};

class PhysicsWorld {
public:
    static PhysicsWorld* Create();
    static void Destroy(PhysicsWorld* pWorld);

    void Step(f32 secDt);        // fixed 60 Hz accumulator + 4 substeps inside

    // Cooked b3 mesh data is cached per pCookKey (use the mesh asset pointer),
    // so instances share cooking; per-instance uniform scale rides the shape.
    PhysBodyHandle AddStaticMesh(TSpan<const Vec3> verts, TSpan<const u32> indices,
                                 const Transform& xform, const void* pCookKey);
    void RemoveBody(PhysBodyHandle hBody);

    RayHit RayCast(Vec3 from, Vec3 to);

    void DebugDraw(RenderSystem& render);   // static wireframes (phys_debug 1)
    u32  BodyCount() const;

    PhysicsWorld() = default;    // use Create/Destroy — public only for MemNew

private:
    struct Impl;
    Impl* m_pImpl = nullptr;
};
