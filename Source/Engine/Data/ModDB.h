#pragma once
#include "Core/CoreTypes.h"
#include "Core/String/String.h"
#include "Core/Containers/THashMap.h"
#include "Engine/Data/FormID.h"

// Record store + load-order layering (docs/03 §7.2 pseudocode is the spec).
// JSON authoring is source of truth; runtime reads the same text JSON (v1).
// Last write wins per record; whole-record replace semantics; tombstones for
// deletions; save patch applies after all mods at slot 0xFE.
//
// TODO ROADMAP (ModDB):
//  - [D2]  vendor yyjson under Source/Core/Json/ + JsonDoc wrapper (no yyjson
//          types outside Core/Json)
//  - [D7]  LoadAll(LoadOrder): parse files, Pack ids, apply override/tombstone;
//          editorId index; data.conflicts + data.missing diagnostics
//  - [D7]  record schemas: Item/Weapon/Armor/Actor/Faction/Door/Static/Cell/
//          Worldspace/Quest/Dialogue/Vendor/Perk/GameSettings (docs/07 §F)
//  - [D12] ApplySavePatch(WorldState) — highest priority layer
//  - [ ]   reload.data live re-layering (editor + dev iteration)
//  - [ ]   PROP-reflection marshal JSON <-> typed record structs

enum class ERecordType : u8 {
    Item, Weapon, Armor, Actor, Faction, Door, Static, Cell, Worldspace,
    Quest, Dialogue, Vendor, Perk, GameSettings, Unknown,
};

struct Record {
    FormID      id;
    ERecordType eType = ERecordType::Unknown;
    Name        editorId;
    u16         version = 1;
    bool        bTombstone = false;
    // TODO(D7): parsed JSON payload (JsonDoc node) or typed struct via reflection
};

class ModDB {
public:
    // TODO(D7): LoadAll(const LoadOrder&), Find(FormID), FindByEditorId(Name),
    //           DumpConflicts()
    THashMap<FormID, Record> m_records;
    THashMap<Name, FormID>   m_editorIdIndex;
    LoadOrder m_loadOrder;
};
