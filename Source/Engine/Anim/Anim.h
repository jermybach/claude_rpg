#pragma once
#include "Core/CoreTypes.h"
#include "Engine/Assets/Assets.h"

// Ozz Animation boundary (docs/03 §11). ozz headers appear only in
// Engine/Anim/*.cpp. Skeletons/clips are cooked offline via gltf2ozz (D13).
//
// TODO ROADMAP (Anim):
//  - [D13] SDLRPG_WITH_OZZ=ON; AnimPart: sampling ctx + 1D locomotion blend
//          (idle/walk/run by speed) -> matrix palette -> skinning cbuffer
//  - [D15] upper-body override layer (aim/fire/hit) via per-joint weight mask
//  - [ ]   anim events (footstep, fire frame) authored in clip meta JSON
//  - [ ]   sampling on worker jobs; skip offscreen actors (tick lists)

struct AnimPart {
    THandle<struct Skeleton> hSkeleton;
    THandle<struct AnimClip> hClipIdle, hClipWalk, hClipRun;
    f32 pctLocomotion = 0;     // 0=idle .. 1=run, from actor speed
    // TODO(D13): ozz runtime contexts behind void* impl
};
