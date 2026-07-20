#pragma once
#include "Core/CoreTypes.h"
#include "Core/Debug/Assert.h"

// Intrusive doubly-linked list. The element embeds a TLink member; the list
// never allocates. Used for tick lists, console registries, LRU chains.
//
//   struct Actor { TLink<Actor> linkTick; ... };
//   TLinkedList<Actor, &Actor::linkTick> tickList;
//
// TODO ROADMAP (TLinkedList):
//  - [ ] range-for adapter
//  - [ ] Dev-build "already linked elsewhere" ownership check

template <typename T>
struct TLink {
    T* pPrev = nullptr;
    T* pNext = nullptr;
    bool IsLinked() const { return pPrev != nullptr || pNext != nullptr; }
};

template <typename T, TLink<T> T::*kMember>
class TLinkedList {
public:
    T*   Head() const { return m_pHead; }
    T*   Tail() const { return m_pTail; }
    u32  Count() const { return m_c; }
    bool IsEmpty() const { return m_c == 0; }
    static T* Next(T* p) { return (p->*kMember).pNext; }
    static T* Prev(T* p) { return (p->*kMember).pPrev; }

    void AddTail(T* p)
    {
        TLink<T>& l = p->*kMember;
        DEV_ASSERT(!l.IsLinked() && p != m_pHead, "element already linked");
        l.pPrev = m_pTail;
        l.pNext = nullptr;
        if (m_pTail) (m_pTail->*kMember).pNext = p; else m_pHead = p;
        m_pTail = p;
        ++m_c;
    }

    void AddHead(T* p)
    {
        TLink<T>& l = p->*kMember;
        DEV_ASSERT(!l.IsLinked() && p != m_pHead, "element already linked");
        l.pNext = m_pHead;
        l.pPrev = nullptr;
        if (m_pHead) (m_pHead->*kMember).pPrev = p; else m_pTail = p;
        m_pHead = p;
        ++m_c;
    }

    void Remove(T* p)
    {
        TLink<T>& l = p->*kMember;
        if (l.pPrev) (l.pPrev->*kMember).pNext = l.pNext; else { DEV_ASSERT(m_pHead == p); m_pHead = l.pNext; }
        if (l.pNext) (l.pNext->*kMember).pPrev = l.pPrev; else { DEV_ASSERT(m_pTail == p); m_pTail = l.pPrev; }
        l.pPrev = l.pNext = nullptr;
        --m_c;
    }

private:
    T*  m_pHead = nullptr;
    T*  m_pTail = nullptr;
    u32 m_c = 0;
};
