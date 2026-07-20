#pragma once
#include "Core/CoreTypes.h"

// TODO ROADMAP (Log):
//  - [D3]  mirror into in-game console ring buffer
//  - [D3]  log file in Saved Games/sdl_rpg/Logs/<timestamp>.log
//  - [ ]   log.filter cvar (category mask), colorized console output
//  - [ ]   thread-safe sink swap for tests capturing output

enum class ELogLevel : u8 { Trace, Info, Warn, Error };
enum class ELogCat : u8 {
    Core, Memory, Assets, Render, Physics, Nav, Anim, Audio,
    World, Actor, Data, Save, Input, Console, UI, AI, Quest, Game, Editor,
    Count
};

void LogRaw(ELogCat cat, ELogLevel level, const char* szFmt, ...);
const char* LogCatName(ELogCat cat);

#define LOG_INFO(cat, ...)  LogRaw(ELogCat::cat, ELogLevel::Info,  __VA_ARGS__)
#define LOG_WARN(cat, ...)  LogRaw(ELogCat::cat, ELogLevel::Warn,  __VA_ARGS__)
#define LOG_ERROR(cat, ...) LogRaw(ELogCat::cat, ELogLevel::Error, __VA_ARGS__)
