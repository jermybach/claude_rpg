#include "Core/Debug/Log.h"
#include "Core/Memory/Memory.h"
#include "Core/Containers/TAtomic.h"
#include "Engine/Console/Console.h"

#ifdef SDLRPG_HAS_SDL
#include <SDL3/SDL.h>
#endif

// Client entry point. TODO ROADMAP (Client):
//  - [D3]  input pump routing into InputSystem + in-game console overlay
//  - [D4]  IRenderDevice::CreateD3D11(hwnd) + render thread + clear/lines
//  - [D6]  GameState stack (MainMenu/Loading/Playing/Paused) replaces this loop
//  - [D8]  execute queued -console commands after data load (coc works from boot)
//  - [D12] quicksave F5 / quickload F9

static TAtomic<i32> g_bQuitRequested;

CONCOMMAND(Cmd_Quit, "quit", "Exit to desktop")
{
    g_bQuitRequested.Store(1);
}

int main(int argc, char** argv)
{
    LOG_INFO(Core, "sdl_rpg client starting");

    // -console "cmd1; cmd2" — held until after data load once GameState exists (D8).
    // Executed immediately for now so `Client.exe -console "help"` demos the path.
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

    while (!g_bQuitRequested.Load()) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_EVENT_QUIT) g_bQuitRequested.Store(1);
            if (ev.type == SDL_EVENT_KEY_DOWN && ev.key.key == SDLK_ESCAPE) g_bQuitRequested.Store(1);
            // TODO(D3): route everything else into InputSystem::Pump
        }
        SDL_Delay(1);   // TODO(D4): replaced by render-thread present pacing
    }

    SDL_DestroyWindow(pWindow);
    SDL_Quit();
#else
    LOG_WARN(Core, "built without SDL (SDLRPG_WITH_SDL=OFF) — headless smoke only");
#endif

    MemDumpStats();
    LOG_INFO(Core, "sdl_rpg client exiting clean");
    return 0;
}
