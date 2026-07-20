#pragma once
#include "Core/CoreTypes.h"
#include "Core/Math/Math.h"
#include "Core/Containers/TArray.h"
#include "Core/Containers/TLinkedList.h"
#include "Engine/Data/FormID.h"

// Custom actor model (docs/03 §5). NOT an ECS: fixed nullable part pointers,
// custom RTTI via EActorKind (RTTI is compiled out project-wide).
//
// TODO ROADMAP (Actor):
//  - [D8]  ActorFactory::Spawn(base record, RefID, Transform) for render-only statics
//  - [D11] StatsPart/InventoryPart/UsablePart + persistent actors + baseline diffing
//  - [D13] AnimPart (ozz playback + locomotion blend)
//  - [D14] AIPart (states, perception) — Game/AI drives, part holds state
//  - [D15] death -> corpse container conversion (bDead, loot via UsablePart)
//  - [ ]   per-need tick lists instead of one mega-list (AI @ full rate,
//          anim only when visible, physics-sync when awake)

enum class EActorKind : u8 {
    Static, Player, NPC, Creature, Door, Container, Projectile, TriggerVolume,
};

enum EActorFlags : u32 {
    kActorFlagNone       = 0,
    kActorFlagDead       = 1 << 0,
    kActorFlagPersistent = 1 << 1,   // exists while cell unloaded (quest NPCs, doors, vendors)
    kActorFlagQuestItem  = 1 << 2,
    kActorFlagCollision  = 1 << 3,   // wants a static body once its mesh is Ready
};

struct RenderPart; struct AnimPart; struct PhysicsPart; struct AIPart;
struct InventoryPart; struct StatsPart; struct DialoguePart; struct UsablePart;

struct Actor {
    FormID     idBase;         // spawning record (template)
    RefID      idRef;          // stable save identity (docs/03 §7)
    EActorKind eKind = EActorKind::Static;
    u32        flags = kActorFlagNone;
    Transform  xform;
    Transform  xformBaseline;  // as-placed transform; unload diffs compare against this
    u32        iCell = kInvalidIndex32;

    RenderPart*    pRender = nullptr;
    AnimPart*      pAnim = nullptr;
    PhysicsPart*   pPhysics = nullptr;
    AIPart*        pAI = nullptr;
    InventoryPart* pInventory = nullptr;
    StatsPart*     pStats = nullptr;
    DialoguePart*  pDialogue = nullptr;
    UsablePart*    pUsable = nullptr;

    TLink<Actor> linkCell;     // intrusive: cell membership list
    TLink<Actor> linkTick;     // intrusive: active tick list

    bool Is(EActorKind e) const { return eKind == e; }
    bool IsDead() const { return (flags & kActorFlagDead) != 0; }
};
