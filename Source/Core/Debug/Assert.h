#pragma once
#include "Core/CoreTypes.h"

// Assertion policy (docs/05 §4):
//  FATAL_ASSERT — enabled in ALL builds including Ship. Invariants that must never break.
//  DEV_ASSERT   — Debug/Dev only. Expensive checks in hot paths.
//  VERIFY       — always evaluates; asserts in Dev, usable in flow control.
//
// TODO ROADMAP (Assert):
//  - [ ] minidump via MiniDumpWriteDump before exit (Platform/Win32)
//  - [ ] message box with assert text + dump path (skip when no interactive session)
//  - [ ] breakpoint trap when debugger attached (IsDebuggerPresent)

[[noreturn]] void FatalAssertFail(const char* szExpr, const char* szFile, i32 line, const char* szFmt, ...);

#define FATAL_ASSERT(expr, ...) \
    do { if (!(expr)) FatalAssertFail(#expr, __FILE__, __LINE__, "" __VA_ARGS__); } while (0)

#if defined(NDEBUG) && !defined(SDLRPG_DEV)
    #define DEV_ASSERT(expr, ...) do { (void)sizeof(expr); } while (0)
    #define VERIFY(expr) (!!(expr))
#else
    #define DEV_ASSERT(expr, ...) FATAL_ASSERT(expr, __VA_ARGS__)
    #define VERIFY(expr) ((expr) ? true : (FatalAssertFail(#expr, __FILE__, __LINE__, "VERIFY failed"), false))
#endif
