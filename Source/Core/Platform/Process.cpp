#include "Core/Platform/Process.h"
#include "Core/Memory/Memory.h"
#include <cstring>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

bool Proc::Run(StringView svCmdLine, i32& outExitCode, String& outOutput)
{
    outExitCode = -1;
    outOutput.Clear();

    SECURITY_ATTRIBUTES sa = { sizeof(sa), nullptr, TRUE };
    HANDLE hRead = nullptr, hWrite = nullptr;
    if (!CreatePipe(&hRead, &hWrite, &sa, 0)) return false;
    SetHandleInformation(hRead, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOA si = {};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = hWrite;
    si.hStdError = hWrite;
    si.hStdInput = INVALID_HANDLE_VALUE;

    // CreateProcess may modify the command line buffer — give it a copy.
    String strCmd(svCmdLine);
    char* pszCmd = static_cast<char*>(MemAlloc(usize(strCmd.Length()) + 1));
    memcpy(pszCmd, strCmd.CStr(), usize(strCmd.Length()) + 1);

    PROCESS_INFORMATION pi = {};
    BOOL bOk = CreateProcessA(nullptr, pszCmd, nullptr, nullptr, TRUE,
                              CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    MemFree(pszCmd);
    CloseHandle(hWrite);              // ours closed so ReadFile sees EOF at child exit
    if (!bOk) {
        CloseHandle(hRead);
        return false;
    }

    // Drain before waiting — a full pipe would deadlock the child otherwise.
    char szBuf[4096];
    DWORD cbRead = 0;
    while (ReadFile(hRead, szBuf, sizeof(szBuf), &cbRead, nullptr) && cbRead > 0)
        outOutput.Append(StringView(szBuf, u32(cbRead)));
    CloseHandle(hRead);

    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD dwExit = DWORD(-1);
    GetExitCodeProcess(pi.hProcess, &dwExit);
    outExitCode = i32(dwExit);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}

#endif
