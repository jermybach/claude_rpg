#include "Tests/TestFramework.h"
#include "Engine/Physics/Physics.h"
#include "Core/Containers/TArray.h"

// Headless CharacterMover behavior tests against hand-built geometry —
// guards the D10 feel contract: settle, slide, step-up, step-reject, snap.

static void AddBox(TArray<Vec3>& verts, TArray<u32>& indices, Vec3 center, Vec3 h)
{
    u32 iBase = verts.Count();
    for (u32 i = 0; i < 8; ++i)
        verts.Add({ center.x + ((i & 1) ? h.x : -h.x),
                    center.y + ((i & 2) ? h.y : -h.y),
                    center.z + ((i & 4) ? h.z : -h.z) });
    static const u32 aQuads[6][4] = {
        { 0, 2, 3, 1 }, { 4, 5, 7, 6 }, { 0, 1, 5, 4 }, { 2, 6, 7, 3 }, { 0, 4, 6, 2 }, { 1, 3, 7, 5 },
    };
    for (u32 f = 0; f < 6; ++f) {
        indices.Add(iBase + aQuads[f][0]); indices.Add(iBase + aQuads[f][1]); indices.Add(iBase + aQuads[f][2]);
        indices.Add(iBase + aQuads[f][0]); indices.Add(iBase + aQuads[f][2]); indices.Add(iBase + aQuads[f][3]);
    }
}

static PhysicsWorld* BuildTestWorld(TArray<Vec3>& verts, TArray<u32>& indices)
{
    PhysicsWorld* pWorld = PhysicsWorld::Create();
    Transform identity;
    pWorld->AddStaticMesh(TSpan<const Vec3>(verts.Data(), verts.Count()),
                          TSpan<const u32>(indices.Data(), indices.Count()), identity, verts.Data());
    return pWorld;
}

// Runs the mover with constant desired horizontal velocity for cSteps ticks.
static void Run(PhysicsWorld& world, CharacterMover& mover, Vec3 velH, u32 cSteps, f32 fGravity = 21.0f)
{
    Vec3 vel = velH;
    for (u32 i = 0; i < cSteps; ++i) {
        vel.x = velH.x;
        vel.z = velH.z;
        vel.y -= fGravity * (1.0f / 60.0f);
        mover.Update(world, vel, 1.0f / 60.0f, false);
        if (mover.IsGrounded() && vel.y < 0) vel.y = 0;
    }
}

TEST(Mover_SettleAndWallSlide)
{
    TArray<Vec3> verts;
    TArray<u32> indices;
    AddBox(verts, indices, { 0, -0.5f, 0 }, { 20, 0.5f, 20 });      // floor, top at y=0
    AddBox(verts, indices, { 3.0f, 1.5f, 0 }, { 0.25f, 1.5f, 6 });  // wall at x=2.75, spans z +-6
    PhysicsWorld* pWorld = BuildTestWorld(verts, indices);

    CharacterMover mover;
    mover.Init(CharacterMoverConfig{});
    mover.Teleport({ 0, 1.0f, 0 });

    // Falls and settles on the floor, grounded, feet at ~0.
    Run(*pWorld, mover, {}, 90);
    CHECK(mover.IsGrounded());
    CHECK(mover.FeetPos().y > -0.05f && mover.FeetPos().y < 0.10f);

    // Walk diagonally into the wall: x advance stops at the wall, z keeps sliding.
    Run(*pWorld, mover, { 3.0f, 0, 3.0f }, 120);
    CHECK(mover.FeetPos().x < 2.75f - 0.30f + 0.05f);   // radius keeps us off the face
    CHECK(mover.FeetPos().x > 1.8f);                    // but we got close to it
    CHECK(mover.FeetPos().z > 3.0f);                    // slide component survived
    CHECK(mover.IsGrounded());

    PhysicsWorld::Destroy(pWorld);
}

TEST(Mover_StepUpAndReject)
{
    TArray<Vec3> verts;
    TArray<u32> indices;
    AddBox(verts, indices, { 0, -0.5f, 0 }, { 20, 0.5f, 20 });        // floor y=0
    AddBox(verts, indices, { 4.0f, 0.15f, 0 }, { 1.0f, 0.15f, 3 });   // 0.30 step (< fStepHeight)
    AddBox(verts, indices, { 10.0f, 0.5f, 0 }, { 1.0f, 0.5f, 3 });    // 1.00 ledge (> fStepHeight)
    PhysicsWorld* pWorld = BuildTestWorld(verts, indices);

    CharacterMover mover;
    mover.Init(CharacterMoverConfig{});
    mover.Teleport({ 1.0f, 0.05f, 0 });
    Run(*pWorld, mover, {}, 30);                        // settle

    // 0.30m step climbs without jumping — sample height while ON the step
    // (the rounded capsule bottom rides small steps so smoothly the mover may
    // already be across by the end of the run).
    f32 fMaxYOnStep = -1.0f;
    {
        Vec3 vel{ 2.5f, 0, 0 };
        for (u32 i = 0; i < 150; ++i) {
            vel.x = 2.5f; vel.z = 0;
            vel.y -= 21.0f * (1.0f / 60.0f);
            mover.Update(*pWorld, vel, 1.0f / 60.0f, false);
            if (mover.IsGrounded() && vel.y < 0) vel.y = 0;
            if (mover.FeetPos().x > 3.2f && mover.FeetPos().x < 4.8f)
                fMaxYOnStep = Max(fMaxYOnStep, mover.FeetPos().y);
        }
    }
    CHECK(fMaxYOnStep > 0.24f);              // stood on top of the step
    CHECK(mover.FeetPos().x > 5.0f);         // and carried on across it

    // ...but the 1.0m ledge blocks (walk further right up to it).
    Run(*pWorld, mover, { 2.5f, 0, 0 }, 240);
    CHECK(mover.FeetPos().x < 9.0f - 0.30f + 0.05f);    // stuck at the ledge face
    CHECK(mover.FeetPos().y < 0.5f);                    // never climbed it

    PhysicsWorld::Destroy(pWorld);
}

TEST(Mover_GroundSnapDownLedge)
{
    TArray<Vec3> verts;
    TArray<u32> indices;
    AddBox(verts, indices, { 0, -0.5f, 0 }, { 4, 0.5f, 4 });          // upper slab, top y=0
    AddBox(verts, indices, { 8.0f, -0.65f, 0 }, { 4, 0.5f, 4 });      // lower slab, top y=-0.15
    PhysicsWorld* pWorld = BuildTestWorld(verts, indices);

    CharacterMover mover;
    mover.Init(CharacterMoverConfig{});
    mover.Teleport({ 2.0f, 0.05f, 0 });
    Run(*pWorld, mover, {}, 30);
    CHECK(mover.IsGrounded());

    // Walking off a 0.15m drop (< fGroundSnap) must stay glued, never airborne.
    bool bStayedGrounded = true;
    Vec3 vel{ 3.0f, 0, 0 };
    for (u32 i = 0; i < 150; ++i) {
        vel.x = 3.0f; vel.z = 0;
        vel.y -= 21.0f * (1.0f / 60.0f);
        mover.Update(*pWorld, vel, 1.0f / 60.0f, false);
        if (mover.IsGrounded()) vel.y = 0;
        if (mover.FeetPos().x > 4.5f && mover.FeetPos().x < 7.0f && !mover.IsGrounded())
            bStayedGrounded = false;
    }
    CHECK(bStayedGrounded);
    CHECK(mover.FeetPos().y < 0.0f && mover.FeetPos().y > -0.30f);   // standing on the lower slab

    PhysicsWorld::Destroy(pWorld);
}
