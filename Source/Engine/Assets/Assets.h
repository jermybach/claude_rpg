#pragma once
#include "Core/CoreTypes.h"
#include "Core/String/String.h"
#include "Core/Containers/THashMap.h"
#include "Core/Containers/TArray.h"
#include "Core/Containers/TAtomic.h"
#include "Core/Platform/Threading.h"
#include "Engine/Render/RenderDevice.h"

// AssetDB (docs/03 §3): path-hash ids, async load on the asset/IO thread,
// placeholder-on-miss. Load* returns a stable pointer immediately; the IO
// thread fills it and flips State() to Ready (GPU creation is safe off-thread —
// ID3D11Device is free-threaded; only the immediate context is confined).
// Game-data JSON records are NOT assets (they go through ModDB).
//
// TODO ROADMAP (Assets):
//  - [D6]  async texture/mesh load + placeholder + WaitAll         (done)
//  - [ ]   refcounts + unload (slice assets are level-lifetime)
//  - [ ]   cooked cache (.mbin/dds) so runtime skips Assimp/stb decode
//  - [D13] ozz skeleton/clip assets
//  - [D20] editor file-watch -> reimport -> AssetReloaded broadcast + GPU swap

struct AssetId {
    u64 v = 0;
    static AssetId FromPath(StringView svPath);   // normalized (lowercase, fwd slashes)
    bool IsValid() const { return v != 0; }
    bool operator==(AssetId rhs) const { return v == rhs.v; }
};
inline u64 HashOf(AssetId id) { return id.v; }

enum class EAssetState : u32 { Loading, Ready, Failed };

struct TextureAsset {
    TAtomic<u32> state{ u32(EAssetState::Loading) };
    TextureHandle hTexture;                       // valid when Ready; else use placeholder
    u32 cx = 0, cy = 0;
    EAssetState State() const { return EAssetState(state.Load()); }
};

struct MeshAsset {
    TAtomic<u32> state{ u32(EAssetState::Loading) };
    BufferHandle hVb, hIb;
    struct SubMesh {
        u32 iFirstIndex = 0;
        u32 cIndices = 0;
        const TextureAsset* pTexture = nullptr;   // null = untextured
    };
    TArray<SubMesh> subMeshes;
    // CPU positions kept for physics cooking + future navmesh bake (docs/03 §11).
    TArray<Vec3> collisionVerts;
    TArray<u32>  collisionIndices;
    EAssetState State() const { return EAssetState(state.Load()); }
};

class AssetDB {
public:
    static AssetDB& Get();

    bool Init(IRenderDevice* pDevice);            // spawns the asset/IO thread
    void Shutdown();

    // Main thread. Idempotent per path — repeated calls return the same asset.
    const TextureAsset* LoadTexture(StringView svPath);
    const MeshAsset*    LoadMesh(StringView svPath);

    void WaitAll();                               // boot/loading-screen barrier
    TextureHandle Placeholder() const { return m_hPlaceholder; }
    bool IsRunning() const { return m_bRunning; }  // false in headless tests — factories skip render parts

private:
    struct Request {
        AssetId id;
        bool bMesh = false;
        String strPath;
    };
    static void IoThreadMain(void* pCtx);
    void ProcessRequest(const Request& request);

    IRenderDevice* m_pDevice = nullptr;
    TextureHandle  m_hPlaceholder;

    Mutex m_lock;                                 // guards maps + queue
    THashMap<AssetId, TextureAsset*> m_textures;  // values are stable MemNew'd ptrs
    THashMap<AssetId, MeshAsset*> m_meshes;
    TArray<Request> m_queue;

    Semaphore    m_semWork{ 0, 4096 };
    Thread       m_thread;
    TAtomic<i32> m_cPending;
    bool m_bQuit = false;
    bool m_bRunning = false;
};
