#pragma once
#include "Core/CoreTypes.h"
#include "Core/Memory/Memory.h"
#include "Core/Hash/Hash.h"

// Engine string types (docs/05: std::string/std::string_view are banned in
// engine code — these are the replacements, available from day one).
//
// TODO ROADMAP (String):
//  - [ ] UTF-8 aware helpers (codepoint iterate) when UI text needs them
//  - [ ] StringBuilder over ArenaAllocator for per-frame composition
//  - [ ] case-insensitive compare/hash variants for editorIds

class String;

// Non-owning view. Not guaranteed null-terminated — use String for C APIs.
class StringView {
public:
    constexpr StringView() = default;
    constexpr StringView(const char* sz) : m_psz(sz), m_cch(CchOf(sz)) {}
    constexpr StringView(const char* p, u32 cch) : m_psz(p), m_cch(cch) {}

    const char* Data() const { return m_psz; }
    u32  Length() const      { return m_cch; }
    bool IsEmpty() const     { return m_cch == 0; }
    char operator[](u32 i) const { return m_psz[i]; }

    bool operator==(StringView rhs) const
    {
        if (m_cch != rhs.m_cch) return false;
        for (u32 i = 0; i < m_cch; ++i) if (m_psz[i] != rhs.m_psz[i]) return false;
        return true;
    }
    bool operator!=(StringView rhs) const { return !(*this == rhs); }

    bool StartsWith(StringView sv) const
    {
        return m_cch >= sv.m_cch && StringView(m_psz, sv.m_cch) == sv;
    }
    StringView Sub(u32 iFirst, u32 cch) const { return StringView(m_psz + iFirst, cch); }

private:
    static constexpr u32 CchOf(const char* sz)
    {
        u32 c = 0;
        if (sz) while (sz[c]) ++c;
        return c;
    }
    const char* m_psz = nullptr;
    u32         m_cch = 0;
};

// Owning string, small-buffer optimized (15 chars inline), always null-terminated.
class String {
public:
    String() { m_szSmall[0] = 0; }
    String(const char* sz) : String(StringView(sz)) {}
    explicit String(StringView sv) { m_szSmall[0] = 0; Assign(sv); }
    ~String() { if (IsHeap()) MemFree(m_pszHeap); }

    String(const String& rhs) { m_szSmall[0] = 0; Assign(rhs.View()); }
    String& operator=(const String& rhs) { if (this != &rhs) Assign(rhs.View()); return *this; }
    String(String&& rhs) noexcept;
    String& operator=(String&& rhs) noexcept;

    const char* CStr() const { return IsHeap() ? m_pszHeap : m_szSmall; }
    u32  Length() const      { return m_cch; }
    bool IsEmpty() const     { return m_cch == 0; }
    StringView View() const  { return StringView(CStr(), m_cch); }
    operator StringView() const { return View(); }

    void Assign(StringView sv);
    void Append(StringView sv);
    void Clear();

    bool operator==(StringView rhs) const { return View() == rhs; }
    bool operator==(const String& rhs) const { return View() == rhs.View(); }
    bool operator!=(const String& rhs) const { return !(*this == rhs); }

    static String Format(const char* szFmt, ...);

private:
    bool IsHeap() const { return m_cchCapacity > kSmall; }
    void Reserve(u32 cch);

    static constexpr u32 kSmall = 15;
    union {
        char  m_szSmall[kSmall + 1];
        char* m_pszHeap;
    };
    u32 m_cch = 0;
    u32 m_cchCapacity = kSmall;
};

inline u64 HashOf(StringView sv)      { return Hash::Fnv1a64(sv.Data(), sv.Length()); }
inline u64 HashOf(const String& str)  { return HashOf(str.View()); }

// Interned name: cheap to copy/compare, backed by a global intern table.
// Use for editorIds, record types, action names — NOT for user-visible text.
class Name {
public:
    Name() = default;
    explicit Name(StringView sv);
    StringView View() const;
    const char* CStr() const { return View().Data(); }
    bool IsNone() const { return m_h == 0; }
    bool operator==(Name rhs) const { return m_h == rhs.m_h; }
    bool operator!=(Name rhs) const { return m_h != rhs.m_h; }
    u64 Value() const { return m_h; }

private:
    u64 m_h = 0;    // fnv of the string; table maps h -> stored String
};

inline u64 HashOf(Name n) { return n.Value(); }
