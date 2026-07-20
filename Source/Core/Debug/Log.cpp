#include "Core/Debug/Log.h"
#include <cstdarg>
#include <cstdio>

#ifdef _WIN32
extern "C" __declspec(dllimport) void __stdcall OutputDebugStringA(const char* lpOutputString);
#endif

static const char* s_aszCatNames[] = {
    "Core", "Memory", "Assets", "Render", "Physics", "Nav", "Anim", "Audio",
    "World", "Actor", "Data", "Save", "Input", "Console", "UI", "AI", "Quest", "Game", "Editor",
};
static_assert(sizeof(s_aszCatNames) / sizeof(s_aszCatNames[0]) == usize(ELogCat::Count),
              "category name table out of sync");

const char* LogCatName(ELogCat cat) { return s_aszCatNames[u8(cat)]; }

void LogRaw(ELogCat cat, ELogLevel level, const char* szFmt, ...)
{
    static const char* aszLevel[] = { "TRACE", "INFO", "WARN", "ERROR" };
    char szMsg[2048];
    va_list args;
    va_start(args, szFmt);
    vsnprintf(szMsg, sizeof(szMsg), szFmt, args);
    va_end(args);

    char szLine[2200];
    snprintf(szLine, sizeof(szLine), "[%s][%s] %s\n", aszLevel[u8(level)], LogCatName(cat), szMsg);
    fputs(szLine, level >= ELogLevel::Warn ? stderr : stdout);
#ifdef _WIN32
    OutputDebugStringA(szLine);
#endif
}
