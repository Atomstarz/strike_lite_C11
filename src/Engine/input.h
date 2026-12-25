#ifndef STRIKE_ENGINE_INPUT_H
#define STRIKE_ENGINE_INPUT_H

#include <stdbool.h>
#include "Engine/settings.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct strike_input_backend {
    void *context;
    bool (*key_down)(void *context, int key);
    bool (*key_pressed)(void *context, int key);
    bool (*mouse_down)(void *context, int button);
    bool (*mouse_pressed)(void *context, int button);
    void (*mouse_delta)(void *context, float *x, float *y);
    float (*mouse_wheel)(void *context);
    void (*set_cursor_captured)(void *context, bool captured);
} strike_input_backend;

typedef struct strike_input_frame {
    float move_x, move_y;
    float look_x, look_y;
    bool jump, jump_pressed;
    bool crouch, quiet;
    bool fire_held, fire_pressed;
    bool reload_pressed, inspect_pressed;
    bool next_weapon, escape_pressed, drop_pressed, pickup_pressed;
    bool aim_held, use_held, buy_pressed;
    int weapon_slot; /* 1..3, zero when no slot key was pressed */
} strike_input_frame;

typedef struct strike_input {
    strike_input_backend backend;
    strike_input_frame frame;
    int bindings[STRIKE_ACTION_COUNT];
    bool captured;
    bool toggle_aim, toggle_crouch;
    unsigned char aim_latch; /* 0 — выключено, 1 и 2 — ступени оптики. */
    bool allow_second_zoom, crouch_latch;
    bool wheel_up_bound, wheel_down_bound, wheel_cycle;
    int capture_skip_frames;
} strike_input;

void strike_input_init(strike_input *input, const strike_input_backend *backend,
                       const strike_settings *settings);
void strike_input_set_backend(strike_input *input, const strike_input_backend *backend);
void strike_input_set_bindings(strike_input *input, const int bindings[STRIKE_ACTION_COUNT]);
void strike_input_set_toggles(strike_input *input, bool toggle_aim, bool toggle_crouch);
void strike_input_reset_latches(strike_input *input);
void strike_input_set_captured(strike_input *input, bool captured);
bool strike_input_is_captured(const strike_input *input);
void strike_input_update(strike_input *input);
const strike_input_frame *strike_input_get_frame(const strike_input *input);
const char *strike_input_key_name(int key, char *buffer, unsigned long buffer_size);

#ifdef __cplusplus
}
#endif
#endif
