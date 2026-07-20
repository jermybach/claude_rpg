#include "Engine/Audio/Audio.h"
#include "Core/Debug/Log.h"

#pragma warning(push, 0)
#define MINIAUDIO_IMPLEMENTATION
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#include "Engine/Audio/miniaudio/miniaudio.h"
#pragma warning(pop)

static ma_engine s_engine;
static bool s_bReady = false;

bool Audio::Init()
{
    ma_result result = ma_engine_init(nullptr, &s_engine);
    if (result != MA_SUCCESS) {
        LOG_ERROR(Audio, "ma_engine_init failed (%d) — audio disabled", int(result));
        return false;
    }
    s_bReady = true;
    LOG_INFO(Audio, "audio up (%u Hz, %u channels)",
             ma_engine_get_sample_rate(&s_engine), ma_engine_get_channels(&s_engine));
    return true;
}

void Audio::Shutdown()
{
    if (!s_bReady) return;
    ma_engine_uninit(&s_engine);
    s_bReady = false;
}

void Audio::Play2D(StringView svPath)
{
    if (!s_bReady) return;
    String strPath(svPath);
    ma_result result = ma_engine_play_sound(&s_engine, strPath.CStr(), nullptr);
    if (result != MA_SUCCESS)
        LOG_WARN(Audio, "play failed (%d): %s", int(result), strPath.CStr());
}

void Audio::Play3D(StringView svPath, Vec3 pos)
{
    // TODO(D15): ma_sound with spatialization + position; fire-and-forget pool.
    (void)pos;
    Play2D(svPath);
}

void Audio::SetListener(Vec3 pos, Vec3 forward, Vec3 up)
{
    if (!s_bReady) return;
    ma_engine_listener_set_position(&s_engine, 0, pos.x, pos.y, pos.z);
    ma_engine_listener_set_direction(&s_engine, 0, forward.x, forward.y, forward.z);
    ma_engine_listener_set_world_up(&s_engine, 0, up.x, up.y, up.z);
}
