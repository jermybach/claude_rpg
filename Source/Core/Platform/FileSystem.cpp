#include "Core/Platform/FileSystem.h"
#include "Core/Memory/Memory.h"
#include <cstdio>

namespace FileSys {

bool Exists(StringView svPath)
{
    String strPath(svPath);          // null-terminated for cstdio
    FILE* pFile = fopen(strPath.CStr(), "rb");
    if (!pFile) return false;
    fclose(pFile);
    return true;
}

bool ReadAllText(StringView svPath, String& out)
{
    String strPath(svPath);
    FILE* pFile = fopen(strPath.CStr(), "rb");
    if (!pFile) return false;

    fseek(pFile, 0, SEEK_END);
    long cb = ftell(pFile);
    fseek(pFile, 0, SEEK_SET);
    if (cb < 0) { fclose(pFile); return false; }

    char* pBuf = static_cast<char*>(MemAlloc(usize(cb) + 1, EMemTag::General));
    usize cbRead = fread(pBuf, 1, usize(cb), pFile);
    fclose(pFile);

    out.Assign(StringView(pBuf, u32(cbRead)));
    MemFree(pBuf);
    return true;
}

bool WriteAllText(StringView svPath, StringView svText)
{
    String strPath(svPath);
    FILE* pFile = fopen(strPath.CStr(), "wb");
    if (!pFile) return false;
    usize cbWritten = fwrite(svText.Data(), 1, svText.Length(), pFile);
    fclose(pFile);
    return cbWritten == svText.Length();
}

bool ReadAllBytes(StringView svPath, TArray<u8>& out)
{
    String strPath(svPath);
    FILE* pFile = fopen(strPath.CStr(), "rb");
    if (!pFile) return false;
    fseek(pFile, 0, SEEK_END);
    long cb = ftell(pFile);
    fseek(pFile, 0, SEEK_SET);
    if (cb < 0) { fclose(pFile); return false; }
    out.Resize(u32(cb));
    usize cbRead = fread(out.Data(), 1, usize(cb), pFile);
    fclose(pFile);
    out.Resize(u32(cbRead));
    return true;
}

bool WriteAllBytes(StringView svPath, TSpan<const u8> bytes)
{
    String strPath(svPath);
    FILE* pFile = fopen(strPath.CStr(), "wb");
    if (!pFile) return false;
    usize cbWritten = fwrite(bytes.begin(), 1, bytes.Count(), pFile);
    fclose(pFile);
    return cbWritten == bytes.Count();
}

} // namespace FileSys

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace FileSys {

u64 ModTime(StringView svPath)
{
    String strPath(svPath);
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (!GetFileAttributesExA(strPath.CStr(), GetFileExInfoStandard, &data)) return 0;
    return (u64(data.ftLastWriteTime.dwHighDateTime) << 32) | data.ftLastWriteTime.dwLowDateTime;
}

bool EnsureDir(StringView svPath)
{
    String strPath(svPath);
    // Create each intermediate segment; existing segments are fine.
    for (u32 i = 1; i <= strPath.Length(); ++i) {
        if (i == strPath.Length() || strPath.CStr()[i] == '/' || strPath.CStr()[i] == '\\') {
            String strPrefix(StringView(strPath.CStr(), i));
            if (!CreateDirectoryA(strPrefix.CStr(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
                return false;
        }
    }
    return true;
}

void ListFiles(StringView svDir, StringView svExtWithDot, TArray<String>& outNames)
{
    String strPattern = String::Format("%.*s/*%.*s",
        int(svDir.Length()), svDir.Data(), int(svExtWithDot.Length()), svExtWithDot.Data());
    WIN32_FIND_DATAA find;
    HANDLE hFind = FindFirstFileA(strPattern.CStr(), &find);
    if (hFind == INVALID_HANDLE_VALUE) return;
    do {
        if (!(find.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
            outNames.Add(String(find.cFileName));
    } while (FindNextFileA(hFind, &find));
    FindClose(hFind);
}

} // namespace FileSys
#endif
