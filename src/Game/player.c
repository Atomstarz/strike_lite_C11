#include "Game/player.h"

#include <math.h>
#include <string.h>

#include "Math/geometry.h"

#define STRIKE_DEG_TO_RAD (STRIKE_PI / 180.0f)
#define STRIKE_RAD_TO_DEG (180.0f / STRIKE_PI)

static float min_float(float a, float b) { return a < b ? a : b; }
static float max_float(float a, float b) { return a > b ? a : b; }
static float clamp_float(float value, float minimum, float maximum)
{
    return min_float(max_float(value, minimum), maximum);
}

static mv_weapon_speed player_weapon_speed(const strike_player *player)
{
    const strike_weapon *weapon = strike_player_weapon_const(player);
    if (weapon != NULL) return strike_weapon_movement_speed(&weapon->def);
    {
        mv_weapon_speed fallback = {"", "", 250.0f, 0.0f, false};
        return fallback;
    }
}

void strike_player_init(strike_player *player, const mv_config *movement_config)
{
    if (player == NULL) return;
    memset(player, 0, sizeof(*player));
    mv_system_init(&player->movement, movement_config);
    mv_state_init(&player->movement_state);
    player->recoil_scale=player->base_scale=player->move_scale=1;
    player->hurt_scale=0.15f; /* градусы при потере 30 HP */
    player->hp = 100.0f;
    player->on_ground = true;
    player->current = -1;
}

void strike_player_set_movement_config(strike_player *player, const mv_config *movement_config)
{
    if (player != NULL) mv_system_init(&player->movement, movement_config);
}

float strike_player_tick_dt(const strike_player *player)
{
    return player != NULL ? mv_system_tick_dt(&player->movement) : (1.0f / 64.0f);
}

void strike_player_set_loadout(strike_player *player, const strike_weapon_catalog *catalog,
                               uint64_t rng_seed)
{
    size_t i;
    if (player == NULL) return;
    player->weapon_count = 0;
    player->current = -1;
    if (catalog == NULL) return;
    player->weapon_count = catalog->count < STRIKE_PLAYER_MAX_WEAPONS ?
        catalog->count : STRIKE_PLAYER_MAX_WEAPONS;
    for (i = 0; i < player->weapon_count; ++i) {
        strike_weapon_init(&player->weapons[i], &catalog->items[i],
                           rng_seed + (uint64_t)i * UINT64_C(0x9E3779B97F4A7C15));
    }
    strike_player_reset_loadout(player);
    if (player->weapon_count > 0) {
        player->current = 0;
        for (i = 0; i < player->weapon_count; ++i) {
            if (player->owned[i] && player->weapons[i].def.slot == 1) {
                player->current = (int)i;
                break;
            }
        }
    }
}

void strike_player_reset_loadout(strike_player *player)
{
    size_t i;
    if (player == NULL) return;
    for (i = 0; i < player->weapon_count; ++i)
        player->owned[i] = player->weapons[i].def.price == 0;
    player->armor = 0.0f;
    player->helmet = false;
    player->kit = false;
}

void strike_player_reset(strike_player *player, mv_vec3 spawn_position)
{
    size_t i;
    int slot;
    if (player == NULL) return;
    mv_state_init(&player->movement_state);
    player->movement_state.pos = mv_vec3_scale(spawn_position, STRIKE_PLAYER_UNITS_PER_METER);
    player->movement_state.on_ground = true;
    player->pos = spawn_position;
    player->vel = mv_vec3_make(0.0f, 0.0f, 0.0f);
    player->yaw = 0.0f;
    player->pitch = 0.0f;
    player->slow=player->acceleration=player->takeoff_y=player->jump_height=0;
    player->tracking_jump=false;
    player->landing=0; player->recoil_return=2.5f;
    player->punch_pitch = 0.0f;
    player->punch_yaw = 0.0f;
    player->pending_pitch=player->pending_yaw=0;
    player->hp = 100.0f;
    player->on_ground = true;
    player->crouching = false;
    player->quiet = false;
    player->crouch_amount = 0.0f;
    player->land_noise_ticks = 0;
    player->noise = 0.0f;
    player->walk_held = false;
    player->scoped = false;
    player->frozen = false;
    for (i = 0; i < player->weapon_count; ++i) strike_weapon_refill(&player->weapons[i]);

    player->current = -1;
    for (slot = 0; slot <= 2 && player->current < 0; ++slot) {
        for (i = 0; i < player->weapon_count; ++i) {
            if (player->owned[i] && player->weapons[i].def.slot == slot) {
                player->current = (int)i;
                break;
            }
        }
    }
    if (player->current < 0 && player->weapon_count > 0) player->current = 0;
    {
        strike_weapon *weapon = strike_player_weapon(player);
        if (weapon != NULL) strike_weapon_equip(weapon);
    }
}

void strike_player_take_damage(strike_player *player, float damage)
{
    if (player != NULL) player->hp -= damage;
}

void strike_player_add_punch(strike_player *player, strike_vec2 pitch_yaw_degrees)
{
    if (player == NULL) return;
    const float pitch=pitch_yaw_degrees.x*STRIKE_DEG_TO_RAD;
    const float yaw=pitch_yaw_degrees.y*STRIKE_DEG_TO_RAD;
    player->punch_pitch+=.35f*pitch;
    player->punch_yaw+=.35f*yaw;
    player->pending_pitch+=.65f*pitch;
    player->pending_yaw+=.65f*yaw;
}

void strike_player_switch_to(strike_player *player, int index)
{
    if (player == NULL || index < 0 || (size_t)index >= player->weapon_count ||
        index == player->current || !player->owned[index]) return;
    {
        strike_weapon *current = strike_player_weapon(player);
        if (current != NULL) {
            strike_weapon_cancel_reload(current);
            strike_weapon_cancel_inspect(current);
        }
    }
    player->current = index;
    strike_weapon_equip(&player->weapons[index]);
}

void strike_player_give_weapon(strike_player *player, int index)
{
    size_t i;
    int slot;
    if (player == NULL || index < 0 || (size_t)index >= player->weapon_count) return;
    slot = player->weapons[index].def.slot;
    for (i = 0; i < player->weapon_count; ++i)
        if (player->weapons[i].def.slot == slot) player->owned[i] = false;
    player->owned[index] = true;
    strike_weapon_refill(&player->weapons[index]);
    strike_player_switch_to(player, index);
}

void strike_player_select_slot(strike_player *player, int slot_type)
{
    size_t i;
    if (player == NULL) return;
    for (i = 0; i < player->weapon_count; ++i) {
        if (player->owned[i] && player->weapons[i].def.slot == slot_type) {
            strike_player_switch_to(player, (int)i);
            return;
        }
    }
}

void strike_player_next_owned(strike_player *player)
{
    size_t step;
    int count;
    if (player == NULL || player->weapon_count == 0) return;
    count = (int)player->weapon_count;
    for (step = 1; step <= player->weapon_count; ++step) {
        int index = (player->current + (int)step) % count;
        if (index >= 0 && player->owned[index]) {
            strike_player_switch_to(player, index);
            return;
        }
    }
}

bool strike_player_alive(const strike_player *player)
{
    return player != NULL && player->hp > 0.0f;
}

float strike_player_height(const strike_player *player)
{
    if (player == NULL) return 0.0f;
    const mv_config *c=&player->movement.config;
    float rise=player->crouching ? player->movement_state.rise_fraction : 1;
    return (c->duck_height+(c->stand_height-c->duck_height)*rise)/STRIKE_PLAYER_UNITS_PER_METER;
}

float strike_player_speed2d(const strike_player *player)
{
    if (player == NULL) return 0.0f;
    return sqrtf(player->vel.x * player->vel.x + player->vel.z * player->vel.z);
}

float strike_player_spread_degrees(const strike_player *player)
{
    const strike_weapon *weapon;
    const strike_weapon_def *definition;
    mv_weapon_speed speed;
    float spread;
    if (player == NULL) return 0.0f;
    weapon = strike_player_weapon_const(player);
    if (weapon == NULL) return 0.0f;
    definition = &weapon->def;
    speed = player_weapon_speed(player);
    float motion=mv_system_move_inaccuracy01(&player->movement,&player->movement_state,
                                             &speed,player->scoped);
    float penalty=motion*definition->move_spread*player->move_scale;
    if(definition->automatic && definition->slot==0 && player->on_ground){
        float run=max_float(0,2*motion-1);
        penalty*=1+.20f*run*run;
    }
    spread=definition->base_spread*player->base_scale;
    if(definition->zoom_fov>0 && !player->scoped)spread+=definition->hip_spread;
    /* Приседание улучшает только устойчивый выстрел после торможения. */
    if(player->crouching && player->on_ground)
        spread*=1-.4f*(1-motion)*(1-player->movement_state.rise_fraction);
    spread+=penalty;
    if(!player->on_ground)spread+=definition->air_spread*(1+min_float(.6f,max_float(0,-player->vel.y)*.07f));
    spread+=player->landing*definition->landing_spread+strike_weapon_bloom(weapon);
    return spread;
}

float strike_player_max_speed_now(const strike_player *player)
{
    mv_weapon_speed speed;
    if (player == NULL) return 0.0f;
    speed = player_weapon_speed(player);
    return mv_system_get_max_speed(&player->movement, &speed, player->scoped,
                                   player->crouching, player->walk_held);
}

mv_vec3 strike_player_eye_position(const strike_player *player)
{
    mv_vec3 eye = {0.0f, 0.0f, 0.0f};
    if (player == NULL) return eye;
    eye = player->pos;
    if (!strike_player_alive(player)) {
        eye.y += 0.3f;
        return eye;
    }
    eye.y += (player->movement.config.eye_stand +
              (player->movement.config.eye_duck - player->movement.config.eye_stand) * player->crouch_amount) /
             STRIKE_PLAYER_UNITS_PER_METER;
    return eye;
}

mv_vec3 strike_player_aim_direction(const strike_player *player)
{
    if (player == NULL) return mv_vec3_make(0.0f, 0.0f, -1.0f);
    return strike_forward_from_angles(strike_player_view_yaw(player), strike_player_view_pitch(player));
}

float strike_player_view_yaw(const strike_player *player)
{
    return player != NULL ? player->yaw + player->punch_yaw : 0.0f;
}

float strike_player_view_pitch(const strike_player *player)
{
    return player != NULL ? player->pitch + player->punch_pitch : 0.0f;
}

strike_weapon *strike_player_weapon(strike_player *player)
{
    if (player == NULL || player->current < 0 || (size_t)player->current >= player->weapon_count) return NULL;
    return &player->weapons[player->current];
}

const strike_weapon *strike_player_weapon_const(const strike_player *player)
{
    if (player == NULL || player->current < 0 || (size_t)player->current >= player->weapon_count) return NULL;
    return &player->weapons[player->current];
}

void strike_player_look(strike_player *player,strike_player_view_input input,
                        float sensitivity_degrees_per_pixel,bool invert_y)
{
    if (player == NULL) return;
    if (strike_player_alive(player)) {
        player->yaw += input.look_x * sensitivity_degrees_per_pixel * STRIKE_DEG_TO_RAD;
        player->pitch -= input.look_y * sensitivity_degrees_per_pixel * (invert_y ? -1.0f : 1.0f) * STRIKE_DEG_TO_RAD;
    }
    player->pitch = clamp_float(player->pitch, -89.0f * STRIKE_DEG_TO_RAD, 89.0f * STRIKE_DEG_TO_RAD);
}

void strike_player_update_view(strike_player *player, strike_player_view_input input,
                               float dt, float sensitivity_degrees_per_pixel, bool invert_y)
{
    size_t i;

    if(!player)return;
    strike_player_look(player,input,sensitivity_degrees_per_pixel,invert_y);
    /* Точное затухание двух компонент. Суммарный импульс возвращается
       к нулю с прежней скоростью, остаток плавно передаётся в прицел. */
    const float decay=expf(-(player->recoil_return>0?player->recoil_return:2.5f)*dt), fast=expf(-48*dt);
    player->punch_pitch=player->punch_pitch*decay+player->pending_pitch*(decay-fast);
    player->punch_yaw=player->punch_yaw*decay+player->pending_yaw*(decay-fast);
    player->pending_pitch*=fast;
    player->pending_yaw*=fast;
    player->walk_held = input.quiet && strike_player_alive(player);
    player->quiet = player->walk_held;
    for (i = 0; i < player->weapon_count; ++i) strike_weapon_update(&player->weapons[i], dt);
}

mv_events strike_player_tick(strike_player *player, const mv_input_state *input,
                             const mv_world *world, float jump_subtick_fraction)
{
    mv_events events = {0};
    mv_input_state filtered;
    mv_weapon_speed speed;
    if (player == NULL || input == NULL || world == NULL) return events;
    filtered = *input;
    if (!strike_player_alive(player) || player->frozen) {
        filtered.climbing = false;
        filtered.forward = false;
        filtered.back = false;
        filtered.left = false;
        filtered.right = false;
        filtered.jump_held = false;
        filtered.jump_pressed = false;
        filtered.jump_throw_pressed = false;
        if (!strike_player_alive(player)) filtered.crouch_held = false;
    }
    player->movement_state.yaw = player->yaw;
    speed = player_weapon_speed(player);
    const float dt=strike_player_tick_dt(player);
    const mv_vec3 before=player->movement_state.vel;
    const float start_y=player->pos.y;
    /* Замедление влияет только на движение. Порог точности считается
       по обычной скорости оружия, вертикальный импульс сохраняется. */
    if(player->slow>0 && player->on_ground && !filtered.climbing){
        speed.max_speed*=1-player->slow;
        speed.max_speed_scoped*=1-player->slow;
        float cap=mv_system_get_max_speed(&player->movement,&speed,player->scoped,
                                         player->crouching,filtered.walk_held);
        float current=mv_speed2d(before);
        if(current>cap && current>0){
            player->movement_state.vel.x*=cap/current;
            player->movement_state.vel.z*=cap/current;
        }
    }
    player->slow=max_float(0,player->slow-2*dt);
    events = mv_system_tick(&player->movement, &player->movement_state, &filtered,
                            &speed, player->scoped, world, jump_subtick_fraction);
    player->pos = mv_vec3_scale(player->movement_state.pos, 1.0f / STRIKE_PLAYER_UNITS_PER_METER);
    player->vel = mv_vec3_scale(player->movement_state.vel, 1.0f / STRIKE_PLAYER_UNITS_PER_METER);
    player->acceleration=mv_speed2d(mv_vec3_sub(player->movement_state.vel,before))/
                         (STRIKE_PLAYER_UNITS_PER_METER*dt);
    if(events.jumped){
        player->tracking_jump=true;
        player->takeoff_y=start_y;
        player->jump_height=0;
    }
    if(player->tracking_jump){
        player->jump_height=max_float(player->jump_height,player->pos.y-player->takeoff_y);
        if(events.landed || filtered.climbing)player->tracking_jump=false;
    }
    player->on_ground = player->movement_state.on_ground;
    player->crouching = player->movement_state.ducked;
    float target=player->crouching ? 1-player->movement_state.rise_fraction : 0;
    float blend=1-expf(-12*strike_player_tick_dt(player));
    player->crouch_amount+=(target-player->crouch_amount)*blend;

    player->landing=max_float(0,player->landing-strike_player_tick_dt(player)*4);
    if(events.landed)player->landing=min_float(1,max_float(0,(events.fall_speed-100)/200));
    if (events.landed && events.fall_speed > 200.0f) player->land_noise_ticks = 26;
    else if (player->land_noise_ticks > 0) --player->land_noise_ticks;
    player->noise = player->land_noise_ticks > 0 ? 14.0f :
        ((player->movement_state.on_ground && events.speed2d > player->movement.config.footstep_speed) ? 12.0f : 0.0f);
    return events;
}
