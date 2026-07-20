#pragma once
#include "Core/CoreTypes.h"
#include "Core/Math/Math.h"

// CPU mirrors of the cbuffer layouts in Shaders/*.slang — hand-maintained
// (docs/03 §4), guarded by static_asserts. All fields are float4-aligned on
// purpose: no packing surprises.
//
// TODO ROADMAP (ShaderInterop):
//  - [D6]  per-object material params (tint) join ObjectConstants
//  - [ ]   light list array when >1 dynamic light lands
//  - [ ]   generate this header from slang reflection (post-slice)

struct FrameConstants {
    Mat44 matViewProj;
    Vec4  camPos;               // xyz used
    Vec4  fogColorDensity;      // rgb color, w density
    Vec4  lightDir;             // xyz world direction
    Vec4  lightColor;           // rgb
    Vec4  ambient;              // rgb
};
static_assert(sizeof(FrameConstants) == 64 + 5 * 16, "FrameCB layout drift vs standard.slang");

struct ObjectConstants {
    Mat44 matWorld;
};
static_assert(sizeof(ObjectConstants) == 64, "ObjectCB layout drift vs standard.slang");
