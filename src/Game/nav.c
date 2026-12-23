#include "Game/nav.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define STRIKE_NAV_LOW_HEIGHT 0.5f
#define STRIKE_NAV_CLEARANCE 0.4f
#define STRIKE_NAV_NEAREST_RADIUS 6
#define STRIKE_NAV_SHORTCUT_LIMIT 14
#define STRIKE_NAV_HEAP_INITIAL_CAPACITY 512u

static int nav_cell(const strike_nav *nav, float value)
{
    int cell;
    if (!isfinite(value) || value <= -STRIKE_LEVEL_HALF_SIZE) return 0;
    if (value >= STRIKE_LEVEL_HALF_SIZE) return nav->size - 1;
    cell = (int)floorf(value + STRIKE_LEVEL_HALF_SIZE);
    if (cell < 0) cell = 0;
    if (cell >= nav->size) cell = nav->size - 1;
    return cell;
}

static bool reserve_heap(strike_nav *nav, size_t needed)
{
    size_t capacity;
    strike_nav_heap_node *new_heap;
    if (needed <= nav->heap_capacity) return true;
    capacity = nav->heap_capacity == 0 ? STRIKE_NAV_HEAP_INITIAL_CAPACITY : nav->heap_capacity;
    while (capacity < needed) {
        if (capacity > SIZE_MAX / 2u) return false;
        capacity *= 2u;
    }
    if (capacity > SIZE_MAX / sizeof(*new_heap)) return false;
    new_heap = (strike_nav_heap_node *)realloc(nav->heap, capacity * sizeof(*new_heap));
    if (new_heap == NULL) return false;
    nav->heap = new_heap;
    nav->heap_capacity = capacity;
    return true;
}

static bool heap_push(strike_nav *nav, float priority, int index)
{
    size_t child;
    strike_nav_heap_node node;
    if (!reserve_heap(nav, nav->heap_count + 1u)) return false;
    node.priority = priority;
    node.index = index;
    child = nav->heap_count++;
    while (child > 0u) {
        const size_t parent = (child - 1u) / 2u;
        if (nav->heap[parent].priority <= priority) break;
        nav->heap[child] = nav->heap[parent];
        child = parent;
    }
    nav->heap[child] = node;
    return true;
}

static strike_nav_heap_node heap_pop(strike_nav *nav)
{
    strike_nav_heap_node result = nav->heap[0];
    strike_nav_heap_node tail = nav->heap[--nav->heap_count];
    size_t parent = 0u;
    while (true) {
        const size_t left = parent * 2u + 1u;
        const size_t right = left + 1u;
        size_t child;
        if (left >= nav->heap_count) break;
        child = left;
        if (right < nav->heap_count &&
            nav->heap[right].priority < nav->heap[left].priority) child = right;
        if (nav->heap[child].priority >= tail.priority) break;
        nav->heap[parent] = nav->heap[child];
        parent = child;
    }
    if (nav->heap_count > 0u) nav->heap[parent] = tail;
    return result;
}

static void nearest_free(const strike_nav *nav, int *cell_x, int *cell_z)
{
    int radius;
    if (!strike_nav_is_blocked(nav, *cell_x, *cell_z)) return;
    for (radius = 1; radius <= STRIKE_NAV_NEAREST_RADIUS; ++radius) {
        int dz;
        for (dz = -radius; dz <= radius; ++dz) {
            int dx;
            for (dx = -radius; dx <= radius; ++dx) {
                const int x = *cell_x + dx;
                const int z = *cell_z + dz;
                if ((abs(dx) > abs(dz) ? abs(dx) : abs(dz)) != radius) continue;
                if (x < 0 || z < 0 || x >= nav->size || z >= nav->size) continue;
                if (strike_nav_is_blocked(nav, x, z)) continue;
                *cell_x = x;
                *cell_z = z;
                return;
            }
        }
    }
}

static bool line_clear(const strike_nav *nav, mv_vec3 a, mv_vec3 b)
{
    mv_vec3 direction = mv_vec3_sub(b, a);
    const float length = sqrtf(direction.x * direction.x + direction.z * direction.z);
    mv_vec3 perpendicular;
    const float offsets[3] = {-STRIKE_NAV_CLEARANCE, 0.0f, STRIKE_NAV_CLEARANCE};
    size_t offset_index;
    if (length < 0.01f) return true;
    direction.x /= length;
    direction.y = 0.0f;
    direction.z /= length;
    perpendicular = mv_vec3_make(-direction.z, 0.0f, direction.x);
    for (offset_index = 0; offset_index < 3u; ++offset_index) {
        mv_vec3 origin = mv_vec3_add(a, mv_vec3_scale(perpendicular, offsets[offset_index]));
        size_t box_index;
        origin.y = STRIKE_NAV_LOW_HEIGHT;
        for (box_index = 0; box_index < nav->low_box_count; ++box_index) {
            float distance = 0.0f;
            if (strike_ray_aabb(origin, direction, nav->low_boxes[box_index], &distance) &&
                distance < length) return false;
        }
    }
    return true;
}

static float heuristic(int x, int z, int goal_x, int goal_z)
{
    const float dx = (float)abs(x - goal_x);
    const float dz = (float)abs(z - goal_z);
    const float minimum = dx < dz ? dx : dz;
    /* Preserve the original C++ heuristic/diagonal cost tuning. */
    return dx + dz - 0.586f * minimum;
}

bool strike_nav_init(strike_nav *nav, strike_level *level)
{
    size_t count;
    if (nav == NULL || level == NULL) return false;
    memset(nav, 0, sizeof(*nav));
    nav->level = level;
    nav->size = STRIKE_NAV_MAX_SIZE;
    count = (size_t)nav->size * (size_t)nav->size;
    nav->cell_count = count;
    nav->blocked_cells = (uint8_t *)calloc(count, sizeof(*nav->blocked_cells));
    nav->cost = (float *)malloc(count * sizeof(*nav->cost));
    nav->parent = (int *)malloc(count * sizeof(*nav->parent));
    nav->seen = (uint32_t *)calloc(count, sizeof(*nav->seen));
    nav->closed = (uint32_t *)calloc(count, sizeof(*nav->closed));
    nav->reverse_path = (int *)malloc(count * sizeof(*nav->reverse_path));
    nav->path_points = (mv_vec3 *)malloc(count * sizeof(*nav->path_points));
    if (nav->blocked_cells == NULL || nav->cost == NULL || nav->parent == NULL ||
        nav->seen == NULL || nav->closed == NULL || nav->reverse_path == NULL ||
        nav->path_points == NULL) {
        strike_nav_destroy(nav);
        return false;
    }
    nav->initialized = true;
    if (!strike_nav_rebuild(nav)) {
        strike_nav_destroy(nav);
        return false;
    }
    return true;
}

bool strike_nav_rebuild(strike_nav *nav)
{
    size_t low_count = 0u;
    size_t i;
    size_t low_index = 0u;
    if (nav == NULL || !nav->initialized || nav->level == NULL) return false;
    for (i = 0u; i < nav->level->box_count; ++i) {
        const strike_aabb box = nav->level->boxes[i].box;
        if (box.min.y <= STRIKE_NAV_LOW_HEIGHT && box.max.y >= STRIKE_NAV_LOW_HEIGHT)
            ++low_count;
    }
    if (low_count > 0u) {
        strike_aabb *new_boxes;
        if (low_count > SIZE_MAX / sizeof(*new_boxes)) return false;
        new_boxes = (strike_aabb *)realloc(nav->low_boxes, low_count * sizeof(*new_boxes));
        if (new_boxes == NULL) return false;
        nav->low_boxes = new_boxes;
    } else {
        free(nav->low_boxes);
        nav->low_boxes = NULL;
    }
    nav->low_box_count = low_count;
    for (i = 0u; i < nav->level->box_count; ++i) {
        const strike_aabb box = nav->level->boxes[i].box;
        if (box.min.y <= STRIKE_NAV_LOW_HEIGHT && box.max.y >= STRIKE_NAV_LOW_HEIGHT)
            nav->low_boxes[low_index++] = box;
    }

    memset(nav->blocked_cells, 0, nav->cell_count * sizeof(*nav->blocked_cells));
    for (int z = 0; z < nav->size; ++z) {
        for (int x = 0; x < nav->size; ++x) {
            const float x0 = (float)x - STRIKE_LEVEL_HALF_SIZE;
            const float z0 = (float)z - STRIKE_LEVEL_HALF_SIZE;
            strike_aabb probe;
            probe.min = mv_vec3_make(x0 - STRIKE_NAV_CLEARANCE,
                                     STRIKE_LEVEL_STEP_HEIGHT + 0.05f,
                                     z0 - STRIKE_NAV_CLEARANCE);
            probe.max = mv_vec3_make(x0 + 1.4f, 1.0f, z0 + 1.4f);
            nav->blocked_cells[(size_t)z * (size_t)nav->size + (size_t)x] =
                strike_level_overlaps_any(nav->level, probe) ? 1u : 0u;
        }
    }
    nav->stamp = 0u;
    memset(nav->seen, 0, nav->cell_count * sizeof(*nav->seen));
    memset(nav->closed, 0, nav->cell_count * sizeof(*nav->closed));
    nav->heap_count = 0u;
    return true;
}

void strike_nav_destroy(strike_nav *nav)
{
    if (nav == NULL) return;
    free(nav->blocked_cells);
    free(nav->low_boxes);
    free(nav->cost);
    free(nav->parent);
    free(nav->seen);
    free(nav->closed);
    free(nav->heap);
    free(nav->reverse_path);
    free(nav->path_points);
    memset(nav, 0, sizeof(*nav));
}

int strike_nav_size(const strike_nav *nav)
{
    return nav != NULL && nav->initialized ? nav->size : 0;
}

bool strike_nav_is_blocked(const strike_nav *nav, int cell_x, int cell_z)
{
    if (nav == NULL || !nav->initialized || cell_x < 0 || cell_z < 0 ||
        cell_x >= nav->size || cell_z >= nav->size) return true;
    return nav->blocked_cells[(size_t)cell_z * (size_t)nav->size + (size_t)cell_x] != 0u;
}

size_t strike_nav_find_path(strike_nav *nav, mv_vec3 from, mv_vec3 to,
                            mv_vec3 *out_points, size_t capacity)
{
    int start_x;
    int start_z;
    int goal_x;
    int goal_z;
    int start;
    int goal;
    bool found = false;
    size_t reverse_count = 0u;
    size_t point_count = 0u;
    size_t output_count = 0u;
    size_t i;
    if (nav == NULL || !nav->initialized || nav->level == NULL ||
        out_points == NULL || capacity == 0u ||
        !isfinite(from.x) || !isfinite(from.z) || !isfinite(to.x) || !isfinite(to.z)) return 0u;

    start_x = nav_cell(nav, from.x);
    start_z = nav_cell(nav, from.z);
    goal_x = nav_cell(nav, to.x);
    goal_z = nav_cell(nav, to.z);
    nearest_free(nav, &start_x, &start_z);
    nearest_free(nav, &goal_x, &goal_z);
    start = start_z * nav->size + start_x;
    goal = goal_z * nav->size + goal_x;

    ++nav->stamp;
    if (nav->stamp == 0u) {
        memset(nav->seen, 0, nav->cell_count * sizeof(*nav->seen));
        memset(nav->closed, 0, nav->cell_count * sizeof(*nav->closed));
        nav->stamp = 1u;
    }
    nav->heap_count = 0u;
    nav->seen[start] = nav->stamp;
    nav->cost[start] = 0.0f;
    nav->parent[start] = -1;
    if (!heap_push(nav, heuristic(start_x, start_z, goal_x, goal_z), start)) return 0u;

    while (nav->heap_count > 0u) {
        const strike_nav_heap_node node = heap_pop(nav);
        const int current = node.index;
        int current_x;
        int current_z;
        if (nav->closed[current] == nav->stamp) continue;
        nav->closed[current] = nav->stamp;
        if (current == goal) {
            found = true;
            break;
        }
        current_x = current % nav->size;
        current_z = current / nav->size;
        for (int dz = -1; dz <= 1; ++dz) {
            for (int dx = -1; dx <= 1; ++dx) {
                int x;
                int z;
                int next;
                float next_cost;
                float old_cost;
                if (dx == 0 && dz == 0) continue;
                x = current_x + dx;
                z = current_z + dz;
                if (x < 0 || z < 0 || x >= nav->size || z >= nav->size ||
                    strike_nav_is_blocked(nav, x, z)) continue;
                /* Do not cut diagonal corners through two touching obstacles. */
                if (dx != 0 && dz != 0 &&
                    (strike_nav_is_blocked(nav, current_x + dx, current_z) ||
                     strike_nav_is_blocked(nav, current_x, current_z + dz))) continue;
                next = z * nav->size + x;
                next_cost = nav->cost[current] + ((dx != 0 && dz != 0) ? 1.414f : 1.0f);
                old_cost = nav->seen[next] == nav->stamp ? nav->cost[next] : FLT_MAX;
                if (next_cost < old_cost) {
                    const float priority = next_cost + heuristic(x, z, goal_x, goal_z);
                    nav->seen[next] = nav->stamp;
                    nav->cost[next] = next_cost;
                    nav->parent[next] = current;
                    if (!heap_push(nav, priority, next)) return 0u;
                }
            }
        }
    }
    if (!found) return 0u;

    for (int current = goal; current != -1; current = nav->parent[current]) {
        if (reverse_count >= nav->cell_count) return 0u;
        nav->reverse_path[reverse_count++] = current;
    }
    if (reverse_count == 0u) return 0u;
    point_count = reverse_count;
    for (i = 0u; i < reverse_count; ++i) {
        const int cell = nav->reverse_path[reverse_count - 1u - i];
        nav->path_points[i] = mv_vec3_make(
            (float)(cell % nav->size) + 0.5f - STRIKE_LEVEL_HALF_SIZE,
            0.0f,
            (float)(cell / nav->size) + 0.5f - STRIKE_LEVEL_HALF_SIZE);
    }
    nav->path_points[0] = from;
    nav->path_points[point_count - 1u] = mv_vec3_make(to.x, 0.0f, to.z);
    {
        const int target_cell_x = nav_cell(nav, to.x);
        const int target_cell_z = nav_cell(nav, to.z);
        if (strike_nav_is_blocked(nav, target_cell_x, target_cell_z)) {
            const size_t replacement = point_count >= 2u ? point_count - 2u : 0u;
            nav->path_points[point_count - 1u] = nav->path_points[replacement];
        }
    }

    /* Greedy path straightening, limited to 14 grid steps just like the C++ port. */
    {
        size_t index = 0u;
        while (index + 1u < point_count) {
            size_t next = point_count - 1u;
            const size_t limit = index + STRIKE_NAV_SHORTCUT_LIMIT;
            if (next > limit) next = limit;
            while (next > index + 1u &&
                   !line_clear(nav, nav->path_points[index], nav->path_points[next])) --next;
            if (output_count < capacity) out_points[output_count] = nav->path_points[next];
            ++output_count;
            index = next;
        }
    }
    return output_count < capacity ? output_count : capacity;
}

bool strike_nav_raycast_callback(void *context, mv_vec3 origin, mv_vec3 direction,
                                 float max_distance, float *hit_distance)
{
    const strike_nav *nav = (const strike_nav *)context;
    if (nav == NULL || !nav->initialized || nav->level == NULL) return false;
    return strike_level_raycast(nav->level, origin, direction, max_distance, hit_distance);
}

void strike_nav_move_callback(void *context, mv_vec3 *position, mv_vec3 *velocity,
                              float radius, float height, float dt)
{
    strike_nav *nav = (strike_nav *)context;
    if (nav == NULL || !nav->initialized || nav->level == NULL) return;
    (void)strike_level_move(nav->level, position, velocity, radius, height, dt);
}

size_t strike_nav_find_path_callback(void *context, mv_vec3 from, mv_vec3 to,
                                     mv_vec3 *out_points, size_t capacity)
{
    return strike_nav_find_path((strike_nav *)context, from, to, out_points, capacity);
}
