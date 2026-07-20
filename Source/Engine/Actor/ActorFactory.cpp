#include "Engine/Actor/ActorFactory.h"
#include "Engine/Actor/Parts.h"
#include "Engine/Assets/Assets.h"
#include "Engine/Data/ModDB.h"
#include "Engine/Physics/Physics.h"
#include "Core/Debug/Log.h"
#include "Core/Memory/Memory.h"

Actor* ActorFactory::SpawnFromRef(const RefSpawn& ref, PhysicsWorld* pPhysics)
{
    const Record* pBase = ModDB::Get().Find(ref.idBase);
    if (!pBase) {
        LOG_WARN(Actor, "ref %llX: base record missing/tombstoned — skipped", ref.idRef.v);
        return nullptr;
    }

    auto* pActor = MemNew<Actor>(EMemTag::Actor);
    pActor->idBase = ref.idBase;
    pActor->idRef = ref.idRef;
    pActor->xform = ref.xform;

    switch (pBase->eType) {
        case ERecordType::Static:
        case ERecordType::Door: {
            pActor->eKind = pBase->eType == ERecordType::Door ? EActorKind::Door : EActorKind::Static;
            if (pBase->payload.Find("bCollision").AsBool(true))
                pActor->flags |= kActorFlagCollision;
            StringView svMesh = pBase->payload.Find("mesh").AsString();
            if (!svMesh.IsEmpty() && AssetDB::Get().IsRunning()) {
                auto* pRender = MemNew<RenderPart>(EMemTag::Actor);
                pRender->pMesh = AssetDB::Get().LoadMesh(svMesh);
                pActor->pRender = pRender;
            }
            if (pBase->eType == ERecordType::Door) {
                auto* pUsable = MemNew<UsablePart>(EMemTag::Actor);
                pUsable->strPrompt = Name(pBase->payload.Find("prompt").AsString("Open"));
                JsonValue teleport = pBase->payload.Find("teleport");
                if (teleport.IsObject()) {
                    pUsable->bTeleport = true;
                    pUsable->teleportCell = Name(teleport.Find("cell").AsString());
                    JsonValue pos = teleport.Find("pos");
                    pUsable->teleportPos = { f32(pos.At(0).AsF64()), f32(pos.At(1).AsF64()), f32(pos.At(2).AsF64()) };
                    pUsable->degTeleportYaw = f32(teleport.Find("yawDeg").AsF64(0));
                }
                pActor->pUsable = pUsable;
            }
            // Collision body attaches once the mesh is Ready (needs CPU geometry) —
            // WorldDB::AttachPhysicsBodies polls during streaming (D9).
            (void)pPhysics;
            break;
        }
        default:
            LOG_WARN(Actor, "base %s: kind %s not spawnable yet — placeholder static",
                     pBase->editorId.CStr(), RecordTypeName(pBase->eType));
            pActor->eKind = EActorKind::Static;
            break;
    }
    return pActor;
}

void ActorFactory::Destroy(Actor* pActor, PhysicsWorld* pPhysics)
{
    if (!pActor) return;
    if (pActor->pPhysics) {
        if (pPhysics && pActor->pPhysics->hBody.IsValid())
            pPhysics->RemoveBody(pActor->pPhysics->hBody);
        MemDelete(pActor->pPhysics);
    }
    if (pActor->pRender) MemDelete(pActor->pRender);
    if (pActor->pUsable) MemDelete(pActor->pUsable);
    MemDelete(pActor);
}
