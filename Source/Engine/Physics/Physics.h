#pragma once
#include "Core/CoreTypes.h"
#include "Core/Math/Math.h"
#include "Core/Containers/TSpan.h"

// Box3D boundary (docs/03 §11, risk R1). ONLY Physics.cpp includes <box3d/...>;
// b3* types never appear here, keeping the Jolt contingency a 2-day swap.
// Consumed subset: world create/step, static tri-mesh bodies, closest raycast,
// mover toolkit (b3World_CastMover/CollideMover/SolvePlanes).
// Pinned to box3d v0.1.0 (ALPHA) — never bump without the R1 escalation.
//
// Mover bake-off verdict (D10): box3d ships the Box2D-v3-proven mover toolkit
// (slide-aware capsule cast + plane gather + plane solver). CharacterMover
// builds on that toolkit and adds explicit step-up + ground snap on top —
// "engine-owned mover on box3d casts", the plan of record.
//
// TODO ROADMAP (Physics):
//  - [D9]  world/step/static-mesh/raycast/debug wireframe            (done)
//  - [D10] CharacterMover (toolkit + step-up + snap)                 (done)
//  - [D11] sensor triggers -> Usable/quest volume events
//  - [D15] dynamic loot props (<=20); switch debug draw to b3World_Draw
//          (createDebugShape callback) once transforms can change per frame
//  - [ ]   crouch capsule resize + stand-up headroom check
//  - [ ]   overlap queries (AI perception assists)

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
    void* pUserData = nullptr;   // whatever AddStaticMesh was given (Actor*)
};

class PhysicsWorld {
public:
    static PhysicsWorld* Create();
    static void Destroy(PhysicsWorld* pWorld);

    void Step(f32 secDt);        // fixed 60 Hz accumulator + 4 substeps inside

    // Cooked b3 mesh data is cached per pCookKey (use the mesh asset pointer),
    // so instances share cooking; per-instance uniform scale rides the shape.
    // pUserData comes back on RayHit (the world passes the owning Actor*).
    PhysBodyHandle AddStaticMesh(TSpan<const Vec3> verts, TSpan<const u32> indices,
                                 const Transform& xform, const void* pCookKey,
                                 void* pUserData = nullptr);
    void RemoveBody(PhysBodyHandle hBody);
    void SetBodyTransform(PhysBodyHandle hBody, const Transform& xform);   // debug moves; expensive for statics

    RayHit RayCast(Vec3 from, Vec3 to);

    void DebugDraw(RenderSystem& render);   // static wireframes (phys_debug 1)
    u32  BodyCount() const;

    PhysicsWorld() = default;    // use Create/Destroy — public only for MemNew

private:
    friend class CharacterMover;            // mover lives in the same b3 TU
    struct Impl;
    Impl* m_pImpl = nullptr;
};

// ---------------------------------------------------------------------------
// CharacterMover — kinematic capsule for the player (and NPCs later).
// Position convention: FEET (bottom of capsule). The controller owns velocity
// integration (gravity/jump/accel); the mover moves, slides, steps, snaps,
// clips velocity against what it touched, and reports ground state.
// ---------------------------------------------------------------------------

struct CharacterMoverConfig {
    // ---- FEEL TWEAKABLES (docs/06 D10 feel-pass) ---------------------------
    f32 fRadius      = 0.35f;   // FEEL: capsule radius (m). Wider = fewer corner snags, tighter doorways.
    f32 fHeight      = 1.80f;   // FEEL: capsule height feet->crown (m). Must clear doorways minus skin.
    f32 fStepHeight  = 0.45f;   // FEEL: tallest ledge climbed WITHOUT jumping (stairs). Crates (1 m) must NOT auto-climb.
    f32 degMaxSlope  = 46.0f;   // FEEL: walkable slope limit. Steeper surfaces don't count as ground (slide/fall).
    f32 fGroundSnap  = 0.40f;   // FEEL: max drop that keeps you glued when walking (stair descent). Too big = rubber-bands off ledges.
    f32 fSkin        = 0.015f;  // FEEL(stability): cast padding (m). Too small = wall jitter; too big = visible hover.
    // ------------------------------------------------------------------------
};

class CharacterMover {
public:
    void Init(const CharacterMoverConfig& config) { m_config = config; }
    void Teleport(Vec3 feetPos) { m_feetPos = feetPos; m_bGrounded = false; }

    // Moves by velocity*dt with slide/step/snap. `velocity` is modified in
    // place (clipped against touched planes; y zeroed when landing).
    // bJumpLift suppresses ground snap on the launch frame.
    void Update(PhysicsWorld& world, Vec3& velocity, f32 secDt, bool bJumpLift);

    Vec3 FeetPos() const { return m_feetPos; }
    bool IsGrounded() const { return m_bGrounded; }
    const CharacterMoverConfig& Config() const { return m_config; }
    u32  DebugLastPlaneCount() const { return m_cLastPlanes; }   // contact planes last Update
    f32  DebugLastCastFraction() const { return m_fLastFraction; }

private:
    f32  CastCapsule(PhysicsWorld& world, Vec3 fromFeet, Vec3 delta) const;

    CharacterMoverConfig m_config;
    Vec3 m_feetPos;
    bool m_bGrounded = false;
    u32  m_cLastPlanes = 0;
    f32  m_fLastFraction = 1.0f;
};
