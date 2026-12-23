#ifndef STRIKE_MOVEMENT_CONFIG_H
#define STRIKE_MOVEMENT_CONFIG_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct mv_config {
    float tick_rate;
    float accelerate, accel_wishspeed_floor, friction, stop_speed, sv_max_speed;
    float walk_modifier, duck_modifier, ground_stick_speed;
    float air_accelerate, air_wishspeed_cap, gravity;
    float jump_impulse, crouch_jump_lift, jump_spam_penalty, jump_buffer, jump_throw_delay;
    bool enable_bunnyhopping, auto_bunnyhopping;
    float bhop_speed_cap, prevent_bhop_factor, bhop_window, land_penalty_fraction;
    float accuracy_threshold, footstep_speed;
    float hull_half_width, stand_height, duck_height, eye_stand, eye_duck;
} mv_config;

mv_config mv_config_default(void);
bool mv_config_load(mv_config *config, const char *path);
bool mv_config_save(const mv_config *config, const char *path);
mv_config mv_config_load_or_create(const char *path);

#ifdef __cplusplus
}
#endif
#endif
