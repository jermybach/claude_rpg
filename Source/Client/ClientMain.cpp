#include "Core/Debug/Log.h"
#include "Core/Memory/Memory.h"
#include "Core/Containers/TAtomic.h"
#include "Core/Platform/FileSystem.h"
#include "Core/Platform/Time.h"
#include "Engine/Console/Console.h"
#include "Engine/Data/ModDB.h"
#include "Engine/Input/Input.h"
#include "Engine/Render/RenderSystem.h"

#ifdef SDLRPG_HAS_SDL
#include <SDL3/SDL.h>
#endif

#include <cstdlib>

// Client entry point. TODO ROADMAP (Client):
//  - [D5]  slang-cooked shaders + textured lit mesh replace the wireframe scene
//  - [D6]  GameState stack (MainMenu/Loading/Playing/Paused) replaces this loop
//  - [D8]  `coc` lands: -console commands queue until world systems are up
//  - [D12] quicksave F5 / quickload F9
//
// Run from the repo root so Data/ resolves (VS debugger workdir is preset).

static TAtomic<i32> g_bQuitRequested;
static f64 g_secQuitAt = 0;    // smoke runs: quit_after <sec>

CONCOMMAND(Cmd_Quit, "quit", "Exit to desktop")
{
    g_bQuitRequested.Store(1);
}

CONCOMMAND(Cmd_QuitAfter, "quit_after", "Exit after N seconds (smoke tests): quit_after 4")
{
    if (args.Count() < 1) { LOG_WARN(Console, "usage: quit_after <seconds>"); return; }
    g_secQuitAt = Time::NowSeconds() + strtod(String(args[0]).CStr(), nullptr);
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

    u32 cxWindow = 1600, cyWindow = 900;
    void* hwnd = SDL_GetPointerProperty(SDL_GetWindowProperties(pWindow),
                                        SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
    if (!hwnd || !RenderSystem::Get().Init(hwnd, cxWindow, cyWindow)) {
        LOG_ERROR(Core, "renderer init failed");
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
                case SDL_EVENT_WINDOW_RESIZED:
                    cxWindow = u32(Max(ev.window.data1, 1));
                    cyWindow = u32(Max(ev.window.data2, 1));
                    break;
                default: break;
            }
        }

        f64 secNow = Time::NowSeconds();
        if (g_secQuitAt > 0 && secNow >= g_secQuitAt) g_bQuitRequested.Store(1);

        // D4 bring-up scene: grid + axes + spinning wireframe cube. The
        // GameState stack replaces this at D6.
        RenderSystem& render = RenderSystem::Get();
        Mat44 matView = Mat44::LookAtRH({ 4.0f, 3.0f, 6.0f }, { 0, 0.8f, 0 }, { 0, 1, 0 });
        Mat44 matProj = Mat44::PerspectiveFovRH(RadFromDeg(60), f32(cxWindow) / f32(cyWindow), 0.1f, 200.0f);
        render.BeginFrame(matView, matProj, cxWindow, cyWindow);
        render.AddGridXZ(1.0f, 8, RGBA(70, 78, 90));
        render.AddAxes({ 0, 0.005f, 0 }, 1.5f);
        Transform xformCube;
        xformCube.pos = { 0, 1.0f, 0 };
        xformCube.rot = Quat::FromAxisAngle({ 0, 1, 0 }, f32(secNow) * 0.9f)
                      * Quat::FromAxisAngle({ 1, 0, 0 }, f32(secNow) * 0.35f);
        render.AddWireBox(Mat44::FromTransform(xformCube), { 0.7f, 0.7f, 0.7f }, RGBA(235, 160, 60));
        render.EndFrame();      // vsync present paces the loop
    }

    RenderSystem::Get().Shutdown();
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
