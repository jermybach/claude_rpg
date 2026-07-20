#pragma once
#include "Core/CoreTypes.h"
#include "Core/Math/Math.h"

// Box3D boundary (docs/03 §11, risk R1). ONLY Engine/Physics/*.cpp may include
// <box3d/...>; b3* types never appear in this header. Consumed subset is kept
// deliberately small so the Jolt contingency stays a 2-day swap:
//   world create/step, static tri-mesh, capsule mover via casts, ray/shape/overlap
//   queries, sensors. NO joints/vehicles/determinism dependencies in the slice.
//
// TODO ROADMAP (Physics):
//  - [D9]  SDLRPG_WITH_BOX3D=ON, pin v0.1.0; PhysicsWorld per worldspace;
//          cooked static tri-mesh per cell; phys_debug draw
//  - [D10] CharacterMover: capsule shape-cast slide loop + step offset + ground
//          snap (engine-owned; bake-off vs Box3D's built-in mover, keep winner)
//  - [D11] sensor triggers -> Usable/quest volume events
//  - [D15] hitscan = RayCast wrapper w/ hit material for impact fx
//  - [ ]   dynamic loot props (<=20), position persisted as item refs on unload

struct PhysBodyHandle { u64 v = 0; bool IsValid() const { return v != 0; } };

struct RayHit {
    bool   bHit = false;
    Vec3   pos;
    Vec3   normal;
    f32    fFraction = 1.0f;
    PhysBodyHandle hBody;
};

class PhysicsWorld {
public:
    // TODO(D9): Create/Destroy, fixed Step(1/60) w/ accumulator, AddStaticMesh(cell),
    //           RemoveStatic(cell), RayCast, ShapeCastCapsule, OverlapSphere, sensor events
    RayHit RayCast(Vec3 from, Vec3 to);
private:
    void* m_pImpl = nullptr;    // b3WorldId lives behind this wall
};

class CharacterMover {
public:
    // TODO(D10): Move(desiredVel, dt) -> slide/step/snap; bOnGround, standing surface
    Vec3 m_pos;
    Vec3 m_vel;
    bool m_bOnGround = false;
};
