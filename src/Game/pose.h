#ifndef STRIKE_POSE_H
#define STRIKE_POSE_H
#include "Game/weapon.h"

/* Local units are centimetres and degrees. phase is distance-driven. */
typedef struct {
    float x,y,z,pitch,yaw,roll,drop,reach,bolt,spin,flash;
} strike_pose;
strike_pose strike_pose_sample(const strike_weapon *w, bool ct, float time,
                               float phase, float stride, float fall);
#endif
