#include "Core/Platform/Time.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

f64 Time::NowSeconds()
{
    static LARGE_INTEGER s_freq = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return f; }();
    static LARGE_INTEGER s_start = [] { LARGE_INTEGER c; QueryPerformanceCounter(&c); return c; }();
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return f64(now.QuadPart - s_start.QuadPart) / f64(s_freq.QuadPart);
}
#endif
