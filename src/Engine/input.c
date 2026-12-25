#include "Engine/input.h"

#include <stdio.h>
#include <string.h>

/* Raylib/GLFW-compatible codes are intentionally used so settings.cfg remains portable. */
enum {
    KEY_SPACE_CODE = 32, KEY_0_CODE = 48,
    KEY_A_CODE = 65,
    KEY_Z_CODE = 90, KEY_ESCAPE_CODE = 256
};

static bool key_down(const strike_input *input, int key)
{
    return input != NULL && input->backend.key_down != NULL &&
           input->backend.key_down(input->backend.context, key);
}

static bool key_pressed(const strike_input *input, int key)
{
    return input != NULL && input->backend.key_pressed != NULL &&
           input->backend.key_pressed(input->backend.context, key);
}

static bool mouse_down(const strike_input *input, int button)
{
    return input != NULL && input->backend.mouse_down != NULL &&
           input->backend.mouse_down(input->backend.context, button);
}

static bool mouse_pressed(const strike_input *input, int button)
{
    return input != NULL && input->backend.mouse_pressed != NULL &&
           input->backend.mouse_pressed(input->backend.context, button);
}

static float wheel(const strike_input *input)
{
    return input != NULL && input->backend.mouse_wheel != NULL ?
           input->backend.mouse_wheel(input->backend.context) : 0.0f;
}

static bool code_down(const strike_input *input, int code)
{
    if (code >= STRIKE_MOUSE_BUTTON_BASE && code < STRIKE_MOUSE_BUTTON_BASE + 16)
        return mouse_down(input, code - STRIKE_MOUSE_BUTTON_BASE);
    if (code == STRIKE_MOUSE_WHEEL_UP) return wheel(input) > 0.0f;
    if (code == STRIKE_MOUSE_WHEEL_DOWN) return wheel(input) < 0.0f;
    return key_down(input, code);
}

static bool code_pressed(const strike_input *input, int code)
{
    if (code >= STRIKE_MOUSE_BUTTON_BASE && code < STRIKE_MOUSE_BUTTON_BASE + 16)
        return mouse_pressed(input, code - STRIKE_MOUSE_BUTTON_BASE);
    if (code == STRIKE_MOUSE_WHEEL_UP) return wheel(input) > 0.0f;
    if (code == STRIKE_MOUSE_WHEEL_DOWN) return wheel(input) < 0.0f;
    return key_pressed(input, code);
}

void strike_input_init(strike_input *input, const strike_input_backend *backend,
                       const strike_settings *settings)
{
    if (input == NULL) return;
    memset(input, 0, sizeof(*input));
    if (backend != NULL) input->backend = *backend;
    input->wheel_cycle = settings && settings->wheel_cycle;
    if (settings != NULL) {
        strike_input_set_bindings(input, settings->keys);
        strike_input_set_toggles(input, settings->toggle_aim, settings->toggle_crouch);
    }
}

void strike_input_set_backend(strike_input *input, const strike_input_backend *backend)
{
    if (input == NULL) return;
    if (backend != NULL) input->backend = *backend;
    else memset(&input->backend, 0, sizeof(input->backend));
}

void strike_input_set_bindings(strike_input *input, const int bindings[STRIKE_ACTION_COUNT])
{
    int i;
    if (input == NULL || bindings == NULL) return;
    input->wheel_up_bound = input->wheel_down_bound = false;
    for (i = 0; i < STRIKE_ACTION_COUNT; ++i) {
        input->bindings[i] = bindings[i];
        if (bindings[i] == STRIKE_MOUSE_WHEEL_UP) input->wheel_up_bound = true;
        if (bindings[i] == STRIKE_MOUSE_WHEEL_DOWN) input->wheel_down_bound = true;
    }
}

void strike_input_set_toggles(strike_input *input, bool toggle_aim, bool toggle_crouch)
{
    if (input == NULL) return;
    input->toggle_aim = toggle_aim;
    input->toggle_crouch = toggle_crouch;
}

void strike_input_reset_latches(strike_input *input)
{
    if (input == NULL) return;
    input->aim_latch = 0;
    input->crouch_latch = false;
}

void strike_input_set_captured(strike_input *input, bool captured)
{
    if (input == NULL || input->captured == captured) return;
    input->captured = captured;
    if (captured) {
        input->capture_skip_frames = 2;
        if (input->backend.set_cursor_captured != NULL)
            input->backend.set_cursor_captured(input->backend.context, true);
    } else {
        input->capture_skip_frames = 0;
        if (input->backend.set_cursor_captured != NULL)
            input->backend.set_cursor_captured(input->backend.context, false);
    }
}

bool strike_input_is_captured(const strike_input *input)
{
    return input != NULL && input->captured;
}

void strike_input_update(strike_input *input)
{
    strike_input_frame *f;
    float dx = 0.0f, dy = 0.0f;
    int i;
    if (input == NULL) return;
    memset(&input->frame, 0, sizeof(input->frame));
    f = &input->frame;

    if (code_down(input, input->bindings[STRIKE_ACT_FORWARD])) f->move_y += 1.0f;
    if (code_down(input, input->bindings[STRIKE_ACT_BACK])) f->move_y -= 1.0f;
    if (code_down(input, input->bindings[STRIKE_ACT_RIGHT])) f->move_x += 1.0f;
    if (code_down(input, input->bindings[STRIKE_ACT_LEFT])) f->move_x -= 1.0f;

    if (input->captured && input->capture_skip_frames == 0 && input->backend.mouse_delta != NULL)
        input->backend.mouse_delta(input->backend.context, &dx, &dy);
    f->look_x = dx;
    f->look_y = dy;
    if (input->capture_skip_frames > 0) --input->capture_skip_frames;

    f->jump = code_down(input, input->bindings[STRIKE_ACT_JUMP]);
    f->jump_pressed = code_pressed(input, input->bindings[STRIKE_ACT_JUMP]);
    f->buy_pressed = code_pressed(input, input->bindings[STRIKE_ACT_BUY]);
    f->escape_pressed = key_pressed(input, KEY_ESCAPE_CODE);
    if (!input->captured) return;
    if (input->toggle_crouch) {
        if (code_pressed(input, input->bindings[STRIKE_ACT_CROUCH]))
            input->crouch_latch = !input->crouch_latch;
        f->crouch = input->crouch_latch;
    } else {
        f->crouch = code_down(input, input->bindings[STRIKE_ACT_CROUCH]);
        input->crouch_latch = false;
    }
    f->use_held = code_down(input, input->bindings[STRIKE_ACT_USE]);
    f->quiet = code_down(input, input->bindings[STRIKE_ACT_QUIET]);
    f->fire_held = code_down(input, input->bindings[STRIKE_ACT_FIRE]);
    f->fire_pressed = code_pressed(input, input->bindings[STRIKE_ACT_FIRE]);
    f->drop_pressed=code_pressed(input,input->bindings[STRIKE_ACT_DROP]);
    f->pickup_pressed=code_pressed(input,input->bindings[STRIKE_ACT_PICKUP]);
    f->reload_pressed = code_pressed(input, input->bindings[STRIKE_ACT_RELOAD]);
    f->inspect_pressed = code_pressed(input, input->bindings[STRIKE_ACT_INSPECT]);
    for (i = 0; i < 3; ++i) {
        if (code_pressed(input, input->bindings[STRIKE_ACT_PRIMARY+i])) f->weapon_slot = i + 1;
    }
    if (input->toggle_aim) {
        if (code_pressed(input, input->bindings[STRIKE_ACT_AIM])) {
            if (!input->aim_latch) input->aim_latch=1;
            else if (input->aim_latch==1 && input->allow_second_zoom) input->aim_latch=2;
            else input->aim_latch=0;
        }
        f->aim_held = input->aim_latch!=0;
    } else {
        f->aim_held = code_down(input, input->bindings[STRIKE_ACT_AIM]);
        input->aim_latch = 0;
    }
    float scroll = input->wheel_cycle ? wheel(input) : 0;
    f->next_weapon = code_pressed(input, input->bindings[STRIKE_ACT_NEXT]) ||
        (scroll > 0 && !input->wheel_up_bound) || (scroll < 0 && !input->wheel_down_bound);
}

const strike_input_frame *strike_input_get_frame(const strike_input *input)
{
    return input != NULL ? &input->frame : NULL;
}

const char *strike_input_key_name(int key, char *buffer, unsigned long buffer_size)
{
    static const char *const names[] = {"Space", "Escape", "Enter", "Tab", "Backspace",
        "Left Shift", "Right Shift", "Left Ctrl", "Right Ctrl", "Left Alt", "Right Alt"};
    static const int codes[] = {KEY_SPACE_CODE, KEY_ESCAPE_CODE, 257, 258, 259, 340, 344, 341, 345, 342, 346};
    size_t i;
    if (buffer == NULL || buffer_size == 0) return "";
    if (key == STRIKE_MOUSE_WHEEL_UP) { (void)snprintf(buffer, (size_t)buffer_size, "Wheel Up"); return buffer; }
    if (key == STRIKE_MOUSE_WHEEL_DOWN) { (void)snprintf(buffer, (size_t)buffer_size, "Wheel Down"); return buffer; }
    if (key >= STRIKE_MOUSE_BUTTON_BASE && key < STRIKE_MOUSE_BUTTON_BASE + 16) {
        (void)snprintf(buffer, (size_t)buffer_size, "Mouse %d", key - STRIKE_MOUSE_BUTTON_BASE + 1);
        return buffer;
    }
    for (i = 0; i < sizeof(codes) / sizeof(codes[0]); ++i) {
        if (key == codes[i]) { (void)snprintf(buffer, (size_t)buffer_size, "%s", names[i]); return buffer; }
    }
    if (key >= 262 && key <= 265) {
        static const char *const arrows[] = {"Right","Left","Down","Up"};
        snprintf(buffer,buffer_size,"%s",arrows[key-262]);
        return buffer;
    }
    if (key >= KEY_A_CODE && key <= KEY_Z_CODE) {
        (void)snprintf(buffer, (size_t)buffer_size, "%c", (char)key);
        return buffer;
    }
    if (key >= KEY_0_CODE && key <= KEY_0_CODE + 9) {
        (void)snprintf(buffer, (size_t)buffer_size, "%c", (char)key);
        return buffer;
    }
    if (key >= 290 && key <= 301) {
        (void)snprintf(buffer, (size_t)buffer_size, "F%d", key - 289);
        return buffer;
    }
    (void)snprintf(buffer, (size_t)buffer_size, "Key %d", key);
    return buffer;
}
