#ifndef STRIKE_RNG_H
#define STRIKE_RNG_H

#include <stdint.h>

/* Small deterministic PRNG. Seed it explicitly for replayable simulations. */
typedef struct strike_rng { uint64_t state; } strike_rng;

static inline void strike_rng_seed(strike_rng *rng, uint64_t seed) {
    if (rng) rng->state = seed ? seed : UINT64_C(0x9E3779B97F4A7C15);
}
static inline uint32_t strike_rng_next(strike_rng *rng) {
    uint64_t x;
    if (!rng) return 0;
    x = rng->state;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    rng->state = x;
    return (uint32_t)((x * UINT64_C(2685821657736338717)) >> 32);
}
static inline float strike_rng_range(strike_rng *rng, float low, float high) {
    const float unit = (float)(strike_rng_next(rng) >> 8) * (1.0f / 16777216.0f);
    return low + (high - low) * unit;
}
static inline int strike_rng_range_int(strike_rng *rng, int low, int high) {
    const uint32_t span = (uint32_t)((int64_t)high - (int64_t)low + 1);
    if (span == 0) return low;
    return low + (int)(strike_rng_next(rng) % span);
}

#endif
