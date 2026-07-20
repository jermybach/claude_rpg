#include "Engine/Render/RenderDevice.h"
#include "Engine/Console/Console.h"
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
//
// TODO ROADMAP (D3D11Device):
//  - [D4]  swapchain/clear/debug-lines/present/resize                 (done)
//  - [D5]  CreateBuffer/CreateShader/CreatePipeline for mesh DrawPackets;
//          debug-line shader moves from embedded HLSL to cooked .slang DXBC
//  - [D6]  CreateTexture + sampler states; state-sorted opaque pass
//  - [ ]   dxgi live-object report at shutdown behind r_reportleaks
//  - [ ]   fullscreen borderless toggle (r_fullscreen)

CONVAR_INT(g_cvVsync, "r_vsync", 1, kConFlagArchive, "Present sync interval (0 = uncapped)");

static const char* kszLineShader = R"(
cbuffer FrameCB : register(b0) { row_major float4x4 g_viewProj; }
struct VSIn  { float3 pos : POSITION; float4 color : COLOR0; };
struct VSOut { float4 pos : SV_Position; float4 color : COLOR0; };
VSOut VSMain(VSIn i) { VSOut o; o.pos = mul(float4(i.pos, 1), g_viewProj); o.color = i.color; return o; }
float4 PSMain(VSOut i) : SV_Target { return i.color; }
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

    BufferHandle   CreateBuffer(const BufferDesc&, const void*) override
    { LOG_WARN(Render, "CreateBuffer TODO(D5)"); return {}; }
    TextureHandle  CreateTexture(const TextureDesc&, const void*) override
    { LOG_WARN(Render, "CreateTexture TODO(D6)"); return {}; }
    ShaderHandle   CreateShader(const ShaderBlob&, const ShaderBlob&) override
    { LOG_WARN(Render, "CreateShader TODO(D5)"); return {}; }
    PipelineHandle CreatePipeline(const PipelineDesc&) override
    { LOG_WARN(Render, "CreatePipeline TODO(D5)"); return {}; }

    void Submit(const RenderFrame& frame) override;

private:
    bool CreateBackbufferViews();
    void ReleaseBackbufferViews();
    bool CreateLinePipeline();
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
    ID3D11RasterizerState*   m_pRaster = nullptr;
    ID3D11DepthStencilState* m_pDepthState = nullptr;
    u32 m_cLineVbCapacity = 0;

    u32 m_cx = 0, m_cy = 0;
};

bool D3D11Device::Init(HWND hwnd, u32 cx, u32 cy)
{
    m_cx = cx; m_cy = cy;

    UINT flags = 0;
#ifndef NDEBUG
    flags |= D3D11_CREATE_DEVICE_DEBUG;
#endif
    D3D_FEATURE_LEVEL aLevels[] = { D3D_FEATURE_LEVEL_11_0 };
    HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags,
                                   aLevels, 1, D3D11_SDK_VERSION, &m_pDevice, nullptr, &m_pCtx);
    if (FAILED(hr) && (flags & D3D11_CREATE_DEVICE_DEBUG)) {
        LOG_WARN(Render, "debug layer unavailable (0x%08X), retrying without", u32(hr));
        flags &= ~UINT(D3D11_CREATE_DEVICE_DEBUG);
        hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags,
                               aLevels, 1, D3D11_SDK_VERSION, &m_pDevice, nullptr, &m_pCtx);
    }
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

    return CreateBackbufferViews() && CreateLinePipeline();
}

D3D11Device::~D3D11Device()
{
    if (m_pCtx) m_pCtx->ClearState();
    SafeRelease(m_pDepthState);
    SafeRelease(m_pRaster);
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

bool D3D11Device::CreateLinePipeline()
{
    ID3DBlob* pVsBlob = nullptr;
    ID3DBlob* pPsBlob = nullptr;
    ID3DBlob* pError = nullptr;

    // TODO(D5): replace with cooked .slang -> DXBC; embedded HLSL is bring-up only.
    HRESULT hr = D3DCompile(kszLineShader, strlen(kszLineShader), "debug_lines", nullptr, nullptr,
                            "VSMain", "vs_5_0", 0, 0, &pVsBlob, &pError);
    if (FAILED(hr)) {
        LOG_ERROR(Render, "line VS compile: %s", pError ? static_cast<const char*>(pError->GetBufferPointer()) : "?");
        SafeRelease(pError);
        return false;
    }
    SafeRelease(pError);   // success path may still carry a warnings blob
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

    D3D11_INPUT_ELEMENT_DESC aLayout[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "COLOR",    0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
    };
    m_pDevice->CreateInputLayout(aLayout, 2, pVsBlob->GetBufferPointer(), pVsBlob->GetBufferSize(), &m_pLineLayout);
    SafeRelease(pPsBlob);
    SafeRelease(pVsBlob);

    D3D11_BUFFER_DESC cbd = {};
    cbd.ByteWidth = sizeof(Mat44);
    cbd.Usage = D3D11_USAGE_DYNAMIC;
    cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    m_pDevice->CreateBuffer(&cbd, nullptr, &m_pFrameCb);

    D3D11_RASTERIZER_DESC rd = {};
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_NONE;
    rd.DepthClipEnable = TRUE;
    rd.AntialiasedLineEnable = TRUE;
    m_pDevice->CreateRasterizerState(&rd, &m_pRaster);

    D3D11_DEPTH_STENCIL_DESC dsd = {};
    dsd.DepthEnable = TRUE;
    dsd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    dsd.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
    m_pDevice->CreateDepthStencilState(&dsd, &m_pDepthState);

    return m_pLineVs && m_pLinePs && m_pLineLayout && m_pFrameCb && m_pRaster && m_pDepthState;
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

    Mat44 matViewProj = frame.matView * frame.matProj;
    if (SUCCEEDED(m_pCtx->Map(m_pFrameCb, 0, D3D11_MAP_WRITE_DISCARD, 0, &map))) {
        memcpy(map.pData, &matViewProj, sizeof(Mat44));
        m_pCtx->Unmap(m_pFrameCb, 0);
    }

    UINT stride = sizeof(DebugLineVert), offset = 0;
    m_pCtx->IASetInputLayout(m_pLineLayout);
    m_pCtx->IASetVertexBuffers(0, 1, &m_pLineVb, &stride, &offset);
    m_pCtx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
    m_pCtx->VSSetShader(m_pLineVs, nullptr, 0);
    m_pCtx->VSSetConstantBuffers(0, 1, &m_pFrameCb);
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

    const f32 aClear[4] = { 0.09f, 0.105f, 0.13f, 1.0f };
    m_pCtx->OMSetRenderTargets(1, &m_pRtv, m_pDsv);
    m_pCtx->ClearRenderTargetView(m_pRtv, aClear);
    m_pCtx->ClearDepthStencilView(m_pDsv, D3D11_CLEAR_DEPTH, 1.0f, 0);

    D3D11_VIEWPORT vp = { 0, 0, f32(m_cx), f32(m_cy), 0, 1 };
    m_pCtx->RSSetViewports(1, &vp);

    // TODO(D5): opaque DrawPacket pass goes here, state-sorted
    DrawLines(frame);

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
