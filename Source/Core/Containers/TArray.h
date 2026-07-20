#pragma once
#include "Core/CoreTypes.h"
#include "Core/Memory/Memory.h"
#include "Core/Debug/Assert.h"
#include <type_traits>   // blessed in template code (docs/05 §3)

// Engine dynamic array (vector-like). Allocator-aware per docs/03 §2.
//
// TODO ROADMAP (TArray):
//  - [ ] TInlineArray<T, N> small-buffer variant for hot per-frame lists
//  - [ ] Sort()/BinarySearch() thin wrappers (STL algorithms stay in .cpp-land;
//        these wrappers are the sanctioned public surface)
//  - [ ] serializer hook for Save/record marshal (PROP reflection)

template <typename T, typename TAlloc = DefaultAllocator>
class TArray {
public:
    TArray() = default;
    explicit TArray(EMemTag tag) : m_tag(tag) {}
    ~TArray() { Clear(); TAlloc::Free(m_pData); }

    TArray(const TArray& rhs) { *this = rhs; }
    TArray& operator=(const TArray& rhs)
    {
        if (this == &rhs) return *this;
        Clear();
        Reserve(rhs.m_c);
        for (u32 i = 0; i < rhs.m_c; ++i) new (m_pData + i) T(rhs.m_pData[i]);
        m_c = rhs.m_c;
        return *this;
    }
    TArray(TArray&& rhs) noexcept { Swap(rhs); }
    TArray& operator=(TArray&& rhs) noexcept { Swap(rhs); return *this; }

    T&       operator[](u32 i)       { DEV_ASSERT(i < m_c, "index %u >= %u", i, m_c); return m_pData[i]; }
    const T& operator[](u32 i) const { DEV_ASSERT(i < m_c, "index %u >= %u", i, m_c); return m_pData[i]; }

    u32  Count() const     { return m_c; }
    bool IsEmpty() const   { return m_c == 0; }
    T*   Data()            { return m_pData; }
    const T* Data() const  { return m_pData; }
    T&   Last()            { DEV_ASSERT(m_c > 0); return m_pData[m_c - 1]; }

    T* begin()             { return m_pData; }
    T* end()               { return m_pData + m_c; }
    const T* begin() const { return m_pData; }
    const T* end() const   { return m_pData + m_c; }

    void Reserve(u32 cNew)
    {
        if (cNew <= m_cCapacity) return;
        if constexpr (std::is_trivially_copyable_v<T>) {
            m_pData = static_cast<T*>(TAlloc::Realloc(m_pData, sizeof(T) * usize(cNew), m_tag));
        } else {
            T* pNew = static_cast<T*>(TAlloc::Alloc(sizeof(T) * usize(cNew), m_tag));
            for (u32 i = 0; i < m_c; ++i) { new (pNew + i) T(static_cast<T&&>(m_pData[i])); m_pData[i].~T(); }
            TAlloc::Free(m_pData);
            m_pData = pNew;
        }
        m_cCapacity = cNew;
    }

    T& Add(const T& v) { return Emplace(v); }
    T& Add(T&& v)      { return Emplace(static_cast<T&&>(v)); }

    template <typename... Args>
    T& Emplace(Args&&... args)
    {
        if (m_c == m_cCapacity) Reserve(m_cCapacity ? m_cCapacity * 2 : 8);
        return *new (m_pData + m_c++) T(std::forward<Args>(args)...);
    }

    void Insert(u32 i, const T& v)
    {
        DEV_ASSERT(i <= m_c);
        Emplace();                                        // grows + default-slot at end
        for (u32 j = m_c - 1; j > i; --j) m_pData[j] = static_cast<T&&>(m_pData[j - 1]);
        m_pData[i] = v;
    }

    void RemoveAt(u32 i)                                  // ordered
    {
        DEV_ASSERT(i < m_c);
        for (u32 j = i; j + 1 < m_c; ++j) m_pData[j] = static_cast<T&&>(m_pData[j + 1]);
        m_pData[--m_c].~T();
    }

    void RemoveAtSwap(u32 i)                              // O(1), order not preserved
    {
        DEV_ASSERT(i < m_c);
        if (i != m_c - 1) m_pData[i] = static_cast<T&&>(m_pData[m_c - 1]);
        m_pData[--m_c].~T();
    }

    u32 Find(const T& v) const
    {
        for (u32 i = 0; i < m_c; ++i) if (m_pData[i] == v) return i;
        return kInvalidIndex32;
    }

    void Resize(u32 cNew)
    {
        if (cNew < m_c) { for (u32 i = cNew; i < m_c; ++i) m_pData[i].~T(); }
        else { Reserve(cNew); for (u32 i = m_c; i < cNew; ++i) new (m_pData + i) T(); }
        m_c = cNew;
    }

    void Clear()
    {
        for (u32 i = 0; i < m_c; ++i) m_pData[i].~T();
        m_c = 0;
    }

private:
    void Swap(TArray& rhs) noexcept
    {
        T* p = m_pData; m_pData = rhs.m_pData; rhs.m_pData = p;
        u32 c = m_c; m_c = rhs.m_c; rhs.m_c = c;
        c = m_cCapacity; m_cCapacity = rhs.m_cCapacity; rhs.m_cCapacity = c;
        EMemTag t = m_tag; m_tag = rhs.m_tag; rhs.m_tag = t;
    }

    T*      m_pData = nullptr;
    u32     m_c = 0;
    u32     m_cCapacity = 0;
    EMemTag m_tag = EMemTag::Containers;
};
