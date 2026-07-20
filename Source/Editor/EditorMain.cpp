#include "Core/Debug/Log.h"
#include "Engine/Console/Console.h"

// Editor entry point. Shares the codebase with the engine (EDITOR=1); NO
// play-in-editor — the toolbar launches Client.exe with console args instead:
//     Client.exe -console "coc <currentCell>"
//
// TODO ROADMAP (Editor) — Week 4, docs/06 D20-D21:
//  - [D20] SDLRPG_WITH_IMGUI=ON + EngineEditor lib variant; SDL3+D3D11 ImGui
//          docked shell; viewport render-to-texture + click picking
//  - [D20] world placement tool: pick/translate/rotate/snap, writes cell JSON
//  - [D20] file watch (Platform ReadDirectoryChangesW) -> auto reimport -> hot swap
//  - [D21] item DB editor, quest editor, dialogue editor (record grid + detail
//          forms + link pickers over ModDB)
//  - [D21] navmesh bake button (Recast, #if EDITOR) + preview mesh
//  - [ ]   single-level undo; source assets exposed directly (png/gltf) with
//          transparent conversion per mandate

int main(int /*argc*/, char** /*argv*/)
{
    LOG_INFO(Editor, "sdl_rpg editor — shell arrives D20 (see docs/06_sprint_plan.md)");
    Console::PrintHelp();
    return 0;
}
