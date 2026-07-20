#pragma once
#include "Core/CoreTypes.h"
#include <new>          // placement new (blessed, docs/05 §3)
#include <utility>      // std::move/forward (blessed)

// Engine memory front door. ALL engine allocations route through MemAlloc/MemFree
// so per-tag tracking works from day one (cvar mem_stats — docs/03 §2).
//
// TODO ROADMAP (Memory):
//  - [D1]  tag counters + mem_stats dump                              (done)
//  - [ ]   leak report at shutdown (per-tag balance must be zero)
//  - [ ]   swap backing to mimalloc-class allocator (route only, API frozen)
//  - [ ]   alignment overloads for SIMD types (16/64)
//  - [ ]   TFunction small-buffer callable when first needed

enum class EMemTag : u8 {
    General, Containers, String, Assets, Render, Physics, Nav, Anim, Audio,
    World, Actor, Data, Save, UI, Editor,
    Count
};

void* MemAlloc(usize cb, EMemTag tag = EMemTag::General);
void* MemRealloc(void* p, usize cbNew, EMemTag tag = EMemTag::General);
void  MemFree(void* p);
u64   MemTagBytes(EMemTag tag);
void  MemDumpStats();

template <typename T, typename... Args>
T* MemNew(EMemTag tag, Args&&... args)
{
    void* p = MemAlloc(sizeof(T), tag);
    return new (p) T(std::forward<Args>(args)...);
}

template <typename T>
void MemDelete(T* p)
{
    if (!p) return;
    p->~T();
    MemFree(p);
}

// Default allocator for engine containers: stateless pass-through to MemAlloc.
// Containers take this as a template parameter (docs/03 §2), e.g.
//   TArray<Actor*, DefaultAllocator>
struct DefaultAllocator {
    static void* Alloc(usize cb, EMemTag tag)              { return MemAlloc(cb, tag); }
    static void* Realloc(void* p, usize cb, EMemTag tag)   { return MemRealloc(p, cb, tag); }
    static void  Free(void* p)                             { MemFree(p); }
};

// Bump arena for per-frame / loader scratch. Not thread-safe by design — one per thread/purpose.
class ArenaAllocator {
public:
    explicit ArenaAllocator(usize cbCapacity, EMemTag tag = EMemTag::General);
    ~ArenaAllocator();
    SDLRPG_NO_COPY(ArenaAllocator);

    void* Alloc(usize cb, usize cbAlign = 8);
    void  Reset();                       // frees nothing, rewinds the cursor
    usize BytesUsed() const { return m_cbUsed; }

private:
    u8*   m_pBase = nullptr;
    usize m_cbCapacity = 0;
    usize m_cbUsed = 0;
};
