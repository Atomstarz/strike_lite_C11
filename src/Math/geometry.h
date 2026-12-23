#ifndef STRIKE_GEOMETRY_H
#define STRIKE_GEOMETRY_H

#include <stdbool.h>
#include <math.h>
#include "Movement/move_math.h"

#define STRIKE_PI 3.14159265358979f

typedef struct strike_aabb {
    mv_vec3 min;
    mv_vec3 max;
} strike_aabb;

static inline mv_vec3 strike_aabb_center(strike_aabb box) {
    return mv_vec3_scale(mv_vec3_add(box.min, box.max), 0.5f);
}
static inline mv_vec3 strike_aabb_size(strike_aabb box) {
    return mv_vec3_sub(box.max, box.min);
}
static inline bool strike_aabb_overlap(strike_aabb a, strike_aabb b) {
    return a.min.x < b.max.x && a.max.x > b.min.x &&
           a.min.y < b.max.y && a.max.y > b.min.y &&
           a.min.z < b.max.z && a.max.z > b.min.z;
}
static inline strike_aabb strike_make_body(mv_vec3 feet, float radius, float height) {
    strike_aabb box = {
        {feet.x - radius, feet.y, feet.z - radius},
        {feet.x + radius, feet.y + height, feet.z + radius}
    };
    return box;
}
static inline bool strike_ray_aabb_span(mv_vec3 origin, mv_vec3 direction, strike_aabb box,
                                        float *t_in, float *t_out) {
    float t_min = 0.0f, t_max = 1.0e30f;
    const float o[3] = {origin.x, origin.y, origin.z};
    const float d[3] = {direction.x, direction.y, direction.z};
    const float bmin[3] = {box.min.x, box.min.y, box.min.z};
    const float bmax[3] = {box.max.x, box.max.y, box.max.z};
    int i;
    for (i = 0; i < 3; ++i) {
        if (fabsf(d[i]) < 1.0e-8f) {
            if (o[i] < bmin[i] || o[i] > bmax[i]) return false;
        } else {
            const float inv = 1.0f / d[i];
            float t1 = (bmin[i] - o[i]) * inv;
            float t2 = (bmax[i] - o[i]) * inv;
            float tmp;
            if (t1 > t2) { tmp = t1; t1 = t2; t2 = tmp; }
            if (t1 > t_min) t_min = t1;
            if (t2 < t_max) t_max = t2;
            if (t_min > t_max) return false;
        }
    }
    if (t_in) *t_in = t_min;
    if (t_out) *t_out = t_max;
    return true;
}
static inline bool strike_ray_aabb(mv_vec3 origin, mv_vec3 direction, strike_aabb box, float *t_hit) {
    return strike_ray_aabb_span(origin, direction, box, t_hit, NULL);
}
static inline float strike_wrap_angle(float angle) {
    while (angle > STRIKE_PI) angle -= 2.0f * STRIKE_PI;
    while (angle < -STRIKE_PI) angle += 2.0f * STRIKE_PI;
    return angle;
}
static inline mv_vec3 strike_forward_from_angles(float yaw, float pitch) {
    return mv_vec3_make(sinf(yaw) * cosf(pitch), sinf(pitch), -cosf(yaw) * cosf(pitch));
}

#endif
