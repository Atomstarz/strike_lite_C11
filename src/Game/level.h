#ifndef STRIKE_GAME_LEVEL_H
#define STRIKE_GAME_LEVEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "Math/geometry.h"
#include "Math/rng.h"

#ifdef __cplusplus
extern "C" {
#endif

#define STRIKE_LEVEL_HALF_SIZE 32.0f
#define STRIKE_LEVEL_STEP_HEIGHT 0.45f
#define STRIKE_LEVEL_MAP_COUNT 10

typedef enum strike_material {
    STRIKE_MAT_FLOOR = 0,
    STRIKE_MAT_CONCRETE = 1,
    STRIKE_MAT_WOOD = 2,
    STRIKE_MAT_METAL = 3,
    STRIKE_MAT_PLASTER = 4
} strike_material;

static inline float strike_material_penetration(strike_material material)
{
    switch (material) {
        case STRIKE_MAT_WOOD: return 0.78f;
        case STRIKE_MAT_PLASTER: return 0.55f;
        case STRIKE_MAT_METAL: return 0.35f;
        default: return 0.0f;
    }
}

typedef struct strike_level_box {
    strike_aabb box;
    mv_vec3 color; /* RGB in the original 0..255 range. */
    strike_material material;
    float slope; /* высота на метр вдоль -Z, ноль для обычного блока */
} strike_level_box;

typedef struct strike_ray_box_hit {
    float t_in;
    float t_out;
    size_t box_index;
} strike_ray_box_hit;

typedef struct strike_zone {
    mv_vec3 pos;
    float radius;
} strike_zone;

typedef struct strike_atmosphere {
    mv_vec3 sun;
    mv_vec3 fog;       /* normalized RGB */
    mv_vec3 sky_top;   /* normalized RGB */
    float fog_near;
    float fog_far;
} strike_atmosphere;

typedef enum strike_map_id {
    STRIKE_MAP_CITADEL = 0,
    STRIKE_MAP_DEPOT = 1,
    STRIKE_MAP_SILO = 2,
    STRIKE_MAP_OBELISK = 3,
    STRIKE_MAP_FOUNDRY = 4, STRIKE_MAP_FREIGHT, STRIKE_MAP_BASTION, STRIKE_MAP_RELAY, STRIKE_MAP_RANGE, STRIKE_MAP_BOXES
} strike_map_id;

/* Лестница на грани, обращённой к +Z. Нулевая высота отключает её. */
typedef struct strike_ladder { float x,z,top; } strike_ladder;

typedef struct strike_level {
    strike_ladder ladder;
    strike_level_box *boxes;
    strike_ray_box_hit *shot_hits; /* Буфер карты для последовательной трассировки. */
    size_t box_count;
    size_t box_capacity;
    size_t core_index;
    bool has_core;
    bool build_failed;

    strike_atmosphere atmosphere;
    mv_vec3 attack_spawn[5];
    mv_vec3 defense_spawn[5];
    strike_zone site_a;
    strike_zone site_b;
    strike_zone push_zone;
    mv_vec3 hold_defuse[5];
    mv_vec3 hold_push[5];
    mv_vec3 hold_core[5];
    mv_vec3 attack_core[3];

    strike_map_id map_id;
    strike_rng rng;
} strike_level;

const char *strike_level_map_name(int map_id);
bool strike_level_init(strike_level *level, int map_id, uint64_t random_seed);
void strike_level_destroy(strike_level *level);

bool strike_level_add_box(strike_level *level, float center_x, float center_z,
                          float size_x, float size_z, float height,
                          strike_material material, mv_vec3 color);
bool strike_level_add_box_y(strike_level *level, float x0, float y0, float z0,
                            float x1, float y1, float z1,
                            strike_material material, mv_vec3 color);
bool strike_level_add_ramp(strike_level *level,float x0,float x1,float top_z,float foot_z,
                           float height,strike_material material,mv_vec3 color);
bool strike_level_snap_down(const strike_level *level,mv_vec3 *pos,float radius);
bool strike_level_add_stairs(strike_level *level, float x0, float x1,
                             float z_start, float direction_z, int steps,
                             strike_material material, mv_vec3 color);

bool strike_level_overlaps_any(const strike_level *level, strike_aabb area);
bool strike_level_move(strike_level *level, mv_vec3 *position, mv_vec3 *velocity,
                       float radius, float height, float dt);
bool strike_level_raycast(const strike_level *level, mv_vec3 origin, mv_vec3 direction,
                          float max_distance, float *distance_out);
float strike_wall_retention(strike_material material,float thickness,float power);
float strike_cover_retention(strike_level *level,mv_vec3 from,mv_vec3 dir,float distance,float power);
size_t strike_level_ray_boxes(const strike_level *level, mv_vec3 origin, mv_vec3 direction,
                              float max_distance, strike_ray_box_hit *hits, size_t capacity);
mv_vec3 strike_level_random_open_point(strike_level *level);

/* C callback adapters for the enemy/player world interfaces. */
bool strike_level_raycast_callback(void *context, mv_vec3 origin, mv_vec3 direction,
                                   float max_distance, float *hit_distance);
void strike_level_move_callback(void *context, mv_vec3 *position, mv_vec3 *velocity,
                                float radius, float height, float dt);

#ifdef __cplusplus
}
#endif
#endif
