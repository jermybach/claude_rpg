#pragma once
#include "Core/CoreTypes.h"
#include "Core/String/String.h"
#include "Core/Containers/THashMap.h"
#include "Engine/Data/FormID.h"

// Split-file save architecture (docs/03 §7.3 — that pseudocode is the spec).
// A save is a FOLDER of JSON files: header, world_global, ws_<Worldspace>...,
// inv_player, inv_actors, player, quests_world, quests_player.
// PlayerState and WorldState separation is structural — different files,
// different serializer owners; save.validate enforces no cross-references.
//
// TODO ROADMAP (Save):
//  - [D11] WorldState in-memory diff layers (RecordDiff/Tombstone/Find on RefID)
//  - [D12] full write/read of all files; atomic tmp-folder swap; quicksave F5/F9;
//          header load-order snapshot + missing-mod tombstone-drop; template coc save
//  - [D12] headless save round-trip unit test (docs/08 §A — the most valuable test)
//  - [ ]   save.validate command (docs/08 §B checklist)
//  - [ ]   dead-NPC corpse persistence: bDead diffs are never pruned (empty
//          inventory does NOT remove the diff — corpses persist by mandate)

struct ActorDiff {
    // Sparse: only fields that differ from the record baseline are written.
    // TODO(D11): xform?, bDead?, hp?, inventory?, door-open?, custom KVs
    bool bDead = false;
    bool bHasXform = false;
    // Transform xform;
};

class WorldState {
public:
    // Keyed by RefID; serialized per-worldspace into ws_*.json with canonical ids.
    THashMap<RefID, ActorDiff> m_diffs;
    THashMap<RefID, bool>      m_tombstones;    // {"deleted": true} refs
    u64 m_nDynamicCounter = 0;                  // persisted in header.json

    RefID AllocDynamicRef() { return RefID::FromDynamic(++m_nDynamicCounter); }
    void  Tombstone(RefID id) { m_tombstones.Insert(id, true); m_diffs.Erase(id); }
    bool  IsTombstoned(RefID id) const { return m_tombstones.Find(id) != nullptr; }
};
