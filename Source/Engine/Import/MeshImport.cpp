#include "Engine/Import/MeshImport.h"
#include "Core/Debug/Log.h"

#ifdef SDLRPG_HAS_ASSIMP
#pragma warning(push, 0)
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#pragma warning(pop)

static String DirOf(StringView svPath)
{
    u32 iSlash = 0;
    for (u32 i = 0; i < svPath.Length(); ++i)
        if (svPath[i] == '/' || svPath[i] == '\\') iSlash = i;
    return String(svPath.Sub(0, iSlash));
}

bool ImportMeshFile(StringView svPath, ImportedMesh& out)
{
    Assimp::Importer importer;
    String strPath(svPath);
    const aiScene* pScene = importer.ReadFile(strPath.CStr(),
        aiProcess_Triangulate | aiProcess_JoinIdenticalVertices |
        aiProcess_GenSmoothNormals | aiProcess_PreTransformVertices |
        aiProcess_FlipUVs);
    if (!pScene || !pScene->HasMeshes()) {
        LOG_ERROR(Assets, "mesh import failed: %s (%s)", strPath.CStr(), importer.GetErrorString());
        return false;
    }

    String strDir = DirOf(svPath);
    for (u32 iMesh = 0; iMesh < pScene->mNumMeshes; ++iMesh) {
        const aiMesh* pMesh = pScene->mMeshes[iMesh];
        u32 iBaseVert = out.verts.Count();

        for (u32 i = 0; i < pMesh->mNumVertices; ++i) {
            MeshVert v;
            v.pos = { pMesh->mVertices[i].x, pMesh->mVertices[i].y, pMesh->mVertices[i].z };
            if (pMesh->HasNormals())
                v.normal = { pMesh->mNormals[i].x, pMesh->mNormals[i].y, pMesh->mNormals[i].z };
            if (pMesh->HasTextureCoords(0))
                v.uv = { pMesh->mTextureCoords[0][i].x, pMesh->mTextureCoords[0][i].y };
            out.verts.Add(v);
        }

        ImportedMesh::SubMesh sub;
        sub.iFirstIndex = out.indices.Count();
        for (u32 i = 0; i < pMesh->mNumFaces; ++i) {
            const aiFace& face = pMesh->mFaces[i];
            if (face.mNumIndices != 3) continue;
            out.indices.Add(iBaseVert + face.mIndices[0]);
            out.indices.Add(iBaseVert + face.mIndices[1]);
            out.indices.Add(iBaseVert + face.mIndices[2]);
        }
        sub.cIndices = out.indices.Count() - sub.iFirstIndex;

        const aiMaterial* pMat = pScene->mMaterials[pMesh->mMaterialIndex];
        aiString texPath;
        if (pMat && pMat->GetTexture(aiTextureType_DIFFUSE, 0, &texPath) == AI_SUCCESS) {
            sub.strTexturePath = String::Format("%s/%s", strDir.CStr(), texPath.C_Str());
        }
        out.subMeshes.Add(static_cast<ImportedMesh::SubMesh&&>(sub));
    }

    LOG_INFO(Assets, "imported %s: %u verts, %u indices, %u submeshes",
             strPath.CStr(), out.verts.Count(), out.indices.Count(), out.subMeshes.Count());
    return true;
}

#else

bool ImportMeshFile(StringView svPath, ImportedMesh&)
{
    LOG_ERROR(Assets, "built without Assimp (SDLRPG_WITH_ASSIMP=OFF): %.*s",
              int(svPath.Length()), svPath.Data());
    return false;
}

#endif
