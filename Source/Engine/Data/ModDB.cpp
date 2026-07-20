#include "Engine/Data/ModDB.h"
#include "Engine/Console/Console.h"
#include "Core/Platform/FileSystem.h"
#include "Core/Debug/Log.h"
#include <cstdlib>

static const char* s_aszRecordTypes[] = {
    "Item", "Weapon", "Armor", "Actor", "Faction", "Door", "Static", "Cell", "Worldspace",
    "Quest", "Dialogue", "Vendor", "Perk", "GameSettings", "Unknown",
};
static_assert(sizeof(s_aszRecordTypes) / sizeof(s_aszRecordTypes[0]) == usize(ERecordType::Unknown) + 1,
              "record type name table out of sync");

ERecordType RecordTypeFromString(StringView sv)
{
    for (u32 i = 0; i < u32(ERecordType::Unknown); ++i)
        if (sv == StringView(s_aszRecordTypes[i])) return ERecordType(i);
    return ERecordType::Unknown;
}

const char* RecordTypeName(ERecordType e) { return s_aszRecordTypes[u8(e)]; }

ModDB& ModDB::Get()
{
    static ModDB s_db;
    return s_db;
}

String ModDB::ResolveFilePath(StringView svDataDir, StringView svFile) const
{
    // Base files live in Data/Base/, mods in Data/Mods/<FileStem>/.
    String strBase = String::Format("%.*s/Base/%.*s",
        int(svDataDir.Length()), svDataDir.Data(), int(svFile.Length()), svFile.Data());
    if (FileSys::Exists(strBase.View())) return strBase;

    u32 cchStem = svFile.Length();
    for (u32 i = 0; i < svFile.Length(); ++i)
        if (svFile[i] == '.') { cchStem = i; break; }
    return String::Format("%.*s/Mods/%.*s/%.*s",
        int(svDataDir.Length()), svDataDir.Data(), int(cchStem), svFile.Data(),
        int(svFile.Length()), svFile.Data());
}

bool ModDB::LoadAll(StringView svDataDir)
{
    m_docs.Clear();
    m_records.Clear();
    m_editorIdIndex.Clear();
    m_conflicts.Clear();

    String strOrderPath = String::Format("%.*s/LoadOrder.txt", int(svDataDir.Length()), svDataDir.Data());
    String strOrderText;
    if (!FileSys::ReadAllText(strOrderPath.View(), strOrderText)) {
        LOG_ERROR(Data, "cannot read %s", strOrderPath.CStr());
        return false;
    }

    // Line-oriented: one file per line, '#' comments, blank lines ignored.
    TArray<String> files;
    StringView svText = strOrderText.View();
    u32 iLineStart = 0;
    for (u32 i = 0; i <= svText.Length(); ++i) {
        if (i == svText.Length() || svText[i] == '\n') {
            u32 cch = i - iLineStart;
            while (cch > 0 && (svText[iLineStart + cch - 1] == '\r' || svText[iLineStart + cch - 1] == ' ')) --cch;
            StringView svLine = svText.Sub(iLineStart, cch);
            if (!svLine.IsEmpty() && svLine[0] != '#') files.Add(String(svLine));
            iLineStart = i + 1;
        }
    }
    FATAL_ASSERT(files.Count() <= 0xFE, "load order exceeds %u file slots", 0xFEu);

    TArray<String> filesCopy = files;                 // LoadOrder consumes one copy
    m_loadOrder.SetFiles(static_cast<TArray<String>&&>(filesCopy));

    for (u32 i = 0; i < files.Count(); ++i) {
        String strPath = ResolveFilePath(svDataDir, files[i].View());
        if (!FileSys::Exists(strPath.View())) {
            LOG_WARN(Data, "load order file missing, skipping: %s", files[i].CStr());
            continue;
        }
        LoadFile(u8(i), strPath.View());
    }

    LOG_INFO(Data, "ModDB: %u records from %u files (%u overrides/deletes)",
             m_records.Count(), files.Count(), m_conflicts.Count());
    return true;
}

bool ModDB::LoadFile(u8 slot, StringView svPath)
{
    JsonDoc doc;
    String strError;
    if (!doc.ParseFile(svPath, &strError)) {
        LOG_ERROR(Data, "%.*s: parse failed: %s", int(svPath.Length()), svPath.Data(), strError.CStr());
        return false;   // whole file skipped; game continues (docs/05 §4: data errors never assert)
    }

    JsonValue records = doc.Root().Find("records");
    if (!records.IsArray()) {
        LOG_ERROR(Data, "%.*s: no 'records' array", int(svPath.Length()), svPath.Data());
        return false;
    }
    m_docs.Add(static_cast<JsonDoc&&>(doc));   // doc must outlive payload views
    StringView svFile = m_loadOrder.FileAt(slot);

    for (u32 i = 0; i < records.Count(); ++i) {
        JsonValue rec = records.At(i);
        if (!rec.IsObject()) continue;

        FormID id;
        JsonValue vOverride = rec.Find("override");
        if (vOverride.IsValid()) {
            id = m_loadOrder.ParseCanonical(vOverride.AsString());
            if (!id.IsValid()) continue;                    // ParseCanonical already warned
        } else {
            StringView svLocal = rec.Find("localId").AsString();
            if (svLocal.IsEmpty()) {
                LOG_ERROR(Data, "%.*s: record %u has neither localId nor override — skipped",
                          int(svFile.Length()), svFile.Data(), i);
                continue;
            }
            String strLocal(svLocal);
            id = FormID::Make(slot, u32(strtoul(strLocal.CStr(), nullptr, 16)));
        }

        Record* pExisting = m_records.Find(id);
        if (pExisting) {
            m_conflicts.Add(String::Format("%s: %.*s overrides %.*s%s",
                m_loadOrder.FormatCanonical(id).CStr(),
                int(svFile.Length()), svFile.Data(),
                int(m_loadOrder.FileAt(pExisting->iWinFile).Length()), m_loadOrder.FileAt(pExisting->iWinFile).Data(),
                rec.Find("deleted").AsBool() ? " (DELETE)" : ""));
            if (!pExisting->editorId.IsNone()) m_editorIdIndex.Erase(pExisting->editorId);
        }

        Record record;
        record.id = id;
        record.iWinFile = slot;
        if (rec.Find("deleted").AsBool()) {
            record.bTombstone = true;                       // last write wins applies to deletes too
        } else {
            record.eType = RecordTypeFromString(rec.Find("type").AsString());
            record.editorId = Name(rec.Find("editorId").AsString());
            record.version = u16(rec.Find("version").AsU32(1));
            record.payload = rec;
            if (record.eType == ERecordType::Unknown)
                LOG_WARN(Data, "%.*s: record %s has unknown type '%.*s'",
                         int(svFile.Length()), svFile.Data(),
                         m_loadOrder.FormatCanonical(id).CStr(),
                         int(rec.Find("type").AsString().Length()), rec.Find("type").AsString().Data());
        }
        m_records.Insert(id, record);
        if (!record.bTombstone && !record.editorId.IsNone())
            m_editorIdIndex.Insert(record.editorId, id);
    }
    return true;
}

const Record* ModDB::Find(FormID id) const
{
    const Record* p = m_records.Find(id);
    return (p && !p->bTombstone) ? p : nullptr;
}

const Record* ModDB::FindByEditorId(Name editorId) const
{
    const FormID* pId = m_editorIdIndex.Find(editorId);
    return pId ? Find(*pId) : nullptr;
}

FormID ModDB::IdOf(Name editorId) const
{
    const FormID* pId = m_editorIdIndex.Find(editorId);
    return pId ? *pId : FormID{};
}

void ModDB::DumpConflicts() const
{
    if (m_conflicts.IsEmpty()) { LOG_INFO(Data, "no record overrides in load order"); return; }
    for (u32 i = 0; i < m_conflicts.Count(); ++i)
        LOG_INFO(Data, "%s", m_conflicts[i].CStr());
}

CONCOMMAND(Cmd_DataConflicts, "data.conflicts", "Dump record override/conflict table")
{
    ModDB::Get().DumpConflicts();
}
