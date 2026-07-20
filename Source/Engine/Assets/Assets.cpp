#include "Engine/Assets/Assets.h"
#include "Engine/Import/TextureImport.h"
#include "Engine/Import/MeshImport.h"
#include "Core/Hash/Hash.h"
#include "Core/Debug/Log.h"
#include "Core/Memory/Memory.h"

#ifdef _WIN32
extern "C" __declspec(dllimport) void __stdcall Sleep(unsigned long ms);
#endif

AssetId AssetId::FromPath(StringView svPath)
{
    // Normalize: lowercase + forward slashes so "A\\b.png" == "a/b.png".
    char szNorm[512];
    u32 cch = svPath.Length() < 511 ? svPath.Length() : 511;
    for (u32 i = 0; i < cch; ++i) {
        char c = svPath[i];
        if (c == '\\') c = '/';
        if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
        szNorm[i] = c;
    }
    return { Hash::Fnv1a64(szNorm, cch) };
}

AssetDB& AssetDB::Get()
{
    static AssetDB s_db;
    return s_db;
}

bool AssetDB::Init(IRenderDevice* pDevice)
{
    FATAL_ASSERT(!m_bRunning, "AssetDB::Init called twice");
    m_pDevice = pDevice;

    const u32 kPink = 0xFFFF00FF;
    u32 aPixels[4] = { kPink, kPink, kPink, kPink };
    m_hPlaceholder = pDevice->CreateTexture({ 2, 2, 1 }, aPixels);

    m_bQuit = false;
    if (!m_thread.Start(&IoThreadMain, this, "AssetIO")) return false;
    m_bRunning = true;
    return true;
}

void AssetDB::Shutdown()
{
    if (!m_bRunning) return;
    m_bQuit = true;
    m_semWork.Release();
    m_thread.Join();
    m_bRunning = false;
    // Asset structs are engine-lifetime in the slice; GPU handles die with the device.
}

const TextureAsset* AssetDB::LoadTexture(StringView svPath)
{
    AssetId id = AssetId::FromPath(svPath);
    ScopedLock lock(m_lock);
    if (TextureAsset** ppExisting = m_textures.Find(id)) return *ppExisting;

    auto* pAsset = MemNew<TextureAsset>(EMemTag::Assets);
    m_textures.Insert(id, pAsset);
    Request request;
    request.id = id;
    request.bMesh = false;
    request.strPath = String(svPath);
    m_queue.Add(static_cast<Request&&>(request));
    m_cPending.FetchAdd(1);
    m_semWork.Release();
    return pAsset;
}

const MeshAsset* AssetDB::LoadMesh(StringView svPath)
{
    AssetId id = AssetId::FromPath(svPath);
    ScopedLock lock(m_lock);
    if (MeshAsset** ppExisting = m_meshes.Find(id)) return *ppExisting;

    auto* pAsset = MemNew<MeshAsset>(EMemTag::Assets);
    m_meshes.Insert(id, pAsset);
    Request request;
    request.id = id;
    request.bMesh = true;
    request.strPath = String(svPath);
    m_queue.Add(static_cast<Request&&>(request));
    m_cPending.FetchAdd(1);
    m_semWork.Release();
    return pAsset;
}

void AssetDB::WaitAll()
{
    // Boot barrier — the loading screen replaces the sleep with UI pumping (D6+).
    while (m_cPending.Load() > 0)
#ifdef _WIN32
        Sleep(1);
#else
        ;
#endif
}

void AssetDB::IoThreadMain(void* pCtx)
{
    AssetDB& self = *static_cast<AssetDB*>(pCtx);
    for (;;) {
        self.m_semWork.Acquire();
        if (self.m_bQuit) break;

        Request request;
        {
            ScopedLock lock(self.m_lock);
            if (self.m_queue.IsEmpty()) continue;
            request = static_cast<Request&&>(self.m_queue[0]);
            self.m_queue.RemoveAt(0);
        }
        self.ProcessRequest(request);
        self.m_cPending.FetchSub(1);
    }
}

void AssetDB::ProcessRequest(const Request& request)
{
    if (!request.bMesh) {
        TextureAsset* pAsset;
        {
            ScopedLock lock(m_lock);
            pAsset = *m_textures.Find(request.id);
        }
        ImportedTexture imported;
        if (ImportTextureFile(request.strPath.View(), imported)) {
            pAsset->hTexture = m_pDevice->CreateTexture({ imported.cx, imported.cy, 1 }, imported.rgba.Data());
            pAsset->cx = imported.cx;
            pAsset->cy = imported.cy;
            pAsset->state.Store(u32(pAsset->hTexture.IsValid() ? EAssetState::Ready : EAssetState::Failed));
        } else {
            pAsset->state.Store(u32(EAssetState::Failed));
        }
        return;
    }

    MeshAsset* pAsset;
    {
        ScopedLock lock(m_lock);
        pAsset = *m_meshes.Find(request.id);
    }
    ImportedMesh imported;
    if (!ImportMeshFile(request.strPath.View(), imported) || imported.indices.IsEmpty()) {
        pAsset->state.Store(u32(EAssetState::Failed));
        return;
    }

    pAsset->hVb = m_pDevice->CreateBuffer(
        { EBufferKind::Vertex, imported.verts.Count() * u32(sizeof(MeshVert)), false }, imported.verts.Data());
    pAsset->hIb = m_pDevice->CreateBuffer(
        { EBufferKind::Index, imported.indices.Count() * u32(sizeof(u32)), false }, imported.indices.Data());

    pAsset->collisionVerts.Reserve(imported.verts.Count());
    for (u32 i = 0; i < imported.verts.Count(); ++i)
        pAsset->collisionVerts.Add(imported.verts[i].pos);
    pAsset->collisionIndices = imported.indices;

    for (u32 i = 0; i < imported.subMeshes.Count(); ++i) {
        MeshAsset::SubMesh sub;
        sub.iFirstIndex = imported.subMeshes[i].iFirstIndex;
        sub.cIndices = imported.subMeshes[i].cIndices;
        if (!imported.subMeshes[i].strTexturePath.IsEmpty())
            sub.pTexture = LoadTexture(imported.subMeshes[i].strTexturePath.View());   // queues behind us
        pAsset->subMeshes.Add(sub);
    }

    bool bOk = pAsset->hVb.IsValid() && pAsset->hIb.IsValid();
    pAsset->state.Store(u32(bOk ? EAssetState::Ready : EAssetState::Failed));
}
