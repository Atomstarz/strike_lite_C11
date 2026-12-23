#include "Engine/audio.h"

#include <math.h>
#include <stddef.h>
#include <stdint.h>

static const strike_sound_spec SOUND_SPECS[STRIKE_SOUND_COUNT] = {
    {900.0f, 180.0f, 0.14f, 0.55f, 0.80f},
    {650.0f, 110.0f, 0.11f, 0.70f, 0.80f},
    {420.0f,  50.0f, 0.35f, 0.75f, 1.00f},
    {300.0f, 900.0f, 0.18f, 0.90f, 0.35f},
    {320.0f, 240.0f, 0.09f, 0.30f, 0.60f},
    {1700.0f,1700.0f,0.07f, 0.00f, 0.55f},
    {1300.0f, 900.0f,0.05f, 0.00f, 0.50f},
    {2000.0f,1500.0f,0.12f, 0.00f, 0.60f},
    {750.0f, 140.0f, 0.12f, 0.60f, 0.70f},
    {220.0f,  90.0f, 0.22f, 0.30f, 0.80f},
    {1500.0f,1200.0f,0.03f, 0.40f, 0.40f}
};

static const char *const SOUND_NAMES[STRIKE_SOUND_COUNT] = {
    "pistol-shot", "rifle-shot", "sniper-shot", "knife", "reload", "beep",
    "hit", "headshot", "enemy-shot", "hurt", "click"
};

static uint32_t next_random(uint32_t *state)
{
    uint32_t value = *state;
    if (value == 0u) value = UINT32_C(0x6D2B79F5);
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    *state = value;
    return value;
}

const strike_sound_spec *strike_audio_get_spec(strike_sound_id sound)
{
    if ((unsigned)sound >= (unsigned)STRIKE_SOUND_COUNT) return NULL;
    return &SOUND_SPECS[(unsigned)sound];
}

const char *strike_audio_sound_name(strike_sound_id sound)
{
    if ((unsigned)sound >= (unsigned)STRIKE_SOUND_COUNT) return "unknown";
    return SOUND_NAMES[(unsigned)sound];
}

size_t strike_audio_synthesize(strike_sound_id sound, int16_t *samples,
                               size_t sample_capacity, unsigned sample_rate,
                               uint32_t seed)
{
    const strike_sound_spec *spec = strike_audio_get_spec(sound);
    size_t frames;
    size_t i;
    float phase = 0.0f;
    uint32_t random_state = seed;
    if (spec == NULL || samples == NULL || sample_rate == 0u) return 0u;
    frames = (size_t)((double)spec->duration_seconds * (double)sample_rate);
    if (frames == 0u || frames > sample_capacity) return 0u;
    for (i = 0u; i < frames; ++i) {
        const float t = (float)i / (float)frames;
        const float frequency = spec->frequency_start +
            (spec->frequency_end - spec->frequency_start) * t;
        const float envelope = powf(1.0f - t, 2.5f);
        const float random_value = (float)(next_random(&random_state) % 2001u) / 1000.0f - 1.0f;
        const float tone = sinf(phase);
        const float mixed = tone * (1.0f - spec->noise_mix) + random_value * spec->noise_mix;
        const float value = mixed * envelope * spec->amplitude * 30000.0f;
        phase += 6.2831853071795864769f * frequency / (float)sample_rate;
        if (value > 32767.0f) samples[i] = INT16_MAX;
        else if (value < -32768.0f) samples[i] = INT16_MIN;
        else samples[i] = (int16_t)value;
    }
    return frames;
}
