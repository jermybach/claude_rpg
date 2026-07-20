#pragma once
#include "Core/CoreTypes.h"
#include "Core/String/String.h"
#include "Core/Containers/THashMap.h"
#include "Core/Containers/TArray.h"
#include "Core/Json/Json.h"
#include "Engine/Data/FormID.h"

// Record store + load-order layering (docs/03 §7.2 pseudocode is the spec).
// JSON authoring is source of truth; runtime reads the same text JSON (v1).
// Last write wins per record (whole-record replace); tombstones for deletions;
// save patch applies after all mods at slot 0xFE.
//
// Record JSON shapes (see Data/Base/Base.json + Data/Mods/DemoMod/DemoMod.json):
//   new record : { "localId": "000001", "type": "Weapon", "editorId": "...", ... }
//   override   : { "override": "Base.json|000001", ...full replacement body... }
//   delete     : { "override": "Base.json|000020", "deleted": true }
//
// TODO ROADMAP (ModDB):
//  - [D7]  layering + conflicts + editorId index                    (done)
//  - [D7]  per-type schema structs via PROP reflection (payload is raw JSON now)
//  - [D12] ApplySavePatch(WorldState) — highest priority layer, slot 0xFE
//  - [ ]   reload.data live re-layering (editor + dev iteration)
//  - [ ]   data.missing: dangling FormID reference scan across all records
//  - [ ]   unknown-field warnings per (type, field) — forward-compat typo catch

enum class ERecordType : u8 {
    Item, Weapon, Armor, Actor, Faction, Door, Static, Cell, Worldspace,
    Quest, Dialogue, Vendor, Perk, GameSettings, Unknown,
};
ERecordType RecordTypeFromString(StringView sv);
const char* RecordTypeName(ERecordType e);

struct Record {
    FormID      id;
    ERecordType eType = ERecordType::Unknown;
    Name        editorId;
    u16         version = 1;
    bool        bTombstone = false;
    u8          iWinFile = 0;      // load-order slot that authored the winning version
    JsonValue   payload;           // view into ModDB-owned JsonDoc — full record body
};

class ModDB {
public:
    static ModDB& Get();

    // Reads <dataDir>/LoadOrder.txt, parses each data file, applies layering.
    // Data errors log and skip (mods must not crash the game) — returns false
    // only when LoadOrder.txt itself is unreadable.
    bool LoadAll(StringView svDataDir);

    const Record* Find(FormID id) const;                 // null if absent or tombstoned
    const Record* FindByEditorId(Name editorId) const;
    FormID        IdOf(Name editorId) const;
    u32           RecordCount() const { return m_records.Count(); }
    const LoadOrder& Order() const { return m_loadOrder; }

    void DumpConflicts() const;    // data.conflicts console command
    u32  ConflictCount() const { return m_conflicts.Count(); }

    // Visits every stored record (including tombstones — callers filter).
    template <typename TFn>
    void ForEachRecord(TFn&& fn) const
    {
        auto& records = const_cast<THashMap<FormID, Record>&>(m_records);
        for (auto it = records.Iter(); it; ++it) fn(it.Value());
    }

private:
    bool   LoadFile(u8 slot, StringView svPath);
    String ResolveFilePath(StringView svDataDir, StringView svFile) const;

    LoadOrder                m_loadOrder;
    TArray<JsonDoc>          m_docs;             // owns parsed docs; Record payloads point in
    THashMap<FormID, Record> m_records;
    THashMap<Name, FormID>   m_editorIdIndex;
    TArray<String>           m_conflicts;        // human-readable layering log
};
