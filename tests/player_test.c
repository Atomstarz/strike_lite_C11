#include "Game/armory.h"
#include "Game/player.h"
#include "Math/geometry.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef struct floor_world { float floor_y; } floor_world;

static mv_move_result test_move_character(void *context, mv_vec3 pos, mv_vec3 vel,
                                          float dt, mv_hull hull, uint32_t flags)
{
    floor_world *world = (floor_world *)context;
    mv_move_result result;
    (void)hull;
    (void)flags;
    memset(&result, 0, sizeof(result));
    result.pos = mv_vec3_add(pos, mv_vec3_scale(vel, dt));
    result.vel = vel;
    if (result.pos.y <= world->floor_y && vel.y <= 0.0f) {
        result.pos.y = world->floor_y;
        result.vel.y = 0.0f;
        result.on_ground = true;
        result.ground_normal = mv_vec3_make(0.0f, 1.0f, 0.0f);
    }
    return result;
}

static bool test_is_free(void *context, mv_vec3 pos, mv_hull hull)
{
    (void)context; (void)pos; (void)hull;
    return true;
}

static void init_world(mv_world *world, floor_world *context)
{
    world->context = context;
    world->move_character = test_move_character;
    world->is_free = test_is_free;
}

static void test_loadout_and_reset(void)
{
    strike_player player;
    strike_weapon_catalog catalog;
    mv_config config = mv_config_default();
    strike_weapon_catalog_default(&catalog);
    strike_player_init(&player, &config);
    strike_player_set_loadout(&player, &catalog, 99);
    assert(player.weapon_count == 5);
    assert(player.current == 3); /* free pistol is the preferred initial weapon */
    assert(player.owned[3] && player.owned[4]);
    assert(!player.owned[0] && !player.owned[1] && !player.owned[2]);

    strike_player_reset(&player, mv_vec3_make(1.0f, 2.0f, 3.0f));
    assert(player.hp == 100.0f && strike_player_alive(&player));
    assert(player.current == 3);
    assert(fabsf(player.pos.x - 1.0f) < 1.0e-6f);
    assert(fabsf(player.pos.y - 2.0f) < 1.0e-6f);
    assert(fabsf(player.pos.z - 3.0f) < 1.0e-6f);
    assert(strike_player_weapon(&player) != NULL);
    assert(strike_player_weapon(&player)->cooldown > 0.0f);
    assert(fabsf(strike_player_height(&player) - 1.8f) < 1.0e-5f);
    assert(fabsf(strike_player_tick_dt(&player) - (1.0f / 64.0f)) < 1.0e-6f);
}

static void test_weapon_ownership_switching(void)
{
    strike_player player;
    strike_weapon_catalog catalog;
    mv_config config = mv_config_default();
    strike_weapon_catalog_default(&catalog);
    strike_player_init(&player, &config);
    strike_player_set_loadout(&player, &catalog, 123);
    strike_player_reset(&player, mv_vec3_make(0.0f, 0.0f, 0.0f));

    strike_player_give_weapon(&player, 0); /* AK replaces primary slot */
    assert(player.current == 0 && player.owned[0]);
    assert(!player.owned[1]);
    strike_player_give_weapon(&player, 1); /* M4 replaces AK */
    assert(player.current == 1 && player.owned[1] && !player.owned[0]);
    strike_player_select_slot(&player, 2);
    assert(player.current == 4);
    strike_player_next_owned(&player);
    assert(player.current == 1);
    strike_player_switch_to(&player, 0); /* cannot select an unowned weapon */
    assert(player.current == 1);

    strike_player_reset_loadout(&player);
    assert(!player.owned[0] && !player.owned[1]);
    assert(player.owned[3] && player.owned[4]);
    assert(player.armor == 0.0f && !player.kit);
}

static void test_view_and_recoil(void)
{
    strike_player player;
    strike_weapon_catalog catalog;
    mv_config config = mv_config_default();
    strike_player_view_input input = {10.0f, 100.0f, true};
    mv_vec3 direction;
    strike_weapon_catalog_default(&catalog);
    strike_player_init(&player, &config);
    strike_player_set_loadout(&player, &catalog, 55);
    strike_player_reset(&player, mv_vec3_make(0.0f, 0.0f, 0.0f));

    strike_player_update_view(&player, input, 1.0f / 60.0f, 2.0f, false);
    assert(player.yaw > 0.0f);
    assert(player.pitch < 0.0f);
    assert(player.quiet && player.walk_held);
    assert(player.pitch >= -89.0f * (STRIKE_PI / 180.0f));

    strike_player_add_punch(&player, (strike_vec2){2.0f, 3.0f});
    assert(strike_player_view_pitch(&player) > player.pitch);
    assert(strike_player_view_yaw(&player) > player.yaw);
    direction = strike_player_aim_direction(&player);
    assert(fabsf(mv_vec3_length(direction) - 1.0f) < 1.0e-5f);

    input = (strike_player_view_input){0.0f, 0.0f, false};
    strike_player_update_view(&player, input, 0.2f, 2.0f, false);
    assert(fabsf(player.punch_pitch) < 0.022f);
    assert(!player.quiet && !player.walk_held);

    input.look_y = 5000.0f;
    strike_player_update_view(&player, input, 0.016f, 2.0f, true);
    assert(player.pitch > 0.0f); /* inverted Y reverses vertical mouse look */
    assert(player.pitch <= 89.0f * (STRIKE_PI / 180.0f));
}

static void test_movement_tick_and_crouch(void)
{
    strike_player player;
    strike_weapon_catalog catalog;
    mv_config config = mv_config_default();
    floor_world floor = {0.0f};
    mv_world world;
    mv_input_state input = {0};
    mv_events events;
    int i;
    strike_weapon_catalog_default(&catalog);
    strike_player_init(&player, &config);
    strike_player_set_loadout(&player, &catalog, 77);
    strike_player_reset(&player, mv_vec3_make(0.0f, 0.0f, 0.0f));
    init_world(&world, &floor);

    input.forward = true;
    for (i = 0; i < 30; ++i) (void)strike_player_tick(&player, &input, &world, -1.0f);
    assert(player.pos.z < 0.0f);
    assert(strike_player_speed2d(&player) > 0.5f);
    assert(strike_player_max_speed_now(&player) == 240.0f);
    assert(player.noise == 12.0f);

    input.forward = false;
    input.crouch_held = true;
    (void)strike_player_tick(&player, &input, &world, -1.0f);
    assert(player.crouching);
    assert(fabsf(strike_player_height(&player) - 1.35f) < 1.0e-5f);
    assert(strike_player_max_speed_now(&player) < 100.0f);
    {
        strike_player_view_input view = {0};
        strike_player_update_view(&player, view, 0.05f, 2.0f, false);
        assert(player.crouch_amount > 0.0f);
        assert(strike_player_eye_position(&player).y < config.eye_stand / STRIKE_PLAYER_UNITS_PER_METER);
    }

    input.crouch_held = false;
    input.jump_pressed = true;
    events = strike_player_tick(&player, &input, &world, -1.0f);
    assert(events.jumped);
    assert(!player.on_ground && player.pos.y > 0.0f);
    input.jump_pressed = false;
    for (i = 0; i < 100 && !player.on_ground; ++i)
        (void)strike_player_tick(&player, &input, &world, -1.0f);
    assert(player.on_ground);
    /* landing_penalty_test */
    assert(player.landing>0);
    float after=strike_player_spread_degrees(&player);
    for(i=0;i<18;i++)(void)strike_player_tick(&player,&input,&world,-1);
    assert(player.landing==0 && strike_player_spread_degrees(&player)<after);
}

static void test_dead_player_and_accuracy(void)
{
    strike_player player;
    strike_weapon_catalog catalog;
    mv_config config = mv_config_default();
    floor_world floor = {0.0f};
    mv_world world;
    mv_input_state input = {0};
    mv_vec3 dead_eye;
    strike_weapon_catalog_default(&catalog);
    strike_player_init(&player, &config);
    strike_player_set_loadout(&player, &catalog, 8);
    strike_player_reset(&player, mv_vec3_make(2.0f, 0.0f, 4.0f));
    init_world(&world, &floor);

    assert(fabsf(strike_player_spread_degrees(&player) - 0.35f) < 1.0e-5f);
    player.movement_state.vel = mv_vec3_make(240.0f, 0.0f, 0.0f);
    assert(strike_player_spread_degrees(&player) > 0.35f);

    strike_player_take_damage(&player, 200.0f);
    assert(!strike_player_alive(&player));
    dead_eye = strike_player_eye_position(&player);
    assert(fabsf(dead_eye.y - 0.3f) < 1.0e-5f);
    player.movement_state.vel = mv_vec3_make(0.0f, 0.0f, 0.0f);
    input.forward = true;
    (void)strike_player_tick(&player, &input, &world, -1.0f);
    assert(fabsf(player.movement_state.vel.x) < 1.0e-5f);
    assert(fabsf(player.movement_state.vel.z) < 1.0e-5f);
}

static void test_shot_control(void)
{
    strike_player p;
    strike_weapon_catalog list;
    mv_config cfg=mv_config_default();
    strike_weapon_catalog_default(&list);
    sl_expand(&list);
    strike_player_init(&p,&cfg);
    strike_player_set_loadout(&p,&list,77);
    strike_player_reset(&p,(mv_vec3){0});
    for(size_t i=0;i<p.weapon_count;i++){
        p.current=(int)i;
        const strike_weapon_def *d=&p.weapons[i].def;
        if(d->melee)continue;
        p.scoped=d->zoom_fov>0;
        float speed=p.scoped && d->max_speed_scoped>0 ? d->max_speed_scoped : d->max_speed;
        p.movement_state.vel.x=0;
        p.crouching=false;
        float base=strike_player_spread_degrees(&p);
        assert(fabsf(base-d->base_spread)<.0001f);
        p.movement_state.vel.x=speed*.30f;
        assert(strike_player_spread_degrees(&p)==base);
        p.movement_state.vel.x=speed*.52f;
        float walk=strike_player_spread_degrees(&p);
        p.movement_state.vel.x=speed;
        float run=strike_player_spread_degrees(&p);
        assert(base<walk && walk<run);
        float gain=d->automatic && d->slot==0 ? 1.2f : 1;
        assert(fabsf(run-base-gain*d->move_spread)<.0001f);
        p.crouching=true;
        assert(fabsf(strike_player_spread_degrees(&p)-run)<.0001f);
        printf("%s: %.3f / %.3f / %.3f градусов\n",d->id,(double)base,(double)walk,(double)run);
    }
    const int fps[]={30,60,120,144,240};
    for(size_t k=0;k<5;k++){
        strike_player_reset(&p,(mv_vec3){0});
        strike_player_add_punch(&p,(strike_vec2){1,0});
        float start=p.punch_pitch;
        for(int frame=0;frame<fps[k]/2;frame++){
            strike_player_update_view(&p,(strike_player_view_input){0},1.f/(float)fps[k],1,false);
            if(!frame)assert(p.punch_pitch>start);
        }
        assert(fabsf(p.punch_pitch-expf(-1.25f)*STRIKE_PI/180)<.000001f);
    }
}
int main(void)
{
    test_loadout_and_reset();
    test_weapon_ownership_switching();
    test_view_and_recoil();
    test_shot_control();
    test_movement_tick_and_crouch();
    test_dead_player_and_accuracy();
    puts("All player tests passed.");
    return 0;
}
