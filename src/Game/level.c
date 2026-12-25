#include "Game/level.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

bool strike_level_build_map(strike_level *level, int map_id);

const char *strike_level_map_name(int map_id)
{
    switch (map_id) {
        case STRIKE_MAP_DEPOT: return "Depot";
        case STRIKE_MAP_SILO: return "Silo";
        case STRIKE_MAP_FREIGHT: return "Freight";
        case STRIKE_MAP_BASTION: return "Bastion";
        case STRIKE_MAP_RELAY: return "Relay";
        case STRIKE_MAP_BOXES: return "Boxes";
        case STRIKE_MAP_RANGE: return "Range";
        case STRIKE_MAP_FOUNDRY: return "Foundry";
        case STRIKE_MAP_OBELISK: return "Obelisk";
        default: return "Citadel";
    }
}

static bool reserve_boxes(strike_level *level, size_t needed)
{
    size_t capacity;
    strike_level_box *new_boxes;
    if (level == NULL) return false;
    if (needed <= level->box_capacity) return true;
    capacity = level->box_capacity == 0 ? 64 : level->box_capacity;
    while (capacity < needed) {
        if (capacity > SIZE_MAX / 2) return false;
        capacity *= 2;
    }
    if (capacity > SIZE_MAX / sizeof(*new_boxes)) return false;
    new_boxes = (strike_level_box *)realloc(level->boxes, capacity * sizeof(*new_boxes));
    if (new_boxes == NULL) return false;
    level->boxes = new_boxes;
    if(capacity>SIZE_MAX/sizeof(*level->shot_hits))return false;
    strike_ray_box_hit *hits=realloc(level->shot_hits,capacity*sizeof *hits);
    if(!hits)return false;
    level->shot_hits=hits;
    level->box_capacity = capacity;
    return true;
}

void strike_level_destroy(strike_level *level)
{
    if (level == NULL) return;
    free(level->shot_hits);
    free(level->boxes);
    memset(level, 0, sizeof(*level));
}

bool strike_level_init(strike_level *level, int map_id, uint64_t random_seed)
{
    if (level == NULL) return false;
    memset(level, 0, sizeof(*level));
    level->core_index = 0;
    level->atmosphere.sun = mv_vec3_make(-0.42f, -0.80f, -0.43f);
    level->atmosphere.fog = mv_vec3_make(178.0f / 255.0f, 202.0f / 255.0f, 226.0f / 255.0f);
    level->atmosphere.sky_top = mv_vec3_make(86.0f / 255.0f, 124.0f / 255.0f, 184.0f / 255.0f);
    level->atmosphere.fog_near = 22.0f;
    level->atmosphere.fog_far = 78.0f;
    level->map_id = (map_id >= 0 && map_id < STRIKE_LEVEL_MAP_COUNT)
        ? (strike_map_id)map_id : STRIKE_MAP_CITADEL;
    strike_rng_seed(&level->rng, random_seed);
    if (!strike_level_build_map(level, (int)level->map_id)) {
        strike_level_destroy(level);
        return false;
    }
    if (level->build_failed || level->box_count == 0) {
        strike_level_destroy(level);
        return false;
    }
    return true;
}

bool strike_level_add_box(strike_level *level, float center_x, float center_z,
                          float size_x, float size_z, float height,
                          strike_material material, mv_vec3 color)
{
    strike_aabb box;
    strike_level_box *entry;
    if (level == NULL || !isfinite(center_x) || !isfinite(center_z) ||
        !isfinite(size_x) || !isfinite(size_z) || !isfinite(height) ||
        size_x < 0.0f || size_z < 0.0f || height < 0.0f ||
        !isfinite(color.x) || !isfinite(color.y) || !isfinite(color.z)) return false;
    if (!reserve_boxes(level, level->box_count + 1)) { level->build_failed = true; return false; }
    box.min = mv_vec3_make(center_x - size_x * 0.5f, 0.0f, center_z - size_z * 0.5f);
    box.max = mv_vec3_make(center_x + size_x * 0.5f, height, center_z + size_z * 0.5f);
    entry = &level->boxes[level->box_count++];
    entry->slope=0;
    entry->box = box;
    entry->color = color;
    entry->material = material;
    return true;
}

bool strike_level_add_box_y(strike_level *level, float x0, float y0, float z0,
                            float x1, float y1, float z1,
                            strike_material material, mv_vec3 color)
{
    strike_level_box *entry;
    if (level == NULL || !isfinite(x0) || !isfinite(y0) || !isfinite(z0) ||
        !isfinite(x1) || !isfinite(y1) || !isfinite(z1) ||
        !isfinite(color.x) || !isfinite(color.y) || !isfinite(color.z) ||
        x0 > x1 || y0 > y1 || z0 > z1) return false;
    if (!reserve_boxes(level, level->box_count + 1)) { level->build_failed = true; return false; }
    entry = &level->boxes[level->box_count++];
    entry->slope=0;
    entry->box.min = mv_vec3_make(x0, y0, z0);
    entry->box.max = mv_vec3_make(x1, y1, z1);
    entry->color = color;
    entry->material = material;
    return true;
}

bool strike_level_add_ramp(strike_level *level,float x0,float x1,float top_z,float foot_z,
                           float height,strike_material material,mv_vec3 color)
{
    float run=foot_z-top_z;
    if(!isfinite(run) || run<=0 || x1<=x0 || height<=0 || height>run)return false;
    if(!strike_level_add_box_y(level,x0,0,top_z,x1,height,foot_z,material,color))return false;
    level->boxes[level->box_count-1].slope=height/run;
    return true;
}

/* Для корпуса с плоской подошвой опорой служит верхняя точка под его краем. */
static strike_aabb hull_box(const strike_level_box *b,float front_z)
{
    strike_aabb box=b->box;
    if(b->slope>0 && front_z>box.min.z)
        box.max.y=fmaxf(0,(box.max.z-front_z)*b->slope);
    return box;
}

/* Пересечение ограничивающего параллелепипеда с полупространством под скатом.
   Для видимости и пробития вычисляется один и тот же отрезок. */
static bool span(const strike_level_box *b,mv_vec3 o,mv_vec3 d,float *enter,float *exit_t)
{
    if(!strike_ray_aabb_span(o,d,b->box,enter,exit_t))return false;
    if(!b->slope)return true;
    float offset=o.y+(o.z-b->box.max.z)*b->slope;
    float rate=d.y+d.z*b->slope;
    if(fabsf(rate)<1.e-8f)return offset<=0;
    float t=-offset/rate;
    if(rate<0)*enter=fmaxf(*enter,t);
    else *exit_t=fminf(*exit_t,t);
    return *enter<=*exit_t;
}

bool strike_level_snap_down(const strike_level *level,mv_vec3 *pos,float radius)
{
    float support=0;
    for(size_t i=0;i<level->box_count;i++){
        strike_aabb b=hull_box(&level->boxes[i],pos->z-radius);
        if(b.max.y>pos->y || b.max.y<=support)continue;
        if(pos->x+radius>b.min.x && pos->x-radius<b.max.x &&
           pos->z+radius>b.min.z && pos->z-radius<b.max.z)support=b.max.y;
    }
    if(pos->y-support>STRIKE_LEVEL_STEP_HEIGHT || pos->y<support)return false;
    pos->y=support;
    return true;
}

bool strike_level_add_stairs(strike_level *level, float x0, float x1,
                             float z_start, float direction_z, int steps,
                             strike_material material, mv_vec3 color)
{
    const float run = 0.75f;
    const float rise = 0.4f;
    float z_end;
    int i;
    if (level == NULL || steps < 0 || !isfinite(direction_z) ||
        !isfinite(z_start) || !isfinite(x0) || !isfinite(x1) || x0 > x1) return false;
    z_end = z_start + direction_z * (float)steps * run;
    for (i = 0; i < steps; ++i) {
        float zi = z_start + direction_z * (float)i * run;
        float z_min = fminf(zi, z_end);
        float z_max = fmaxf(zi, z_end);
        if (!strike_level_add_box_y(level, x0, 0.0f, z_min, x1,
                                    rise * (float)(i + 1), z_max, material, color)) return false;
    }
    return true;
}

bool strike_level_overlaps_any(const strike_level *level, strike_aabb area)
{
    size_t i;
    if (level == NULL) return false;
    for (i = 0; i < level->box_count; ++i)
        if (strike_aabb_overlap(area, hull_box(&level->boxes[i],area.min.z))) return true;
    return false;
}

static void resolve_axis(const strike_level *level, mv_vec3 *position, mv_vec3 *velocity,
                         float radius, float height, int axis, float delta, bool *ground)
{
    const float epsilon = 1.0e-4f;
    size_t i;
    for (i = 0; i < level->box_count; ++i) {
        const strike_aabb box = hull_box(&level->boxes[i],position->z-radius);
        if (!strike_aabb_overlap(strike_make_body(*position, radius, height), box)) continue;
        if (axis == 0 || axis == 2) {
            float rise = box.max.y - position->y;
            if (delta != 0.0f && velocity->y <= 0.1f && rise > 0.0f &&
                rise <= STRIKE_LEVEL_STEP_HEIGHT) {
                mv_vec3 up = *position;
                up.y = box.max.y + epsilon;
                if (!strike_level_overlaps_any(level, strike_make_body(up, radius, height))) {
                    *position = up;
                    continue;
                }
            }
        }
        if (axis == 0) {
            if (delta > 0.0f) position->x = box.min.x - radius - epsilon;
            else if (delta < 0.0f) position->x = box.max.x + radius + epsilon;
            else continue;
            velocity->x = 0.0f;
        } else if (axis == 2) {
            if (delta > 0.0f) position->z = box.min.z - radius - epsilon;
            else if (delta < 0.0f) position->z = box.max.z + radius + epsilon;
            else continue;
            velocity->z = 0.0f;
        } else {
            if (delta > 0.0f) {
                position->y = box.min.y - height - epsilon;
                velocity->y = 0.0f;
            } else if (delta < 0.0f) {
                position->y = box.max.y;
                velocity->y = 0.0f;
                *ground = true;
            }
        }
    }
}

bool strike_level_move(strike_level *level, mv_vec3 *position, mv_vec3 *velocity,
                       float radius, float height, float dt)
{
    bool grounded = false;
    float delta;
    if (level == NULL || position == NULL || velocity == NULL || !isfinite(dt) || dt < 0.0f ||
        !isfinite(radius) || !isfinite(height) || radius < 0.0f || height < 0.0f) return false;
    /* Subdivide fast moves so a thin face cannot lie between both hulls. */
    float travel=fmaxf(fabsf(velocity->x),fmaxf(fabsf(velocity->z),fabsf(velocity->y)))*dt;
    float limit=fmaxf(.01f,fminf(radius,height*.5f));
    if(!isfinite(travel)||travel>limit*4096) return false;
    int steps=(int)fmaxf(1,ceilf(travel/limit));
    dt/=(float)steps;
    for(int step=0;step<steps;step++){
    delta = velocity->x * dt;
    position->x += delta;
    resolve_axis(level, position, velocity, radius, height, 0, delta, &grounded);
    delta = velocity->z * dt;
    position->z += delta;
    resolve_axis(level, position, velocity, radius, height, 2, delta, &grounded);
    delta = velocity->y * dt;
    position->y += delta;
    resolve_axis(level, position, velocity, radius, height, 1, delta, &grounded);
    if (position->y < 0.0f) {
        position->y = 0.0f;
        if (velocity->y < 0.0f) velocity->y = 0.0f;
        grounded = true;
    }
    }
    return grounded;
}

bool strike_level_raycast(const strike_level *level, mv_vec3 origin, mv_vec3 direction,
                          float max_distance, float *distance_out)
{
    bool hit = false;
    float best;
    size_t i;
    if (level == NULL || !isfinite(max_distance) || max_distance < 0.0f) return false;
    best = max_distance;
    for (i = 0; i < level->box_count; ++i) {
        float t = 0.0f,end;
        if (span(&level->boxes[i],origin,direction,&t,&end) && t < best) {
            best = t;
            hit = true;
        }
    }
    if (direction.y < -1.0e-6f) {
        float t = -origin.y / direction.y;
        if (t > 0.0f && t < best) {
            best = t;
            hit = true;
        }
    }
    if (distance_out != NULL) *distance_out = best;
    return hit;
}

static bool hit_less(strike_ray_box_hit a, strike_ray_box_hit b)
{
    return a.t_in < b.t_in;
}

float strike_wall_retention(strike_material material,float thickness,float power)
{
    float factor=strike_material_penetration(material);
    return factor>0 && power>0?powf(factor,thickness/(.5f*fmaxf(.1f,power))):0;
}

float strike_cover_retention(strike_level *level,mv_vec3 from,mv_vec3 dir,float distance,float power)
{
    if(!level->box_count)return 1;
    if(!level->shot_hits)return 0;
    size_t n=strike_level_ray_boxes(level,from,dir,distance,level->shot_hits,level->box_count);
    float retention=1;
    for(size_t i=0;i<n;i++){
        strike_ray_box_hit hit=level->shot_hits[i];
        retention*=strike_wall_retention(level->boxes[hit.box_index].material,hit.t_out-hit.t_in,power);
        if(retention<.12f)return 0;
    }
    return retention;
}

size_t strike_level_ray_boxes(const strike_level *level, mv_vec3 origin, mv_vec3 direction,
                              float max_distance, strike_ray_box_hit *hits, size_t capacity)
{
    size_t count = 0;
    size_t i;
    if (level == NULL || hits == NULL || capacity == 0 || !isfinite(max_distance) || max_distance < 0.0f)
        return 0;
    for (i = 0; i < level->box_count; ++i) {
        float t_in = 0.0f, t_out = 0.0f;
        strike_ray_box_hit item;
        size_t at;
        if (!span(&level->boxes[i],origin,direction,&t_in,&t_out) ||
            t_in >= max_distance) continue;
        item.t_in = t_in;
        item.t_out = t_out;
        item.box_index = i;
        if (count < capacity) {
            at = count++;
        } else {
            if (!hit_less(item, hits[count - 1])) continue;
            at = count - 1;
        }
        while (at > 0 && hit_less(item, hits[at - 1])) {
            if (at < capacity) hits[at] = hits[at - 1];
            --at;
        }
        hits[at] = item;
    }
    return count;
}

mv_vec3 strike_level_random_open_point(strike_level *level)
{
    int i;
    if (level == NULL) return mv_vec3_make(0.0f, 0.0f, -17.0f);
    for (i = 0; i < 40; ++i) {
        float x = strike_rng_range(&level->rng, -STRIKE_LEVEL_HALF_SIZE + 2.5f,
                                   STRIKE_LEVEL_HALF_SIZE - 2.5f);
        float z = strike_rng_range(&level->rng, -STRIKE_LEVEL_HALF_SIZE + 2.5f,
                                   STRIKE_LEVEL_HALF_SIZE - 2.5f);
        strike_aabb probe;
        probe.min = mv_vec3_make(x - 0.8f, 0.0f, z - 0.8f);
        probe.max = mv_vec3_make(x + 0.8f, 3.0f, z + 0.8f);
        if (!strike_level_overlaps_any(level, probe)) return mv_vec3_make(x, 0.0f, z);
    }
    return mv_vec3_make(0.0f, 0.0f, -17.0f);
}

bool strike_level_raycast_callback(void *context, mv_vec3 origin, mv_vec3 direction,
                                   float max_distance, float *hit_distance)
{
    return strike_level_raycast((const strike_level *)context, origin, direction,
                                max_distance, hit_distance);
}

void strike_level_move_callback(void *context, mv_vec3 *position, mv_vec3 *velocity,
                                float radius, float height, float dt)
{
    (void)strike_level_move((strike_level *)context, position, velocity, radius, height, dt);
}
