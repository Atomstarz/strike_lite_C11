#ifndef STRIKE_MOVEMENT_TYPES_H
#define STRIKE_MOVEMENT_TYPES_H

#include <stdbool.h>
#include <stdint.h>
#include "Movement/move_math.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct mv_input_state {
    bool forward, back, left, right;
    bool jump_held, jump_pressed, jump_throw_pressed;
    bool crouch_held, walk_held;
    bool attack1_held, attack2_held;
    bool climbing;
    mv_vec3 climb_velocity;
} mv_input_state;

typedef struct mv_hull {
    float half_width;
    float height;
} mv_hull;

typedef struct mv_move_result {
    mv_vec3 pos, vel;
    bool on_ground;
    mv_vec3 ground_normal;
    bool hit_ceiling, hit_wall;
} mv_move_result;

typedef struct mv_world {
    void *context;
    mv_move_result (*move_character)(void *context, mv_vec3 pos, mv_vec3 vel,
                                     float dt, mv_hull hull, uint32_t flags);
    bool (*is_free)(void *context, mv_vec3 pos, mv_hull hull);
} mv_world;

enum { MV_MOVE_NONE = 0u };

typedef struct mv_weapon_speed {
    const char *id;
    const char *name;
    float max_speed;
    float max_speed_scoped;
    bool is_melee;
} mv_weapon_speed;

typedef struct mv_state {
    mv_vec3 pos, vel;
    float yaw;
    bool on_ground, ducked, air_lift;
    /* Секунды удержания, нагрузка и доля подъёма от 0 до 1. */
    float duck_seconds, duck_load, rise_fraction, rise_seconds;
    int ground_ticks, air_ticks, land_ticks;
    bool land_pending;
    int bhop_chain, jump_cooldown, jump_buffer, jump_throw_ticks;
    uint32_t tick;
} mv_state;

typedef struct mv_events {
    bool jumped, landed, bhop_chained, bhop_penalty, release_attack;
    float fall_speed, speed2d;
} mv_events;

void mv_state_init(mv_state *state);

#ifdef __cplusplus
}
#endif
#endif
