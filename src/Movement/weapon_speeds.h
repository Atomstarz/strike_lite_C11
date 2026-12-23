#ifndef STRIKE_WEAPON_SPEEDS_H
#define STRIKE_WEAPON_SPEEDS_H

#include <stddef.h>
#include "Movement/movement_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct mv_weapon_speed_def {
    const char *id;
    const char *name;
    float max_speed;
    float max_speed_scoped;
    bool is_melee;
} mv_weapon_speed_def;

extern const mv_weapon_speed_def mv_cs2_weapon_speeds[];
extern const size_t mv_cs2_weapon_speed_count;
const mv_weapon_speed_def *mv_find_weapon_speed(const char *id);
mv_weapon_speed mv_to_weapon_speed(const mv_weapon_speed_def *definition);

#ifdef __cplusplus
}
#endif
#endif
