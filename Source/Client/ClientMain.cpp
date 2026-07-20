#include "Core/Debug/Log.h"
#include "Core/Memory/Memory.h"
#include "Core/Containers/TAtomic.h"
#include "Core/Platform/FileSystem.h"
#include "Engine/Console/Console.h"
#include "Engine/Data/ModDB.h"
#include "Engine/Input/Input.h"

#ifdef SDLRPG_HAS_SDL
#include <SDL3/SDL.h>
#endif

// Client entry point. TODO ROADMAP (Client):
//  - [D4]  IRenderDevice::CreateD3D11(hwnd) + render thread + clear/lines
//  - [D6]  GameState stack (MainMenu/Loading/Playing/Paused) replaces this loop
//  - [D8]  `coc` lands: -console commands queue until world systems are up
//  - [D12] quicksave F5 / quickload F9
//
// Run from the repo root so Data/ resolves (VS debugger workdir is preset).

static TAtomic<i32> g_bQuitRequested;

CONCOMMAND(Cmd_Quit, "quit", "Exit to desktop")
{
    g_bQuitRequested.Store(1);
}

int main(int argc, char** argv)
{
    LOG_INFO(Core, "sdl_rpg client starting");

    // Boot order: user.cfg (archive cvars) -> data load -> command line.
    if (FileSys::Exists("user.cfg"))
        Console::ExecFile("user.cfg");

    if (FileSys::Exists("Data/LoadOrder.txt"))
        ModDB::Get().LoadAll("Data");
    else
        LOG_WARN(Data, "Data/LoadOrder.txt not found (cwd is not repo root?) — no records loaded");

    for (int i = 1; i < argc - 1; ++i)
        if (StringView(argv[i]) == StringView("-console"))
            Console::Exec(StringView(argv[i + 1]));

#ifdef SDLRPG_HAS_SDL
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        LOG_ERROR(Core, "SDL_Init failed: %s", SDL_GetError());
        return 1;
    }
    SDL_Window* pWindow = SDL_CreateWindow("sdl_rpg", 1600, 900, SDL_WINDOW_RESIZABLE);
    if (!pWindow) {
        LOG_ERROR(Core, "SDL_CreateWindow failed: %s", SDL_GetError());
        return 1;
    }

    InputSystem& input = InputSystem::Get();
    while (!g_bQuitRequested.Load()) {
        input.BeginFrame();
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            switch (ev.type) {
                case SDL_EVENT_QUIT:            g_bQuitRequested.Store(1); break;
                case SDL_EVENT_KEY_DOWN:
                    if (ev.key.key == SDLK_ESCAPE) g_bQuitRequested.Store(1);
                    input.OnKey(ev.key.scancode, true);
                    break;
                case SDL_EVENT_KEY_UP:          input.OnKey(ev.key.scancode, false); break;
                case SDL_EVENT_MOUSE_BUTTON_DOWN: input.OnMouseButton(ev.button.button - 1, true); break;
                case SDL_EVENT_MOUSE_BUTTON_UP:   input.OnMouseButton(ev.button.button - 1, false); break;
                case SDL_EVENT_MOUSE_MOTION:    input.OnMouseMotion(ev.motion.xrel, ev.motion.yrel); break;
                case SDL_EVENT_MOUSE_WHEEL:     input.OnMouseWheel(ev.wheel.y); break;
                default: break;
            }
        }
        SDL_Delay(1);   // TODO(D4): replaced by render-thread present pacing
    }

    SDL_DestroyWindow(pWindow);
    SDL_Quit();
#else
    LOG_WARN(Core, "built without SDL (SDLRPG_WITH_SDL=OFF) — headless smoke only");
#endif

    Console::SaveArchive("user.cfg");
    MemDumpStats();
    LOG_INFO(Core, "sdl_rpg client exiting clean");
    return 0;
}
