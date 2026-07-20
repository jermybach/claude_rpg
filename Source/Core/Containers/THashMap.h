#pragma once
#include "Core/CoreTypes.h"
#include "Core/Memory/Memory.h"
#include "Core/Debug/Assert.h"
#include "Core/Hash/Hash.h"
#include <type_traits>

// Open-addressing hash map, linear probing, power-of-two capacity, byte state
// array (Empty/Full/Tomb). Keys need HashOf(K) + operator==.
//
// TODO ROADMAP (THashMap):
//  - [ ] robin-hood displacement if probe lengths show up in profiles
//  - [ ] THashSet<K> thin variant
//  - [ ] iterator invalidation asserts (generation counter) in Dev builds

template <typename K, typename V, typename TAlloc = DefaultAllocator>
class THashMap {
    enum class ESlot : u8 { Empty = 0, Full = 1, Tomb = 2 };
public:
    THashMap() = default;
    ~THashMap() { Clear(); TAlloc::Free(m_pSlots); TAlloc::Free(m_pStates); }
    SDLRPG_NO_COPY(THashMap);   // copies of maps are almost always bugs; add explicit Clone() if needed
    THashMap(THashMap&& rhs) noexcept { Swap(rhs); }
    THashMap& operator=(THashMap&& rhs) noexcept { Swap(rhs); return *this; }

    u32  Count() const { return m_cUsed; }
    bool IsEmpty() const { return m_cUsed == 0; }

    V* Find(const K& key)
    {
        if (!m_cCapacity) return nullptr;
        u32 i = IndexOf(key);
        return i != kInvalidIndex32 ? &m_pSlots[i].value : nullptr;
    }
    const V* Find(const K& key) const { return const_cast<THashMap*>(this)->Find(key); }

    V& Insert(const K& key, const V& value)
    {
        if (V* p = Find(key)) { *p = value; return *p; }
        return *EmplaceNew(key, value);
    }

    V& operator[](const K& key)
    {
        if (V* p = Find(key)) return *p;
        return *EmplaceNew(key, V());
    }

    bool Erase(const K& key)
    {
        if (!m_cCapacity) return false;
        u32 i = IndexOf(key);
        if (i == kInvalidIndex32) return false;
        m_pSlots[i].~Slot();
        m_pStates[i] = ESlot::Tomb;
        --m_cUsed;
        return true;
    }

    void Clear()
    {
        for (u32 i = 0; i < m_cCapacity; ++i)
            if (m_pStates[i] == ESlot::Full) { m_pSlots[i].~Slot(); m_pStates[i] = ESlot::Empty; }
        m_cUsed = 0; m_cTombs = 0;
    }

    // Iteration: for (auto it = map.Iter(); it; ++it) { it.Key(); it.Value(); }
    struct Iterator {
        THashMap* pMap; u32 i;
        explicit operator bool() const { return i < pMap->m_cCapacity; }
        void operator++() { ++i; SkipHoles(); }
        const K& Key() const   { return pMap->m_pSlots[i].key; }
        V&       Value() const { return pMap->m_pSlots[i].value; }
        void SkipHoles() { while (i < pMap->m_cCapacity && pMap->m_pStates[i] != ESlot::Full) ++i; }
    };
    Iterator Iter() { Iterator it{ this, 0 }; it.SkipHoles(); return it; }

private:
    struct Slot { K key; V value; };

    u32 IndexOf(const K& key) const
    {
        u64 h = HashOf(key);
        u32 mask = m_cCapacity - 1;
        for (u32 i = u32(h) & mask, cProbe = 0; cProbe < m_cCapacity; i = (i + 1) & mask, ++cProbe) {
            if (m_pStates[i] == ESlot::Empty) return kInvalidIndex32;
            if (m_pStates[i] == ESlot::Full && m_pSlots[i].key == key) return i;
        }
        return kInvalidIndex32;
    }

    V* EmplaceNew(const K& key, const V& value)
    {
        if ((m_cUsed + m_cTombs + 1) * 10 >= m_cCapacity * 7) Rehash(m_cCapacity ? m_cCapacity * 2 : 16);
        u64 h = HashOf(key);
        u32 mask = m_cCapacity - 1;
        for (u32 i = u32(h) & mask;; i = (i + 1) & mask) {
            if (m_pStates[i] != ESlot::Full) {
                if (m_pStates[i] == ESlot::Tomb) --m_cTombs;
                new (&m_pSlots[i]) Slot{ key, value };
                m_pStates[i] = ESlot::Full;
                ++m_cUsed;
                return &m_pSlots[i].value;
            }
        }
    }

    void Rehash(u32 cNewCapacity)
    {
        Slot*  pOldSlots = m_pSlots;
        ESlot* pOldStates = m_pStates;
        u32    cOld = m_cCapacity;

        m_pSlots  = static_cast<Slot*>(TAlloc::Alloc(sizeof(Slot) * usize(cNewCapacity), EMemTag::Containers));
        m_pStates = static_cast<ESlot*>(TAlloc::Alloc(cNewCapacity, EMemTag::Containers));
        for (u32 i = 0; i < cNewCapacity; ++i) m_pStates[i] = ESlot::Empty;
        m_cCapacity = cNewCapacity;
        m_cUsed = 0; m_cTombs = 0;

        for (u32 i = 0; i < cOld; ++i) {
            if (pOldStates[i] == ESlot::Full) {
                EmplaceNew(pOldSlots[i].key, pOldSlots[i].value);
                pOldSlots[i].~Slot();
            }
        }
        TAlloc::Free(pOldSlots);
        TAlloc::Free(pOldStates);
    }

    void Swap(THashMap& rhs) noexcept
    {
        Slot* ps = m_pSlots; m_pSlots = rhs.m_pSlots; rhs.m_pSlots = ps;
        ESlot* pt = m_pStates; m_pStates = rhs.m_pStates; rhs.m_pStates = pt;
        u32 v;
        v = m_cCapacity; m_cCapacity = rhs.m_cCapacity; rhs.m_cCapacity = v;
        v = m_cUsed; m_cUsed = rhs.m_cUsed; rhs.m_cUsed = v;
        v = m_cTombs; m_cTombs = rhs.m_cTombs; rhs.m_cTombs = v;
    }

    Slot*  m_pSlots = nullptr;
    ESlot* m_pStates = nullptr;
    u32    m_cCapacity = 0;
    u32    m_cUsed = 0;
    u32    m_cTombs = 0;
};
