#pragma once
#include "Core/CoreTypes.h"
#include "Core/Math/Math.h"
#include "Core/String/String.h"
#include "Core/Containers/TArray.h"
#include "Core/Containers/THashMap.h"
#include "Engine/Data/FormID.h"

// Split-file save architecture (docs/03 §7.3 — that pseudocode is the spec).
// WorldState is the LIVE in-memory diff layer: cell unload flushes actor
// deltas here, cell load re-applies them, and D12 serializes it into the
// per-worldspace ws_*.json save files (keyed by canonical ids, never packed).
// PlayerState and WorldState separation stays structural — different files,
// different serializer owners.
//
// TODO ROADMAP (Save):
//  - [D11] WorldState diff layer: RecordDiff/Find/Apply + tombstones   (done)
//  - [D12] full write/read of all split files; atomic tmp-folder swap;
//          quicksave F5/F9; header load-order snapshot + missing-mod drop;
//          template coc save; headless save round-trip test (docs/08 §A)
//  - [D12] inventory diffs join ActorDiff (containers looted, NPC pickpocket)
//  - [ ]   save.validate command (docs/08 §B checklist)
//  - [ ]   dead-NPC corpse persistence: bDead diffs are never pruned (empty
//          inventory does NOT remove the diff — corpses persist by mandate)

struct ActorDiff {
    // Sparse: only fields that differ from the record baseline are written.
    bool bHasXform = false;
    Transform xform;
    bool bDead = false;
    // TODO(D12): inventory delta, hp, door-open state, custom KVs
};

class WorldState {
public:
    void RecordDiff(RefID id, const ActorDiff& diff) { m_diffs.Insert(id, diff); }
    const ActorDiff* FindDiff(RefID id) const { return m_diffs.Find(id); }
    void ClearDiff(RefID id) { m_diffs.Erase(id); }

    void Tombstone(RefID id)
    {
        m_tombstones.Insert(id, true);
        m_diffs.Erase(id);
    }
    bool IsTombstoned(RefID id) const { return m_tombstones.Find(id) != nullptr; }

    RefID AllocDynamicRef() { return RefID::FromDynamic(++m_nDynamicCounter); }

    u32 DiffCount() const { return m_diffs.Count(); }
    u32 TombstoneCount() const { return m_tombstones.Count(); }
    void Reset()
    {
        m_diffs.Clear();
        m_tombstones.Clear();
        m_nDynamicCounter = 0;
    }

private:
    THashMap<RefID, ActorDiff> m_diffs;
    THashMap<RefID, bool>      m_tombstones;
    u64 m_nDynamicCounter = 0;     // persisted in header.json (D12)
};
