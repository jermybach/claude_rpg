#pragma once
#include "Core/CoreTypes.h"
#include "Core/String/String.h"

// Narrow helper namespace (docs/05 §2). Portable cstdio implementation — the
// Linux-aware seam: no Win32 here until file-watch lands.
//
// TODO ROADMAP (FileSys):
//  - [D6]  async read on Asset/IO thread (this stays the sync primitive)
//  - [D12] EnsureDir + atomic folder-swap rename for save writes
//  - [D20] #if EDITOR file watch (ReadDirectoryChangesW) behind this wall
//  - [ ]   Saved Games/sdl_rpg/ path provider (SHGetKnownFolderPath)

namespace FileSys {
    bool Exists(StringView svPath);
    bool ReadAllText(StringView svPath, String& out);
    bool WriteAllText(StringView svPath, StringView svText);
}
