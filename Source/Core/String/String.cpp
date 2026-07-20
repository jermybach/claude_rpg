#include "Core/String/String.h"
#include "Core/Containers/THashMap.h"
#include "Core/Debug/Assert.h"
#include <cstdarg>
#include <cstdio>
#include <cstring>

String::String(String&& rhs) noexcept
{
    memcpy(this, &rhs, sizeof(String));
    rhs.m_szSmall[0] = 0;
    rhs.m_cch = 0;
    rhs.m_cchCapacity = kSmall;
}

String& String::operator=(String&& rhs) noexcept
{
    if (this == &rhs) return *this;
    if (IsHeap()) MemFree(m_pszHeap);
    memcpy(this, &rhs, sizeof(String));
    rhs.m_szSmall[0] = 0;
    rhs.m_cch = 0;
    rhs.m_cchCapacity = kSmall;
    return *this;
}

void String::Reserve(u32 cch)
{
    if (cch <= m_cchCapacity) return;
    u32 cchNew = m_cchCapacity * 2 > cch ? m_cchCapacity * 2 : cch;
    char* psz = static_cast<char*>(MemAlloc(usize(cchNew) + 1, EMemTag::String));
    memcpy(psz, CStr(), usize(m_cch) + 1);
    if (IsHeap()) MemFree(m_pszHeap);
    m_pszHeap = psz;
    m_cchCapacity = cchNew;
}

void String::Assign(StringView sv)
{
    Reserve(sv.Length());
    char* psz = IsHeap() ? m_pszHeap : m_szSmall;
    memcpy(psz, sv.Data(), sv.Length());
    psz[sv.Length()] = 0;
    m_cch = sv.Length();
}

void String::Append(StringView sv)
{
    Reserve(m_cch + sv.Length());
    char* psz = IsHeap() ? m_pszHeap : m_szSmall;
    memcpy(psz + m_cch, sv.Data(), sv.Length());
    m_cch += sv.Length();
    psz[m_cch] = 0;
}

void String::Clear()
{
    char* psz = IsHeap() ? m_pszHeap : m_szSmall;
    psz[0] = 0;
    m_cch = 0;
}

String String::Format(const char* szFmt, ...)
{
    char szBuf[1024];
    va_list args;
    va_start(args, szFmt);
    int cch = vsnprintf(szBuf, sizeof(szBuf), szFmt, args);
    va_end(args);
    if (cch < 0) cch = 0;
    if (cch >= int(sizeof(szBuf))) cch = int(sizeof(szBuf)) - 1;   // clamp; 1 KB is a policy limit, not a bug
    return String(StringView(szBuf, u32(cch)));
}

// ---- Name intern table -----------------------------------------------------
// Function-local static avoids init-order issues (same pattern as console registry).
// Threading: intern happens on main/asset threads only pre-slice. TODO: mutex when needed.
static THashMap<u64, String>& InternTable()
{
    static THashMap<u64, String> s_table;
    return s_table;
}

Name::Name(StringView sv)
{
    if (sv.IsEmpty()) return;
    m_h = Hash::Fnv1a64(sv.Data(), sv.Length());
    THashMap<u64, String>& table = InternTable();
    if (const String* pExisting = table.Find(m_h)) {
        // fnv64 collision across distinct editorIds would corrupt identity — refuse loudly.
        FATAL_ASSERT(pExisting->View() == sv, "Name hash collision: '%s' vs '%.*s'",
                     pExisting->CStr(), int(sv.Length()), sv.Data());
    } else {
        table.Insert(m_h, String(sv));
    }
}

StringView Name::View() const
{
    if (m_h == 0) return StringView("");
    const String* p = InternTable().Find(m_h);
    return p ? p->View() : StringView("<unknown-name>");
}
