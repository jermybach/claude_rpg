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
                                           const Transform& xform, const void* pCookKey)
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
    }
    return hit;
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
