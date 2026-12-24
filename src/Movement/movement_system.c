#include "Movement/movement_system.h"

#include <math.h>
#include <string.h>

static float minf(float a, float b) { return a < b ? a : b; }
static float maxf(float a, float b) { return a > b ? a : b; }
static float clampf(float v, float lo, float hi) { return minf(maxf(v, lo), hi); }

void mv_state_init(mv_state *state) {
    if (!state) return;
    memset(state, 0, sizeof *state);
}

void mv_system_init(mv_system *system, const mv_config *config) {
    if (!system) return;
    system->config = config ? *config : mv_config_default();
    if (system->config.tick_rate < 1.0f) system->config.tick_rate = 64.0f;
}

float mv_system_tick_dt(const mv_system *system) {
    if (!system || system->config.tick_rate <= 0.0f) return 1.0f / 64.0f;
    return 1.0f / system->config.tick_rate;
}

static int ticks_from_seconds(float seconds, float dt) {
    return (int)lroundf(seconds / dt);
}

static void scale_horizontal(mv_vec3 *v, float scale) {
    v->x *= scale;
    v->z *= scale;
}

static void cap_horizontal(mv_vec3 *v, float cap) {
    const float speed = mv_speed2d(*v);
    if (speed > cap && speed > 1.0e-6f) scale_horizontal(v, cap / speed);
}

static void apply_friction(mv_vec3 *v, const mv_config *config, float dt) {
    const float speed = mv_speed2d(*v);
    float control, drop, new_speed;
    if (speed < 0.1f) { v->x = 0.0f; v->z = 0.0f; return; }
    control = maxf(speed, config->stop_speed);
    drop = control * config->friction * dt;
    new_speed = maxf(speed - drop, 0.0f);
    scale_horizontal(v, new_speed / speed);
}

static void accelerate(mv_vec3 *v, mv_vec3 wish_dir, float wish_speed,
                       float accel, float floor_speed, float dt) {
    const float current = v->x * wish_dir.x + v->z * wish_dir.z;
    const float add = wish_speed - current;
    float amount;
    if (add <= 0.0f) return;
    amount = minf(accel * dt * maxf(floor_speed, wish_speed), add);
    v->x += wish_dir.x * amount;
    v->z += wish_dir.z * amount;
}

static void air_accelerate(mv_vec3 *v, mv_vec3 wish_dir, float wish_speed,
                           const mv_config *config, float dt) {
    const float capped = minf(wish_speed, config->air_wishspeed_cap);
    const float current = v->x * wish_dir.x + v->z * wish_dir.z;
    const float add = capped - current;
    float amount;
    if (add <= 0.0f) return;
    amount = minf(config->air_accelerate * wish_speed * dt, add);
    v->x += wish_dir.x * amount;
    v->z += wish_dir.z * amount;
}

float mv_system_get_max_speed(const mv_system *system, const mv_weapon_speed *weapon,
                              bool aiming, bool ducking, bool walking) {
    float base, modifier = 1.0f;
    if (!system || !weapon) return 0.0f;
    base = aiming && weapon->max_speed_scoped > 0.0f ? weapon->max_speed_scoped : weapon->max_speed;
    if (ducking) modifier = minf(modifier, system->config.duck_modifier);
    if (walking) modifier = minf(modifier, system->config.walk_modifier);
    return minf(base * modifier, system->config.sv_max_speed);
}

float mv_system_move_inaccuracy01(const mv_system *system, const mv_state *state,
                                  const mv_weapon_speed *weapon, bool aiming) {
    float base, threshold, speed;
    (void)system;
    if (!state || !weapon) return 1.0f;
    if (!state->on_ground) return 1.0f;
    base = aiming && weapon->max_speed_scoped > 0.0f ? weapon->max_speed_scoped : weapon->max_speed;
    threshold = (system ? system->config.accuracy_threshold : 0.34f) * base;
    speed = mv_speed2d(state->vel);
    if (speed <= threshold) return 0.0f;
    return clampf((speed - threshold) / maxf(base - threshold, 1.0e-3f), 0.0f, 1.0f);
}

bool mv_system_is_accurate(const mv_system *system, const mv_state *state,
                           const mv_weapon_speed *weapon, bool aiming) {
    return mv_system_move_inaccuracy01(system, state, weapon, aiming) <= 0.0f;
}

mv_events mv_system_tick(const mv_system *system, mv_state *state, const mv_input_state *input,
                         const mv_weapon_speed *weapon, bool aiming, const mv_world *world,
                         float jump_subtick_fraction) {
    mv_events ev = {0};
    const mv_config *c;
    const float dt = mv_system_tick_dt(system);
    mv_hull stand, duck;
    bool was_ground, jumped = false, want_jump;
    float base_max, max_speed, wish_speed, pre_vy;
    int window_ticks;
    mv_vec3 fwd, right, wish, wish_dir;
    mv_move_result result;

    if (!system || !state || !input || !weapon || !world || !world->move_character || !world->is_free) return ev;
    c = &system->config;
    stand.half_width = duck.half_width = c->hull_half_width;
    stand.height = c->stand_height;
    duck.height = c->duck_height;
    ++state->tick;
    if(input->climbing){
        state->rise_fraction=state->rise_seconds=0;
        state->jump_buffer=state->land_ticks=state->ground_ticks=state->air_ticks=0;
        state->air_lift=state->land_pending=false;
        mv_vec3 velocity=input->climb_velocity;
        if(input->jump_pressed){
            velocity.y=c->jump_impulse;
            ev.jumped=true;
            state->jump_cooldown=ticks_from_seconds(c->jump_spam_penalty,dt);
        }
        result=world->move_character(world->context,state->pos,velocity,dt,
                                     state->ducked ? duck : stand,MV_MOVE_NONE);
        state->pos=result.pos;
        state->on_ground=result.on_ground;
        /* При отпускании хвата не переносим скорость подъёма в прыжок. */
        state->vel=ev.jumped ? result.vel : mv_vec3_make(0,0,0);
        return ev;
    }

    /* Нагрузка считается в тиках симуляции. Первое короткое приседание свободно. */
    if(input->crouch_held){
        if(!state->ducked || state->rise_fraction>0)
            state->duck_load=minf(1, state->duck_load+.40f);
        state->duck_seconds=minf(15,state->duck_seconds+dt);
        state->rise_fraction=state->rise_seconds=0;
        if(!state->on_ground && !state->ducked && !state->air_lift){
            mv_vec3 lifted=state->pos;
            lifted.y+=c->crouch_jump_lift;
            if(world->is_free(world->context,lifted,duck)){
                state->pos=lifted;
                state->air_lift=true;
            }
        }
        state->ducked=true;
    }else if(state->ducked){
        mv_vec3 feet=state->pos;
        if(state->air_lift)feet.y-=c->crouch_jump_lift;
        if(world->is_free(world->context,feet,stand)){
            if(state->rise_seconds==0){
                float repeated=clampf((state->duck_load-.4f)/.6f,0,1);
                float sustained=clampf((state->duck_seconds-8)/7,0,1);
                state->rise_seconds=.32f*maxf(repeated,sustained);
            }
            if(state->air_lift){
                state->pos=feet;
                state->air_lift=false;
            }
            state->rise_fraction+=dt/maxf(dt,state->rise_seconds);
            if(state->rise_fraction>=1){
                state->ducked=false;
                state->rise_fraction=state->rise_seconds=state->duck_seconds=0;
            }
        }
    }else{
        state->duck_load=maxf(0,state->duck_load-dt*.65f);
    }
    duck.height+=(stand.height-duck.height)*state->rise_fraction;

    /* 2. Tick counters and buffered jump. */
    was_ground = state->on_ground;
    if (was_ground) {
        ++state->ground_ticks;
        state->air_ticks = 0;
        if (state->land_pending) ++state->land_ticks;
    } else {
        state->ground_ticks = 0;
        ++state->air_ticks;
    }
    if (state->jump_cooldown > 0) --state->jump_cooldown;
    if (input->jump_pressed || input->jump_throw_pressed) {
        const int buffer_ticks = ticks_from_seconds(c->jump_buffer, dt);
        state->jump_buffer = buffer_ticks > 1 ? buffer_ticks : 1;
    }
    window_ticks = ticks_from_seconds(c->bhop_window, dt);

    /* 3. Desired movement. */
    base_max = aiming && weapon->max_speed_scoped > 0.0f ? weapon->max_speed_scoped : weapon->max_speed;
    max_speed = mv_system_get_max_speed(system, weapon, aiming, state->ducked, input->walk_held);
    fwd = mv_vec3_make(sinf(state->yaw), 0.0f, -cosf(state->yaw));
    right = mv_vec3_make(cosf(state->yaw), 0.0f, sinf(state->yaw));
    wish = mv_vec3_add(
        mv_vec3_scale(fwd, (input->forward ? 1.0f : 0.0f) - (input->back ? 1.0f : 0.0f)),
        mv_vec3_scale(right, (input->right ? 1.0f : 0.0f) - (input->left ? 1.0f : 0.0f)));
    if (mv_vec3_length(wish) > 1.0e-4f) {
        wish_dir = mv_vec3_normalize(wish);
        wish_speed = max_speed;
    } else {
        wish_dir = mv_vec3_make(0.0f, 0.0f, 0.0f);
        wish_speed = 0.0f;
    }

    /* 4. Jump. */
    want_jump = state->jump_buffer > 0 || (c->auto_bunnyhopping && input->jump_held);
    if (was_ground && state->jump_cooldown == 0 && want_jump) {
        const bool chained = state->land_pending && state->land_ticks <= window_ticks;
        state->bhop_chain = chained ? state->bhop_chain + 1 : 1;
        ev.bhop_chained = chained;
        state->land_pending = false;
        state->vel.y = c->jump_impulse;
        cap_horizontal(&state->vel, c->enable_bunnyhopping ? c->bhop_speed_cap : c->prevent_bhop_factor * base_max);
        if (input->crouch_held) {
            mv_vec3 lifted;
            state->ducked = true;
            lifted = state->pos;
            lifted.y += c->crouch_jump_lift;
            if (world->is_free(world->context, lifted, duck)) {
                state->pos = lifted;
                state->air_lift = true;
            }
        }
        state->jump_cooldown = ticks_from_seconds(c->jump_spam_penalty, dt);
        state->jump_buffer = 0;
        if (input->jump_throw_pressed)
            state->jump_throw_ticks = (int)maxf(1.0f, (float)ticks_from_seconds(c->jump_throw_delay, dt));
        state->on_ground = false;
        jumped = true;
        ev.jumped = true;
    }

    /* 5. Ground or air acceleration. */
    if (!jumped && was_ground) {
        if (state->land_pending && state->land_ticks > window_ticks) {
            cap_horizontal(&state->vel, c->land_penalty_fraction * base_max);
            state->land_pending = false;
            state->bhop_chain = 0;
            ev.bhop_penalty = true;
        }
        {
            const bool bhop_intent = state->land_pending && state->land_ticks <= window_ticks &&
                                     (input->jump_held || state->jump_buffer > 0);
            if (!bhop_intent) apply_friction(&state->vel, c, dt);
        }
        accelerate(&state->vel, wish_dir, wish_speed, c->accelerate, c->accel_wishspeed_floor, dt);
        state->vel.y = -c->ground_stick_speed;
    } else {
        state->vel.y -= c->gravity * dt * 0.5f;
        air_accelerate(&state->vel, wish_dir, wish_speed, c, dt);
        if (c->enable_bunnyhopping) cap_horizontal(&state->vel, c->bhop_speed_cap);
    }

    /* 6. Collision. */
    pre_vy = state->vel.y;
    result = world->move_character(world->context, state->pos, state->vel, dt,
                                   state->ducked ? duck : stand, MV_MOVE_NONE);
    state->pos = result.pos;
    state->vel = result.vel;
    if (jumped && jump_subtick_fraction >= 0.0f)
        state->pos.y -= c->jump_impulse * dt * clampf(jump_subtick_fraction, 0.0f, 1.0f);

    /* 7. Finish gravity and landing. */
    if (!result.on_ground) state->vel.y -= c->gravity * dt * 0.5f;
    if (result.on_ground) {
        if (!was_ground) {
            ev.landed = true;
            ev.fall_speed = maxf(0.0f, -pre_vy);
            state->land_pending = true;
            state->land_ticks = 0;
            state->air_lift = false;
        }
        state->vel.y = 0.0f;
    }
    state->on_ground = result.on_ground;

    /* 8. Delayed jump-throw release. */
    if (state->jump_throw_ticks > 0 && --state->jump_throw_ticks == 0) ev.release_attack = true;
    if (state->jump_buffer > 0 && !jumped) --state->jump_buffer;
    ev.speed2d = mv_speed2d(state->vel);
    return ev;
}
