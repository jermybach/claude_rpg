#pragma once
#include "Core/CoreTypes.h"
#include "Core/String/String.h"
#include "Core/Containers/TSpan.h"

// Quake/Source-style console: ConVars + ConCommands, statically registered from
// any translation unit, heavily used engine-wide for settings/debug/control
// (docs/03 §12). Registration is an intrusive list built at static-init;
// Console::Exec resolves names lazily so registration order never matters.
//
// TODO ROADMAP (Console):
//  - [D3]  in-game console UI (line edit + log view + tab completion)
//  - [D3]  user.cfg load/save for Archive cvars; exec <file> command
//  - [D3]  command line pass-through: Client.exe -console "coc TestCell; tgm"
//  - [ ]   cheat-flag gating (Ship builds require sv_cheats-style unlock)
//  - [ ]   cvar change callbacks (renderer reacts to r_* without polling)
//  - [ ]   history + persistent history file

enum EConFlags : u32 {
    kConFlagNone    = 0,
    kConFlagArchive = 1 << 0,   // persisted to user.cfg
    kConFlagCheat   = 1 << 1,
    kConFlagReadOnly= 1 << 2,
};

enum class EConVarType : u8 { Float, Int, Str };

class ConVar {
public:
    ConVar(const char* szName, f32 fDefault, u32 flags, const char* szHelp);
    ConVar(const char* szName, i32 nDefault, u32 flags, const char* szHelp);
    ConVar(const char* szName, const char* szDefault, u32 flags, const char* szHelp);

    const char* SzName() const { return m_szName; }
    const char* SzHelp() const { return m_szHelp; }
    EConVarType Type() const   { return m_eType; }
    u32  Flags() const         { return m_flags; }

    f32  GetFloat() const { return m_fValue; }
    i32  GetInt() const   { return m_nValue; }
    bool GetBool() const  { return m_nValue != 0 || m_fValue != 0.0f; }
    StringView GetStr() const { return m_strValue.View(); }

    void SetFromString(StringView sv);
    String ToString() const;

    ConVar* m_pNextRegistered;      // intrusive registry chain — console internals only

private:
    void Register();
    const char* m_szName;
    const char* m_szHelp;
    EConVarType m_eType;
    u32  m_flags;
    f32  m_fValue = 0;
    i32  m_nValue = 0;
    String m_strValue;
};

using ConCommandFn = void (*)(TSpan<const StringView> args);

class ConCommand {
public:
    ConCommand(const char* szName, ConCommandFn fn, const char* szHelp);
    const char* SzName() const { return m_szName; }
    const char* SzHelp() const { return m_szHelp; }
    void Invoke(TSpan<const StringView> args) const { m_fn(args); }

    ConCommand* m_pNextRegistered;

private:
    const char* m_szName;
    const char* m_szHelp;
    ConCommandFn m_fn;
};

// Convenience macros — place at file scope in any .cpp:
//   CONVAR_FLOAT(g_cvFov, "fov", 75.0f, kConFlagArchive, "Vertical field of view");
//   CONCOMMAND(Cmd_Quit, "quit", "Exit to desktop") { RequestQuit(); }
#define CONVAR_FLOAT(var, name, def, flags, help) ConVar var(name, f32(def), flags, help)
#define CONVAR_INT(var, name, def, flags, help)   ConVar var(name, i32(def), flags, help)
#define CONVAR_STR(var, name, def, flags, help)   ConVar var(name, def, flags, help)
#define CONCOMMAND(fnName, name, help) \
    static void fnName(TSpan<const StringView> args); \
    static ConCommand s_cmd_##fnName(name, &fnName, help); \
    static void fnName([[maybe_unused]] TSpan<const StringView> args)

namespace Console {
    // Executes "name", "name value", or "command arg1 arg2"; ';' separates statements.
    void Exec(StringView svLine);
    ConVar* FindVar(StringView svName);
    ConCommand* FindCommand(StringView svName);
    void PrintHelp();       // lists everything registered

    // Config files: line-oriented, '#'/'//' comments. user.cfg holds Archive cvars.
    bool ExecFile(StringView svPath);
    bool SaveArchive(StringView svPath);
}
