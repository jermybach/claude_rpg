#include "Core/Debug/Assert.h"
#include "Core/Debug/Log.h"
#include <cstdarg>
#include <cstdio>
#include <cstdlib>

[[noreturn]] void FatalAssertFail(const char* szExpr, const char* szFile, i32 line, const char* szFmt, ...)
{
    char szMsg[1024] = { 0 };
    if (szFmt && szFmt[0]) {
        va_list args;
        va_start(args, szFmt);
        vsnprintf(szMsg, sizeof(szMsg), szFmt, args);
        va_end(args);
    }
    LogRaw(ELogCat::Core, ELogLevel::Error, "FATAL ASSERT: (%s) at %s:%d %s", szExpr, szFile, line, szMsg);
    fflush(nullptr);
    // TODO(D3+): minidump + message box here (see header roadmap)
    abort();
}
