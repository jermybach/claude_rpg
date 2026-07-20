#pragma once
#include "Core/CoreTypes.h"
#include "Core/String/String.h"
#include "Core/Containers/TArray.h"

// Stable FormID system (docs/03 §7.1). Creation-Engine-inspired:
//   FormID (u32): [ 8-bit load slot | 24-bit local id ]  — meaning is RUNTIME-ONLY;
//   slots depend on the current load order. Anything persistent (saves, cross-file
//   references in mods) uses the CANONICAL form "FileName.json|00007B" and is
//   remapped through LoadOrder at startup.
//
// Slots: 0x00..0xFD data files, 0xFE save-created dynamics, 0xFF runtime temp (never saved).
//
// TODO ROADMAP (FormID/Data):
//  - [D7] ModDB: record parse + last-write-wins layering + tombstones (docs/03 §7.2)
//  - [D7] editorId -> FormID lookup table (Forms::Find("PistolRusty"))
//  - [D7] data.conflicts / data.missing diagnostics
//  - [D12] dynamic RefID counter persisted in save header
//  - [ ]  record schema version int + forward-compat unknown-field warnings

inline constexpr u8 kSlotSave    = 0xFE;
inline constexpr u8 kSlotRuntime = 0xFF;

struct FormID {
    u32 v = 0;

    static FormID Make(u8 slot, u32 idLocal) { return FormID{ (u32(slot) << 24) | (idLocal & 0xFFFFFF) }; }
    u8   Slot() const     { return u8(v >> 24); }
    u32  Local() const    { return v & 0xFFFFFF; }
    bool IsValid() const  { return v != 0; }
    bool operator==(FormID rhs) const { return v == rhs.v; }
    bool operator!=(FormID rhs) const { return v != rhs.v; }
};
inline u64 HashOf(FormID id) { return HashOf(id.v); }

// Stable instance identity for placed/spawned things — the save-file key for
// world diffs, tombstones, inventories (docs/03 §7.3-7.4).
struct RefID {
    u64 v = 0;
    static RefID FromPlaced(FormID idRefRecord) { return RefID{ u64(idRefRecord.v) }; }
    static RefID FromDynamic(u64 nCounter)      { return RefID{ (u64(kSlotSave) << 56) | nCounter }; }
    bool IsDynamic() const { return (v >> 56) == kSlotSave; }
    bool IsValid() const   { return v != 0; }
    bool operator==(RefID rhs) const { return v == rhs.v; }
};
inline u64 HashOf(RefID id) { return HashOf(id.v); }

// Canonical (load-order independent) form. This is what saves store.
struct CanonicalID {
    String strFile;     // "Base.json"
    u32    idLocal = 0;
};

class LoadOrder {
public:
    // Files ascending priority (later overrides earlier) — from Data/LoadOrder.txt.
    void SetFiles(TArray<String>&& files) { m_files = static_cast<TArray<String>&&>(files); }
    u32  FileCount() const { return m_files.Count(); }
    StringView FileAt(u32 i) const { return m_files[i].View(); }

    // kInvalidIndex32 when the file is absent (mod removed) — caller tombstone-drops.
    u32 SlotOf(StringView svFile) const;

    FormID Pack(StringView svFile, u32 idLocal) const;             // invalid FormID if file absent
    bool   Unpack(FormID id, CanonicalID& out) const;

    String      FormatCanonical(FormID id) const;                  // "Base.json|00007B"
    FormID      ParseCanonical(StringView sv) const;               // inverse; invalid if file absent

private:
    TArray<String> m_files;
};
