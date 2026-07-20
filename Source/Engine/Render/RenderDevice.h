#pragma once
#include "Core/CoreTypes.h"
#include "Core/Math/Math.h"
#include "Core/Containers/TSpan.h"

// Renderer abstraction boundary (docs/03 §4). Game/Engine code sees ONLY this
// header — no D3D types anywhere else. Backend lives in Engine/Render/D3D11/.
//
// TODO ROADMAP (Render):
//  - [D4]  D3D11Device: device/swapchain from SDL3 HWND, clear, debug-line pass,
//          render thread + RenderFrame double buffer
//  - [D5]  mesh vb/ib, ShaderInterop.h, slangc-compiled standard.slang, lit+fog
//  - [D6]  texture upload (stb_image), frustum cull into DrawPackets
//  - [D17] UI overlay pass (scissored quads, font atlas)
//  - [D24] sun shadow map (only if all green — first on the cut list)

struct BufferHandle   { u32 v = 0; bool IsValid() const { return v != 0; } };
struct TextureHandle  { u32 v = 0; bool IsValid() const { return v != 0; } };
struct ShaderHandle   { u32 v = 0; bool IsValid() const { return v != 0; } };
struct PipelineHandle { u32 v = 0; bool IsValid() const { return v != 0; } };

enum class EBufferKind : u8 { Vertex, Index, Constant };
struct BufferDesc  { EBufferKind eKind; u32 cb; bool bDynamic; };
struct TextureDesc { u32 cx, cy, cMips; /* TODO(D6): format enum */ };
struct ShaderBlob  { TSpan<const u8> dxbc; };
struct PipelineDesc {
    ShaderHandle hVs, hPs;
    // TODO(D5): vertex layout, blend/depth/raster state enums
};

struct DrawPacket {
    PipelineHandle hPipeline;
    BufferHandle   hVb, hIb;
    u32            cIndices = 0;
    TextureHandle  ahTextures[4];
    Mat44          xformWorld;
    u32            obCbData = 0;      // byte offset into the frame's cbuffer arena
};

struct DebugLineVert {
    Vec3 pos;
    u32  rgba;     // R lowest byte (matches DXGI_FORMAT_R8G8B8A8_UNORM memory order)
};

inline constexpr u32 RGBA(u8 r, u8 g, u8 b, u8 a = 255)
{
    return u32(r) | (u32(g) << 8) | (u32(b) << 16) | (u32(a) << 24);
}

// Built on the sim thread, consumed by the render thread. POD + spans into
// the owning frame slot — nothing here allocates.
struct RenderFrame {
    Mat44 matView;
    Mat44 matProj;
    u32   cxViewport = 0;     // current window client size; device resizes when it differs
    u32   cyViewport = 0;
    // TODO(D5): light list, fog params (from r_fog* cvars)
    TSpan<const DrawPacket> packets;
    TSpan<const DebugLineVert> debugLines;
};

// Backend contract. Submit executes + presents one frame and is called ONLY
// from the render thread; Create* are called from the render thread too until
// the asset-upload queue lands (D6).
struct IRenderDevice {
    virtual ~IRenderDevice() = default;
    virtual BufferHandle   CreateBuffer(const BufferDesc& desc, const void* pData) = 0;
    virtual TextureHandle  CreateTexture(const TextureDesc& desc, const void* pTexels) = 0;
    virtual ShaderHandle   CreateShader(const ShaderBlob& vs, const ShaderBlob& ps) = 0;
    virtual PipelineHandle CreatePipeline(const PipelineDesc& desc) = 0;
    virtual void Submit(const RenderFrame& frame) = 0;

    static IRenderDevice* CreateD3D11(void* hwnd, u32 cx, u32 cy);
    static void Destroy(IRenderDevice* pDevice);
};
