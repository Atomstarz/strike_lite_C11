#ifndef STRIKE_GAME_PLAYER_H
#define STRIKE_GAME_PLAYER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "Game/weapon.h"
#include "Movement/movement_system.h"

#ifdef __cplusplus
extern "C" {
#endif

#define STRIKE_PLAYER_UNITS_PER_METER 40.0f
#define STRIKE_PLAYER_MAX_WEAPONS STRIKE_WEAPON_MAX_DEFS

typedef struct strike_player_view_input {
    float look_x;
    float look_y;
    bool quiet;
} strike_player_view_input;

typedef struct strike_player {
    /* World-space values exposed to gameplay are in metres and metres/second. */
    mv_vec3 pos;
    mv_vec3 vel;
    float yaw;
    float pitch;
    float punch_pitch;
    float punch_yaw;
    float pending_pitch, pending_yaw; /* Радианы, ещё не переданные камере. */
    float recoil_scale, base_scale, move_scale, hurt_scale;
    float landing, recoil_return;
    float slow, acceleration, takeoff_y, jump_height;
    bool tracking_jump;
    float hp;
    bool on_ground;
    bool crouching;
    bool quiet;
    float noise;

    int current;
    bool scoped;
    bool frozen;
    bool kit;
    float armor;
    bool helmet;

    strike_weapon weapons[STRIKE_PLAYER_MAX_WEAPONS];
    bool owned[STRIKE_PLAYER_MAX_WEAPONS];
    size_t weapon_count;

    mv_system movement;
    mv_state movement_state;
    float crouch_amount;
    int land_noise_ticks;
    bool walk_held;
} strike_player;

void strike_player_init(strike_player *player, const mv_config *movement_config);
void strike_player_set_movement_config(strike_player *player, const mv_config *movement_config);
float strike_player_tick_dt(const strike_player *player);
void strike_player_set_loadout(strike_player *player, const strike_weapon_catalog *catalog,
                               uint64_t rng_seed);
void strike_player_reset_loadout(strike_player *player);
void strike_player_reset(strike_player *player, mv_vec3 spawn_position);

void strike_player_take_damage(strike_player *player, float damage);
void strike_player_add_punch(strike_player *player, strike_vec2 pitch_yaw_degrees);
void strike_player_switch_to(strike_player *player, int index);
void strike_player_give_weapon(strike_player *player, int index);
void strike_player_select_slot(strike_player *player, int slot_type);
void strike_player_next_owned(strike_player *player);

bool strike_player_alive(const strike_player *player);
float strike_player_height(const strike_player *player);
float strike_player_speed2d(const strike_player *player);
float strike_player_spread_degrees(const strike_player *player);
float strike_player_max_speed_now(const strike_player *player);
mv_vec3 strike_player_eye_position(const strike_player *player);
mv_vec3 strike_player_aim_direction(const strike_player *player);
float strike_player_view_yaw(const strike_player *player);
float strike_player_view_pitch(const strike_player *player);
strike_weapon *strike_player_weapon(strike_player *player);
const strike_weapon *strike_player_weapon_const(const strike_player *player);

/* Независимый от частоты симуляции поворот камеры. */
void strike_player_look(strike_player *player,strike_player_view_input input,
                        float sensitivity_degrees_per_pixel,bool invert_y);
void strike_player_update_view(strike_player *player, strike_player_view_input input,
                               float dt, float sensitivity_degrees_per_pixel, bool invert_y);

/* Called once per fixed movement tick. Collision callbacks receive movement units (40 u = 1 m). */
mv_events strike_player_tick(strike_player *player, const mv_input_state *input,
                             const mv_world *world, float jump_subtick_fraction);

#ifdef __cplusplus
}
#endif
#endif
