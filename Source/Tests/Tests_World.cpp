#include "Tests/TestFramework.h"
#include "Engine/World/World.h"
#include "Engine/Actor/Parts.h"
#include "Engine/Physics/Physics.h"
#include "Engine/Data/ModDB.h"
#include "Engine/Console/Console.h"

// Headless streaming test against the checked-in WorldTest fixture (5x5 cells,
// cellSize 32). AssetDB is not initialized, so actors spawn without render
// parts — exactly the docs/08 §A "headless world" configuration. A physics
// world IS created (box3d runs fine headless); no bodies attach without meshes.

TEST(World_StreamingRing)
{
    // ModDB fixture already loaded by Tests_ModDB (test order is reversed
    // registration; be defensive and (re)load — LoadAll is idempotent).
    CHECK(ModDB::Get().LoadAll(SDLRPG_SOURCE_DIR "/Data"));
    WorldDB& world = WorldDB::Get();
    CHECK(world.LoadFromRecords());
    CHECK(world.WorldspaceCount() == 2);   // WsTest + WsShack01 interior

    // coc via the console path (proves command registration end-to-end)
    CHECK(Console::FindCommand("coc") != nullptr);
    Console::Exec("coc TestCell");
    CHECK(world.Active() != nullptr);
    CHECK(world.Active()->m_name == Name(StringView("WsTest")));
    CHECK(world.Active()->m_fCellSize == 32.0f);

    Vec3 pos;
    CHECK(world.ConsumeTeleport(pos));
    CHECK(pos.x == 16.0f && pos.z == 16.0f);      // center of cell (0,0)
    CHECK(!world.ConsumeTeleport(pos));           // one-shot

    // Ring radius 1 around (0,0) -> 3x3 = 9 cells
    world.UpdateStreaming(pos);
    CHECK(world.LoadedCellCount() == 9);
    u32 cActors = world.LoadedActorCount();
    CHECK(cActors >= 9 * 3);                      // slab + >=2 crates per cell

    // Cross one cell east: ring shifts, hysteresis keeps the row behind
    Vec3 posEast{ pos.x + 32.0f, pos.y, pos.z };
    world.UpdateStreaming(posEast);
    CHECK(world.LoadedCellCount() == 12);         // 3 new loaded, old row within r+1 stays

    // Two cells further: out-of-ring cells beyond r+1 unload
    Vec3 posFarEast{ pos.x + 64.0f, pos.y, pos.z };
    world.UpdateStreaming(posFarEast);
    // center now (2,0): loaded = ring(1..2 cols within grid) minus unloaded col -2..-1
    CHECK(world.LoadedCellCount() < 12);
    CHECK(world.LoadedActorCount() > 0);

    // coc again re-centers cleanly (worldspace unchanged)
    Console::Exec("coc WsTestCell_-2_-2");
    CHECK(world.ConsumeTeleport(pos));
    world.UpdateStreaming(pos);
    CHECK(world.LoadedCellCount() >= 4);          // corner cell: 2x2 ring inside the grid

    // Physics world exists for the active worldspace (box3d headless)
    CHECK(world.ActivePhysics() != nullptr);
    CHECK(world.ActivePhysics()->BodyCount() == 0);   // no meshes -> no bodies (headless)
    RayHit hit = world.ActivePhysics()->RayCast({ 0, 10, 0 }, { 0, -10, 0 });
    CHECK(!hit.bHit);                             // empty world: clean miss, no crash
}

TEST(World_DoorTransition)
{
    // Self-sufficient: test registration is LIFO, so never rely on another
    // test having loaded the fixture first.
    CHECK(ModDB::Get().LoadAll(SDLRPG_SOURCE_DIR "/Data"));
    WorldDB& world = WorldDB::Get();
    CHECK(world.LoadFromRecords());
    Console::Exec("coc TestCell");
    Vec3 pos;
    CHECK(world.ConsumeTeleport(pos));
    world.UpdateStreaming(pos);

    // Find the shack door among the loaded actors (headless spawn has parts).
    Actor* pDoor = nullptr;
    Worldspace* pWs = world.Active();
    for (u32 iCell = 0; iCell < pWs->m_cells.Count() && !pDoor; ++iCell) {
        Cell& cell = pWs->m_cells[iCell];
        if (!cell.bLoaded) continue;
        for (u32 i = 0; i < cell.actors.Count(); ++i)
            if (cell.actors[i]->pUsable) { pDoor = cell.actors[i]; break; }
    }
    CHECK(pDoor != nullptr);
    CHECK(pDoor->eKind == EActorKind::Door);
    CHECK(pDoor->pUsable->bTeleport);

    // Activate -> fade out -> swap at black -> fade in.
    world.Activate(*pDoor);
    CHECK(world.IsTransitioning());
    for (u32 i = 0; i < 60 && world.IsTransitioning(); ++i) {
        world.UpdateTransition(1.0f / 60.0f);
        if (world.FadeAlpha() >= 1.0f) break;
    }
    CHECK(world.Active()->m_name == Name(StringView("WsShack01")));   // swapped at black

    f32 radYaw = 0;
    CHECK(world.ConsumeTeleport(pos, &radYaw));
    CHECK(pos.x > 990.0f && pos.x < 1010.0f);     // shack interior position
    CHECK(radYaw > 3.0f);                         // 180 degrees facing back into the room

    // Interior worldspace loads whole on streaming
    world.UpdateStreaming(pos);
    CHECK(world.LoadedActorCount() >= 5);         // slab, crates, pillar, exit door

    // Fade completes back to clear
    for (u32 i = 0; i < 120 && world.IsTransitioning(); ++i)
        world.UpdateTransition(1.0f / 60.0f);
    CHECK(!world.IsTransitioning());
    CHECK(world.FadeAlpha() == 0.0f);
}
