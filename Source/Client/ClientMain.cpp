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
#include "Engine/Render/RenderSystem.h"
#include "Engine/Render/ShaderCook.h"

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

CONVAR_FLOAT(g_cvFogDensity, "r_fogdensity", 0.028f, kConFlagArchive, "Exp2 fog density");
CONVAR_FLOAT(g_cvFogR, "r_fog_r", 0.09f, kConFlagArchive, "Fog/clear color red (0-1)");
CONVAR_FLOAT(g_cvFogG, "r_fog_g", 0.105f, kConFlagArchive, "Fog/clear color green (0-1)");
CONVAR_FLOAT(g_cvFogB, "r_fog_b", 0.13f, kConFlagArchive, "Fog/clear color blue (0-1)");

static void BuildCubeMesh(TArray<MeshVert>& outVerts, TArray<u32>& outIndices)
{
    static const Vec3 aNormals[6] = {
        { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 },
    };
    for (u32 iFace = 0; iFace < 6; ++iFace) {
        Vec3 vN = aNormals[iFace];
        Vec3 vU = (iFace == 2 || iFace == 3) ? Vec3{ 1, 0, 0 } : Vec3{ 0, 1, 0 };
        Vec3 vV = vN.Cross(vU);
        u32 iBase = outVerts.Count();
        for (u32 i = 0; i < 4; ++i) {
            f32 su = (i == 1 || i == 2) ? 1.0f : -1.0f;
            f32 sv = (i >= 2) ? 1.0f : -1.0f;
            MeshVert vert;
            vert.pos = vN + vU * su + vV * sv;      // unit half-extent; world matrix scales
            vert.normal = vN;
            vert.uv = { su * 0.5f + 0.5f, sv * 0.5f + 0.5f };
            outVerts.Add(vert);
        }
        outIndices.Add(iBase + 0); outIndices.Add(iBase + 1); outIndices.Add(iBase + 2);
        outIndices.Add(iBase + 0); outIndices.Add(iBase + 2); outIndices.Add(iBase + 3);
    }
}

static TextureHandle MakeCheckerTexture(IRenderDevice* pDevice, u32 rgbaA, u32 rgbaB, u32 cCells)
{
    const u32 kcx = 256;
    TArray<u32> pixels;
    pixels.Resize(kcx * kcx);
    u32 cbCell = kcx / cCells;
    for (u32 y = 0; y < kcx; ++y)
        for (u32 x = 0; x < kcx; ++x)
            pixels[y * kcx + x] = (((x / cbCell) ^ (y / cbCell)) & 1) ? rgbaA : rgbaB;
    return pDevice->CreateTexture({ kcx, kcx, 1 }, pixels.Data());
}

// Free-fly debug camera (docs/06 D6). The real player controller lands at D10.
struct FlyCamera {
    Vec3 pos{ 10.0f, 4.5f, 14.0f };
    f32  radYaw = 0.6f;        // facing scene center from the +X/+Z corner
    f32  radPitch = -0.22f;

    Vec3 Forward() const
    {
        f32 cp = cosf(radPitch);
        return { -sinf(radYaw) * cp, sinf(radPitch), -cosf(radYaw) * cp };
    }

    void Update(InputSystem& input, f32 dt, bool bLook)
    {
        if (bLook) {
            Vec2 d = input.MouseDelta();
            radYaw -= d.x * 0.0032f;
            radPitch = Clamp(radPitch - d.y * 0.0032f, -1.5f, 1.5f);
        }
        Vec3 fwd = Forward();
        Vec3 right = fwd.Cross({ 0, 1, 0 }).Normalized();
        Vec3 move{};
        if (input.IsKeyDown(SDL_SCANCODE_W)) move = move + fwd;
        if (input.IsKeyDown(SDL_SCANCODE_S)) move = move - fwd;
        if (input.IsKeyDown(SDL_SCANCODE_D)) move = move + right;
        if (input.IsKeyDown(SDL_SCANCODE_A)) move = move - right;
        if (input.IsKeyDown(SDL_SCANCODE_SPACE) || input.IsKeyDown(SDL_SCANCODE_E)) move.y += 1;
        if (input.IsKeyDown(SDL_SCANCODE_LCTRL) || input.IsKeyDown(SDL_SCANCODE_Q)) move.y -= 1;
        f32 fSpeed = input.IsKeyDown(SDL_SCANCODE_LSHIFT) ? 18.0f : 6.0f;
        if (move.Length() > 0.01f) pos = pos + move.Normalized() * (fSpeed * dt);
    }
};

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

    // D6 boot: assets + audio come up, shaders cook, the test scene imports
    // through the async AssetDB. GameState/loading screen replace WaitAll at D8.
    AssetDB::Get().Init(RenderSystem::Get().Device());
    Audio::Init();
    ShaderCook::CookAll("Shaders", "Data/Cooked/Shaders");

    PipelineHandle hPipe;
    BufferHandle hCubeVb, hCubeIb;
    TextureHandle hTexCube;
    u32 cCubeIndices = 0;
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

            TArray<MeshVert> verts;
            TArray<u32> indices;
            BuildCubeMesh(verts, indices);
            cCubeIndices = indices.Count();
            hCubeVb = pDevice->CreateBuffer({ EBufferKind::Vertex, verts.Count() * u32(sizeof(MeshVert)), false }, verts.Data());
            hCubeIb = pDevice->CreateBuffer({ EBufferKind::Index, indices.Count() * u32(sizeof(u32)), false }, indices.Data());
            hTexCube = MakeCheckerTexture(pDevice, RGBA(214, 138, 62), RGBA(64, 58, 52), 8);
        } else {
            LOG_ERROR(Render, "cooked shaders missing — mesh path disabled, debug lines only");
        }
    }
    const bool bMeshScene = hPipe.IsValid() && hTexCube.IsValid();

    const MeshAsset* pScene = bMeshScene ? AssetDB::Get().LoadMesh("SourceAssets/Meshes/test_scene.obj") : nullptr;
    AssetDB::Get().WaitAll();
    if (pScene && pScene->State() != EAssetState::Ready) {
        LOG_ERROR(Assets, "test scene failed to import — flying an empty world");
        pScene = nullptr;
    }

    FlyCamera camera;
    bool bLookPrev = false;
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

        // Fly camera: WASD + space/ctrl, shift = fast, hold RMB to look.
        bool bLook = input.IsMouseDown(2);
        if (bLook != bLookPrev) {
            SDL_SetWindowRelativeMouseMode(pWindow, bLook);
            bLookPrev = bLook;
        }
        camera.Update(input, dt, bLook);
        if (input.WasMousePressed(0))
            Audio::Play2D("SourceAssets/Audio/ui_click.wav");

        // D6 scene: imported kitbash world + spinning landmark cube.
        RenderSystem& render = RenderSystem::Get();
        Mat44 matView = Mat44::LookAtRH(camera.pos, camera.pos + camera.Forward(), { 0, 1, 0 });
        Mat44 matProj = Mat44::PerspectiveFovRH(RadFromDeg(70), f32(cxWindow) / f32(cyWindow), 0.1f, 300.0f);
        render.BeginFrame(matView, matProj, cxWindow, cyWindow);
        render.SetFrameEnv(camera.pos,
                           { g_cvFogR.GetFloat(), g_cvFogG.GetFloat(), g_cvFogB.GetFloat() },
                           g_cvFogDensity.GetFloat());
        render.AddAxes({ 0, 0.02f, 0 }, 1.5f);

        Transform xformCube;
        xformCube.pos = { 0, 3.2f, 0 };
        xformCube.rot = Quat::FromAxisAngle({ 0, 1, 0 }, f32(secNow) * 0.9f)
                      * Quat::FromAxisAngle({ 1, 0, 0 }, f32(secNow) * 0.35f);
        xformCube.scale = 0.8f;

        if (pScene) {
            for (u32 i = 0; i < pScene->subMeshes.Count(); ++i) {
                const MeshAsset::SubMesh& sub = pScene->subMeshes[i];
                DrawPacket packet;
                packet.hPipeline = hPipe;
                packet.hVb = pScene->hVb;
                packet.hIb = pScene->hIb;
                packet.iFirstIndex = sub.iFirstIndex;
                packet.cIndices = sub.cIndices;
                packet.ahTextures[0] = (sub.pTexture && sub.pTexture->State() == EAssetState::Ready)
                    ? sub.pTexture->hTexture : AssetDB::Get().Placeholder();
                packet.xformWorld = Mat44{};
                render.AddMesh(packet);
            }
        }
        if (bMeshScene) {
            DrawPacket cube;
            cube.hPipeline = hPipe;
            cube.hVb = hCubeVb;
            cube.hIb = hCubeIb;
            cube.cIndices = cCubeIndices;
            cube.ahTextures[0] = hTexCube;
            cube.xformWorld = Mat44::FromTransform(xformCube);
            render.AddMesh(cube);
        } else {
            render.AddGridXZ(1.0f, 8, RGBA(70, 78, 90));
            render.AddWireBox(Mat44::FromTransform(xformCube), { 0.7f, 0.7f, 0.7f }, RGBA(235, 160, 60));
        }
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
