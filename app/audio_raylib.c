#include "audio_raylib.h"

#include "raylib.h"

#include <stdint.h>
#include <string.h>

#define STRIKE_AUDIO_SAMPLE_RATE 44100u
#define STRIKE_AUDIO_MAX_FRAMES 16384u

bool strike_raylib_audio_init(strike_raylib_audio *audio, float master_volume)
{
    unsigned index;
    if (audio == NULL) return false;
    memset(audio, 0, sizeof(*audio));
    InitAudioDevice();
    if (!IsAudioDeviceReady()) return false;
    SetMasterVolume(master_volume);
    for (index = 0u; index < (unsigned)STRIKE_SOUND_COUNT; ++index) {
        int16_t *samples;
        size_t frames;
        Wave wave;
        Sound *sound;
        samples = (int16_t *)MemAlloc((unsigned int)(STRIKE_AUDIO_MAX_FRAMES * sizeof(*samples)));
        if (samples == NULL) continue;
        frames = strike_audio_synthesize((strike_sound_id)index, samples,
                                         STRIKE_AUDIO_MAX_FRAMES,
                                         STRIKE_AUDIO_SAMPLE_RATE,
                                         UINT32_C(0x51A7E11E) + index * UINT32_C(7919));
        if (frames == 0u) {
            MemFree(samples);
            continue;
        }
        memset(&wave, 0, sizeof(wave));
        wave.frameCount = (unsigned int)frames;
        wave.sampleRate = STRIKE_AUDIO_SAMPLE_RATE;
        wave.sampleSize = 16u;
        wave.channels = 1u;
        wave.data = samples;
        sound = (Sound *)MemAlloc((unsigned int)sizeof(*sound));
        if (sound == NULL) {
            UnloadWave(wave);
            continue;
        }
        *sound = LoadSoundFromWave(wave);
        UnloadWave(wave);
        if (!IsSoundReady(*sound)) {
            MemFree(sound);
            continue;
        }
        audio->sounds[index] = sound;
    }
    audio->initialized = true;
    return true;
}

void strike_raylib_audio_destroy(strike_raylib_audio *audio)
{
    unsigned index;
    if (audio == NULL) return;
    if (audio->initialized) {
        for (index = 0u; index < (unsigned)STRIKE_SOUND_COUNT; ++index) {
            Sound *sound = (Sound *)audio->sounds[index];
            if (sound != NULL) {
                UnloadSound(*sound);
                MemFree(sound);
                audio->sounds[index] = NULL;
            }
        }
        CloseAudioDevice();
    }
    memset(audio, 0, sizeof(*audio));
}

void strike_raylib_audio_play(void *context, strike_sound_id sound,
                              float volume, float pitch, float pan)
{
    strike_raylib_audio *audio = (strike_raylib_audio *)context;
    Sound *instance;
    if (audio == NULL || !audio->initialized || (unsigned)sound >= (unsigned)STRIKE_SOUND_COUNT)
        return;
    instance = (Sound *)audio->sounds[(unsigned)sound];
    if (instance == NULL) return;
    SetSoundVolume(*instance, volume < 0.0f ? 0.0f : (volume > 1.0f ? 1.0f : volume));
    SetSoundPitch(*instance, pitch < 0.25f ? 0.25f : (pitch > 4.0f ? 4.0f : pitch));
    SetSoundPan(*instance, pan < 0.0f ? 0.0f : (pan > 1.0f ? 1.0f : pan));
    PlaySound(*instance);
}
