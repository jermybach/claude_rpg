#include "Tests/TestFramework.h"
#include "Engine/World/World.h"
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
    CHECK(world.WorldspaceCount() == 1);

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
