#pragma once
#include "Core/CoreTypes.h"

// Engine-owned thread primitives (docs/03 §0 threading model). Win32 impl in
// Threading.cpp — the Linux seam is this header's API staying OS-free.
//
// TODO ROADMAP (Threading):
//  - [ ] Jobs/ worker pool built on these (parallel-for, JobHandle)
//  - [ ] thread names visible in debugger via SetThreadDescription   (done)
//  - [ ] Mutex/CondVar wrappers when a queue needs them (SPSC + semaphores so far)
//  - [ ] pthread implementation for Linux

class Thread {
public:
    using ThreadFn = void (*)(void* pCtx);

    Thread() = default;
    ~Thread();
    SDLRPG_NO_COPY(Thread);

    bool Start(ThreadFn fn, void* pCtx, const char* szName);
    void Join();
    bool IsRunning() const { return m_hThread != nullptr; }

private:
    void* m_hThread = nullptr;
};

class Semaphore {
public:
    explicit Semaphore(u32 cInitial, u32 cMax = 16);
    ~Semaphore();
    SDLRPG_NO_COPY(Semaphore);

    void Acquire();              // blocks
    void Release(u32 c = 1);

private:
    void* m_hSem = nullptr;
};

class Mutex {
public:
    Mutex();
    ~Mutex();
    SDLRPG_NO_COPY(Mutex);
    void Lock();
    void Unlock();

private:
    alignas(8) u8 m_storage[40];   // CRITICAL_SECTION lives here (size checked in .cpp)
};

class ScopedLock {
public:
    explicit ScopedLock(Mutex& mutex) : m_mutex(mutex) { m_mutex.Lock(); }
    ~ScopedLock() { m_mutex.Unlock(); }
    SDLRPG_NO_COPY(ScopedLock);

private:
    Mutex& m_mutex;
};
