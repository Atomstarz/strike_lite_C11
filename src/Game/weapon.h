#ifndef STRIKE_GAME_WEAPON_H
#define STRIKE_GAME_WEAPON_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "Math/rng.h"
#include "Movement/movement_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define STRIKE_WEAPON_MAX_DEFS 32
#define STRIKE_WEAPON_PATTERN_MAX 60
#define STRIKE_WEAPON_ID_CAP 32
#define STRIKE_WEAPON_NAME_CAP 64
#define STRIKE_WEAPON_VISUAL_CAP 32
#define STRIKE_WEAPON_PATH_CAP 160

typedef struct strike_vec2 { float x, y; } strike_vec2;

typedef struct strike_weapon_def {
    char id[STRIKE_WEAPON_ID_CAP];
    char name[STRIKE_WEAPON_NAME_CAP];
    char visual[STRIKE_WEAPON_VISUAL_CAP];
    char model[STRIKE_WEAPON_PATH_CAP];
    char texture[STRIKE_WEAPON_PATH_CAP];

    float damage, head_mul, interval;
    float chest_mul, stomach_mul, arm_mul, leg_mul;
    float recovery, return_rate, kick_scale, air_spread, landing_spread;
    int mag_size, reserve;
    float reload_time;
    bool automatic;
    float base_spread, move_spread, spray_inc, max_spray, range;
    bool melee;
    float backstab, zoom_fov, hip_spread;
    int sound; /* 0 pistol, 1 rifle, 2 sniper, 3 knife */
    int price;
    int slot; /* 0 primary, 1 secondary, 2 melee */
    int team; /* 0 both, 1 attack, 2 defend */
    int kill_reward;
    float max_speed, max_speed_scoped;
    float pen_power, range_mod, armor_pen;
    mv_vec3 offset, rotation;
    float scale;

    strike_vec2 pattern[STRIKE_WEAPON_PATTERN_MAX];
    size_t pattern_count;
} strike_weapon_def;

typedef struct strike_weapon_catalog {
    strike_weapon_def items[STRIKE_WEAPON_MAX_DEFS];
    size_t count;
} strike_weapon_catalog;

typedef struct strike_weapon {
    strike_weapon_def def;
    int mag;
    int reserve;
    float cooldown, cadence_credit;
    float reload_timer;
    float since_shot;
    float since_equip;
    float equip_duration;
    float inspect_timer;
    float inspect_duration;
    float trick_spin_timer;
    bool reloading, empty_reload;
    unsigned inspections, swings;
    int spray_index;
    float bloom;
    strike_vec2 last_recoil;
    strike_rng rng;
} strike_weapon;

void strike_weapon_def_default(strike_weapon_def *definition, const char *id);
void strike_weapon_catalog_default(strike_weapon_catalog *catalog);
/* Loads a version-4 weapons.cfg. Missing/old files are replaced with built-in defaults. */
bool strike_weapon_catalog_load(strike_weapon_catalog *catalog, const char *path);
const strike_weapon_def *strike_weapon_find(const strike_weapon_catalog *catalog, const char *id);
mv_weapon_speed strike_weapon_movement_speed(const strike_weapon_def *definition);

void strike_weapon_init(strike_weapon *weapon, const strike_weapon_def *definition, uint64_t rng_seed);
void strike_weapon_seed(strike_weapon *weapon, uint64_t rng_seed);
void strike_weapon_update(strike_weapon *weapon, float dt);
void strike_weapon_profiles(strike_weapon_catalog *catalog,const char *path);
float strike_weapon_bloom(const strike_weapon *w);
bool strike_weapon_prepare(strike_weapon *weapon);
void strike_weapon_commit(strike_weapon *weapon);
bool strike_weapon_fire(strike_weapon *weapon);
bool strike_weapon_start_reload(strike_weapon *weapon);
void strike_weapon_cancel_reload(strike_weapon *weapon);
void strike_weapon_start_inspect(strike_weapon *weapon);
void strike_weapon_start_trick_spin(strike_weapon *weapon);
void strike_weapon_cancel_inspect(strike_weapon *weapon);
void strike_weapon_equip(strike_weapon *weapon);
void strike_weapon_refill(strike_weapon *weapon);

float strike_weapon_reload_progress(const strike_weapon *weapon);
float strike_weapon_equip_progress(const strike_weapon *weapon);
float strike_weapon_inspect_progress(const strike_weapon *weapon);
float strike_weapon_trick_spin_progress(const strike_weapon *weapon);
bool strike_weapon_inspecting(const strike_weapon *weapon);
bool strike_weapon_trick_spinning(const strike_weapon *weapon);

#ifdef __cplusplus
}
#endif
#endif
