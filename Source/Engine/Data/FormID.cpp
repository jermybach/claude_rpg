#include "Engine/Data/FormID.h"
#include "Core/Debug/Log.h"
#include <cstdio>
#include <cstdlib>

u32 LoadOrder::SlotOf(StringView svFile) const
{
    for (u32 i = 0; i < m_files.Count(); ++i)
        if (m_files[i].View() == svFile) return i;
    return kInvalidIndex32;
}

FormID LoadOrder::Pack(StringView svFile, u32 idLocal) const
{
    u32 slot = SlotOf(svFile);
    if (slot == kInvalidIndex32) return FormID{};
    return FormID::Make(u8(slot), idLocal);
}

bool LoadOrder::Unpack(FormID id, CanonicalID& out) const
{
    u8 slot = id.Slot();
    if (slot >= m_files.Count()) return false;      // save/runtime slots have no file
    out.strFile = m_files[slot];
    out.idLocal = id.Local();
    return true;
}

String LoadOrder::FormatCanonical(FormID id) const
{
    CanonicalID canon;
    if (!Unpack(id, canon)) {
        // Save-slot dynamics serialize as "@dyn|<local>" — no owning file by definition.
        return String::Format("@dyn|%06X", id.Local());
    }
    return String::Format("%s|%06X", canon.strFile.CStr(), canon.idLocal);
}

FormID LoadOrder::ParseCanonical(StringView sv) const
{
    u32 iSep = kInvalidIndex32;
    for (u32 i = 0; i < sv.Length(); ++i)
        if (sv[i] == '|') { iSep = i; break; }
    if (iSep == kInvalidIndex32) return FormID{};

    String strLocal(sv.Sub(iSep + 1, sv.Length() - iSep - 1));
    u32 idLocal = u32(strtoul(strLocal.CStr(), nullptr, 16)) & 0xFFFFFF;

    StringView svFile = sv.Sub(0, iSep);
    if (svFile == StringView("@dyn")) return FormID::Make(kSlotSave, idLocal);

    FormID id = Pack(svFile, idLocal);
    if (!id.IsValid())
        LOG_WARN(Data, "canonical id references absent file: %.*s", int(sv.Length()), sv.Data());
    return id;
}
