#pragma once
#include "Core/CoreTypes.h"
#include "Engine/Assets/Assets.h"
#include "Engine/Data/FormID.h"
#include "Engine/Physics/Physics.h"

// Actor part structs (docs/03 §5): plain nullable members, MemNew'd by the
// factory. Parts grow per the sprint plan — one struct here per gameplay need.
//
// TODO ROADMAP (Parts):
//  - [D8]  RenderPart (mesh asset)                                  (done)
//  - [D9]  PhysicsPart (static body handle)                         (done)
//  - [D11] StatsPart (hp/level/skills), InventoryPart, UsablePart (doors/containers)
//  - [D13] AnimPart joins from Engine/Anim/Anim.h
//  - [D14] AIPart (state, perception timers, path)

struct RenderPart {
    const MeshAsset* pMesh = nullptr;
};

struct PhysicsPart {
    PhysBodyHandle hBody;
};

// Doors, buttons, containers. Door teleports (docs/03 §6 seamless feel);
// containers flag here and carry their contents in the actor's InventoryPart
// (loot UI arrives D17 — until then interaction logs contents).
struct UsablePart {
    Name strPrompt;              // "Open", "Use" — HUD prompt text (D17)
    bool bTeleport = false;
    Name teleportCell;           // target cell editorId (any worldspace)
    Vec3 teleportPos;            // world position in the target worldspace
    f32  degTeleportYaw = 0;     // facing after arrival
    bool bContainer = false;
};

// One inventory line. KV metadata (docs/03 §10: {"health":"0.9"}) joins at D17
// with the inventory UI — the field layout here is already save-file shape.
struct ItemStack {
    FormID idItem;
    u32    cCount = 1;
};

struct InventoryPart {
    TArray<ItemStack> items;
};

struct StatsPart {
    f32 fHp = 100;
    f32 fHpMax = 100;
    u32 nLevel = 1;
    // TODO(D18): xp + skills (barter for vendors) once progression lands
};
