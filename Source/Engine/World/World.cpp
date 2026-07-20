#include "Engine/World/World.h"
#include "Engine/Actor/Parts.h"
#include "Engine/Console/Console.h"
#include "Engine/Data/ModDB.h"
#include "Engine/Physics/Physics.h"
#include "Engine/Render/RenderSystem.h"
#include "Core/Debug/Log.h"
#include "Core/Memory/Memory.h"
#include <cmath>
#include <cstdlib>

CONVAR_INT(g_cvStreamRadius, "stream_radius", 1, kConFlagArchive, "Cell streaming ring radius");

Cell* Worldspace::FindCell(CellCoord coord)
{
    u32* pIndex = m_cellLookup.Find(coord);
    return pIndex ? &m_cells[*pIndex] : nullptr;
}

CellCoord Worldspace::CoordFromPos(Vec3 pos) const
{
    return { i32(floorf(pos.x / m_fCellSize)), i32(floorf(pos.z / m_fCellSize)) };
}

WorldDB& WorldDB::Get()
{
    static WorldDB s_world;
    return s_world;
}

static Vec3 ParseVec3(JsonValue v)
{
    return { f32(v.At(0).AsF64()), f32(v.At(1).AsF64()), f32(v.At(2).AsF64()) };
}

bool WorldDB::LoadFromRecords()
{
    // Rebuild from scratch (reload.data path re-enters here).
    for (u32 i = 0; i < m_worldspaces.Count(); ++i) {
        Worldspace* pWs = m_worldspaces[i];
        Worldspace* pPrevActive = m_pActive;
        m_pActive = pWs;                       // UnloadCell resolves physics via active
        for (u32 iCell = 0; iCell < pWs->m_cells.Count(); ++iCell)
            if (pWs->m_cells[iCell].bLoaded) UnloadCell(pWs->m_cells[iCell]);
        for (u32 iPark = 0; iPark < pWs->m_persistent.Count(); ++iPark)
            ActorFactory::Destroy(pWs->m_persistent[iPark], pWs->m_pPhysics);
        pWs->m_persistent.Clear();
        m_pActive = pPrevActive;
        if (pWs->m_pPhysics) PhysicsWorld::Destroy(pWs->m_pPhysics);
        MemDelete(pWs);
    }
    m_worldspaces.Clear();
    m_pActive = nullptr;
    m_worldState.Reset();
    m_eTransition = ETransition::None;
    m_fFade = 0;

    ModDB& db = ModDB::Get();
    THashMap<u64, Worldspace*> byName;

    // Pass 1: worldspaces.
    db.ForEachRecord([&](const Record& record) {
        if (record.eType != ERecordType::Worldspace || record.bTombstone) return;
        auto* pWs = MemNew<Worldspace>(EMemTag::World);
        pWs->m_name = record.editorId;
        pWs->m_bInterior = record.payload.Find("bInterior").AsBool(false);
        pWs->m_fCellSize = f32(record.payload.Find("cellSize").AsF64(160.0));
        m_worldspaces.Add(pWs);
        byName.Insert(record.editorId.Value(), pWs);
    });

    // Pass 2: cells + refs.
    u32 cCells = 0, cRefs = 0;
    db.ForEachRecord([&](const Record& record) {
        if (record.eType != ERecordType::Cell || record.bTombstone) return;
        Name wsName(record.payload.Find("worldspace").AsString());
        Worldspace** ppWs = byName.Find(wsName.Value());
        if (!ppWs) {
            LOG_WARN(World, "cell %s references unknown worldspace '%s'", record.editorId.CStr(), wsName.CStr());
            return;
        }
        Worldspace& ws = **ppWs;

        Cell cell;
        cell.idRecord = record.id;
        cell.editorId = record.editorId;
        JsonValue coord = record.payload.Find("coord");
        cell.coord = { i32(coord.At(0).AsI64()), i32(coord.At(1).AsI64()) };

        JsonValue refs = record.payload.Find("refs");
        for (u32 i = 0; i < refs.Count(); ++i) {
            JsonValue refJson = refs.At(i);
            RefSpawn ref;
            String strLocal(refJson.Find("localId").AsString());
            u32 idLocal = u32(strtoul(strLocal.CStr(), nullptr, 16));
            // Ref identity lives in the same file slot as its cell record.
            ref.idRef = RefID::FromPlaced(FormID::Make(record.id.Slot(), idLocal));
            ref.idBase = db.IdOf(Name(refJson.Find("base").AsString()));
            if (!ref.idBase.IsValid()) {
                LOG_WARN(World, "cell %s ref %u: unknown base '%.*s'", record.editorId.CStr(), i,
                         int(refJson.Find("base").AsString().Length()), refJson.Find("base").AsString().Data());
                continue;
            }
            ref.xform.pos = ParseVec3(refJson.Find("pos"));
            ref.xform.rot = Quat::FromAxisAngle({ 0, 1, 0 }, RadFromDeg(f32(refJson.Find("yawDeg").AsF64(0))));
            ref.xform.scale = f32(refJson.Find("scale").AsF64(1.0));
            cell.refs.Add(ref);
            ++cRefs;
        }
        ws.m_cellLookup.Insert(cell.coord, ws.m_cells.Count());
        ws.m_cells.Add(static_cast<Cell&&>(cell));
        ++cCells;
    });

    LOG_INFO(World, "world db: %u worldspaces, %u cells, %u refs", m_worldspaces.Count(), cCells, cRefs);
    return m_worldspaces.Count() > 0;
}

void WorldDB::SetActive(Worldspace* pWorldspace)
{
    if (m_pActive == pWorldspace) return;
    if (m_pActive) {
        for (u32 i = 0; i < m_pActive->m_cells.Count(); ++i)
            if (m_pActive->m_cells[i].bLoaded) UnloadCell(m_pActive->m_cells[i]);
        // Physics world survives on the inactive worldspace: persistent-actor
        // simulation stays off until D11 decides otherwise. TODO(D11).
    }
    m_pActive = pWorldspace;
    if (m_pActive && !m_pActive->m_pPhysics)
        m_pActive->m_pPhysics = PhysicsWorld::Create();
    LOG_INFO(World, "active worldspace: %s", m_pActive ? m_pActive->m_name.CStr() : "<none>");
}

bool WorldDB::TeleportToCell(Name cellEditorId, Vec3 pos, f32 radYaw)
{
    for (u32 iWs = 0; iWs < m_worldspaces.Count(); ++iWs) {
        Worldspace* pWs = m_worldspaces[iWs];
        for (u32 i = 0; i < pWs->m_cells.Count(); ++i) {
            Cell& cell = pWs->m_cells[i];
            if (cell.editorId != cellEditorId) continue;
            SetActive(pWs);
            m_teleportPos = pos;
            m_radTeleportYaw = radYaw;
            m_bTeleportPending = true;
            return true;
        }
    }
    LOG_WARN(World, "teleport: no cell named '%s'", cellEditorId.CStr());
    return false;
}

bool WorldDB::Coc(Name cellEditorId)
{
    for (u32 iWs = 0; iWs < m_worldspaces.Count(); ++iWs) {
        Worldspace* pWs = m_worldspaces[iWs];
        for (u32 i = 0; i < pWs->m_cells.Count(); ++i) {
            Cell& cell = pWs->m_cells[i];
            if (cell.editorId != cellEditorId) continue;
            f32 fSize = pWs->m_fCellSize;
            Vec3 pos{ (f32(cell.coord.x) + 0.5f) * fSize, 2.0f, (f32(cell.coord.y) + 0.5f) * fSize };
            LOG_INFO(World, "coc %s -> %s (%d,%d)", cellEditorId.CStr(), pWs->m_name.CStr(),
                     cell.coord.x, cell.coord.y);
            return TeleportToCell(cellEditorId, pos, 0);
        }
    }
    LOG_WARN(World, "coc: no cell named '%s'", cellEditorId.CStr());
    return false;
}

bool WorldDB::ConsumeTeleport(Vec3& outPos, f32* pOutRadYaw)
{
    if (!m_bTeleportPending) return false;
    outPos = m_teleportPos;
    if (pOutRadYaw) *pOutRadYaw = m_radTeleportYaw;
    m_bTeleportPending = false;
    return true;
}

void WorldDB::Activate(Actor& actor)
{
    if (!actor.pUsable) return;
    UsablePart& usable = *actor.pUsable;
    if (usable.bTeleport) {
        if (m_eTransition != ETransition::None) return;    // one door at a time
        m_eTransition = ETransition::FadeOut;
        m_transitionCell = usable.teleportCell;
        m_transitionPos = usable.teleportPos;
        m_degTransitionYaw = usable.degTeleportYaw;
        LOG_INFO(World, "door -> %s", usable.teleportCell.CStr());
    } else if (usable.bContainer) {
        // Loot UI arrives D17 — log contents so interaction is testable now.
        if (!actor.pInventory || actor.pInventory->items.IsEmpty()) {
            LOG_INFO(World, "container: empty");
            return;
        }
        for (u32 i = 0; i < actor.pInventory->items.Count(); ++i) {
            const ItemStack& stack = actor.pInventory->items[i];
            const Record* pItem = ModDB::Get().Find(stack.idItem);
            LOG_INFO(World, "container: %ux %s", stack.cCount,
                     pItem ? pItem->editorId.CStr() : "<missing>");
        }
    }
}

void WorldDB::UpdateTransition(f32 secDt)
{
    switch (m_eTransition) {
        case ETransition::FadeOut:
            m_fFade += secDt / kSecFadeOut;
            if (m_fFade >= 1.0f) {
                m_fFade = 1.0f;
                // At black: swap worldspace + queue the arrival teleport. The
                // next UpdateStreaming (same frame, post-teleport) loads the
                // destination — interiors load whole, so arrival is instant.
                TeleportToCell(m_transitionCell, m_transitionPos, RadFromDeg(m_degTransitionYaw));
                m_eTransition = ETransition::FadeIn;
            }
            break;
        case ETransition::FadeIn:
            m_fFade -= secDt / kSecFadeIn;
            if (m_fFade <= 0.0f) {
                m_fFade = 0.0f;
                m_eTransition = ETransition::None;
            }
            break;
        case ETransition::None:
            break;
    }
}

static bool XformDiffers(const Transform& a, const Transform& b)
{
    const f32 kEps = 1e-3f;
    Vec3 d = a.pos - b.pos;
    f32 fRotDot = a.rot.x * b.rot.x + a.rot.y * b.rot.y + a.rot.z * b.rot.z + a.rot.w * b.rot.w;
    return d.Length() > kEps || fRotDot < 0.9999f || (a.scale - b.scale > kEps) || (b.scale - a.scale > kEps);
}

void WorldDB::LoadCell(Cell& cell)
{
    cell.bLoaded = true;
    u32 iCell = u32(&cell - m_pActive->m_cells.Data());
    PhysicsWorld* pPhysics = m_pActive->m_pPhysics;

    for (u32 i = 0; i < cell.refs.Count(); ++i) {
        const RefSpawn& ref = cell.refs[i];
        if (m_worldState.IsTombstoned(ref.idRef)) continue;

        // Persistent actors were parked, not destroyed — reclaim by identity.
        Actor* pActor = nullptr;
        for (u32 iPark = 0; iPark < m_pActive->m_persistent.Count(); ++iPark) {
            if (m_pActive->m_persistent[iPark]->idRef == ref.idRef) {
                pActor = m_pActive->m_persistent[iPark];
                m_pActive->m_persistent.RemoveAtSwap(iPark);
                break;
            }
        }
        if (!pActor) {
            pActor = ActorFactory::SpawnFromRef(ref, pPhysics);
            if (!pActor) continue;
            if (const ActorDiff* pDiff = m_worldState.FindDiff(ref.idRef)) {
                if (pDiff->bHasXform) pActor->xform = pDiff->xform;
                if (pDiff->bDead) pActor->flags |= kActorFlagDead;
            }
        }
        pActor->iCell = iCell;
        cell.actors.Add(pActor);
    }
    LOG_INFO(World, "cell (%d,%d) loaded: %u actors", cell.coord.x, cell.coord.y, cell.actors.Count());
}

void WorldDB::UnloadCell(Cell& cell)
{
    PhysicsWorld* pPhysics = m_pActive ? m_pActive->m_pPhysics : nullptr;
    for (u32 i = 0; i < cell.actors.Count(); ++i) {
        Actor* pActor = cell.actors[i];

        // Flush the live delta vs the as-placed baseline (docs/03 §7.4).
        ActorDiff diff;
        diff.bHasXform = XformDiffers(pActor->xform, pActor->xformBaseline);
        if (diff.bHasXform) diff.xform = pActor->xform;
        diff.bDead = pActor->IsDead();
        if (diff.bHasXform || diff.bDead)
            m_worldState.RecordDiff(pActor->idRef, diff);
        else
            m_worldState.ClearDiff(pActor->idRef);      // reverted to default state

        if (pActor->flags & kActorFlagPersistent) {
            // Park: drop the physics body (worldspace may swap), keep the actor.
            if (pActor->pPhysics) {
                if (pPhysics && pActor->pPhysics->hBody.IsValid())
                    pPhysics->RemoveBody(pActor->pPhysics->hBody);
                MemDelete(pActor->pPhysics);
                pActor->pPhysics = nullptr;
            }
            m_pActive->m_persistent.Add(pActor);
        } else {
            ActorFactory::Destroy(pActor, pPhysics);
        }
    }
    cell.actors.Clear();
    cell.bLoaded = false;
    LOG_INFO(World, "cell (%d,%d) unloaded", cell.coord.x, cell.coord.y);
}

void WorldDB::UpdateStreaming(Vec3 focusPos)
{
    if (!m_pActive) return;
    Worldspace& ws = *m_pActive;

    if (ws.m_bInterior) {
        for (u32 i = 0; i < ws.m_cells.Count(); ++i)
            if (!ws.m_cells[i].bLoaded) LoadCell(ws.m_cells[i]);
        return;
    }

    CellCoord center = ws.CoordFromPos(focusPos);
    i32 r = Max(g_cvStreamRadius.GetInt(), 0);
    for (u32 i = 0; i < ws.m_cells.Count(); ++i) {
        Cell& cell = ws.m_cells[i];
        i32 dx = cell.coord.x - center.x;
        i32 dy = cell.coord.y - center.y;
        i32 dist = Max(dx < 0 ? -dx : dx, dy < 0 ? -dy : dy);   // chebyshev ring
        if (!cell.bLoaded && dist <= r) LoadCell(cell);
        else if (cell.bLoaded && dist > r + 1) UnloadCell(cell);   // +1 hysteresis avoids boundary thrash
    }
    AttachPhysicsBodies();
}

void WorldDB::AttachPhysicsBodies()
{
    PhysicsWorld* pPhysics = ActivePhysics();
    if (!pPhysics) return;
    for (u32 iCell = 0; iCell < m_pActive->m_cells.Count(); ++iCell) {
        Cell& cell = m_pActive->m_cells[iCell];
        if (!cell.bLoaded) continue;
        for (u32 i = 0; i < cell.actors.Count(); ++i) {
            Actor* pActor = cell.actors[i];
            if (pActor->pPhysics || !(pActor->flags & kActorFlagCollision)) continue;
            if (!pActor->pRender || !pActor->pRender->pMesh) continue;
            const MeshAsset& mesh = *pActor->pRender->pMesh;
            if (mesh.State() != EAssetState::Ready) continue;

            PhysBodyHandle hBody = pPhysics->AddStaticMesh(
                TSpan<const Vec3>(mesh.collisionVerts.Data(), mesh.collisionVerts.Count()),
                TSpan<const u32>(mesh.collisionIndices.Data(), mesh.collisionIndices.Count()),
                pActor->xform, &mesh, pActor);
            if (hBody.IsValid()) {
                auto* pPart = MemNew<PhysicsPart>(EMemTag::Physics);
                pPart->hBody = hBody;
                pActor->pPhysics = pPart;
            } else {
                pActor->flags &= ~u32(kActorFlagCollision);   // don't retry a failed cook every frame
            }
        }
    }
}

void WorldDB::SubmitDraws(RenderSystem& render, PipelineHandle hPipe)
{
    if (!m_pActive) return;
    for (u32 iCell = 0; iCell < m_pActive->m_cells.Count(); ++iCell) {
        Cell& cell = m_pActive->m_cells[iCell];
        if (!cell.bLoaded) continue;
        for (u32 i = 0; i < cell.actors.Count(); ++i) {
            Actor* pActor = cell.actors[i];
            if (!pActor->pRender || !pActor->pRender->pMesh) continue;
            const MeshAsset& mesh = *pActor->pRender->pMesh;
            if (mesh.State() != EAssetState::Ready) continue;
            Mat44 matWorld = Mat44::FromTransform(pActor->xform);
            for (u32 iSub = 0; iSub < mesh.subMeshes.Count(); ++iSub) {
                const MeshAsset::SubMesh& sub = mesh.subMeshes[iSub];
                DrawPacket packet;
                packet.hPipeline = hPipe;
                packet.hVb = mesh.hVb;
                packet.hIb = mesh.hIb;
                packet.iFirstIndex = sub.iFirstIndex;
                packet.cIndices = sub.cIndices;
                packet.ahTextures[0] = (sub.pTexture && sub.pTexture->State() == EAssetState::Ready)
                    ? sub.pTexture->hTexture : AssetDB::Get().Placeholder();
                packet.xformWorld = matWorld;
                render.AddMesh(packet);
            }
        }
    }
}

u32 WorldDB::LoadedCellCount() const
{
    u32 c = 0;
    if (m_pActive)
        for (u32 i = 0; i < m_pActive->m_cells.Count(); ++i)
            if (m_pActive->m_cells[i].bLoaded) ++c;
    return c;
}

u32 WorldDB::LoadedActorCount() const
{
    u32 c = 0;
    if (m_pActive)
        for (u32 i = 0; i < m_pActive->m_cells.Count(); ++i)
            if (m_pActive->m_cells[i].bLoaded) c += m_pActive->m_cells[i].actors.Count();
    return c;
}

CONCOMMAND(Cmd_Coc, "coc", "Center-on-cell: coc <cellEditorId>")
{
    if (args.Count() < 1) { LOG_WARN(Console, "usage: coc <cellEditorId>"); return; }
    WorldDB::Get().Coc(Name(args[0]));
}
