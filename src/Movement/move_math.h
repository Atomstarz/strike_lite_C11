#ifndef STRIKE_MOVE_MATH_H
#define STRIKE_MOVE_MATH_H

#include <math.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct mv_vec3 {
    float x, y, z;
} mv_vec3;

static inline mv_vec3 mv_vec3_make(float x, float y, float z) {
    mv_vec3 v = {x, y, z}; return v;
}
static inline mv_vec3 mv_vec3_add(mv_vec3 a, mv_vec3 b) {
    return mv_vec3_make(a.x + b.x, a.y + b.y, a.z + b.z);
}
static inline mv_vec3 mv_vec3_sub(mv_vec3 a, mv_vec3 b) {
    return mv_vec3_make(a.x - b.x, a.y - b.y, a.z - b.z);
}
static inline mv_vec3 mv_vec3_scale(mv_vec3 a, float s) {
    return mv_vec3_make(a.x * s, a.y * s, a.z * s);
}
static inline mv_vec3 mv_vec3_div(mv_vec3 a, float s) {
    return mv_vec3_make(a.x / s, a.y / s, a.z / s);
}
static inline float mv_vec3_dot(mv_vec3 a, mv_vec3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
static inline float mv_vec3_length(mv_vec3 a) {
    return sqrtf(mv_vec3_dot(a, a));
}
static inline mv_vec3 mv_vec3_normalize(mv_vec3 a) {
    const float len = mv_vec3_length(a);
    return len > 1.0e-6f ? mv_vec3_div(a, len) : mv_vec3_make(0.0f, 0.0f, 0.0f);
}
static inline float mv_speed2d(mv_vec3 v) {
    return sqrtf(v.x * v.x + v.z * v.z);
}

#ifdef __cplusplus
}
#endif
#endif
