#ifndef STRIKE_GAME_ENEMY_H
#define STRIKE_GAME_ENEMY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "Math/rng.h"
#include "Math/geometry.h"
#include "Movement/move_math.h"

#ifdef __cplusplus
extern "C" {
#endif

#define STRIKE_ENEMY_PATH_MAX 256

typedef enum strike_hitgroup {
    HIT_CHEST, HIT_HEAD, HIT_STOMACH, HIT_ARM_L, HIT_ARM_R,
    HIT_LEG_L, HIT_LEG_R, HIT_ZONE_COUNT
} strike_hitgroup;

strike_aabb strike_zone_box(strike_hitgroup group, bool duck);
bool strike_trace_body(mv_vec3 feet, float yaw, bool duck, mv_vec3 origin,
                       mv_vec3 dir, float limit, float *distance, strike_hitgroup *zone);

/* Potential opponent supplied by the game/match layer. id=0 is normally the player. */
typedef struct strike_target_info {
    int id;
    mv_vec3 pos;
    mv_vec3 eye;
    bool crouching;
    float noise, yaw;
} strike_target_info;

typedef struct strike_enemy_event {
    bool fired;
    bool hit;
    float damage;
    mv_vec3 from;
    mv_vec3 to;
    int target_id;
    strike_hitgroup group;
    float target_distance; /* До цели за возможной преградой. */
} strike_enemy_event;

typedef enum strike_enemy_state {
    STRIKE_ENEMY_IDLE = 0,
    STRIKE_ENEMY_PATROL,
    STRIKE_ENEMY_CHASE,
    STRIKE_ENEMY_ATTACK,
    STRIKE_ENEMY_DEAD
} strike_enemy_state;

/* The map/nav layer is injected through callbacks; no Level/Nav C++ objects are required. */
typedef struct strike_enemy_world {
    void *context;
    /* Return true when the ray hits geometry before max_distance. */
    bool (*raycast)(void *context, mv_vec3 origin, mv_vec3 direction,
                    float max_distance, float *hit_distance);
    /* Update feet position and velocity using the same collision rules as the player. */
    void (*move_character)(void *context, mv_vec3 *position, mv_vec3 *velocity,
                           float radius, float height, float dt);
    /* Write a path (without the start point) and return the number of written points. */
    size_t (*find_path)(void *context, mv_vec3 from, mv_vec3 to,
                        mv_vec3 *out_points, size_t capacity);
} strike_enemy_world;

typedef struct strike_enemy {
    mv_vec3 pos;
    mv_vec3 vel;
    float yaw;
    float hp;
    strike_enemy_state state;
    float hit_flash, slow;
    float dead_time;
    float flash;

    int team;
    int id;
    float armor;
    bool helmet, crouching;
    int money;
    bool rifle;
    bool kit;

    mv_vec3 goal;
    bool has_goal;
    bool hold;
    float look_yaw;
    float act_t;

    float skill;
    float fire_timer;
    float lose_timer;
    float strafe_timer;
    float stuck;
    float repath_timer;
    float noise_timer;
    float speed_now;
    float idle_timer;
    int burst_left;
    int strafe_dir;
    int path_index;
    bool have_last;
    float side_sign;
    mv_vec3 last_known;
    mv_vec3 path_goal;
    mv_vec3 path[STRIKE_ENEMY_PATH_MAX];
    size_t path_count;
    strike_rng rng;
} strike_enemy;

void strike_enemy_init(strike_enemy *enemy, mv_vec3 spawn, float skill,
                       int team, int id, uint64_t rng_seed);
void strike_enemy_respawn(strike_enemy *enemy, mv_vec3 position, float yaw);
void strike_enemy_set_skill(strike_enemy *enemy, float skill);
strike_enemy_event strike_enemy_update(strike_enemy *enemy, float dt,
                                       const strike_enemy_world *world,
                                       const strike_target_info *targets,
                                       size_t target_count);
bool strike_enemy_take_damage(strike_enemy *enemy, float damage, mv_vec3 from);
bool strike_enemy_ray_hit(const strike_enemy *enemy, mv_vec3 origin, mv_vec3 direction,
                          float max_distance, float *distance_out, bool *head_out);

bool strike_enemy_alive(const strike_enemy *enemy);
mv_vec3 strike_enemy_eye_position(const strike_enemy *enemy);
mv_vec3 strike_enemy_forward(const strike_enemy *enemy);
mv_vec3 strike_enemy_gun_position(const strike_enemy *enemy);
float strike_enemy_noise(const strike_enemy *enemy);

#ifdef __cplusplus
}
#endif
#endif
