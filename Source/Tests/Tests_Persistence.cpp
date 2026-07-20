#include "Tests/TestFramework.h"
#include "Engine/World/World.h"
#include "Engine/Actor/Parts.h"
#include "Engine/Data/ModDB.h"
#include "Engine/Console/Console.h"

// D11 acceptance (docs/06): leave/return cell -> moved actor position
// persists in-session; persistent NPCs survive unload by identity;
// tombstones suppress respawn. This is the in-memory half of the save
// round-trip test that D12 extends to disk.

static Actor* FindActorOfKind(Cell& cell, EActorKind eKind, Actor* pSkip = nullptr)
{
    for (u32 i = 0; i < cell.actors.Count(); ++i)
        if (cell.actors[i]->eKind == eKind && cell.actors[i] != pSkip)
            return cell.actors[i];
    return nullptr;
}

TEST(Persistence_DiffsAndPersistentActors)
{
    CHECK(ModDB::Get().LoadAll(SDLRPG_SOURCE_DIR "/Data"));
    WorldDB& world = WorldDB::Get();
    CHECK(world.LoadFromRecords());
    Console::Exec("coc TestCell");
    Vec3 spawnPos;
    CHECK(world.ConsumeTeleport(spawnPos));
    world.UpdateStreaming(spawnPos);

    Cell* pCenter = world.Active()->FindCell({ 0, 0 });
    CHECK(pCenter != nullptr && pCenter->bLoaded);

    // NPC spawned from its Actor record with stats + inventory, persistent.
    Actor* pNpc = FindActorOfKind(*pCenter, EActorKind::NPC);
    CHECK(pNpc != nullptr);
    CHECK((pNpc->flags & kActorFlagPersistent) != 0);
    CHECK(pNpc->pStats && pNpc->pStats->fHpMax == 40.0f && pNpc->pStats->nLevel == 2);
    CHECK(pNpc->pInventory && pNpc->pInventory->items.Count() == 2);
    CHECK(pNpc->pInventory->items[1].cCount == 2);          // 2x stimpack

    // Container carries its record inventory.
    Actor* pLocker = FindActorOfKind(*pCenter, EActorKind::Container);
    CHECK(pLocker != nullptr);
    CHECK(pLocker->pUsable && pLocker->pUsable->bContainer);
    CHECK(pLocker->pInventory && pLocker->pInventory->items.Count() == 2);
    world.Activate(*pLocker);                               // logs contents; must not crash

    // Move a plain crate and remember identities.
    Actor* pCrate = FindActorOfKind(*pCenter, EActorKind::Static);
    CHECK(pCrate != nullptr);
    RefID idCrate = pCrate->idRef;
    Vec3 posMoved = pCrate->xform.pos + Vec3{ 0, 3.0f, 0 };
    pCrate->xform.pos = posMoved;
    RefID idNpc = pNpc->idRef;

    // Walk far east: center cell unloads (beyond r+1 hysteresis).
    Vec3 posFar{ spawnPos.x + 4 * 32.0f, spawnPos.y, spawnPos.z };
    world.UpdateStreaming(posFar);
    CHECK(!pCenter->bLoaded);
    CHECK(world.State().DiffCount() >= 1);                  // crate delta flushed
    CHECK(world.Active()->m_persistent.Count() >= 2);       // both NPCs parked, alive

    // Return: crate respawns at the MOVED position, NPC comes back by identity.
    world.UpdateStreaming(spawnPos);
    CHECK(pCenter->bLoaded);
    Actor* pCrateBack = nullptr;
    Actor* pNpcBack = nullptr;
    for (u32 i = 0; i < pCenter->actors.Count(); ++i) {
        if (pCenter->actors[i]->idRef == idCrate) pCrateBack = pCenter->actors[i];
        if (pCenter->actors[i]->idRef == idNpc) pNpcBack = pCenter->actors[i];
    }
    CHECK(pCrateBack != nullptr);
    CHECK(pCrateBack != pCrate);                            // fresh spawn...
    Vec3 dApplied = pCrateBack->xform.pos - posMoved;
    CHECK(dApplied.Length() < 0.01f);                       // ...at the persisted transform
    CHECK(pNpcBack == pNpc);                                // SAME actor reclaimed, not respawned
    CHECK(pNpcBack->pInventory && pNpcBack->pInventory->items.Count() == 2);

    // Reverting a diff clears it: move the crate back to baseline and unload.
    pCrateBack->xform = pCrateBack->xformBaseline;
    world.UpdateStreaming(posFar);
    CHECK(world.State().FindDiff(idCrate) == nullptr);

    // Tombstone: the crate never comes back.
    world.State().Tombstone(idCrate);
    world.UpdateStreaming(spawnPos);
    bool bCrateFound = false;
    for (u32 i = 0; i < pCenter->actors.Count(); ++i)
        if (pCenter->actors[i]->idRef == idCrate) bCrateFound = true;
    CHECK(!bCrateFound);
}
