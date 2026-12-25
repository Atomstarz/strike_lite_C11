#include "Game/combat.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>

static void armor_case(int weapon,int head,int expected)
{
    strike_settings s;
    strike_settings_default(&s);
    s.map=STRIKE_MAP_BOXES;
    strike_match_runtime r;
    assert(strike_match_runtime_init(&r,&s,NULL,NULL,42,NULL,NULL));
    assert(strike_match_runtime_start(&r));
    strike_match_runtime_update(&r,6.1f,false,false,false);
    strike_player_give_weapon(&r.player,weapon);
    r.player.pitch=r.player.yaw=0;
    strike_enemy *target=NULL;
    for(size_t i=0;i<r.enemy_count;i++){
        r.enemies[i].pos.x=500;
        if(r.enemies[i].team!=(int)r.match.player_team)target=&r.enemies[i];
    }
    assert(target && target->armor==100 && target->hp==100);
    target->pos=mv_vec3_add(strike_player_eye_position(&r.player),
        mv_vec3_scale(strike_player_aim_direction(&r.player),13));
    target->pos.y-=head?1.65f:1.0f;
    /* Изолированный луч без стен, разброса и отклонения после предыдущей пули. */
    size_t count=r.level.box_count;
    r.level.box_count=0;
    strike_combat b;
    strike_combat_init(&b,42);
    for(int i=1;i<=expected;i++){
        strike_combat_result z=strike_combat_fire(&b,&r,0);
        assert(z.hit && z.headshot==head && z.target_id==target->id);
        assert(z.killed==(i==expected));
        r.player.punch_pitch=r.player.punch_yaw=0;
    }
    r.level.box_count=count;
    strike_match_runtime_destroy(&r);
}

int main(void)
{
    armor_case(0,1,1);
    armor_case(0,0,4);
    armor_case(1,1,2);
    armor_case(1,0,5);
    strike_settings settings;
    strike_match_runtime runtime;
    strike_combat combat;
    strike_combat_result result;
    size_t i;
    int target_index = -1;
    strike_settings_default(&settings);
    settings.enemy_bots = 2;
    settings.ally_bots = 0;
    settings.difficulty = 0;
    assert(strike_match_runtime_init(&runtime, &settings, NULL, NULL, 0x1234, NULL, NULL));
    assert(strike_match_runtime_start(&runtime));
    assert(strike_match_runtime_update != NULL);
    strike_match_runtime_update(&runtime, runtime.rules.freeze_time + 0.1f, false, false, false);
    assert(runtime.match.phase == STRIKE_MATCH_LIVE);

    /* Place a defender on an unobstructed ray in front of the player. */
    for (i = 0; i < runtime.enemy_count; ++i) {
        if (runtime.enemies[i].team != (int)runtime.match.player_team) { target_index = (int)i; break; }
    }
    assert(target_index >= 0);
    {
        strike_enemy *enemy = &runtime.enemies[target_index];
        bool placed = false;
        int angle_index;
        for (angle_index = -8; angle_index <= 8 && !placed; ++angle_index) {
            float yaw = (float)angle_index * 0.035f;
            mv_vec3 dir = strike_forward_from_angles(yaw, 0.0f);
            mv_vec3 candidate = mv_vec3_add(runtime.player.pos, mv_vec3_scale(dir, 5.0f));
            float wall_distance = 0.0f;
            if (!strike_level_raycast(&runtime.level,
                    mv_vec3_add(runtime.player.pos, mv_vec3_make(0.0f, 1.45f, 0.0f)),
                    dir, 4.4f, &wall_distance)) {
                enemy->pos = candidate;
                enemy->hp = 100.0f;
                enemy->state = STRIKE_ENEMY_IDLE;
                runtime.player.yaw = yaw;
                runtime.player.pitch = 0.0f;
                placed = true;
            }
        }
        assert(placed);
    }
    /* Select a non-melee weapon owned at round start (the sidearm). */
    for (i = 0; i < runtime.player.weapon_count; ++i) {
        if (runtime.player.owned[i] && !runtime.player.weapons[i].def.melee) {
            strike_player_switch_to(&runtime.player, (int)i);
            break;
        }
    }
    assert(strike_player_weapon(&runtime.player) != NULL);
    strike_weapon_update(strike_player_weapon(&runtime.player), 1.0f);
    assert(strike_weapon_fire(strike_player_weapon(&runtime.player)));
    strike_combat_init(&combat, 0xBEEF);
    result = strike_combat_fire(&combat, &runtime, 0.0f);
    assert(result.fired);
    assert(combat.shots_fired == 1);
    assert(combat.tracer_count == 1);
    assert(combat.tracers[0].life > 0.0f);
    assert(mv_vec3_length(mv_vec3_sub(combat.tracers[0].from,strike_player_eye_position(&runtime.player)))<.0001f);
    assert(mv_vec3_length(mv_vec3_sub(combat.tracers[0].to,result.end_position))<.0001f);
    assert(result.hit);
    assert(result.target_id == runtime.enemies[target_index].id);
    assert(runtime.enemies[target_index].hp < 100.0f);

    strike_combat_update(&combat, 0.1f);
    assert(combat.tracer_count == 0);
    strike_match_runtime_destroy(&runtime);
    puts("combat_test: all checks passed");
    return 0;
}
