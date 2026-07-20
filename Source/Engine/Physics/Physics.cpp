#include "Engine/Physics/Physics.h"
#include "Engine/Render/RenderSystem.h"
#include "Core/Containers/TArray.h"
#include "Core/Containers/THashMap.h"
#include "Core/Debug/Assert.h"
#include "Core/Debug/Log.h"
#include "Core/Memory/Memory.h"

#pragma warning(push, 0)
#include <box3d/box3d.h>
#include <box3d/collision.h>
#pragma warning(pop)
#include <cstring>
#include <cfloat>

// The ONLY translation unit including box3d headers (docs/04 rule 3).
// box3d v0.1.0, single-precision build (b3Pos == b3Vec3).

static b3Vec3 ToB3(Vec3 v) { return { v.x, v.y, v.z }; }

static b3Quat ToB3(Quat q)
{
    b3Quat r;
    r.v = { q.x, q.y, q.z };
    r.s = q.w;
    return r;
}

static b3Pos ToB3Pos(Vec3 v)
{
    b3Pos p;
    p.x = v.x; p.y = v.y; p.z = v.z;
    return p;
}

static Vec3 FromB3Pos(b3Pos p) { return { f32(p.x), f32(p.y), f32(p.z) }; }

static u64 PackBodyId(b3BodyId id)
{
    static_assert(sizeof(b3BodyId) == sizeof(u64), "b3BodyId packing changed");
    u64 v;
    memcpy(&v, &id, sizeof(v));
    return v;
}

static b3BodyId UnpackBodyId(u64 v)
{
    b3BodyId id;
    memcpy(&id, &v, sizeof(id));
    return id;
}

inline constexpr f32 kSecFixedStep = 1.0f / 60.0f;

struct PhysicsWorld::Impl {
    b3WorldId world;
    f32 secAccum = 0;
    THashMap<u64, b3MeshData*> meshCache;     // key = cook-key pointer value

    struct BodyRec {
        u64 idPacked = 0;
        const b3MeshData* pMesh = nullptr;
        Transform xform;
        bool bUsed = false;
    };
    TArray<BodyRec> bodies;                   // handle = index + 1
    u32 cBodies = 0;
};

PhysicsWorld* PhysicsWorld::Create()
{
    auto* pWorld = MemNew<PhysicsWorld>(EMemTag::Physics);
    pWorld->m_pImpl = MemNew<Impl>(EMemTag::Physics);
    b3WorldDef def = b3DefaultWorldDef();
    // Default scheduler v1; our job system hooks in via enqueueTask later (docs/03 §11).
    pWorld->m_pImpl->world = b3CreateWorld(&def);
    LOG_INFO(Physics, "box3d world created");
    return pWorld;
}

void PhysicsWorld::Destroy(PhysicsWorld* pWorld)
{
    if (!pWorld) return;
    Impl* pImpl = pWorld->m_pImpl;
    b3DestroyWorld(pImpl->world);
    for (auto it = pImpl->meshCache.Iter(); it; ++it)
        b3DestroyMesh(it.Value());
    MemDelete(pImpl);
    MemDelete(pWorld);
}

void PhysicsWorld::Step(f32 secDt)
{
    Impl& impl = *m_pImpl;
    impl.secAccum += Min(secDt, 0.25f);       // clamp away debugger-pause spirals
    while (impl.secAccum >= kSecFixedStep) {
        b3World_Step(impl.world, kSecFixedStep, 4);
        impl.secAccum -= kSecFixedStep;
    }
}

PhysBodyHandle PhysicsWorld::AddStaticMesh(TSpan<const Vec3> verts, TSpan<const u32> indices,
                                           const Transform& xform, const void* pCookKey,
                                           void* pUserData)
{
    Impl& impl = *m_pImpl;
    if (verts.Count() < 3 || indices.Count() < 3) return {};

    u64 cookKey = u64(reinterpret_cast<usize>(pCookKey));
    b3MeshData* pMesh = nullptr;
    if (b3MeshData** ppCached = impl.meshCache.Find(cookKey)) {
        pMesh = *ppCached;
    } else {
        // b3MeshDef wants mutable arrays — feed it copies (cooked once per mesh asset).
        TArray<b3Vec3> b3Verts;
        b3Verts.Reserve(verts.Count());
        for (u32 i = 0; i < verts.Count(); ++i) b3Verts.Add(ToB3(verts[i]));
        TArray<i32> b3Indices;
        b3Indices.Reserve(indices.Count());
        for (u32 i = 0; i < indices.Count(); ++i) b3Indices.Add(i32(indices[i]));

        b3MeshDef meshDef = {};
        meshDef.vertices = b3Verts.Data();
        meshDef.indices = b3Indices.Data();
        meshDef.vertexCount = i32(verts.Count());
        meshDef.triangleCount = i32(indices.Count() / 3);
        pMesh = b3CreateMesh(&meshDef, nullptr, 0);
        if (!pMesh) {
            LOG_ERROR(Physics, "b3CreateMesh failed (%u verts, %u tris)", verts.Count(), indices.Count() / 3);
            return {};
        }
        impl.meshCache.Insert(cookKey, pMesh);
    }

    b3BodyDef bodyDef = b3DefaultBodyDef();
    bodyDef.type = b3_staticBody;
    bodyDef.position = ToB3Pos(xform.pos);
    bodyDef.rotation = ToB3(xform.rot);
    bodyDef.userData = pUserData;
    b3BodyId body = b3CreateBody(impl.world, &bodyDef);

    b3ShapeDef shapeDef = b3DefaultShapeDef();
    f32 s = xform.scale;
    b3CreateMeshShape(body, &shapeDef, pMesh, b3Vec3{ s, s, s });

    // Slot reuse keeps handles dense; generation checks arrive with dynamic bodies.
    u32 iSlot = kInvalidIndex32;
    for (u32 i = 0; i < impl.bodies.Count(); ++i)
        if (!impl.bodies[i].bUsed) { iSlot = i; break; }
    if (iSlot == kInvalidIndex32) {
        impl.bodies.Add({});
        iSlot = impl.bodies.Count() - 1;
    }
    Impl::BodyRec& rec = impl.bodies[iSlot];
    rec.idPacked = PackBodyId(body);
    rec.pMesh = pMesh;
    rec.xform = xform;
    rec.bUsed = true;
    ++impl.cBodies;
    return { u64(iSlot) + 1 };
}

void PhysicsWorld::RemoveBody(PhysBodyHandle hBody)
{
    Impl& impl = *m_pImpl;
    if (!hBody.IsValid() || hBody.v > impl.bodies.Count()) return;
    Impl::BodyRec& rec = impl.bodies[u32(hBody.v) - 1];
    if (!rec.bUsed) return;
    b3DestroyBody(UnpackBodyId(rec.idPacked));
    rec.bUsed = false;
    rec.pMesh = nullptr;
    --impl.cBodies;
}

void PhysicsWorld::SetBodyTransform(PhysBodyHandle hBody, const Transform& xform)
{
    Impl& impl = *m_pImpl;
    if (!hBody.IsValid() || hBody.v > impl.bodies.Count()) return;
    Impl::BodyRec& rec = impl.bodies[u32(hBody.v) - 1];
    if (!rec.bUsed) return;
    b3Body_SetTransform(UnpackBodyId(rec.idPacked), ToB3Pos(xform.pos), ToB3(xform.rot));
    rec.xform = xform;      // keep debug draw honest
}

RayHit PhysicsWorld::RayCast(Vec3 from, Vec3 to)
{
    b3RayResult result = b3World_CastRayClosest(m_pImpl->world, ToB3Pos(from), ToB3(to - from),
                                                b3DefaultQueryFilter());
    RayHit hit;
    hit.bHit = result.hit;
    if (result.hit) {
        hit.pos = FromB3Pos(result.point);
        hit.normal = { result.normal.x, result.normal.y, result.normal.z };
        hit.fFraction = result.fraction;
        hit.pUserData = b3Body_GetUserData(b3Shape_GetBody(result.shapeId));
    }
    return hit;
}

// ---------------------------------------------------------------------------
// CharacterMover — b3 mover toolkit (CastMover/CollideMover/SolvePlanes) plus
// explicit step-up and ground snap. See Physics.h for the FEEL tweakables.
// ---------------------------------------------------------------------------

namespace {
struct PlaneCollector {
    b3CollisionPlane aPlanes[8];
    i32 cPlanes = 0;
};

// Called once per touching shape; pPlanes is an ARRAY of planeCount results
// (a single mesh shape reports every face it contacts — floor AND wall).
bool CollectPlane(b3ShapeId /*shapeId*/, const b3PlaneResult* pPlanes, i32 cPlanes, void* pContext)
{
    auto* pCollector = static_cast<PlaneCollector*>(pContext);
    for (i32 i = 0; i < cPlanes && pCollector->cPlanes < 8; ++i) {
        b3CollisionPlane& out = pCollector->aPlanes[pCollector->cPlanes++];
        out.plane = pPlanes[i].plane;
        out.pushLimit = FLT_MAX;      // rigid world geometry
        out.push = 0;
        out.clipVelocity = true;
    }
    return pCollector->cPlanes < 8;
}
} // namespace

static b3Capsule MoverCapsule(const CharacterMoverConfig& config)
{
    // Local space, relative to the FEET origin passed as the cast origin.
    b3Capsule capsule;
    capsule.center1 = { 0, config.fRadius + config.fSkin, 0 };
    capsule.center2 = { 0, config.fHeight - config.fRadius, 0 };
    capsule.radius = config.fRadius;
    return capsule;
}

f32 CharacterMover::CastCapsule(PhysicsWorld& world, Vec3 fromFeet, Vec3 delta) const
{
    b3Capsule capsule = MoverCapsule(m_config);
    return b3World_CastMover(world.m_pImpl->world, ToB3Pos(fromFeet), &capsule, ToB3(delta),
                             b3DefaultQueryFilter(), nullptr, nullptr);
}

void CharacterMover::Update(PhysicsWorld& world, Vec3& velocity, f32 secDt, bool bJumpLift)
{
    const bool bWasGrounded = m_bGrounded;
    const f32 kfCosMaxSlope = cosf(RadFromDeg(m_config.degMaxSlope));
    Vec3 delta = velocity * secDt;

    // 1) Advance along the slide-aware mover cast.
    f32 fFraction = CastCapsule(world, m_feetPos, delta);
    Vec3 posAfter = m_feetPos + delta * fFraction;
    Vec3 remaining = delta * (1.0f - fFraction);

    // 2) Step-up: blocked while grounded with horizontal intent -> try over the ledge.
    if (fFraction < 0.98f && bWasGrounded) {
        Vec3 remainingH{ remaining.x, 0, remaining.z };
        if (remainingH.Length() > 1e-5f) {
            Vec3 up{ 0, m_config.fStepHeight, 0 };
            f32 fUp = CastCapsule(world, posAfter, up);
            Vec3 posUp = posAfter + up * fUp;
            f32 fFwd = CastCapsule(world, posUp, remainingH);
            Vec3 posFwd = posUp + remainingH * fFwd;
            Vec3 down{ 0, -(m_config.fStepHeight * fUp + 0.02f), 0 };
            f32 fDown = CastCapsule(world, posFwd, down);
            Vec3 posStepped = posFwd + down * fDown;

            // Accept only if the step actually gained forward progress.
            Vec3 dirH = remainingH.Normalized();
            f32 fPlainGain = (posAfter - m_feetPos).Dot(dirH);
            f32 fStepGain = (posStepped - m_feetPos).Dot(dirH);
            if (fStepGain > fPlainGain + 0.001f) {
                posAfter = posStepped;
                remaining = Vec3{};
            }
        }
    }

    // 3) Depenetrate + consume any remainder via the plane solver; clip velocity.
    PlaneCollector collector;
    b3Capsule capsule = MoverCapsule(m_config);
    b3World_CollideMover(world.m_pImpl->world, ToB3Pos(posAfter), &capsule,
                         b3DefaultQueryFilter(), &CollectPlane, &collector);
    if (collector.cPlanes > 0) {
        b3PlaneSolverResult solved = b3SolvePlanes(ToB3(remaining), collector.aPlanes, collector.cPlanes);
        posAfter = posAfter + Vec3{ solved.delta.x, solved.delta.y, solved.delta.z };
        b3Vec3 clipped = b3ClipVector(ToB3(velocity), collector.aPlanes, collector.cPlanes);
        velocity = { clipped.x, clipped.y, clipped.z };
    } else {
        posAfter = posAfter + remaining;
    }

    m_cLastPlanes = u32(collector.cPlanes);
    m_fLastFraction = fFraction;

    // 4) Ground state from the contact planes gathered this frame.
    m_bGrounded = false;
    for (i32 i = 0; i < collector.cPlanes; ++i)
        if (collector.aPlanes[i].plane.normal.y >= kfCosMaxSlope) { m_bGrounded = true; break; }

    // 5) Ground snap: keep feet glued walking down stairs/ledges (never on jump launch).
    if (!m_bGrounded && bWasGrounded && !bJumpLift && velocity.y <= 0.01f) {
        Vec3 snap{ 0, -m_config.fGroundSnap, 0 };
        f32 fSnap = CastCapsule(world, posAfter, snap);
        if (fSnap < 1.0f) {
            posAfter = posAfter + snap * fSnap;
            m_bGrounded = true;
            if (velocity.y < 0) velocity.y = 0;
        }
    }
    if (m_bGrounded && velocity.y < 0) velocity.y = 0;

    m_feetPos = posAfter;
}

void PhysicsWorld::DebugDraw(RenderSystem& render)
{
    // Static wireframes straight from the cooked BVH data — exact for static
    // bodies; b3World_Draw takes over when transforms can change (D15).
    Impl& impl = *m_pImpl;
    const u32 kRgba = RGBA(80, 230, 120);
    for (u32 iBody = 0; iBody < impl.bodies.Count(); ++iBody) {
        const Impl::BodyRec& rec = impl.bodies[iBody];
        if (!rec.bUsed || !rec.pMesh) continue;
        Mat44 matWorld = Mat44::FromTransform(rec.xform);
        const b3Vec3* pVerts = b3GetMeshVertices(rec.pMesh);
        const b3MeshTriangle* pTris = b3GetMeshTriangles(rec.pMesh);
        for (i32 iTri = 0; iTri < rec.pMesh->triangleCount; ++iTri) {
            Vec3 a = TransformPoint(matWorld, { pVerts[pTris[iTri].index1].x, pVerts[pTris[iTri].index1].y, pVerts[pTris[iTri].index1].z });
            Vec3 b = TransformPoint(matWorld, { pVerts[pTris[iTri].index2].x, pVerts[pTris[iTri].index2].y, pVerts[pTris[iTri].index2].z });
            Vec3 c = TransformPoint(matWorld, { pVerts[pTris[iTri].index3].x, pVerts[pTris[iTri].index3].y, pVerts[pTris[iTri].index3].z });
            render.AddLine(a, b, kRgba);
            render.AddLine(b, c, kRgba);
            render.AddLine(c, a, kRgba);
        }
    }
}

u32 PhysicsWorld::BodyCount() const { return m_pImpl->cBodies; }
