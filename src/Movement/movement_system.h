#ifndef STRIKE_MOVEMENT_SYSTEM_H
#define STRIKE_MOVEMENT_SYSTEM_H

#include "Movement/movement_config.h"
#include "Movement/movement_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct mv_system {
    mv_config config;
} mv_system;

void mv_system_init(mv_system *system, const mv_config *config);
float mv_system_tick_dt(const mv_system *system);
float mv_system_get_max_speed(const mv_system *system, const mv_weapon_speed *weapon,
                              bool aiming, bool ducking, bool walking);
float mv_system_move_inaccuracy01(const mv_system *system, const mv_state *state,
                                  const mv_weapon_speed *weapon, bool aiming);
bool mv_system_is_accurate(const mv_system *system, const mv_state *state,
                           const mv_weapon_speed *weapon, bool aiming);

/* jump_subtick_fraction: -1 disables sub-tick correction; otherwise clamped to [0, 1]. */
mv_events mv_system_tick(const mv_system *system, mv_state *state, const mv_input_state *input,
                         const mv_weapon_speed *weapon, bool aiming, const mv_world *world,
                         float jump_subtick_fraction);

#ifdef __cplusplus
}
#endif
#endif
