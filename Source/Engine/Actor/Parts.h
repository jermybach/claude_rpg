#pragma once
#include "Core/CoreTypes.h"
#include "Engine/Assets/Assets.h"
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
