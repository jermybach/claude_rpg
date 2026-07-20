#pragma once
#include "Core/CoreTypes.h"
#include "Core/Math/Math.h"
#include "Engine/Actor/Actor.h"
#include "Engine/Data/FormID.h"

// Spawns actors from records (docs/03 §5). v1 supports Static bases; NPC/Door/
// Container kinds arrive with their sprint days.
//
// TODO ROADMAP (ActorFactory):
//  - [D8]  Static spawn w/ render part                              (done)
//  - [D9]  static collision body via worldspace physics             (done)
//  - [D10] Door kind + UsablePart teleport targets
//  - [D11] NPC/Container kinds, StatsPart/InventoryPart from records
//  - [D14] AIPart attach for NPC kind

struct RefSpawn {
    RefID  idRef;
    FormID idBase;
    Transform xform;
};

class PhysicsWorld;

namespace ActorFactory {
    // Returns null when the base record is missing/unsupported (logged, not fatal —
    // mods must not crash the game). pPhysics may be null (headless tests).
    Actor* SpawnFromRef(const RefSpawn& ref, PhysicsWorld* pPhysics);
    void   Destroy(Actor* pActor, PhysicsWorld* pPhysics);
}
