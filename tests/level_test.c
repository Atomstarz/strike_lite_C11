#include "Game/level.h"

#include <stdlib.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "CHECK failed: %s (%s:%d)\n", #expr, __FILE__, __LINE__); abort(); } } while (0)

static void test_map_builds(void)
{
    strike_level level;
    int map;
    const size_t minimum_boxes[STRIKE_LEVEL_MAP_COUNT] = {70, 65, 60, 75, 80, 25, 50, 35, 25, 20};
    const char *names[STRIKE_LEVEL_MAP_COUNT] = {"Citadel", "Depot", "Silo", "Obelisk", "Foundry","Freight","Bastion","Relay","Range","Boxes"};
    for (map = 0; map < STRIKE_LEVEL_MAP_COUNT; ++map) {
        CHECK(strike_level_init(&level, map, 1234u));
        CHECK(level.map_id == (strike_map_id)map);
        CHECK(level.box_count >= minimum_boxes[map]);
        CHECK(level.has_core);
        CHECK(level.core_index < level.box_count);
        CHECK(level.boxes[level.core_index].material == STRIKE_MAT_METAL);
        CHECK(strcmp(strike_level_map_name(map), names[map]) == 0);
        CHECK(level.atmosphere.fog_far > level.atmosphere.fog_near);
        CHECK(level.site_a.radius > 0.0f && level.site_b.radius > 0.0f);
        CHECK(level.attack_spawn[0].z > 0.0f);
        CHECK(level.defense_spawn[0].z < 0.0f);
        for(int j=0;j<5;j++){
            CHECK(!strike_level_overlaps_any(&level,strike_make_body(level.attack_spawn[j],.35f,1.8f)));
            CHECK(!strike_level_overlaps_any(&level,strike_make_body(level.defense_spawn[j],.35f,1.8f)));
        }
        strike_level_destroy(&level);
    }
}

static void test_geometry_and_collision(void)
{
    strike_level level;
    mv_vec3 pos = mv_vec3_make(0.0f, 0.0f, 0.0f);
    mv_vec3 vel = mv_vec3_make(4.0f, 0.0f, 0.0f);
    strike_aabb area;
    memset(&level, 0, sizeof(level));
    CHECK(strike_level_add_box(&level, 2.0f, 0.0f, 1.0f, 4.0f, 2.0f,
                                STRIKE_MAT_WOOD, mv_vec3_make(120, 80, 40)));
    area.min = mv_vec3_make(1.7f, 0.0f, -0.2f);
    area.max = mv_vec3_make(2.3f, 1.0f, 0.2f);
    CHECK(strike_level_overlaps_any(&level, area));
    CHECK(strike_material_penetration(STRIKE_MAT_WOOD) == 0.78f);
    CHECK(strike_material_penetration(STRIKE_MAT_CONCRETE) == 0.0f);

    CHECK(!strike_level_move(&level, &pos, &vel, 0.35f, 1.8f, 0.5f));
    CHECK(pos.x < 1.16f && pos.x > 1.14f);
    CHECK(vel.x == 0.0f);

    pos = mv_vec3_make(2.0f, 2.0f, 0.0f);
    vel = mv_vec3_make(0.0f, -4.0f, 0.0f);
    CHECK(strike_level_move(&level, &pos, &vel, 0.35f, 1.8f, 0.5f));
    CHECK(pos.y == 2.0f);
    CHECK(vel.y == 0.0f);
    strike_level_destroy(&level);
}

static void test_step_up_and_ray_queries(void)
{
    strike_level level;
    mv_vec3 pos = mv_vec3_make(0.0f, 0.0f, 0.0f);
    mv_vec3 vel = mv_vec3_make(2.0f, 0.0f, 0.0f);
    strike_ray_box_hit hits[4];
    float distance = -1.0f;
    size_t count;
    memset(&level, 0, sizeof(level));
    CHECK(strike_level_add_box(&level, 1.0f, 0.0f, 0.6f, 2.0f, 0.3f,
                                STRIKE_MAT_CONCRETE, mv_vec3_make(100, 100, 100)));
    CHECK(!strike_level_move(&level, &pos, &vel, 0.25f, 1.7f, 0.5f));
    CHECK(pos.y > 0.29f && pos.y < 0.31f);

    CHECK(strike_level_add_box(&level, 4.0f, 0.0f, 1.0f, 2.0f, 3.0f,
                                STRIKE_MAT_METAL, mv_vec3_make(100, 100, 100)));
    CHECK(strike_level_add_box(&level, 7.0f, 0.0f, 1.0f, 2.0f, 3.0f,
                                STRIKE_MAT_WOOD, mv_vec3_make(100, 100, 100)));
    CHECK(strike_level_raycast(&level, mv_vec3_make(0, 0.1f, 0), mv_vec3_make(1, 0, 0), 10, &distance));
    CHECK(distance > 0.6f && distance < 0.8f);
    count = strike_level_ray_boxes(&level, mv_vec3_make(0, 0.1f, 0), mv_vec3_make(1, 0, 0), 10, hits, 4);
    CHECK(count == 3);
    CHECK(hits[0].t_in < hits[1].t_in && hits[1].t_in < hits[2].t_in);
    CHECK(hits[1].box_index == 1 && hits[2].box_index == 2);
    strike_level_destroy(&level);
}

static void test_ground_random_and_callbacks(void)
{
    strike_level level;
    mv_vec3 pos = mv_vec3_make(0.0f, 0.1f, 0.0f);
    mv_vec3 vel = mv_vec3_make(0.0f, -1.0f, 0.0f);
    mv_vec3 point;
    float hit = -1.0f;
    memset(&level, 0, sizeof(level));
    strike_rng_seed(&level.rng, 55u);
    CHECK(strike_level_move(&level, &pos, &vel, 0.3f, 1.8f, 0.2f));
    CHECK(pos.y == 0.0f && vel.y == 0.0f);
    CHECK(strike_level_raycast_callback(&level, mv_vec3_make(0, 2, 0),
                                         mv_vec3_make(0, -1, 0), 5, &hit));
    CHECK(fabsf(hit - 2.0f) < 1.0e-6f);
    point = strike_level_random_open_point(&level);
    CHECK(point.y == 0.0f);
    CHECK(point.x >= -29.5f && point.x <= 29.5f);
    CHECK(point.z >= -29.5f && point.z <= 29.5f);
    strike_level_destroy(&level);
}

int main(void)
{
    test_map_builds();
    strike_level fast={0};
    mv_vec3 pos={0,0,0},vel={140,0,0};
    CHECK(strike_level_add_box(&fast,2,0,.03f,5,4,STRIKE_MAT_METAL,pos));
    strike_level_move(&fast,&pos,&vel,.4f,1.8f,.05f);
    CHECK(pos.x>1.5f && pos.x<1.6f && vel.x==0);
    strike_level_destroy(&fast);
    test_geometry_and_collision();
    test_step_up_and_ray_queries();
    test_ground_random_and_callbacks();
    puts("All level tests passed.");
    return 0;
}
