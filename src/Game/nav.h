#ifndef STRIKE_GAME_NAV_H
#define STRIKE_GAME_NAV_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "Game/level.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The original maps occupy a 64 x 64 metre square with one-metre nav cells. */
#define STRIKE_NAV_CELL_SIZE 1.0f
#define STRIKE_NAV_MAX_SIZE ((int)(2.0f * STRIKE_LEVEL_HALF_SIZE))

typedef struct strike_nav_heap_node {
    float priority;
    int index;
} strike_nav_heap_node;

/*
 * A* navigation grid ported from the original C++ Nav class.
 *
 * find_path reuses mutable scratch buffers and is therefore not thread-safe;
 * call it from the game/main thread, as the original implementation did.
 * The Level pointer must remain valid for the lifetime of this object. If a
 * map is rebuilt in-place, call strike_nav_rebuild afterwards.
 */
typedef struct strike_nav {
    strike_level *level;
    int size;
    size_t cell_count;
    uint8_t *blocked_cells;
    strike_aabb *low_boxes;
    size_t low_box_count;
    float *cost;
    int *parent;
    uint32_t *seen;
    uint32_t *closed;
    uint32_t stamp;
    strike_nav_heap_node *heap;
    size_t heap_count;
    size_t heap_capacity;
    int *reverse_path;
    mv_vec3 *path_points;
    bool initialized;
} strike_nav;

bool strike_nav_init(strike_nav *nav, strike_level *level);
bool strike_nav_rebuild(strike_nav *nav);
void strike_nav_destroy(strike_nav *nav);

int strike_nav_size(const strike_nav *nav);
bool strike_nav_is_blocked(const strike_nav *nav, int cell_x, int cell_z);

/* Writes a path without its start point. Returns the number of points written. */
size_t strike_nav_find_path(strike_nav *nav, mv_vec3 from, mv_vec3 to,
                            mv_vec3 *out_points, size_t capacity);

/* Enemy-world adapters use the Nav context for both Level and path queries. */
bool strike_nav_raycast_callback(void *context, mv_vec3 origin, mv_vec3 direction,
                                 float max_distance, float *hit_distance);
void strike_nav_move_callback(void *context, mv_vec3 *position, mv_vec3 *velocity,
                              float radius, float height, float dt);
size_t strike_nav_find_path_callback(void *context, mv_vec3 from, mv_vec3 to,
                                     mv_vec3 *out_points, size_t capacity);

#ifdef __cplusplus
}
#endif
#endif
