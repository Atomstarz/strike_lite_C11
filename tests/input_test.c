#include "Engine/input.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct fake_input {
    bool keys_down[512];
    bool keys_pressed[512];
    bool mouse_down[8];
    bool mouse_pressed[8];
    float dx, dy, wheel;
    bool cursor_captured;
} fake_input;

static bool key_down_cb(void *ctx, int key) { fake_input *f = ctx; return key >= 0 && key < 512 && f->keys_down[key]; }
static bool key_pressed_cb(void *ctx, int key) { fake_input *f = ctx; return key >= 0 && key < 512 && f->keys_pressed[key]; }
static bool mouse_down_cb(void *ctx, int button) { fake_input *f = ctx; return button >= 0 && button < 8 && f->mouse_down[button]; }
static bool mouse_pressed_cb(void *ctx, int button) { fake_input *f = ctx; return button >= 0 && button < 8 && f->mouse_pressed[button]; }
static void mouse_delta_cb(void *ctx, float *x, float *y) { fake_input *f = ctx; *x = f->dx; *y = f->dy; }
static float mouse_wheel_cb(void *ctx) { return ((fake_input *)ctx)->wheel; }
static void capture_cb(void *ctx, bool captured) { ((fake_input *)ctx)->cursor_captured = captured; }

int main(void)
{
    fake_input fake;
    strike_input_backend backend;
    strike_settings settings;
    strike_input input;
    const strike_input_frame *frame;
    char name[32];
    memset(&fake, 0, sizeof(fake));
    memset(&backend, 0, sizeof(backend));
    backend.context = &fake;
    backend.key_down = key_down_cb;
    backend.key_pressed = key_pressed_cb;
    backend.mouse_down = mouse_down_cb;
    backend.mouse_pressed = mouse_pressed_cb;
    backend.mouse_delta = mouse_delta_cb;
    backend.mouse_wheel = mouse_wheel_cb;
    backend.set_cursor_captured = capture_cb;
    strike_settings_default(&settings);
    strike_input_init(&input, &backend, &settings);

    fake.keys_down['W'] = true;
    fake.keys_down['D'] = true;
    fake.keys_down[32] = true;
    fake.keys_pressed[32] = true;
    fake.mouse_down[0] = true;
    fake.dx = 12.0f; fake.dy = -4.0f;
    strike_input_update(&input);
    frame = strike_input_get_frame(&input);
    assert(frame->move_y == 1.0f && frame->move_x == 1.0f);
    assert(frame->jump && frame->jump_pressed);
    assert(!frame->fire_held && frame->look_x == 0.0f);

    strike_input_set_captured(&input, true);
    assert(fake.cursor_captured);
    strike_input_update(&input); /* first ignored mouse-delta frame */
    assert(strike_input_get_frame(&input)->look_x == 0.0f);
    strike_input_update(&input); /* second ignored frame */
    assert(strike_input_get_frame(&input)->look_x == 0.0f);
    strike_input_update(&input);
    frame = strike_input_get_frame(&input);
    assert(frame->look_x == 12.0f && frame->look_y == -4.0f);
    assert(frame->fire_held);

    fake.keys_pressed['B'] = true;
    strike_input_update(&input);
    assert(strike_input_get_frame(&input)->buy_pressed);
    fake.keys_pressed['B'] = false;
    fake.mouse_pressed[1] = true;
    strike_input_set_toggles(&input, true, true);
    strike_input_update(&input);
    assert(strike_input_get_frame(&input)->aim_held);
    fake.mouse_pressed[1] = false;
    fake.keys_pressed[341] = true; /* default crouch binding: left control */
    strike_input_update(&input);
    assert(strike_input_get_frame(&input)->crouch);

    assert(strcmp(strike_input_key_name(STRIKE_MOUSE_WHEEL_UP, name, sizeof(name)), "Wheel Up") == 0);
    strike_input_set_captured(&input, false);
    assert(!fake.cursor_captured);
    memset(&fake,0,sizeof fake);
    settings.toggle_aim=false; /* Проверка режима удержания. */
    settings.keys[STRIKE_ACT_FIRE]='V';
    settings.keys[STRIKE_ACT_AIM]=STRIKE_MOUSE_BUTTON_BASE+4;
    settings.keys[STRIKE_ACT_PRIMARY]='X';
    settings.keys[STRIKE_ACT_NEXT]='N';
    settings.keys[STRIKE_ACT_JUMP]=STRIKE_MOUSE_WHEEL_UP;
    strike_input_init(&input,&backend,&settings);
    fake.keys_down['V']=fake.keys_pressed['V']=true;
    fake.mouse_down[4]=true;
    fake.keys_pressed['X']=true;
    fake.wheel=1;
    strike_input_update(&input);
    assert(!frame->fire_pressed && !frame->aim_held);
    strike_input_set_captured(&input,true);
    strike_input_update(&input);
    assert(frame->fire_pressed && frame->fire_held && frame->aim_held);
    assert(frame->jump_pressed && !frame->next_weapon && frame->weapon_slot==1);
    memset(&fake,0,sizeof fake);
    fake.mouse_down[0]=true;
    fake.keys_pressed['1']=fake.keys_pressed['Q']=true;
    strike_input_update(&input);
    assert(!frame->weapon_slot && !frame->next_weapon && !frame->fire_held);
    fake.wheel=-1;
    strike_input_update(&input);
    assert(frame->next_weapon && !frame->jump);
    input.wheel_cycle=false;
    strike_input_update(&input);
    assert(!frame->next_weapon);
    fake.keys_pressed['N']=true;
    strike_input_update(&input);
    assert(frame->next_weapon);
    puts("input_test: all checks passed");
    return 0;
}
