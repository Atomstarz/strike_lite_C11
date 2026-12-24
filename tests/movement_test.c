#include "Movement/movement_system.h"
#include "Movement/weapon_speeds.h"
#include "Math/geometry.h"

#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct test_world {
    float crate_x0;
    float crate_top;
} test_world;

static mv_move_result test_move_character(void *context, mv_vec3 pos, mv_vec3 vel,
                                          float dt, mv_hull hull, uint32_t flags) {
    test_world *world = (test_world *)context;
    mv_move_result result;
    bool has_crate = world->crate_top > 0.0f;
    float floor_y;
    (void)flags;
    memset(&result, 0, sizeof result);
    result.pos = pos;
    result.vel = vel;
    result.pos.x += vel.x * dt;
    result.pos.z += vel.z * dt;
    if (has_crate && pos.y < world->crate_top - 0.01f && result.pos.x + hull.half_width > world->crate_x0) {
        result.pos.x = world->crate_x0 - hull.half_width;
        result.vel.x = 0.0f;
        result.hit_wall = true;
    }
    result.pos.y += vel.y * dt;
    floor_y = (has_crate && result.pos.x + hull.half_width > world->crate_x0 &&
               pos.y >= world->crate_top - 0.01f) ? world->crate_top : 0.0f;
    if (result.pos.y <= floor_y && vel.y <= 0.0f) {
        result.pos.y = floor_y;
        result.vel.y = 0.0f;
        result.on_ground = true;
        result.ground_normal = mv_vec3_make(0.0f, 1.0f, 0.0f);
    }
    return result;
}

static bool test_is_free(void *context, mv_vec3 pos, mv_hull hull) {
    (void)context; (void)pos; (void)hull;
    return true;
}

static void world_init(mv_world *world, test_world *context) {
    world->context = context;
    world->move_character = test_move_character;
    world->is_free = test_is_free;
}

static const mv_weapon_speed k_ak = {"ak47", "AK-47", 215.0f, 0.0f, false};
static const mv_weapon_speed k_awp = {"awp", "AWP", 200.0f, 100.0f, false};

static mv_state grounded_state(void) {
    mv_state state;
    mv_state_init(&state);
    state.on_ground = true;
    return state;
}

static void settle(const mv_system *system, mv_state *state, const mv_world *world) {
    mv_input_state input = {0};
    int i;
    for (i = 0; i < 3; ++i)
        (void)mv_system_tick(system, state, &input, &k_ak, false, world, -1.0f);
}

static void test_acceleration(void) {
    mv_config config = mv_config_default();
    mv_system system;
    test_world world_context = {0};
    mv_world world;
    struct speed_case { const char *name; bool walking, ducking; } cases[] = {
        {"run", false, false}, {"walk", true, false}, {"crouch", false, true}
    };
    size_t i;
    mv_system_init(&system, &config);
    world_init(&world, &world_context);
    for (i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        mv_state state = grounded_state();
        mv_input_state input = {0};
        float expected;
        int tick, reached = -1;
        settle(&system, &state, &world);
        input.forward = true;
        input.walk_held = cases[i].walking;
        input.crouch_held = cases[i].ducking;
        expected = mv_system_get_max_speed(&system, &k_ak, false, cases[i].ducking, cases[i].walking);
        for (tick = 1; tick <= 60; ++tick) {
            (void)mv_system_tick(&system, &state, &input, &k_ak, false, &world, -1.0f);
            if (reached < 0 && mv_speed2d(state.vel) >= 0.99f * expected) reached = tick;
        }
        assert(fabsf(mv_speed2d(state.vel) - expected) < 0.05f);
        printf("%-7s: %.1f / %.1f u/s, 99%% in %d ticks\n",
               cases[i].name, mv_speed2d(state.vel), expected, reached);
    }
    assert(mv_system_get_max_speed(&system, &k_awp, true, false, false) == 100.0f);
}

static float jump_peak(bool crouch) {
    mv_config config = mv_config_default();
    mv_system system;
    test_world world_context = {0};
    mv_world world;
    mv_state state = grounded_state();
    mv_input_state input = {0};
    float peak = 0.0f;
    int i;
    mv_system_init(&system, &config);
    world_init(&world, &world_context);
    settle(&system, &state, &world);
    input.jump_pressed = true;
    input.crouch_held = crouch;
    for (i = 0; i < 100; ++i) {
        (void)mv_system_tick(&system, &state, &input, &k_ak, false, &world, -1.0f);
        input.jump_pressed = false;
        if (state.pos.y > peak) peak = state.pos.y;
    }
    return peak;
}

static void test_jump(void) {
    const float normal = jump_peak(false);
    const float crouch = jump_peak(true);
    printf("jump peak: normal %.1f u, crouch %.1f u\n", normal, crouch);
    assert(normal > 50.0f && normal < 63.0f);
    assert(crouch > normal + 7.0f);
}

static void test_accuracy_and_geometry(void) {
    mv_config config = mv_config_default();
    mv_system system;
    mv_state state = grounded_state();
    strike_aabb a = strike_make_body(mv_vec3_make(0, 0, 0), 1.0f, 2.0f);
    strike_aabb b = {{0.5f, 1.0f, 0.5f}, {3.0f, 4.0f, 3.0f}};
    float tin = 0.0f, tout = 0.0f;
    mv_system_init(&system, &config);
    assert(strike_aabb_overlap(a, b));
    assert(strike_ray_aabb_span(mv_vec3_make(-2, 1, 1), mv_vec3_make(1, 0, 0), a, &tin, &tout));
    assert(fabsf(tin - 1.0f) < 1.0e-5f && fabsf(tout - 3.0f) < 1.0e-5f);
    state.vel = mv_vec3_make(10.0f, 0.0f, 0.0f);
    assert(mv_system_is_accurate(&system, &state, &k_ak, false));
    state.vel = mv_vec3_make(200.0f, 0.0f, 0.0f);
    assert(!mv_system_is_accurate(&system, &state, &k_ak, false));
}

static void test_jump_throw(void) {
    mv_config config = mv_config_default();
    mv_system system;
    test_world world_context = {0};
    mv_world world;
    mv_state state = grounded_state();
    mv_input_state input = {0};
    mv_events event;
    int i;
    mv_system_init(&system, &config);
    world_init(&world, &world_context);
    settle(&system, &state, &world);
    input.jump_pressed = true;
    input.jump_throw_pressed = true;
    event = mv_system_tick(&system, &state, &input, &k_ak, false, &world, -1.0f);
    assert(event.jumped && !event.release_attack);
    input.jump_pressed = false;
    input.jump_throw_pressed = false;
    for (i = 0; i < 4; ++i) {
        event = mv_system_tick(&system, &state, &input, &k_ak, false, &world, -1.0f);
        assert(!event.release_attack);
    }
    event = mv_system_tick(&system, &state, &input, &k_ak, false, &world, -1.0f);
    assert(event.release_attack);
}

static void test_config_round_trip(void) {
    const char *path = "movement_test_config.cfg";
    mv_config saved = mv_config_default();
    mv_config loaded = mv_config_default();
    saved.tick_rate = 128.0f;
    saved.gravity = 777.0f;
    saved.enable_bunnyhopping = false;
    saved.auto_bunnyhopping = true;
    assert(mv_config_save(&saved, path));
    assert(mv_config_load(&loaded, path));
    assert(fabsf(loaded.tick_rate - 128.0f) < 1.0e-5f);
    assert(fabsf(loaded.gravity - 777.0f) < 1.0e-5f);
    assert(!loaded.enable_bunnyhopping && loaded.auto_bunnyhopping);
    (void)remove(path);
}

static uint64_t hash_u64(uint64_t hash, uint64_t value) {
    int i;
    for (i = 0; i < 8; ++i) {
        hash ^= (unsigned char)(value & 0xffu);
        hash *= UINT64_C(1099511628211);
        value >>= 8;
    }
    return hash;
}

static uint64_t state_hash(const mv_state *state) {
    uint64_t hash = UINT64_C(1469598103934665603);
    uint32_t bits;
#define HASH_FLOAT(value) do { memcpy(&bits, &(value), sizeof bits); hash = hash_u64(hash, bits); } while (0)
    HASH_FLOAT(state->pos.x); HASH_FLOAT(state->pos.y); HASH_FLOAT(state->pos.z);
    HASH_FLOAT(state->vel.x); HASH_FLOAT(state->vel.y); HASH_FLOAT(state->vel.z);
    HASH_FLOAT(state->yaw);
#undef HASH_FLOAT
    hash = hash_u64(hash, state->tick);
    hash = hash_u64(hash, (uint64_t)state->on_ground | ((uint64_t)state->ducked << 1));
    return hash;
}

static uint64_t deterministic_run(void) {
    mv_config config = mv_config_default();
    mv_system system;
    test_world world_context = {0};
    mv_world world;
    mv_state state = grounded_state();
    int i;
    mv_system_init(&system, &config);
    world_init(&world, &world_context);
    for (i = 0; i < 2000; ++i) {
        mv_input_state input = {0};
        input.forward = (i / 7) % 3 != 0;
        input.right = (i / 11) % 2 == 0;
        input.jump_pressed = (i % 23) == 0;
        input.jump_held = (i % 23) < 5;
        input.crouch_held = (i / 50) % 4 == 3;
        input.walk_held = (i / 90) % 5 == 4;
        state.yaw = 0.01f * (float)i;
        (void)mv_system_tick(&system, &state, &input, &k_ak, false, &world, -1.0f);
    }
    return state_hash(&state);
}

static void test_determinism(void) {
    const uint64_t first = deterministic_run();
    const uint64_t second = deterministic_run();
    printf("deterministic state hash: %016llx / %016llx\n",
           (unsigned long long)first, (unsigned long long)second);
    assert(first == second);
}

static bool low_roof(void *ctx,mv_vec3 pos,mv_hull h)
{
    (void)ctx;(void)pos;
    return h.height<=55;
}

static void test_stance(int rate)
{
    mv_config c=mv_config_default();
    c.tick_rate=(float)rate;
    mv_system sys;
    mv_system_init(&sys,&c);
    test_world ctx={0};
    mv_world world;
    world_init(&world,&ctx);
    mv_state s=grounded_state();
    mv_input_state in={0};
    for(int pass=0;pass<4;pass++){
        in.crouch_held=true;
        int hold=(pass==2 ? 15*rate : rate/8);
        for(int i=0;i<hold;i++)mv_system_tick(&sys,&s,&in,&k_ak,false,&world,-1);
        assert(s.ducked);
        in.crouch_held=false;
        if(pass==2){
            world.is_free=low_roof;
            for(int i=0;i<rate;i++)mv_system_tick(&sys,&s,&in,&k_ak,false,&world,-1);
            assert(s.ducked && s.rise_fraction==0);
            world.is_free=test_is_free;
        }
        int ticks=0;
        while(s.ducked && ticks<rate){
            float before=s.rise_fraction;
            mv_system_tick(&sys,&s,&in,&k_ak,false,&world,-1);
            assert(!s.ducked || s.rise_fraction>before);
            ticks++;
        }
        assert(!s.ducked);
        if(pass==0 || pass==3)assert(ticks==1);
        if(pass==1)assert(ticks>rate/6);
        if(pass==2){
            assert(fabsf((float)ticks/(float)rate-.32f)<1.01f/(float)rate);
            for(int i=0;i<rate*2;i++)mv_system_tick(&sys,&s,&in,&k_ak,false,&world,-1);
        }
        printf("Приседание %d Гц, цикл %d, подъём %d тиков\n",rate,pass+1,ticks);
    }
}
static void test_hop_window(int hz)
{
    mv_config cfg=mv_config_default();
    cfg.tick_rate=(float)hz;
    mv_system sys;
    mv_system_init(&sys,&cfg);
    test_world ctx={0};
    mv_world world;
    world_init(&world,&ctx);
    int window=hz/32;
    for(int offset=0;offset<=window+1;offset++){
        mv_state s=grounded_state();
        s.land_pending=true;
        s.land_ticks=offset;
        s.vel.x=280;
        mv_input_state in={.jump_pressed=true};
        mv_events ev=mv_system_tick(&sys,&s,&in,&k_ak,false,&world,-1);
        assert(ev.jumped && ev.bhop_chained==(offset<window));
        assert(ev.bhop_penalty==(offset>=window));
        assert(offset<window ? s.vel.x>270 : s.vel.x<170);
    }
    for(int early=window;early<=window+1;early++){
        mv_state s={0};
        s.pos.y=1;
        s.vel.y=-1;
        mv_input_state in={.jump_pressed=true,.jump_held=true};
        for(int i=0;i<early;i++){
            if(i==early-1)s.pos.y=.00001f;
            mv_events ev=mv_system_tick(&sys,&s,&in,&k_ak,false,&world,-1);
            assert(!ev.jumped);
            in.jump_pressed=false;
        }
        assert(s.on_ground);
        s.vel.x=275;
        mv_events ev=mv_system_tick(&sys,&s,&in,&k_ak,false,&world,-1);
        assert(ev.bhop_chained==(early==window));
        if(early>window)assert(!ev.jumped && s.vel.x<275);
    }
    printf("Баннихоп %d Гц, окно %d тиков, ранний и поздний ввод проверены\n",hz,window);
}
int main(void) {
    const mv_config config = mv_config_default();
    const mv_weapon_speed_def *ak = mv_find_weapon_speed("ak47");
    assert(ak != NULL && ak->max_speed == 215.0f);
    printf("Strike Lite C11 movement core: tickrate %.0f Hz (dt %.6f s)\n",
           config.tick_rate, 1.0f / config.tick_rate);
    test_hop_window(64);test_hop_window(128);
    test_stance(64);test_stance(128);
    test_acceleration();
    test_jump();
    test_accuracy_and_geometry();
    test_jump_throw();
    test_config_round_trip();
    test_determinism();
    puts("All movement-core tests passed.");
    return 0;
}
