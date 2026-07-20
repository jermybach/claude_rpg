#pragma once
#include "Core/CoreTypes.h"
#include "Core/Debug/Assert.h"

// Non-owning view over contiguous elements. Preferred parameter type for
// array-ish inputs on public APIs (docs/05 §5).
template <typename T>
class TSpan {
public:
    TSpan() = default;
    TSpan(T* pData, u32 c) : m_pData(pData), m_c(c) {}
    template <u32 N> TSpan(T (&a)[N]) : m_pData(a), m_c(N) {}

    T&  operator[](u32 i) const { DEV_ASSERT(i < m_c); return m_pData[i]; }
    u32 Count() const   { return m_c; }
    bool IsEmpty() const { return m_c == 0; }
    T*  begin() const   { return m_pData; }
    T*  end() const     { return m_pData + m_c; }
    TSpan Sub(u32 iFirst, u32 c) const { DEV_ASSERT(iFirst + c <= m_c); return TSpan(m_pData + iFirst, c); }

private:
    T*  m_pData = nullptr;
    u32 m_c = 0;
};
