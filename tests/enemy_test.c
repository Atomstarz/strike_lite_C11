#include "Game/enemy.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef struct mock_world {
    bool block_sight;
    int ray_calls;
    int move_calls;
    int path_calls;
} mock_world;

static bool mock_raycast(void *context, mv_vec3 origin, mv_vec3 direction,
                         float max_distance, float *hit_distance)
{
    mock_world *world = (mock_world *)context;
    (void)origin;
    (void)direction;
    (void)max_distance;
    ++world->ray_calls;
    if (world->block_sight && hit_distance != NULL) *hit_distance = 1.0f;
    return world->block_sight;
}

static bool low_wall(void *context,mv_vec3 origin,mv_vec3 direction,float limit,float *hit)
{
    (void)context; (void)direction;
    if(origin.y>=1.55f || limit<1)return false;
    *hit=1;
    return true;
}

static void mock_move(void *context, mv_vec3 *position, mv_vec3 *velocity,
                      float radius, float height, float dt)
{
    mock_world *world = (mock_world *)context;
    (void)radius;
    (void)height;
    ++world->move_calls;
    *position = mv_vec3_add(*position, mv_vec3_scale(*velocity, dt));
    if (position->y <= 0.0f && velocity->y <= 0.0f) {
        position->y = 0.0f;
        velocity->y = 0.0f;
    }
}

static size_t mock_find_path(void *context, mv_vec3 from, mv_vec3 to,
                             mv_vec3 *out_points, size_t capacity)
{
    mock_world *world = (mock_world *)context;
    (void)from;
    ++world->path_calls;
    if (capacity == 0) return 0;
    out_points[0] = to;
    return 1;
}

static strike_enemy_world make_world(mock_world *context)
{
    strike_enemy_world world;
    world.context = context;
    world.raycast = mock_raycast;
    world.move_character = mock_move;
    world.find_path = mock_find_path;
    return world;
}

static void test_lifecycle_and_helpers(void)
{
    strike_enemy enemy;
    mv_vec3 forward;
    mv_vec3 eye;
    mv_vec3 gun;
    strike_enemy_init(&enemy, mv_vec3_make(1.0f, 0.0f, 2.0f), 0.8f, 1, 7, 42);
    assert(strike_enemy_alive(&enemy));
    assert(enemy.state == STRIKE_ENEMY_IDLE);
    assert(enemy.hp == 100.0f && enemy.money == 800);
    assert(fabsf(enemy.pos.x - 1.0f) < 1.0e-6f);
    assert(fabsf(strike_enemy_noise(&enemy)) < 1.0e-6f);

    forward = strike_enemy_forward(&enemy);
    eye = strike_enemy_eye_position(&enemy);
    gun = strike_enemy_gun_position(&enemy);
    assert(fabsf(forward.z + 1.0f) < 1.0e-6f);
    assert(fabsf(eye.y - 1.6f) < 1.0e-6f);
    assert(gun.y > 1.0f && gun.z < enemy.pos.z);

    strike_enemy_respawn(&enemy, mv_vec3_make(-2.0f, 0.0f, 3.0f), 0.5f);
    assert(enemy.hp == 100.0f && enemy.state == STRIKE_ENEMY_IDLE);
    assert(fabsf(enemy.yaw - 0.5f) < 1.0e-6f);
    strike_enemy_set_skill(&enemy, 0.0f);
    assert(enemy.skill >= 0.1f);
    strike_enemy_set_skill(&enemy, 1.35f);
    assert(fabsf(enemy.skill - 1.35f) < 0.0001f);
}

static void test_visibility_attack_and_fire(void)
{
    strike_enemy enemy;
    strike_target_info target;
    mock_world mock = {false, 0, 0, 0};
    strike_enemy_world world = make_world(&mock);
    strike_enemy_event event = {0};
    int i;
    strike_enemy_init(&enemy, mv_vec3_make(0.0f, 0.0f, 0.0f), 1.0f, 1, 4, 101);
    memset(&target, 0, sizeof(target));
    target.id = 0;
    target.pos = mv_vec3_make(0.0f, 0.0f, -8.0f);
    target.eye = mv_vec3_make(0.0f, 1.6f, -8.0f);

    for (i = 0; i < 120; ++i) {
        event = strike_enemy_update(&enemy, 1.0f / 30.0f, &world, &target, 1);
        assert(enemy.state == STRIKE_ENEMY_ATTACK || enemy.state == STRIKE_ENEMY_CHASE);
        if (event.fired) break;
    }
    assert(mock.ray_calls > 0);
    assert(mock.move_calls > 0);
    assert(event.fired);
    assert(event.target_id == 0);
    assert(event.damage >= 5.0f && event.damage <= 7.0f);
    assert(enemy.flash > 0.0f);
    assert(strike_enemy_noise(&enemy) == 30.0f);
    world.raycast=low_wall;
    enemy.hold=true;
    for(i=0;i<180;i++){
        event=strike_enemy_update(&enemy,1.f/60,&world,&target,1);
        if(event.fired)break;
    }
    assert(event.fired && !event.hit);
    assert(fabsf(mv_vec3_length(mv_vec3_sub(event.to,event.from))-1)<.01f);
}

static void test_hearing_chase_and_path(void)
{
    strike_enemy enemy;
    strike_target_info target;
    mock_world mock = {true, 0, 0, 0};
    strike_enemy_world world = make_world(&mock);
    strike_enemy_event event;
    strike_enemy_init(&enemy, mv_vec3_make(0.0f, 0.0f, 0.0f), 0.9f, 0, 8, 77);
    memset(&target, 0, sizeof(target));
    target.id = 12;
    target.pos = mv_vec3_make(0.0f, 0.0f, -7.0f);
    target.eye = mv_vec3_make(0.0f, 1.6f, -7.0f);
    target.noise = 10.0f;

    event = strike_enemy_update(&enemy, 0.1f, &world, &target, 1);
    assert(!event.fired);
    assert(enemy.state == STRIKE_ENEMY_CHASE);
    assert(enemy.have_last);
    assert(mock.path_calls == 1);
    assert(enemy.pos.z < 0.0f);

    enemy.hold = true;
    enemy.has_goal = true;
    enemy.goal = mv_vec3_make(5.0f, 0.0f, 0.0f);
    event = strike_enemy_update(&enemy, 0.1f, &world, NULL, 0);
    assert(enemy.state == STRIKE_ENEMY_CHASE || enemy.state == STRIKE_ENEMY_IDLE);
}

static void test_patrol_and_lost_target(void)
{
    strike_enemy enemy;
    mock_world mock = {false, 0, 0, 0};
    strike_enemy_world world = make_world(&mock);
    strike_target_info target;
    int i;
    strike_enemy_init(&enemy, mv_vec3_make(0.0f, 0.0f, 0.0f), 1.0f, 0, 2, 99);
    enemy.has_goal = true;
    enemy.goal = mv_vec3_make(4.0f, 0.0f, 0.0f);
    (void)strike_enemy_update(&enemy, 0.1f, &world, NULL, 0);
    assert(enemy.state == STRIKE_ENEMY_PATROL);
    assert(mock.path_calls == 1);
    assert(enemy.pos.x > 0.0f);

    memset(&target, 0, sizeof(target));
    target.id = 3;
    target.pos = mv_vec3_make(0.0f, 0.0f, -8.0f);
    target.eye = mv_vec3_make(0.0f, 1.6f, -8.0f);
    (void)strike_enemy_update(&enemy, 0.05f, &world, &target, 1);
    assert(enemy.have_last);
    mock.block_sight = true;
    for (i = 0; i < 130; ++i)
        (void)strike_enemy_update(&enemy, 0.05f, &world, NULL, 0);
    assert(!enemy.have_last);
}

static void test_damage_and_ray_hit(void)
{
    strike_enemy enemy;
    float distance = -1.0f;
    bool head = false;
    strike_enemy_init(&enemy, mv_vec3_make(0.0f, 0.0f, 0.0f), 1.0f, 1, 1, 12);
    assert(strike_enemy_ray_hit(&enemy, mv_vec3_make(0.0f, 1.0f, -4.0f),
                                mv_vec3_make(0.0f, 0.0f, 1.0f), 10.0f,
                                &distance, &head));
    assert(!head && fabsf(distance - 3.65f) < 1.0e-5f);
    assert(strike_enemy_ray_hit(&enemy, mv_vec3_make(0.0f, 1.7f, -4.0f),
                                mv_vec3_make(0.0f, 0.0f, 1.0f), 10.0f,
                                &distance, &head));
    assert(head);
    assert(!strike_enemy_ray_hit(&enemy, mv_vec3_make(0.0f, 3.0f, -4.0f),
                                 mv_vec3_make(0.0f, 0.0f, 1.0f), 10.0f,
                                 &distance, &head));

    assert(!strike_enemy_take_damage(&enemy, 35.0f, mv_vec3_make(2.0f, 0.0f, 0.0f)));
    assert(enemy.hp == 65.0f && enemy.have_last && enemy.hit_flash > 0.0f);
    assert(strike_enemy_take_damage(&enemy, 100.0f, mv_vec3_make(2.0f, 0.0f, 0.0f)));
    assert(!strike_enemy_alive(&enemy));
    (void)strike_enemy_update(&enemy, 0.5f, NULL, NULL, 0);
    assert(fabsf(enemy.dead_time - 0.5f) < 1.0e-6f);
    assert(!strike_enemy_take_damage(&enemy, 100.0f, mv_vec3_make(0.0f, 0.0f, 0.0f)));
}

int main(void)
{
    test_lifecycle_and_helpers();
    test_visibility_attack_and_fire();
    test_hearing_chase_and_path();
    test_patrol_and_lost_target();
    test_damage_and_ray_hit();
    puts("All enemy tests passed.");
    return 0;
}
