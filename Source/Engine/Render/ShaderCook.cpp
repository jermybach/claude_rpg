#include "Engine/Render/ShaderCook.h"
#include "Core/Platform/FileSystem.h"
#include "Core/Platform/Process.h"
#include "Core/Containers/TArray.h"
#include "Core/Debug/Log.h"

static bool CookStage(StringView svSrcPath, StringView svOutPath,
                      const char* szEntry, const char* szStage)
{
    String strCmd = String::Format(
        "slangc \"%.*s\" -target dxbc -profile sm_5_0 -matrix-layout-row-major "
        "-entry %s -stage %s -o \"%.*s\"",
        int(svSrcPath.Length()), svSrcPath.Data(), szEntry, szStage,
        int(svOutPath.Length()), svOutPath.Data());

    i32 nExit = -1;
    String strOutput;
    if (!Proc::Run(strCmd.View(), nExit, strOutput)) {
        LOG_ERROR(Render, "slangc not found on PATH (cooking %.*s)",
                  int(svSrcPath.Length()), svSrcPath.Data());
        return false;
    }
    if (nExit != 0) {
        LOG_ERROR(Render, "slangc failed (%d) for %.*s %s:\n%s",
                  nExit, int(svSrcPath.Length()), svSrcPath.Data(), szEntry, strOutput.CStr());
        return false;
    }
    return true;
}

bool ShaderCook::CookAll(StringView svSrcDir, StringView svOutDir)
{
    if (!FileSys::EnsureDir(svOutDir)) {
        LOG_ERROR(Render, "cannot create %.*s", int(svOutDir.Length()), svOutDir.Data());
        return false;
    }

    TArray<String> names;
    FileSys::ListFiles(svSrcDir, ".slang", names);
    if (names.IsEmpty()) {
        LOG_WARN(Render, "no .slang files in %.*s", int(svSrcDir.Length()), svSrcDir.Data());
        return true;
    }

    bool bAllOk = true;
    for (u32 i = 0; i < names.Count(); ++i) {
        StringView svName = names[i].View();
        u32 cchStem = svName.Length() - 6;      // strip ".slang"
        String strSrc = String::Format("%.*s/%.*s",
            int(svSrcDir.Length()), svSrcDir.Data(), int(svName.Length()), svName.Data());
        String strVs = String::Format("%.*s/%.*s.vs.dxbc",
            int(svOutDir.Length()), svOutDir.Data(), int(cchStem), svName.Data());
        String strPs = String::Format("%.*s/%.*s.ps.dxbc",
            int(svOutDir.Length()), svOutDir.Data(), int(cchStem), svName.Data());

        u64 tSrc = FileSys::ModTime(strSrc.View());
        if (tSrc != 0 && FileSys::ModTime(strVs.View()) > tSrc && FileSys::ModTime(strPs.View()) > tSrc)
            continue;   // up to date

        LOG_INFO(Render, "cooking shader %.*s", int(svName.Length()), svName.Data());
        bool bOk = CookStage(strSrc.View(), strVs.View(), "vsMain", "vertex")
                && CookStage(strSrc.View(), strPs.View(), "psMain", "fragment");
        bAllOk = bAllOk && bOk;
    }
    return bAllOk;
}
