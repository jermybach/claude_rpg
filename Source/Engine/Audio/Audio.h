#pragma once
#include "Core/CoreTypes.h"
#include "Core/Math/Math.h"
#include "Engine/Assets/Assets.h"

// miniaudio boundary (docs/03 §11, risk R12). miniaudio.h is vendored into
// Engine/Audio/miniaudio/ and included ONLY by Audio.cpp. miniaudio owns the
// WASAPI device directly — SDL's audio subsystem is never initialized
// (SDL_AUDIO=OFF in Deps.cmake). No extra abstraction layer by mandate: this
// header IS the engine audio API, implemented straight on ma_engine.
//
// TODO ROADMAP (Audio):
//  - [D6]  vendor miniaudio; ma_engine init; Play2D for UI sounds
//  - [D15] Play3D one-shots (gunfire/hits) + SetListener from camera
//  - [D22] per-worldspace ambient loop crossfade; footsteps-lite
//  - [ ]   snd_volume/snd_debug cvars; voice cap + priority (post-slice)

struct SoundHandle { u32 v = 0; bool IsValid() const { return v != 0; } };

namespace Audio {
    bool Init();
    void Shutdown();
    void SetListener(Vec3 pos, Vec3 forward, Vec3 up);
    SoundHandle Play2D(THandle<struct Sound> hSound, f32 pctVolume = 1.0f);
    SoundHandle Play3D(THandle<struct Sound> hSound, Vec3 pos, f32 pctVolume = 1.0f);
    SoundHandle PlayLoop(THandle<struct Sound> hSound, f32 pctVolume = 1.0f);
    void Stop(SoundHandle h, f32 secFade = 0.0f);
}
