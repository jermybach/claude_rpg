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

} // namespace FileSys
