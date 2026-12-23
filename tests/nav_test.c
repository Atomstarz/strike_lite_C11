#include "Game/nav.h"
#include "Game/enemy.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static const mv_vec3 TEST_COLOR = {100.0f, 100.0f, 100.0f};

static void init_empty_level(strike_level *level)
{
    memset(level, 0, sizeof(*level));
    level->map_id = STRIKE_MAP_CITADEL;
    strike_rng_seed(&level->rng, 123u);
}

static void test_open_map_and_shortcut(void)
{
    strike_level level;
    strike_nav nav;
    mv_vec3 path[32];
    size_t count;
    init_empty_level(&level);
    assert(strike_nav_init(&nav, &level));
    assert(strike_nav_size(&nav) == 64);
    assert(!strike_nav_is_blocked(&nav, 10, 10));
    assert(strike_nav_is_blocked(&nav, -1, 10));
    assert(strike_nav_is_blocked(&nav, 64, 10));

    count = strike_nav_find_path(&nav, mv_vec3_make(-12.0f, 0.0f, -8.0f),
                                 mv_vec3_make(12.0f, 0.0f, 8.0f), path, 32u);
    assert(count >= 1u && count <= 3u); /* Original shortcut checks at most 14 cells per segment. */
    assert(fabsf(path[count - 1u].x - 12.0f) < 1.0e-5f);
    assert(fabsf(path[count - 1u].z - 8.0f) < 1.0e-5f);

    /* Huge finite coordinates are safely clamped to the grid instead of overflowing int. */
    count = strike_nav_find_path(&nav, mv_vec3_make(-1.0e30f, 0.0f, -1.0e30f),
                                 mv_vec3_make(1.0e30f, 0.0f, 1.0e30f), path, 32u);
    assert(count > 0u);

    strike_nav_destroy(&nav);
    strike_level_destroy(&level);
}

static void test_wall_detour_and_goal_adjustment(void)
{
    strike_level level;
    strike_nav nav;
    mv_vec3 path[64];
    size_t count;
    bool detoured = false;
    size_t i;
    init_empty_level(&level);
    assert(strike_level_add_box_y(&level, -0.5f, 0.0f, -4.0f,
                                  0.5f, 3.0f, 4.0f,
                                  STRIKE_MAT_CONCRETE, TEST_COLOR));
    assert(strike_nav_init(&nav, &level));
    assert(strike_nav_is_blocked(&nav, 31, 31));
    assert(strike_nav_is_blocked(&nav, 32, 32));

    count = strike_nav_find_path(&nav, mv_vec3_make(-7.0f, 0.0f, 0.0f),
                                 mv_vec3_make(7.0f, 0.0f, 0.0f), path, 64u);
    assert(count > 1u);
    for (i = 0u; i < count; ++i) {
        if (fabsf(path[i].z) > 4.0f) detoured = true;
    }
    assert(detoured);

    /* A target inside solid geometry is replaced by the last reachable waypoint. */
    count = strike_nav_find_path(&nav, mv_vec3_make(-7.0f, 0.0f, 0.0f),
                                 mv_vec3_make(0.0f, 0.0f, 0.0f), path, 64u);
    assert(count > 0u);
    assert(!(path[count - 1u].x > -0.5f && path[count - 1u].x < 0.5f &&
             path[count - 1u].z > -4.0f && path[count - 1u].z < 4.0f));

    strike_nav_destroy(&nav);
    strike_level_destroy(&level);
}

static void test_no_path_and_rebuild(void)
{
    strike_level level;
    strike_nav nav;
    mv_vec3 path[16];
    size_t count;
    init_empty_level(&level);
    assert(strike_nav_init(&nav, &level));
    assert(!strike_nav_is_blocked(&nav, 31, 20));

    assert(strike_level_add_box_y(&level, -0.5f, 0.0f, -40.0f,
                                  0.5f, 3.0f, 40.0f,
                                  STRIKE_MAT_METAL, TEST_COLOR));
    assert(strike_nav_rebuild(&nav));
    assert(strike_nav_is_blocked(&nav, 31, 20));
    assert(strike_nav_is_blocked(&nav, 32, 20));
    count = strike_nav_find_path(&nav, mv_vec3_make(-8.0f, 0.0f, 0.0f),
                                 mv_vec3_make(8.0f, 0.0f, 0.0f), path, 16u);
    assert(count == 0u);

    strike_nav_destroy(&nav);
    strike_level_destroy(&level);
}

static void test_original_maps_have_routes(void)
{
    strike_level level;
    strike_nav nav;
    mv_vec3 path[STRIKE_ENEMY_PATH_MAX];
    int map_id;
    for (map_id = 0; map_id < STRIKE_LEVEL_MAP_COUNT; ++map_id) {
        size_t count;
        assert(strike_level_init(&level, map_id, 900u + (uint64_t)map_id));
        assert(strike_nav_init(&nav, &level));
        count = strike_nav_find_path(&nav, level.defense_spawn[0],
                                     level.attack_spawn[0], path,
                                     STRIKE_ENEMY_PATH_MAX);
        assert(count > 0u);
        assert(count <= STRIKE_ENEMY_PATH_MAX);
        if (map_id >= STRIKE_MAP_FOUNDRY) {
            for (int i=0; i<10; ++i) {
                mv_vec3 p=i<5 ? level.attack_spawn[i] : level.defense_spawn[i-5];
                assert(!strike_nav_is_blocked(&nav,(int)p.x+32,(int)p.z+32));
                assert(strike_nav_find_path(&nav,p,level.site_a.pos,path,STRIKE_ENEMY_PATH_MAX));
                assert(strike_nav_find_path(&nav,p,level.site_b.pos,path,STRIKE_ENEMY_PATH_MAX));
            }
        }
        strike_nav_destroy(&nav);
        strike_level_destroy(&level);
    }
}

static void test_enemy_world_callback_adapters(void)
{
    strike_level level;
    strike_nav nav;
    strike_enemy_world world;
    mv_vec3 path[8];
    mv_vec3 position = mv_vec3_make(0.0f, 1.0f, 0.0f);
    mv_vec3 velocity = mv_vec3_make(0.0f, -2.0f, 0.0f);
    float hit_distance = -1.0f;
    size_t count;

    init_empty_level(&level);
    assert(strike_nav_init(&nav, &level));
    world.context = &nav;
    world.raycast = strike_nav_raycast_callback;
    world.move_character = strike_nav_move_callback;
    world.find_path = strike_nav_find_path_callback;

    assert(world.raycast(world.context, mv_vec3_make(0.0f, 2.0f, 0.0f),
                         mv_vec3_make(0.0f, -1.0f, 0.0f), 5.0f, &hit_distance));
    assert(fabsf(hit_distance - 2.0f) < 1.0e-5f);
    world.move_character(world.context, &position, &velocity, 0.35f, 1.8f, 0.6f);
    assert(position.y == 0.0f && velocity.y == 0.0f);
    count = world.find_path(world.context, mv_vec3_make(-3.0f, 0.0f, 0.0f),
                            mv_vec3_make(3.0f, 0.0f, 0.0f), path, 8u);
    assert(count >= 1u && count <= 2u);
    strike_nav_destroy(&nav);
    strike_level_destroy(&level);
}

int main(void)
{
    test_open_map_and_shortcut();
    test_wall_detour_and_goal_adjustment();
    test_no_path_and_rebuild();
    test_original_maps_have_routes();
    test_enemy_world_callback_adapters();
    puts("All navigation tests passed.");
    return 0;
}
