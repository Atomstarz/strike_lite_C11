#ifndef STRIKE_ENGINE_SETTINGS_H
#define STRIKE_ENGINE_SETTINGS_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define STRIKE_ACTION_COUNT 19
#define STRIKE_MP_ADDR_CAP 128
#define STRIKE_MOUSE_BUTTON_BASE 1000
#define STRIKE_MOUSE_WHEEL_UP 1100
#define STRIKE_MOUSE_WHEEL_DOWN 1101

typedef enum strike_action {
    STRIKE_ACT_FORWARD = 0, STRIKE_ACT_BACK, STRIKE_ACT_LEFT, STRIKE_ACT_RIGHT,
    STRIKE_ACT_JUMP, STRIKE_ACT_CROUCH, STRIKE_ACT_QUIET, STRIKE_ACT_RELOAD,
    STRIKE_ACT_USE, STRIKE_ACT_BUY, STRIKE_ACT_INSPECT,
    STRIKE_ACT_FIRE, STRIKE_ACT_AIM, STRIKE_ACT_NEXT,
    STRIKE_ACT_PRIMARY, STRIKE_ACT_SECONDARY, STRIKE_ACT_MELEE,
    STRIKE_ACT_DROP, STRIKE_ACT_PICKUP
} strike_action;

typedef struct strike_settings {
    float sensitivity, zoom_sens;
    bool invert_y, toggle_aim, toggle_crouch, wheel_cycle;
    int keys[STRIKE_ACTION_COUNT];

    int res_w, res_h, display_mode;
    bool fullscreen, vsync;
    float fov;
    int max_fps;
    bool show_fps;
    int quality;
    bool msaa;
    int enemy_color;

    float volume;

    int cross_size, cross_thick, cross_gap, cross_color, cross_alpha;
    bool cross_dynamic, cross_dot, cross_outline, cross_t;

    int difficulty;
    bool show_hints;

    int mode, map, side, enemy_bots, ally_bots, rounds_to_win;
    int rule_round_time, rule_freeze, rule_start_money, rule_reward_pct;
    int rule_bomb_time, rule_plant_time, rule_defuse_time, rule_capture_time, rule_core_hp;

    char mp_addr[STRIKE_MP_ADDR_CAP];
    int mp_port;
} strike_settings;

void strike_settings_default(strike_settings *settings);
void strike_settings_clamp(strike_settings *settings);
const char *strike_settings_action_name(int action);
/* Resets to defaults before loading. Returns false if the file cannot be read. */
bool strike_settings_load(strike_settings *settings, const char *path);
bool strike_settings_save(const strike_settings *settings, const char *path);

#ifdef __cplusplus
}
#endif
#endif
