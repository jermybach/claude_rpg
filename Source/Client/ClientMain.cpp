#include "Core/Debug/Log.h"
#include "Core/Memory/Memory.h"
#include "Core/Containers/TAtomic.h"
#include "Core/Platform/FileSystem.h"
#include "Core/Platform/Time.h"
#include "Engine/Assets/Assets.h"
#include "Engine/Audio/Audio.h"
#include "Engine/Console/Console.h"
#include "Engine/Data/ModDB.h"
#include "Engine/Input/Input.h"
#include "Engine/Actor/Parts.h"
#include "Engine/Physics/Physics.h"
#include "Engine/Render/RenderSystem.h"
#include "Engine/Render/ShaderCook.h"
#include "Engine/World/World.h"
#include "Game/Player/PlayerController.h"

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
static PlayerController* g_pPlayer = nullptr;   // console commands poke the player

CONCOMMAND(Cmd_Quit, "quit", "Exit to desktop")
{
    g_bQuitRequested.Store(1);
}

CONCOMMAND(Cmd_QuitAfter, "quit_after", "Exit after N seconds (smoke tests): quit_after 4")
{
    if (args.Count() < 1) { LOG_WARN(Console, "usage: quit_after <seconds>"); return; }
    g_secQuitAt = Time::NowSeconds() + strtod(String(args[0]).CStr(), nullptr);
}

CONVAR_FLOAT(g_cvFogDensity, "r_fogdensity", 0.018f, kConFlagArchive, "Exp2 fog density");
CONVAR_FLOAT(g_cvFogR, "r_fog_r", 0.09f, kConFlagArchive, "Fog/clear color red (0-1)");
CONVAR_FLOAT(g_cvFogG, "r_fog_g", 0.105f, kConFlagArchive, "Fog/clear color green (0-1)");
CONVAR_FLOAT(g_cvFogB, "r_fog_b", 0.13f, kConFlagArchive, "Fog/clear color blue (0-1)");
CONVAR_INT(g_cvPhysDebug, "phys_debug", 0, kConFlagNone, "Draw collision wireframes");

CONCOMMAND(Cmd_RefNudge, "ref.nudge", "Move the actor under the crosshair: ref.nudge <dx> <dy> <dz> (persistence demo)")
{
    if (!g_pPlayer || !g_pPlayer->LookTarget()) { LOG_WARN(Console, "no actor under crosshair"); return; }
    if (args.Count() < 3) { LOG_WARN(Console, "usage: ref.nudge <dx> <dy> <dz>"); return; }
    Actor* pActor = g_pPlayer->LookTarget();
    Vec3 d{ f32(strtod(String(args[0]).CStr(), nullptr)),
            f32(strtod(String(args[1]).CStr(), nullptr)),
            f32(strtod(String(args[2]).CStr(), nullptr)) };
    pActor->xform.pos = pActor->xform.pos + d;
    if (pActor->pPhysics && WorldDB::Get().ActivePhysics())
        WorldDB::Get().ActivePhysics()->SetBodyTransform(pActor->pPhysics->hBody, pActor->xform);
    LOG_INFO(World, "nudged ref %llX to (%.2f %.2f %.2f) — leave the cell and return to see it persist",
             pActor->idRef.v, pActor->xform.pos.x, pActor->xform.pos.y, pActor->xform.pos.z);
}

// D10: first-person PlayerController is the camera. A debug fly-cam returns
// as a `tfc` toggle when someone needs it (post-slice).

int main(int argc, char** argv)
{
    LOG_INFO(Core, "sdl_rpg client starting");

    // Boot order: user.cfg (archive cvars) -> data load -> command line.
    if (FileSys::Exists("user.cfg"))
        Console::ExecFile("user.cfg");

    if (FileSys::Exists("Data/LoadOrder.txt")) {
        ModDB::Get().LoadAll("Data");
        WorldDB::Get().LoadFromRecords();
    } else {
        LOG_WARN(Data, "Data/LoadOrder.txt not found (cwd is not repo root?) — no records loaded");
    }

    for (int i = 1; i < argc - 1; ++i)
        if (StringView(argv[i]) == StringView("-console"))
            Console::Exec(StringView(argv[i + 1]));

    // Default drop-in until the main menu exists (D17): land in the test cell.
    if (!WorldDB::Get().Active() && WorldDB::Get().WorldspaceCount() > 0)
        Console::Exec("coc TestCell");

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

    // Boot: assets + audio up, shaders cook, world streams in around the camera
    // (no WaitAll — cells appear as their meshes finish, which IS the streaming).
    AssetDB::Get().Init(RenderSystem::Get().Device());
    Audio::Init();
    ShaderCook::CookAll("Shaders", "Data/Cooked/Shaders");

    PipelineHandle hPipe;
    {
        IRenderDevice* pDevice = RenderSystem::Get().Device();
        TArray<u8> vsBlob, psBlob;
        if (FileSys::ReadAllBytes("Data/Cooked/Shaders/standard.vs.dxbc", vsBlob) &&
            FileSys::ReadAllBytes("Data/Cooked/Shaders/standard.ps.dxbc", psBlob)) {
            ShaderBlob vs{ TSpan<const u8>(vsBlob.Data(), vsBlob.Count()) };
            ShaderBlob ps{ TSpan<const u8>(psBlob.Data(), psBlob.Count()) };
            ShaderHandle hShader = pDevice->CreateShader(vs, ps);
            PipelineDesc pd;
            pd.hShader = hShader;
            pd.eLayout = EVertexLayout::Mesh;
            hPipe = pDevice->CreatePipeline(pd);
        } else {
            LOG_ERROR(Render, "cooked shaders missing — mesh path disabled, debug lines only");
        }
    }

    PlayerController player;
    player.Init();
    g_pPlayer = &player;
    SDL_SetWindowRelativeMouseMode(pWindow, true);   // FPS mouse capture; menus release it (D17)
    f64 secPrev = Time::NowSeconds();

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
        f32 dt = f32(secNow - secPrev);
        secPrev = secNow;
        if (g_secQuitAt > 0 && secNow >= g_secQuitAt) g_bQuitRequested.Store(1);

        if (input.WasMousePressed(0))
            Audio::Play2D("SourceAssets/Audio/ui_click.wav");

        // World tick: teleports (coc/doors), streaming ring, fades, physics.
        WorldDB& world = WorldDB::Get();
        Vec3 teleportPos;
        f32 radTeleportYaw = 0;
        if (world.ConsumeTeleport(teleportPos, &radTeleportYaw))
            player.Teleport(teleportPos, radTeleportYaw);
        world.UpdateStreaming(player.FeetPos());
        world.UpdateTransition(dt);
        if (PhysicsWorld* pPhysics = world.ActivePhysics())
            pPhysics->Step(dt);

        // Hold the player until the destination has collision — prevents
        // falling through ground whose mesh is still streaming in.
        bool bWorldSolid = world.ActivePhysics() && world.ActivePhysics()->BodyCount() > 0;
        if (bWorldSolid && !world.IsTransitioning())
            player.Update(input, world, dt);

        RenderSystem& render = RenderSystem::Get();
        Mat44 matView = player.ViewMatrix();
        Mat44 matProj = Mat44::PerspectiveFovRH(RadFromDeg(70), f32(cxWindow) / f32(cyWindow), 0.1f, 300.0f);
        render.BeginFrame(matView, matProj, cxWindow, cyWindow);
        render.SetFrameEnv(player.EyePos(),
                           { g_cvFogR.GetFloat(), g_cvFogG.GetFloat(), g_cvFogB.GetFloat() },
                           g_cvFogDensity.GetFloat());
        render.SetFade(world.FadeAlpha());
        render.AddAxes({ 0, 0.02f, 0 }, 1.5f);

        if (hPipe.IsValid())
            world.SubmitDraws(render, hPipe);
        else
            render.AddGridXZ(1.0f, 8, RGBA(70, 78, 90));

        if (g_cvPhysDebug.GetInt())
            if (PhysicsWorld* pPhysics = world.ActivePhysics())
                pPhysics->DebugDraw(render);

        render.EndFrame();      // vsync present paces the loop
    }

    AssetDB::Get().Shutdown();
    Audio::Shutdown();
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
