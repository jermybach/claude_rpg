#pragma once
#include "Core/CoreTypes.h"
#include "Core/String/String.h"
#include "Core/Containers/TArray.h"
#include "Engine/Render/RenderDevice.h"

// Assimp static-mesh import (the only module touching assimp headers).
// Node transforms are pre-baked (static scenes); submeshes split per material
// with the diffuse texture path resolved relative to the mesh file.
//
// TODO ROADMAP (MeshImport):
//  - [D6]  obj/gltf static import                                   (done)
//  - [ ]   cook to .mbin + meta json (skip Assimp at runtime); Data/Cooked cache
//  - [D13] skinned meshes go through ozz_gltf instead (risk R7) — NOT here
//  - [D20] #if EDITOR move; editor file-watch reimport

struct ImportedMesh {
    TArray<MeshVert> verts;
    TArray<u32> indices;
    struct SubMesh {
        u32 iFirstIndex = 0;
        u32 cIndices = 0;
        String strTexturePath;     // resolved relative to the source file; empty = untextured
    };
    TArray<SubMesh> subMeshes;
};

bool ImportMeshFile(StringView svPath, ImportedMesh& out);
