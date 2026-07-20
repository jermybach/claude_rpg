#pragma once
#include "Core/CoreTypes.h"
#include "Core/String/String.h"

// AssetDB: path-hash ids, refcounted handles, async load on the Asset/IO thread,
// placeholder-on-miss (pink texture / error mesh), hot reload broadcast
// (docs/03 §3). Assets are cooked binaries in Data/Cooked; game-data JSON
// records are NOT assets (they load through ModDB).
//
// TODO ROADMAP (Assets):
//  - [D6]  AssetDB + async loader thread + THandle<Mesh>/THandle<Texture>
//  - [D6]  cook step: Assimp static mesh -> .mbin, stb_image -> raw+mips
//  - [D5]  slangc subprocess cook: .slang -> .dxbc pair
//  - [D13] ozz skeleton/clip cook via gltf2ozz
//  - [D20] editor file-watch (ReadDirectoryChangesW in Platform) -> reimport ->
//          AssetReloaded(id) -> GPU resource swap without handle invalidation

struct AssetId {
    u64 v = 0;                  // Hash::Fnv1a64 of normalized source-relative path
    static AssetId FromPath(StringView svPath);
    bool IsValid() const { return v != 0; }
    bool operator==(AssetId rhs) const { return v == rhs.v; }
};
inline u64 HashOf(AssetId id) { return id.v; }

enum class EAssetState : u8 { Unloaded, Loading, Ready, Failed };

template <typename T>
struct THandle {
    AssetId id;
    // TODO(D6): resolve through AssetDB; Ready ? asset : placeholder
};
