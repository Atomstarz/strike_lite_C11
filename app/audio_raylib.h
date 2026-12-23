#ifndef STRIKE_APP_AUDIO_RAYLIB_H
#define STRIKE_APP_AUDIO_RAYLIB_H

#include <stdbool.h>
#include "Engine/audio.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct strike_raylib_audio {
    void *sounds[STRIKE_SOUND_COUNT];
    bool initialized;
} strike_raylib_audio;

bool strike_raylib_audio_init(strike_raylib_audio *audio, float master_volume);
void strike_raylib_audio_destroy(strike_raylib_audio *audio);
void strike_raylib_audio_play(void *context, strike_sound_id sound,
                              float volume, float pitch, float pan);

#ifdef __cplusplus
}
#endif
#endif
