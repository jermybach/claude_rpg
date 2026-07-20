#pragma once
#include "Core/CoreTypes.h"
#include "Core/String/String.h"
#include "Core/Containers/TArray.h"

// stb_image decode -> RGBA8 (the only module touching stb_image headers).
//
// TODO ROADMAP (TextureImport):
//  - [D6]  png/jpg/tga decode                                       (done)
//  - [ ]   mip chain generation at import; dds/block compression cook
//  - [D20] #if EDITOR move + cooked-texture runtime load

struct ImportedTexture {
    u32 cx = 0, cy = 0;
    TArray<u8> rgba;       // cx*cy*4
};

bool ImportTextureFile(StringView svPath, ImportedTexture& out);
