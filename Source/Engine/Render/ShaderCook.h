#pragma once
#include "Core/CoreTypes.h"
#include "Core/String/String.h"

// Offline shader cook: Shaders/*.slang -> Data/Cooked/Shaders/<stem>.{vs,ps}.dxbc
// via slangc (assumed on PATH — docs/01 A2). Stale-checked by file mtime, so
// editing a .slang and relaunching recompiles just that file (the D5 loop);
// the editor file-watch (D20) calls the same entry point on save.
//
// TODO ROADMAP (ShaderCook):
//  - [D5]  vs/ps cook + stale check + error surfacing              (done)
//  - [D20] editor file-watch hook -> CookAll + AssetReloaded broadcast
//  - [ ]   entry-point discovery from slang reflection instead of the
//          fixed vsMain/psMain convention
//  - [ ]   compute stage when a use case appears

namespace ShaderCook {
    // Returns false if any shader failed to cook (failures are logged with
    // slangc's own diagnostics; already-cooked shaders still load).
    bool CookAll(StringView svSrcDir, StringView svOutDir);
}
