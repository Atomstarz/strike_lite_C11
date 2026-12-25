#ifndef STRIKE_FALL_H
#define STRIKE_FALL_H
#include "Game/enemy.h"
#include "Game/level.h"

/* Позиции суставов в метрах. Визуальная модель не участвует в попаданиях. */
typedef enum {
    SL_HIP, SL_CHEST, SL_HEAD, SL_LSH, SL_RSH, SL_LEL, SL_REL, SL_LHAND, SL_RHAND,
    SL_LHIP, SL_RHIP, SL_LKNEE, SL_RKNEE, SL_LFOOT, SL_RFOOT, SL_JOINTS
} sl_joint;

typedef struct {
    mv_vec3 p[SL_JOINTS], prev[SL_JOINTS], start[SL_JOINTS], push;
    float remainder;
    int tick;
    bool active;
} sl_fall;

void sl_fall_update(sl_fall *body,const strike_enemy *enemy,const strike_level *level,float dt);
#endif
