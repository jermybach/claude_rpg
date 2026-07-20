#pragma once
#include "Core/CoreTypes.h"
#include "Core/Math/Math.h"
#include "Core/String/String.h"

// miniaudio boundary (docs/03 §11, risk R12). miniaudio.h is vendored under
// Engine/Audio/miniaudio/ and included ONLY by Audio.cpp. miniaudio owns the
// WASAPI device directly — SDL's audio subsystem is never initialized
// (SDL_AUDIO=OFF in Deps.cmake). No extra abstraction layer by mandate: this
// header IS the engine audio API, implemented straight on ma_engine.
//
// v1 API is path-based (ma_engine decodes/caches); sound assets join AssetDB
// when the cook pipeline covers audio (copy-through).
//
// TODO ROADMAP (Audio):
//  - [D6]  ma_engine init + Play2D one-shots                        (done)
//  - [D15] Play3D positional one-shots + SetListener from camera
//  - [D22] per-worldspace ambient loop crossfade; footsteps-lite
//  - [ ]   snd_volume cvar -> ma_engine_set_volume; voice cap + priority

namespace Audio {
    bool Init();
    void Shutdown();
    void Play2D(StringView svPath);
    void Play3D(StringView svPath, Vec3 pos);                  // TODO(D15): spatializer config
    void SetListener(Vec3 pos, Vec3 forward, Vec3 up);
}
