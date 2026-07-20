#pragma once
#include "Core/CoreTypes.h"
#include "Core/Math/Math.h"
#include "Core/Containers/TArray.h"
#include "Core/Platform/Threading.h"
#include "Engine/Render/RenderDevice.h"

// Sim-facing renderer front end (docs/03 §0/§4). Owns the render thread and a
// 2-deep frame pipeline: sim builds slot A while the render thread executes
// slot B. Present with vsync throttles the sim naturally.
//
//   sim:    BeginFrame(view,proj,size) -> AddLine/AddWireBox/... -> EndFrame()
//   render: acquire slot -> device->Submit(frame) -> release slot
//
// TODO ROADMAP (RenderSystem):
//  - [D4]  debug-line pass + clear + resize + vsync cvar            (done)
//  - [D5]  mesh DrawPackets (vb/ib/pipeline/cbuffer arena) + slang shaders
//  - [D6]  frustum cull -> packets from world actors; r_stats overlay counters
//  - [D17] UI overlay pass packets (scissored quads, font atlas)
//  - [ ]   GPU upload queue so asset thread can create resources safely

class RenderSystem {
public:
    static RenderSystem& Get();

    bool Init(void* hwnd, u32 cx, u32 cy);
    void Shutdown();

    // Resource creation passthrough. ID3D11Device is free-threaded, so scene
    // setup on the sim thread is safe; per-frame creation belongs to the
    // upload queue (TODO D6).
    IRenderDevice* Device() { return m_pDevice; }

    // -- sim thread only --
    void BeginFrame(const Mat44& matView, const Mat44& matProj, u32 cxViewport, u32 cyViewport);
    void SetFrameEnv(Vec3 camPos, Vec3 fogColor, f32 fogDensity);
    void SetFade(f32 fadeAlpha);
    void AddMesh(const DrawPacket& packet);
    void AddLine(Vec3 a, Vec3 b, u32 rgba);
    void AddWireBox(const Mat44& xform, Vec3 halfExtents, u32 rgba);
    void AddAxes(Vec3 origin, f32 fLength);
    void AddGridXZ(f32 fCellSize, i32 cCellsPerSide, u32 rgba);
    void EndFrame();

private:
    static void RenderThreadMain(void* pCtx);

    struct FrameSlot {
        Mat44 matView, matProj;
        u32   cx = 0, cy = 0;
        Vec3  camPos;
        Vec3  fogColor{ 0.09f, 0.105f, 0.13f };
        f32   fogDensity = 0;
        f32   fadeAlpha = 0;
        TArray<DrawPacket> packets;
        TArray<DebugLineVert> lineVerts;
    };

    IRenderDevice* m_pDevice = nullptr;
    Thread     m_thread;
    Semaphore  m_semFree{ 2, 2 };     // slots available to the sim
    Semaphore  m_semReady{ 0, 2 };    // slots queued for the render thread
    FrameSlot  m_aSlots[2];
    u32        m_iWrite = 0;
    u32        m_iRead = 0;
    bool       m_bBuilding = false;
    bool       m_bQuit = false;
    bool       m_bRunning = false;
};
