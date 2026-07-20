#include "Core/Platform/Threading.h"
#include "Core/Debug/Assert.h"
#include "Core/Memory/Memory.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <process.h>

namespace {
struct ThreadStart {
    Thread::ThreadFn fn = nullptr;
    void* pCtx = nullptr;
    wchar_t wszName[64] = {};
};

unsigned __stdcall ThreadTrampoline(void* pArg)
{
    ThreadStart start = *static_cast<ThreadStart*>(pArg);
    MemDelete(static_cast<ThreadStart*>(pArg));
    SetThreadDescription(GetCurrentThread(), start.wszName);
    start.fn(start.pCtx);
    return 0;
}
}

Thread::~Thread()
{
    FATAL_ASSERT(m_hThread == nullptr, "Thread destroyed without Join()");
}

bool Thread::Start(ThreadFn fn, void* pCtx, const char* szName)
{
    FATAL_ASSERT(m_hThread == nullptr, "Thread already started");
    auto* pStart = MemNew<ThreadStart>(EMemTag::General);
    pStart->fn = fn;
    pStart->pCtx = pCtx;
    for (u32 i = 0; i < 63 && szName[i]; ++i) pStart->wszName[i] = wchar_t(szName[i]);
    uintptr_t h = _beginthreadex(nullptr, 0, &ThreadTrampoline, pStart, 0, nullptr);
    if (h == 0) { MemDelete(pStart); return false; }
    m_hThread = reinterpret_cast<void*>(h);
    return true;
}

void Thread::Join()
{
    if (!m_hThread) return;
    WaitForSingleObject(static_cast<HANDLE>(m_hThread), INFINITE);
    CloseHandle(static_cast<HANDLE>(m_hThread));
    m_hThread = nullptr;
}

Semaphore::Semaphore(u32 cInitial, u32 cMax)
{
    m_hSem = CreateSemaphoreW(nullptr, LONG(cInitial), LONG(cMax), nullptr);
    FATAL_ASSERT(m_hSem != nullptr, "CreateSemaphore failed");
}

Semaphore::~Semaphore() { CloseHandle(static_cast<HANDLE>(m_hSem)); }

void Semaphore::Acquire() { WaitForSingleObject(static_cast<HANDLE>(m_hSem), INFINITE); }

void Semaphore::Release(u32 c) { ReleaseSemaphore(static_cast<HANDLE>(m_hSem), LONG(c), nullptr); }

Mutex::Mutex()
{
    static_assert(sizeof(CRITICAL_SECTION) <= sizeof(m_storage), "grow Mutex::m_storage");
    InitializeCriticalSection(reinterpret_cast<CRITICAL_SECTION*>(m_storage));
}

Mutex::~Mutex() { DeleteCriticalSection(reinterpret_cast<CRITICAL_SECTION*>(m_storage)); }
void Mutex::Lock() { EnterCriticalSection(reinterpret_cast<CRITICAL_SECTION*>(m_storage)); }
void Mutex::Unlock() { LeaveCriticalSection(reinterpret_cast<CRITICAL_SECTION*>(m_storage)); }

#else
#error "Threading: pthread implementation pending (Linux-aware, not Linux-ready — docs/01 A9)"
#endif
