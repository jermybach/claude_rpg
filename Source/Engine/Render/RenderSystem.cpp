#include "Engine/Render/RenderSystem.h"
#include "Core/Debug/Assert.h"
#include "Core/Debug/Log.h"

RenderSystem& RenderSystem::Get()
{
    static RenderSystem s_system;
    return s_system;
}

bool RenderSystem::Init(void* hwnd, u32 cx, u32 cy)
{
    FATAL_ASSERT(!m_bRunning, "RenderSystem::Init called twice");
    m_pDevice = IRenderDevice::CreateD3D11(hwnd, cx, cy);
    if (!m_pDevice) return false;

    m_bQuit = false;
    if (!m_thread.Start(&RenderThreadMain, this, "RenderThread")) {
        IRenderDevice::Destroy(m_pDevice);
        m_pDevice = nullptr;
        return false;
    }
    m_bRunning = true;
    LOG_INFO(Render, "render system up (%ux%u)", cx, cy);
    return true;
}

void RenderSystem::Shutdown()
{
    if (!m_bRunning) return;
    m_bQuit = true;
    m_semReady.Release();      // wake the render thread; it checks m_bQuit first
    m_thread.Join();
    IRenderDevice::Destroy(m_pDevice);
    m_pDevice = nullptr;
    m_bRunning = false;
    LOG_INFO(Render, "render system down");
}

void RenderSystem::BeginFrame(const Mat44& matView, const Mat44& matProj, u32 cxViewport, u32 cyViewport)
{
    FATAL_ASSERT(m_bRunning && !m_bBuilding, "BeginFrame outside Init/EndFrame pairing");
    m_semFree.Acquire();
    m_bBuilding = true;
    FrameSlot& slot = m_aSlots[m_iWrite];
    slot.matView = matView;
    slot.matProj = matProj;
    slot.cx = cxViewport;
    slot.cy = cyViewport;
    slot.lineVerts.Clear();    // keeps capacity — no per-frame allocs at steady state
    slot.packets.Clear();
    slot.fadeAlpha = 0;
}

void RenderSystem::SetFrameEnv(Vec3 camPos, Vec3 fogColor, f32 fogDensity)
{
    DEV_ASSERT(m_bBuilding, "SetFrameEnv outside BeginFrame/EndFrame");
    FrameSlot& slot = m_aSlots[m_iWrite];
    slot.camPos = camPos;
    slot.fogColor = fogColor;
    slot.fogDensity = fogDensity;
}

void RenderSystem::AddMesh(const DrawPacket& packet)
{
    DEV_ASSERT(m_bBuilding, "AddMesh outside BeginFrame/EndFrame");
    m_aSlots[m_iWrite].packets.Add(packet);
}

void RenderSystem::SetFade(f32 fadeAlpha)
{
    DEV_ASSERT(m_bBuilding, "SetFade outside BeginFrame/EndFrame");
    m_aSlots[m_iWrite].fadeAlpha = Clamp(fadeAlpha, 0.0f, 1.0f);
}

void RenderSystem::AddLine(Vec3 a, Vec3 b, u32 rgba)
{
    DEV_ASSERT(m_bBuilding, "AddLine outside BeginFrame/EndFrame");
    TArray<DebugLineVert>& v = m_aSlots[m_iWrite].lineVerts;
    v.Add({ a, rgba });
    v.Add({ b, rgba });
}

void RenderSystem::AddWireBox(const Mat44& xform, Vec3 h, u32 rgba)
{
    Vec3 c[8];
    for (u32 i = 0; i < 8; ++i) {
        Vec3 local{ (i & 1) ? h.x : -h.x, (i & 2) ? h.y : -h.y, (i & 4) ? h.z : -h.z };
        c[i] = TransformPoint(xform, local);
    }
    static const u8 aEdges[12][2] = {
        { 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 },     // x edges
        { 0, 2 }, { 1, 3 }, { 4, 6 }, { 5, 7 },     // y edges
        { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 },     // z edges
    };
    for (u32 i = 0; i < 12; ++i)
        AddLine(c[aEdges[i][0]], c[aEdges[i][1]], rgba);
}

void RenderSystem::AddAxes(Vec3 o, f32 f)
{
    AddLine(o, o + Vec3{ f, 0, 0 }, RGBA(230, 60, 60));
    AddLine(o, o + Vec3{ 0, f, 0 }, RGBA(60, 230, 60));
    AddLine(o, o + Vec3{ 0, 0, f }, RGBA(60, 120, 230));
}

void RenderSystem::AddGridXZ(f32 fCell, i32 cSide, u32 rgba)
{
    f32 fExtent = fCell * f32(cSide);
    for (i32 i = -cSide; i <= cSide; ++i) {
        f32 f = fCell * f32(i);
        AddLine({ f, 0, -fExtent }, { f, 0, fExtent }, rgba);
        AddLine({ -fExtent, 0, f }, { fExtent, 0, f }, rgba);
    }
}

void RenderSystem::EndFrame()
{
    FATAL_ASSERT(m_bBuilding, "EndFrame without BeginFrame");
    m_bBuilding = false;
    m_iWrite ^= 1;
    m_semReady.Release();
}

void RenderSystem::RenderThreadMain(void* pCtx)
{
    RenderSystem& self = *static_cast<RenderSystem*>(pCtx);
    for (;;) {
        self.m_semReady.Acquire();
        if (self.m_bQuit) break;

        FrameSlot& slot = self.m_aSlots[self.m_iRead];
        RenderFrame frame;
        frame.matView = slot.matView;
        frame.matProj = slot.matProj;
        frame.cxViewport = slot.cx;
        frame.cyViewport = slot.cy;
        frame.camPos = slot.camPos;
        frame.fogColor = slot.fogColor;
        frame.fogDensity = slot.fogDensity;
        frame.fadeAlpha = slot.fadeAlpha;
        frame.packets = TSpan<const DrawPacket>(slot.packets.Data(), slot.packets.Count());
        frame.debugLines = TSpan<const DebugLineVert>(slot.lineVerts.Data(), slot.lineVerts.Count());
        self.m_pDevice->Submit(frame);

        self.m_iRead ^= 1;
        self.m_semFree.Release();
    }
}
