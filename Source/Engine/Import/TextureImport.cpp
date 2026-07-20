#include "Engine/Import/TextureImport.h"
#include "Core/Platform/FileSystem.h"
#include "Core/Debug/Log.h"
#include <cstring>

#pragma warning(push, 0)
#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO          // engine file IO feeds stb from memory
#include "Engine/Import/stb/stb_image.h"
#pragma warning(pop)

bool ImportTextureFile(StringView svPath, ImportedTexture& out)
{
    TArray<u8> file;
    if (!FileSys::ReadAllBytes(svPath, file)) {
        LOG_ERROR(Assets, "texture read failed: %.*s", int(svPath.Length()), svPath.Data());
        return false;
    }

    int cx = 0, cy = 0, cChannels = 0;
    u8* pPixels = stbi_load_from_memory(file.Data(), int(file.Count()), &cx, &cy, &cChannels, 4);
    if (!pPixels) {
        LOG_ERROR(Assets, "texture decode failed: %.*s (%s)",
                  int(svPath.Length()), svPath.Data(), stbi_failure_reason());
        return false;
    }

    out.cx = u32(cx);
    out.cy = u32(cy);
    out.rgba.Resize(u32(cx) * u32(cy) * 4);
    memcpy(out.rgba.Data(), pPixels, out.rgba.Count());
    stbi_image_free(pPixels);
    return true;
}
