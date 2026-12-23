#ifndef STRIKE_GAME_COMBAT_H
#define STRIKE_GAME_COMBAT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "Game/match_runtime.h"

#ifdef __cplusplus
extern "C" {
#endif

#define STRIKE_COMBAT_MAX_TRACERS 48
#define STRIKE_COMBAT_MAX_IMPACTS 96

typedef struct strike_combat_tracer {
    mv_vec3 from;
    mv_vec3 to;
    float life;
    bool hit;
    bool headshot;
    bool wallbang;
    int target_id;
} strike_combat_tracer;

typedef struct strike_combat_impact {
    mv_vec3 position;
    strike_material material;
    float life;
} strike_combat_impact;

typedef struct strike_combat_result {
    bool fired;
    bool hit;
    bool headshot;
    bool killed;
    bool wallbang;
    bool core_hit;
    int target_id;
    float damage;
    mv_vec3 end_position;
} strike_combat_result;

typedef struct strike_combat {
    strike_rng rng;
    strike_combat_tracer tracers[STRIKE_COMBAT_MAX_TRACERS];
    size_t tracer_count;
    strike_combat_impact impacts[STRIKE_COMBAT_MAX_IMPACTS];
    size_t impact_count;
    unsigned long shots_fired;
    unsigned long hits;
    unsigned long headshots;
    unsigned long kills;
} strike_combat;

void strike_combat_init(strike_combat *combat, uint64_t random_seed);
void strike_combat_update(strike_combat *combat, float dt);
/* Fire an already-authorized hitscan shot. The caller handles cooldown/ammo. */
strike_combat_result strike_combat_fire(strike_combat *combat,
                                        strike_match_runtime *runtime,
                                        float spread_degrees);
/* Fire a melee attack with the current weapon's range/backstab/head multipliers. */
strike_combat_result strike_combat_melee(strike_combat *combat,
                                         strike_match_runtime *runtime);

#ifdef __cplusplus
}
#endif
#endif
