#include "Engine/Console/Console.h"
#include "Core/Debug/Log.h"
#include "Core/Containers/TArray.h"
#include "Core/Platform/FileSystem.h"
#include <cstdlib>
#include <cstdio>

// Registry heads live in function-local statics: immune to static-init ordering
// across translation units (constructors of global ConVars call these).
static ConVar*& VarListHead()        { static ConVar* s_pHead = nullptr; return s_pHead; }
static ConCommand*& CmdListHead()    { static ConCommand* s_pHead = nullptr; return s_pHead; }

ConVar::ConVar(const char* szName, f32 fDefault, u32 flags, const char* szHelp)
    : m_szName(szName), m_szHelp(szHelp), m_eType(EConVarType::Float), m_flags(flags), m_fValue(fDefault)
{ Register(); }

ConVar::ConVar(const char* szName, i32 nDefault, u32 flags, const char* szHelp)
    : m_szName(szName), m_szHelp(szHelp), m_eType(EConVarType::Int), m_flags(flags), m_nValue(nDefault)
{ Register(); }

ConVar::ConVar(const char* szName, const char* szDefault, u32 flags, const char* szHelp)
    : m_szName(szName), m_szHelp(szHelp), m_eType(EConVarType::Str), m_flags(flags), m_strValue(szDefault)
{ Register(); }

void ConVar::Register()
{
    m_pNextRegistered = VarListHead();
    VarListHead() = this;
}

void ConVar::SetFromString(StringView sv)
{
    if (m_flags & kConFlagReadOnly) { LOG_WARN(Console, "%s is read-only", m_szName); return; }
    String str(sv);    // null-terminated copy for strtod/atoi
    switch (m_eType) {
        case EConVarType::Float: m_fValue = f32(strtod(str.CStr(), nullptr)); break;
        case EConVarType::Int:   m_nValue = i32(strtol(str.CStr(), nullptr, 0)); break;
        case EConVarType::Str:   m_strValue = str; break;
    }
    // TODO(roadmap): change callbacks fire here
}

String ConVar::ToString() const
{
    switch (m_eType) {
        case EConVarType::Float: return String::Format("%g", m_fValue);
        case EConVarType::Int:   return String::Format("%d", m_nValue);
        default:                 return m_strValue;
    }
}

ConCommand::ConCommand(const char* szName, ConCommandFn fn, const char* szHelp)
    : m_szName(szName), m_szHelp(szHelp), m_fn(fn)
{
    m_pNextRegistered = CmdListHead();
    CmdListHead() = this;
}

ConVar* Console::FindVar(StringView svName)
{
    for (ConVar* p = VarListHead(); p; p = p->m_pNextRegistered)
        if (StringView(p->SzName()) == svName) return p;
    return nullptr;
}

ConCommand* Console::FindCommand(StringView svName)
{
    for (ConCommand* p = CmdListHead(); p; p = p->m_pNextRegistered)
        if (StringView(p->SzName()) == svName) return p;
    return nullptr;
}

// Tokenizer: whitespace-separated, double quotes group, ';' ends a statement.
static u32 Tokenize(StringView svLine, u32 iStart, TArray<StringView>& outTokens)
{
    u32 i = iStart;
    const u32 cch = svLine.Length();
    while (i < cch) {
        while (i < cch && (svLine[i] == ' ' || svLine[i] == '\t')) ++i;
        if (i >= cch || svLine[i] == ';') { ++i; break; }
        if (svLine[i] == '"') {
            u32 iBegin = ++i;
            while (i < cch && svLine[i] != '"') ++i;
            outTokens.Add(svLine.Sub(iBegin, i - iBegin));
            if (i < cch) ++i;
        } else {
            u32 iBegin = i;
            while (i < cch && svLine[i] != ' ' && svLine[i] != '\t' && svLine[i] != ';') ++i;
            outTokens.Add(svLine.Sub(iBegin, i - iBegin));
        }
    }
    return i;
}

void Console::Exec(StringView svLine)
{
    u32 i = 0;
    while (i < svLine.Length()) {
        TArray<StringView> tokens;
        i = Tokenize(svLine, i, tokens);
        if (tokens.IsEmpty()) continue;

        if (ConVar* pVar = FindVar(tokens[0])) {
            if (tokens.Count() >= 2) {
                pVar->SetFromString(tokens[1]);
                LOG_INFO(Console, "%s = %s", pVar->SzName(), pVar->ToString().CStr());
            } else {
                LOG_INFO(Console, "%s = %s  // %s", pVar->SzName(), pVar->ToString().CStr(), pVar->SzHelp());
            }
        } else if (ConCommand* pCmd = FindCommand(tokens[0])) {
            pCmd->Invoke(TSpan<const StringView>(tokens.Data() + 1, tokens.Count() - 1));
        } else {
            LOG_WARN(Console, "unknown: %.*s", int(tokens[0].Length()), tokens[0].Data());
        }
    }
}

void Console::PrintHelp()
{
    for (ConCommand* p = CmdListHead(); p; p = p->m_pNextRegistered)
        LOG_INFO(Console, "  %-24s %s", p->SzName(), p->SzHelp());
    for (ConVar* p = VarListHead(); p; p = p->m_pNextRegistered)
        LOG_INFO(Console, "  %-24s = %-10s %s", p->SzName(), p->ToString().CStr(), p->SzHelp());
}

bool Console::ExecFile(StringView svPath)
{
    String strText;
    if (!FileSys::ReadAllText(svPath, strText)) return false;

    StringView svText = strText.View();
    u32 iLineStart = 0;
    for (u32 i = 0; i <= svText.Length(); ++i) {
        if (i == svText.Length() || svText[i] == '\n') {
            u32 cch = i - iLineStart;
            while (cch > 0 && (svText[iLineStart + cch - 1] == '\r')) --cch;
            StringView svLine = svText.Sub(iLineStart, cch);
            bool bComment = svLine.IsEmpty() || svLine[0] == '#' ||
                            (svLine.Length() >= 2 && svLine[0] == '/' && svLine[1] == '/');
            if (!bComment) Exec(svLine);
            iLineStart = i + 1;
        }
    }
    return true;
}

bool Console::SaveArchive(StringView svPath)
{
    String strOut("# generated - archive cvars, executed at startup\n");
    for (ConVar* p = VarListHead(); p; p = p->m_pNextRegistered) {
        if (!(p->Flags() & kConFlagArchive)) continue;
        strOut.Append(p->SzName());
        strOut.Append(" \"");
        strOut.Append(p->ToString().View());
        strOut.Append("\"\n");
    }
    return FileSys::WriteAllText(svPath, strOut.View());
}

CONCOMMAND(Cmd_Help, "help", "List all console variables and commands")
{
    Console::PrintHelp();
}

CONCOMMAND(Cmd_Exec, "exec", "Execute a config file: exec <path>")
{
    if (args.Count() < 1) { LOG_WARN(Console, "usage: exec <path>"); return; }
    if (!Console::ExecFile(args[0]))
        LOG_WARN(Console, "exec: cannot read %.*s", int(args[0].Length()), args[0].Data());
}
