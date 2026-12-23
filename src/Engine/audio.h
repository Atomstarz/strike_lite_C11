#ifndef STRIKE_ENGINE_AUDIO_H
#define STRIKE_ENGINE_AUDIO_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum strike_sound_id {
    STRIKE_SOUND_PISTOL_SHOT = 0,
    STRIKE_SOUND_RIFLE_SHOT,
    STRIKE_SOUND_SNIPER_SHOT,
    STRIKE_SOUND_KNIFE,
    STRIKE_SOUND_RELOAD,
    STRIKE_SOUND_BEEP,
    STRIKE_SOUND_HIT,
    STRIKE_SOUND_HEADSHOT,
    STRIKE_SOUND_ENEMY_SHOT,
    STRIKE_SOUND_HURT,
    STRIKE_SOUND_CLICK,
    STRIKE_SOUND_COUNT
} strike_sound_id;

typedef struct strike_sound_spec {
    float frequency_start;
    float frequency_end;
    float duration_seconds;
    float noise_mix;
    float amplitude;
} strike_sound_spec;

/* Deterministic mono signed-16-bit synthesis; returns frames written or zero on error. */
size_t strike_audio_synthesize(strike_sound_id sound, int16_t *samples,
                               size_t sample_capacity, unsigned sample_rate,
                               uint32_t seed);
const strike_sound_spec *strike_audio_get_spec(strike_sound_id sound);
const char *strike_audio_sound_name(strike_sound_id sound);

#ifdef __cplusplus
}
#endif
#endif
