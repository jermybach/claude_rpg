#include "Core/Memory/Memory.h"
#include "Core/Debug/Assert.h"
#include "Core/Debug/Log.h"
#include <cstdlib>
#include <cstring>
#include <atomic>   // private impl detail — not exposed in headers

// Header stamp in front of every allocation keeps Free/Realloc tag-aware without
// a side table. 16 bytes preserves default max_align for the payload.
namespace {
struct AllocHeader { u64 cb; u32 tag; u32 magic; };
constexpr u32 kMagic = 0x5D17B06Au;
static_assert(sizeof(AllocHeader) == 16, "header must preserve 16-byte alignment");

std::atomic<u64> s_acbTag[usize(EMemTag::Count)];
}

void* MemAlloc(usize cb, EMemTag tag)
{
    if (cb == 0) cb = 1;
    auto* pHdr = static_cast<AllocHeader*>(malloc(sizeof(AllocHeader) + cb));
    FATAL_ASSERT(pHdr != nullptr, "out of memory allocating %llu bytes (tag %u)", (u64)cb, u32(tag));
    pHdr->cb = cb; pHdr->tag = u32(tag); pHdr->magic = kMagic;
    s_acbTag[u32(tag)].fetch_add(cb, std::memory_order_relaxed);
    return pHdr + 1;
}

void* MemRealloc(void* p, usize cbNew, EMemTag tag)
{
    if (!p) return MemAlloc(cbNew, tag);
    auto* pHdr = static_cast<AllocHeader*>(p) - 1;
    FATAL_ASSERT(pHdr->magic == kMagic, "realloc of non-engine pointer");
    s_acbTag[pHdr->tag].fetch_sub(pHdr->cb, std::memory_order_relaxed);
    auto* pNew = static_cast<AllocHeader*>(realloc(pHdr, sizeof(AllocHeader) + cbNew));
    FATAL_ASSERT(pNew != nullptr, "out of memory reallocating %llu bytes", (u64)cbNew);
    pNew->cb = cbNew; pNew->tag = u32(tag);
    s_acbTag[u32(tag)].fetch_add(cbNew, std::memory_order_relaxed);
    return pNew + 1;
}

void MemFree(void* p)
{
    if (!p) return;
    auto* pHdr = static_cast<AllocHeader*>(p) - 1;
    FATAL_ASSERT(pHdr->magic == kMagic, "free of non-engine pointer");
    pHdr->magic = 0;
    s_acbTag[pHdr->tag].fetch_sub(pHdr->cb, std::memory_order_relaxed);
    free(pHdr);
}

u64 MemTagBytes(EMemTag tag) { return s_acbTag[u32(tag)].load(std::memory_order_relaxed); }

void MemDumpStats()
{
    static const char* aszTag[] = {
        "General", "Containers", "String", "Assets", "Render", "Physics", "Nav", "Anim",
        "Audio", "World", "Actor", "Data", "Save", "UI", "Editor",
    };
    static_assert(sizeof(aszTag) / sizeof(aszTag[0]) == usize(EMemTag::Count), "tag name table out of sync");
    for (u32 i = 0; i < u32(EMemTag::Count); ++i)
        if (u64 cb = s_acbTag[i].load(std::memory_order_relaxed))
            LOG_INFO(Memory, "%-10s %10llu bytes", aszTag[i], cb);
}

ArenaAllocator::ArenaAllocator(usize cbCapacity, EMemTag tag)
    : m_pBase(static_cast<u8*>(MemAlloc(cbCapacity, tag))), m_cbCapacity(cbCapacity) {}

ArenaAllocator::~ArenaAllocator() { MemFree(m_pBase); }

void* ArenaAllocator::Alloc(usize cb, usize cbAlign)
{
    // Align the absolute address, not the offset — SIMD consumers need real alignment.
    usize addr = reinterpret_cast<usize>(m_pBase) + m_cbUsed;
    usize addrAligned = (addr + (cbAlign - 1)) & ~(cbAlign - 1);
    usize obStart = addrAligned - reinterpret_cast<usize>(m_pBase);
    FATAL_ASSERT(obStart + cb <= m_cbCapacity, "arena exhausted: %llu + %llu > %llu",
                 (u64)obStart, (u64)cb, (u64)m_cbCapacity);
    m_cbUsed = obStart + cb;
    return m_pBase + obStart;
}

void ArenaAllocator::Reset() { m_cbUsed = 0; }
