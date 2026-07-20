#include "Engine/Render/RenderDevice.h"
#include "Engine/Render/ShaderInterop.h"
#include "Engine/Console/Console.h"
#include "Core/Containers/TArray.h"
#include "Core/Debug/Assert.h"
#include "Core/Debug/Log.h"
#include "Core/Memory/Memory.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <d3d11.h>
#include <dxgi1_2.h>
#include <d3dcompiler.h>
#include <cstring>

// The ONLY translation unit that includes D3D headers (docs/04 rule 3).
// Debug layer intentionally unused (user decision 2026-07-19) — validation
// happens via smoke tests; do not add D3D11_CREATE_DEVICE_DEBUG back.
//
// TODO ROADMAP (D3D11Device):
//  - [D4]  swapchain/clear/debug-lines/present/resize                 (done)
//  - [D5]  buffers/shaders/textures/pipelines + mesh pass             (done)
//  - [D6]  state-sorted opaque pass, texture formats/mips (dds), samplers table
//  - [ ]   debug-line shader moves from embedded HLSL to cooked .slang DXBC
//  - [ ]   handle generations + destroy paths (slice leaks-by-design are
//          engine-lifetime resources only)
//  - [ ]   fullscreen borderless toggle (r_fullscreen)

CONVAR_INT(g_cvVsync, "r_vsync", 1, kConFlagArchive, "Present sync interval (0 = uncapped)");

static const char* kszLineShader = R"(
cbuffer FrameCB : register(b0) { row_major float4x4 g_viewProj; }
struct VSIn  { float3 pos : POSITION; float4 color : COLOR0; };
struct VSOut { float4 pos : SV_Position; float4 color : COLOR0; };
VSOut VSMain(VSIn i) { VSOut o; o.pos = mul(float4(i.pos, 1), g_viewProj); o.color = i.color; return o; }
float4 PSMain(VSOut i) : SV_Target { return i.color; }
)";

// Fullscreen fade overlay: SV_VertexID triangle, no vertex buffer, alpha in c0.
static const char* kszFadeShader = R"(
cbuffer FadeCB : register(b0) { float4 g_fade; }
float4 VSMain(uint id : SV_VertexID) : SV_Position {
    float2 uv = float2((id << 1) & 2, id & 2);
    return float4(uv * float2(2, -2) + float2(-1, 1), 0, 1);
}
float4 PSMain() : SV_Target { return float4(0, 0, 0, g_fade.x); }
)";

template <typename T>
static void SafeRelease(T*& p)
{
    if (p) { p->Release(); p = nullptr; }
}

namespace {

class D3D11Device final : public IRenderDevice {
public:
    bool Init(HWND hwnd, u32 cx, u32 cy);
    ~D3D11Device() override;

    BufferHandle   CreateBuffer(const BufferDesc& desc, const void* pData) override;
    TextureHandle  CreateTexture(const TextureDesc& desc, const void* pTexels) override;
    ShaderHandle   CreateShader(const ShaderBlob& vs, const ShaderBlob& ps) override;
    PipelineHandle CreatePipeline(const PipelineDesc& desc) override;
    void Submit(const RenderFrame& frame) override;

private:
    bool CreateBackbufferViews();
    void ReleaseBackbufferViews();
    bool CreateCommonState();
    void UpdateFrameConstants(const RenderFrame& frame);
    void DrawPackets(const RenderFrame& frame);
    void DrawLines(const RenderFrame& frame);

    ID3D11Device*           m_pDevice = nullptr;
    ID3D11DeviceContext*    m_pCtx = nullptr;
    IDXGISwapChain1*        m_pSwapChain = nullptr;
    ID3D11RenderTargetView* m_pRtv = nullptr;
    ID3D11Texture2D*        m_pDepthTex = nullptr;
    ID3D11DepthStencilView* m_pDsv = nullptr;

    ID3D11VertexShader*      m_pLineVs = nullptr;
    ID3D11PixelShader*       m_pLinePs = nullptr;
    ID3D11InputLayout*       m_pLineLayout = nullptr;
    ID3D11Buffer*            m_pLineVb = nullptr;
    ID3D11Buffer*            m_pFrameCb = nullptr;
    ID3D11Buffer*            m_pObjectCb = nullptr;
    ID3D11RasterizerState*   m_pRaster = nullptr;
    ID3D11DepthStencilState* m_pDepthState = nullptr;
    ID3D11SamplerState*      m_pSampler = nullptr;
    ID3D11VertexShader*      m_pFadeVs = nullptr;
    ID3D11PixelShader*       m_pFadePs = nullptr;
    ID3D11Buffer*            m_pFadeCb = nullptr;
    ID3D11BlendState*        m_pAlphaBlend = nullptr;
    ID3D11DepthStencilState* m_pNoDepth = nullptr;
    u32 m_cLineVbCapacity = 0;

    // Handle slot arrays: handle = index + 1. Engine-lifetime resources in the
    // slice; per-asset destroy paths land with the AssetDB refcounts (D6).
    struct ShaderPair {
        ID3D11VertexShader* pVs = nullptr;
        ID3D11PixelShader*  pPs = nullptr;
        TArray<u8> vsBytecode;      // kept for input-layout creation
    };
    struct PipelineRec {
        u32 iShader = 0;
        ID3D11InputLayout* pLayout = nullptr;
    };
    TArray<ID3D11Buffer*> m_buffers;
    TArray<ShaderPair>    m_shaders;
    TArray<PipelineRec>   m_pipelines;
    TArray<ID3D11ShaderResourceView*> m_textures;

    u32 m_cx = 0, m_cy = 0;
};

bool D3D11Device::Init(HWND hwnd, u32 cx, u32 cy)
{
    m_cx = cx; m_cy = cy;

    D3D_FEATURE_LEVEL aLevels[] = { D3D_FEATURE_LEVEL_11_0 };
    HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
                                   aLevels, 1, D3D11_SDK_VERSION, &m_pDevice, nullptr, &m_pCtx);
    if (FAILED(hr)) { LOG_ERROR(Render, "D3D11CreateDevice failed: 0x%08X", u32(hr)); return false; }

    IDXGIDevice* pDxgiDevice = nullptr;
    IDXGIAdapter* pAdapter = nullptr;
    IDXGIFactory2* pFactory = nullptr;
    m_pDevice->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void**>(&pDxgiDevice));
    pDxgiDevice->GetAdapter(&pAdapter);
    pAdapter->GetParent(__uuidof(IDXGIFactory2), reinterpret_cast<void**>(&pFactory));

    DXGI_SWAP_CHAIN_DESC1 scd = {};
    scd.Width = cx;
    scd.Height = cy;
    scd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    scd.SampleDesc.Count = 1;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.BufferCount = 2;
    scd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    hr = pFactory->CreateSwapChainForHwnd(m_pDevice, hwnd, &scd, nullptr, nullptr, &m_pSwapChain);
    pFactory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);   // fullscreen is ours later
    SafeRelease(pFactory);
    SafeRelease(pAdapter);
    SafeRelease(pDxgiDevice);
    if (FAILED(hr)) { LOG_ERROR(Render, "CreateSwapChainForHwnd failed: 0x%08X", u32(hr)); return false; }

    return CreateBackbufferViews() && CreateCommonState();
}

D3D11Device::~D3D11Device()
{
    if (m_pCtx) m_pCtx->ClearState();
    SafeRelease(m_pNoDepth);
    SafeRelease(m_pAlphaBlend);
    SafeRelease(m_pFadeCb);
    SafeRelease(m_pFadePs);
    SafeRelease(m_pFadeVs);
    for (u32 i = 0; i < m_buffers.Count(); ++i) SafeRelease(m_buffers[i]);
    for (u32 i = 0; i < m_textures.Count(); ++i) SafeRelease(m_textures[i]);
    for (u32 i = 0; i < m_pipelines.Count(); ++i) SafeRelease(m_pipelines[i].pLayout);
    for (u32 i = 0; i < m_shaders.Count(); ++i) {
        SafeRelease(m_shaders[i].pVs);
        SafeRelease(m_shaders[i].pPs);
    }
    SafeRelease(m_pSampler);
    SafeRelease(m_pDepthState);
    SafeRelease(m_pRaster);
    SafeRelease(m_pObjectCb);
    SafeRelease(m_pFrameCb);
    SafeRelease(m_pLineVb);
    SafeRelease(m_pLineLayout);
    SafeRelease(m_pLinePs);
    SafeRelease(m_pLineVs);
    ReleaseBackbufferViews();
    SafeRelease(m_pSwapChain);
    SafeRelease(m_pCtx);
    SafeRelease(m_pDevice);
}

bool D3D11Device::CreateBackbufferViews()
{
    ID3D11Texture2D* pBackbuffer = nullptr;
    HRESULT hr = m_pSwapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&pBackbuffer));
    if (FAILED(hr)) return false;
    hr = m_pDevice->CreateRenderTargetView(pBackbuffer, nullptr, &m_pRtv);
    SafeRelease(pBackbuffer);
    if (FAILED(hr)) return false;

    D3D11_TEXTURE2D_DESC dd = {};
    dd.Width = m_cx;
    dd.Height = m_cy;
    dd.MipLevels = 1;
    dd.ArraySize = 1;
    dd.Format = DXGI_FORMAT_D32_FLOAT;
    dd.SampleDesc.Count = 1;
    dd.Usage = D3D11_USAGE_DEFAULT;
    dd.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    if (FAILED(m_pDevice->CreateTexture2D(&dd, nullptr, &m_pDepthTex))) return false;
    if (FAILED(m_pDevice->CreateDepthStencilView(m_pDepthTex, nullptr, &m_pDsv))) return false;
    return true;
}

void D3D11Device::ReleaseBackbufferViews()
{
    SafeRelease(m_pDsv);
    SafeRelease(m_pDepthTex);
    SafeRelease(m_pRtv);
}

bool D3D11Device::CreateCommonState()
{
    ID3DBlob* pVsBlob = nullptr;
    ID3DBlob* pPsBlob = nullptr;
    ID3DBlob* pError = nullptr;

    // Built-in debug-line shader stays embedded HLSL — bring-up tool, not content.
    HRESULT hr = D3DCompile(kszLineShader, strlen(kszLineShader), "debug_lines", nullptr, nullptr,
                            "VSMain", "vs_5_0", 0, 0, &pVsBlob, &pError);
    if (FAILED(hr)) {
        LOG_ERROR(Render, "line VS compile: %s", pError ? static_cast<const char*>(pError->GetBufferPointer()) : "?");
        SafeRelease(pError);
        return false;
    }
    SafeRelease(pError);
    hr = D3DCompile(kszLineShader, strlen(kszLineShader), "debug_lines", nullptr, nullptr,
                    "PSMain", "ps_5_0", 0, 0, &pPsBlob, &pError);
    if (FAILED(hr)) {
        LOG_ERROR(Render, "line PS compile: %s", pError ? static_cast<const char*>(pError->GetBufferPointer()) : "?");
        SafeRelease(pError);
        SafeRelease(pVsBlob);
        return false;
    }
    SafeRelease(pError);

    m_pDevice->CreateVertexShader(pVsBlob->GetBufferPointer(), pVsBlob->GetBufferSize(), nullptr, &m_pLineVs);
    m_pDevice->CreatePixelShader(pPsBlob->GetBufferPointer(), pPsBlob->GetBufferSize(), nullptr, &m_pLinePs);

    D3D11_INPUT_ELEMENT_DESC aLineLayout[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "COLOR",    0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
    };
    m_pDevice->CreateInputLayout(aLineLayout, 2, pVsBlob->GetBufferPointer(), pVsBlob->GetBufferSize(), &m_pLineLayout);
    SafeRelease(pPsBlob);
    SafeRelease(pVsBlob);

    D3D11_BUFFER_DESC cbd = {};
    cbd.ByteWidth = sizeof(FrameConstants);
    cbd.Usage = D3D11_USAGE_DYNAMIC;
    cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    m_pDevice->CreateBuffer(&cbd, nullptr, &m_pFrameCb);
    cbd.ByteWidth = sizeof(ObjectConstants);
    m_pDevice->CreateBuffer(&cbd, nullptr, &m_pObjectCb);

    D3D11_RASTERIZER_DESC rd = {};
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_NONE;    // TODO(D6): cull-back once mesh winding is enforced by import
    rd.DepthClipEnable = TRUE;
    rd.AntialiasedLineEnable = TRUE;
    m_pDevice->CreateRasterizerState(&rd, &m_pRaster);

    D3D11_DEPTH_STENCIL_DESC dsd = {};
    dsd.DepthEnable = TRUE;
    dsd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    dsd.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
    m_pDevice->CreateDepthStencilState(&dsd, &m_pDepthState);

    D3D11_SAMPLER_DESC sd = {};
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
    sd.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;
    sd.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
    sd.MaxLOD = D3D11_FLOAT32_MAX;
    m_pDevice->CreateSamplerState(&sd, &m_pSampler);

    // Fade overlay pipeline (fullscreen triangle, alpha blend, depth off).
    hr = D3DCompile(kszFadeShader, strlen(kszFadeShader), "fade", nullptr, nullptr,
                    "VSMain", "vs_5_0", 0, 0, &pVsBlob, &pError);
    if (SUCCEEDED(hr))
        m_pDevice->CreateVertexShader(pVsBlob->GetBufferPointer(), pVsBlob->GetBufferSize(), nullptr, &m_pFadeVs);
    SafeRelease(pError);
    SafeRelease(pVsBlob);
    hr = D3DCompile(kszFadeShader, strlen(kszFadeShader), "fade", nullptr, nullptr,
                    "PSMain", "ps_5_0", 0, 0, &pPsBlob, &pError);
    if (SUCCEEDED(hr))
        m_pDevice->CreatePixelShader(pPsBlob->GetBufferPointer(), pPsBlob->GetBufferSize(), nullptr, &m_pFadePs);
    SafeRelease(pError);
    SafeRelease(pPsBlob);

    cbd.ByteWidth = 16;
    m_pDevice->CreateBuffer(&cbd, nullptr, &m_pFadeCb);

    D3D11_BLEND_DESC bld = {};
    bld.RenderTarget[0].BlendEnable = TRUE;
    bld.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
    bld.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    bld.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    bld.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    bld.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO;
    bld.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    bld.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    m_pDevice->CreateBlendState(&bld, &m_pAlphaBlend);

    dsd.DepthEnable = FALSE;
    dsd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    m_pDevice->CreateDepthStencilState(&dsd, &m_pNoDepth);

    return m_pLineVs && m_pLinePs && m_pLineLayout && m_pFrameCb && m_pObjectCb
        && m_pRaster && m_pDepthState && m_pSampler
        && m_pFadeVs && m_pFadePs && m_pFadeCb && m_pAlphaBlend && m_pNoDepth;
}

// ---- resource creation (ID3D11Device methods are free-threaded; the sim
// thread creates during scene setup, before any packet references a handle) ---

BufferHandle D3D11Device::CreateBuffer(const BufferDesc& desc, const void* pData)
{
    D3D11_BUFFER_DESC bd = {};
    bd.ByteWidth = desc.cb;
    bd.Usage = desc.bDynamic ? D3D11_USAGE_DYNAMIC : D3D11_USAGE_IMMUTABLE;
    bd.CPUAccessFlags = desc.bDynamic ? D3D11_CPU_ACCESS_WRITE : 0;
    switch (desc.eKind) {
        case EBufferKind::Vertex:   bd.BindFlags = D3D11_BIND_VERTEX_BUFFER; break;
        case EBufferKind::Index:    bd.BindFlags = D3D11_BIND_INDEX_BUFFER; break;
        case EBufferKind::Constant: bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER; break;
    }
    FATAL_ASSERT(pData || desc.bDynamic, "immutable buffer requires initial data");

    D3D11_SUBRESOURCE_DATA init = { pData, 0, 0 };
    ID3D11Buffer* pBuffer = nullptr;
    if (FAILED(m_pDevice->CreateBuffer(&bd, pData ? &init : nullptr, &pBuffer))) {
        LOG_ERROR(Render, "CreateBuffer failed (%u bytes)", desc.cb);
        return {};
    }
    m_buffers.Add(pBuffer);
    return { m_buffers.Count() };
}

TextureHandle D3D11Device::CreateTexture(const TextureDesc& desc, const void* pTexels)
{
    D3D11_TEXTURE2D_DESC td = {};
    td.Width = desc.cx;
    td.Height = desc.cy;
    td.MipLevels = 1;                 // TODO(D6): mip chain from import
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_IMMUTABLE;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    D3D11_SUBRESOURCE_DATA init = { pTexels, desc.cx * 4, 0 };
    ID3D11Texture2D* pTex = nullptr;
    if (FAILED(m_pDevice->CreateTexture2D(&td, &init, &pTex))) {
        LOG_ERROR(Render, "CreateTexture failed (%ux%u)", desc.cx, desc.cy);
        return {};
    }
    ID3D11ShaderResourceView* pSrv = nullptr;
    HRESULT hr = m_pDevice->CreateShaderResourceView(pTex, nullptr, &pSrv);
    SafeRelease(pTex);                // view keeps the texture alive
    if (FAILED(hr)) return {};
    m_textures.Add(pSrv);
    return { m_textures.Count() };
}

ShaderHandle D3D11Device::CreateShader(const ShaderBlob& vs, const ShaderBlob& ps)
{
    ShaderPair pair;
    if (FAILED(m_pDevice->CreateVertexShader(vs.dxbc.begin(), vs.dxbc.Count(), nullptr, &pair.pVs)) ||
        FAILED(m_pDevice->CreatePixelShader(ps.dxbc.begin(), ps.dxbc.Count(), nullptr, &pair.pPs))) {
        LOG_ERROR(Render, "CreateShader failed (vs %u bytes, ps %u bytes)", vs.dxbc.Count(), ps.dxbc.Count());
        SafeRelease(pair.pVs);
        SafeRelease(pair.pPs);
        return {};
    }
    pair.vsBytecode.Resize(vs.dxbc.Count());
    memcpy(pair.vsBytecode.Data(), vs.dxbc.begin(), vs.dxbc.Count());
    m_shaders.Add(static_cast<ShaderPair&&>(pair));
    return { m_shaders.Count() };
}

PipelineHandle D3D11Device::CreatePipeline(const PipelineDesc& desc)
{
    if (!desc.hShader.IsValid() || desc.hShader.v > m_shaders.Count()) return {};
    ShaderPair& shader = m_shaders[desc.hShader.v - 1];

    static const D3D11_INPUT_ELEMENT_DESC aMesh[] = {
        { "POSITION",  0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0,  D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "NORMAL",    0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD",  0, DXGI_FORMAT_R32G32_FLOAT,    0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0 },
    };
    static const D3D11_INPUT_ELEMENT_DESC aLine[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0,  D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "COLOR",    0, DXGI_FORMAT_R8G8B8A8_UNORM,  0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
    };
    const D3D11_INPUT_ELEMENT_DESC* pElems = desc.eLayout == EVertexLayout::Mesh ? aMesh : aLine;
    u32 cElems = desc.eLayout == EVertexLayout::Mesh ? 3 : 2;

    PipelineRec rec;
    rec.iShader = desc.hShader.v - 1;
    if (FAILED(m_pDevice->CreateInputLayout(pElems, cElems, shader.vsBytecode.Data(),
                                            shader.vsBytecode.Count(), &rec.pLayout))) {
        LOG_ERROR(Render, "CreateInputLayout failed (layout %u)", u32(desc.eLayout));
        return {};
    }
    m_pipelines.Add(rec);
    return { m_pipelines.Count() };
}

// ---- frame execution (render thread) ---------------------------------------

void D3D11Device::UpdateFrameConstants(const RenderFrame& frame)
{
    FrameConstants fc;
    fc.matViewProj = frame.matView * frame.matProj;
    fc.camPos = { frame.camPos.x, frame.camPos.y, frame.camPos.z, 1 };
    fc.fogColorDensity = { frame.fogColor.x, frame.fogColor.y, frame.fogColor.z, frame.fogDensity };
    fc.lightDir = { frame.lightDir.x, frame.lightDir.y, frame.lightDir.z, 0 };
    fc.lightColor = { frame.lightColor.x, frame.lightColor.y, frame.lightColor.z, 0 };
    fc.ambient = { frame.ambient.x, frame.ambient.y, frame.ambient.z, 0 };

    D3D11_MAPPED_SUBRESOURCE map;
    if (SUCCEEDED(m_pCtx->Map(m_pFrameCb, 0, D3D11_MAP_WRITE_DISCARD, 0, &map))) {
        memcpy(map.pData, &fc, sizeof(fc));
        m_pCtx->Unmap(m_pFrameCb, 0);
    }
}

void D3D11Device::DrawPackets(const RenderFrame& frame)
{
    if (frame.packets.IsEmpty()) return;

    m_pCtx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_pCtx->RSSetState(m_pRaster);
    m_pCtx->OMSetDepthStencilState(m_pDepthState, 0);
    m_pCtx->VSSetConstantBuffers(0, 1, &m_pFrameCb);
    m_pCtx->PSSetConstantBuffers(0, 1, &m_pFrameCb);
    m_pCtx->VSSetConstantBuffers(1, 1, &m_pObjectCb);
    m_pCtx->PSSetSamplers(0, 1, &m_pSampler);

    for (u32 i = 0; i < frame.packets.Count(); ++i) {
        const DrawPacket& packet = frame.packets[i];
        if (!packet.hPipeline.IsValid() || packet.hPipeline.v > m_pipelines.Count()) continue;
        PipelineRec& pipe = m_pipelines[packet.hPipeline.v - 1];
        ShaderPair& shader = m_shaders[pipe.iShader];

        D3D11_MAPPED_SUBRESOURCE map;
        if (SUCCEEDED(m_pCtx->Map(m_pObjectCb, 0, D3D11_MAP_WRITE_DISCARD, 0, &map))) {
            ObjectConstants oc;
            oc.matWorld = packet.xformWorld;
            memcpy(map.pData, &oc, sizeof(oc));
            m_pCtx->Unmap(m_pObjectCb, 0);
        }

        m_pCtx->IASetInputLayout(pipe.pLayout);
        m_pCtx->VSSetShader(shader.pVs, nullptr, 0);
        m_pCtx->PSSetShader(shader.pPs, nullptr, 0);

        UINT stride = sizeof(MeshVert), offset = 0;
        ID3D11Buffer* pVb = m_buffers[packet.hVb.v - 1];
        m_pCtx->IASetVertexBuffers(0, 1, &pVb, &stride, &offset);
        m_pCtx->IASetIndexBuffer(m_buffers[packet.hIb.v - 1], DXGI_FORMAT_R32_UINT, 0);

        ID3D11ShaderResourceView* pSrv = packet.ahTextures[0].IsValid()
            ? m_textures[packet.ahTextures[0].v - 1] : nullptr;
        m_pCtx->PSSetShaderResources(0, 1, &pSrv);

        m_pCtx->DrawIndexed(packet.cIndices, packet.iFirstIndex, 0);
    }
}

void D3D11Device::DrawLines(const RenderFrame& frame)
{
    u32 cVerts = frame.debugLines.Count();
    if (cVerts == 0) return;

    if (cVerts > m_cLineVbCapacity) {
        SafeRelease(m_pLineVb);
        m_cLineVbCapacity = Max(cVerts, Max(m_cLineVbCapacity * 2, 65536u));
        D3D11_BUFFER_DESC bd = {};
        bd.ByteWidth = m_cLineVbCapacity * sizeof(DebugLineVert);
        bd.Usage = D3D11_USAGE_DYNAMIC;
        bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        if (FAILED(m_pDevice->CreateBuffer(&bd, nullptr, &m_pLineVb))) return;
    }

    D3D11_MAPPED_SUBRESOURCE map;
    if (FAILED(m_pCtx->Map(m_pLineVb, 0, D3D11_MAP_WRITE_DISCARD, 0, &map))) return;
    memcpy(map.pData, frame.debugLines.begin(), cVerts * sizeof(DebugLineVert));
    m_pCtx->Unmap(m_pLineVb, 0);

    UINT stride = sizeof(DebugLineVert), offset = 0;
    m_pCtx->IASetInputLayout(m_pLineLayout);
    m_pCtx->IASetVertexBuffers(0, 1, &m_pLineVb, &stride, &offset);
    m_pCtx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
    m_pCtx->VSSetShader(m_pLineVs, nullptr, 0);
    m_pCtx->VSSetConstantBuffers(0, 1, &m_pFrameCb);   // line VS reads the leading viewProj
    m_pCtx->PSSetShader(m_pLinePs, nullptr, 0);
    m_pCtx->RSSetState(m_pRaster);
    m_pCtx->OMSetDepthStencilState(m_pDepthState, 0);
    m_pCtx->Draw(cVerts, 0);
}

void D3D11Device::Submit(const RenderFrame& frame)
{
    if (frame.cxViewport && frame.cyViewport && (frame.cxViewport != m_cx || frame.cyViewport != m_cy)) {
        m_cx = frame.cxViewport;
        m_cy = frame.cyViewport;
        m_pCtx->OMSetRenderTargets(0, nullptr, nullptr);
        ReleaseBackbufferViews();
        HRESULT hr = m_pSwapChain->ResizeBuffers(0, m_cx, m_cy, DXGI_FORMAT_UNKNOWN, 0);
        if (FAILED(hr) || !CreateBackbufferViews()) {
            LOG_ERROR(Render, "swapchain resize to %ux%u failed", m_cx, m_cy);
            return;
        }
    }

    UpdateFrameConstants(frame);

    const f32 aClear[4] = { frame.fogColor.x, frame.fogColor.y, frame.fogColor.z, 1.0f };
    m_pCtx->OMSetRenderTargets(1, &m_pRtv, m_pDsv);
    m_pCtx->ClearRenderTargetView(m_pRtv, aClear);
    m_pCtx->ClearDepthStencilView(m_pDsv, D3D11_CLEAR_DEPTH, 1.0f, 0);

    D3D11_VIEWPORT vp = { 0, 0, f32(m_cx), f32(m_cy), 0, 1 };
    m_pCtx->RSSetViewports(1, &vp);

    DrawPackets(frame);
    DrawLines(frame);

    if (frame.fadeAlpha > 0.001f) {
        D3D11_MAPPED_SUBRESOURCE map;
        if (SUCCEEDED(m_pCtx->Map(m_pFadeCb, 0, D3D11_MAP_WRITE_DISCARD, 0, &map))) {
            f32 aFade[4] = { frame.fadeAlpha, 0, 0, 0 };
            memcpy(map.pData, aFade, sizeof(aFade));
            m_pCtx->Unmap(m_pFadeCb, 0);
        }
        const f32 aBlendFactor[4] = { 0, 0, 0, 0 };
        m_pCtx->IASetInputLayout(nullptr);
        m_pCtx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        m_pCtx->VSSetShader(m_pFadeVs, nullptr, 0);
        m_pCtx->PSSetShader(m_pFadePs, nullptr, 0);
        m_pCtx->PSSetConstantBuffers(0, 1, &m_pFadeCb);
        m_pCtx->OMSetBlendState(m_pAlphaBlend, aBlendFactor, 0xFFFFFFFF);
        m_pCtx->OMSetDepthStencilState(m_pNoDepth, 0);
        m_pCtx->Draw(3, 0);
        m_pCtx->OMSetBlendState(nullptr, aBlendFactor, 0xFFFFFFFF);
    }

    m_pSwapChain->Present(UINT(Max(g_cvVsync.GetInt(), 0)), 0);
}

} // namespace

IRenderDevice* IRenderDevice::CreateD3D11(void* hwnd, u32 cx, u32 cy)
{
    auto* pDevice = MemNew<D3D11Device>(EMemTag::Render);
    if (!pDevice->Init(static_cast<HWND>(hwnd), cx, cy)) {
        MemDelete(pDevice);
        return nullptr;
    }
    return pDevice;
}

void IRenderDevice::Destroy(IRenderDevice* pDevice)
{
    MemDelete(pDevice);
}
