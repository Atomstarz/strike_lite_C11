#include "Game/duel.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    strike_game_loop g;
    strike_settings s;
    strike_settings_default(&s);
    s.map=STRIKE_MAP_FOUNDRY;
    assert(strike_game_loop_init(&g,&s,NULL,NULL,NULL,12,NULL,NULL));
    assert(strike_game_loop_start_match(&g));
    sl_duel_begin(&g,true);
    strike_net_state peer={.x=0,.z=20,.hp=100,.round_generation=1,.map_id=STRIKE_MAP_FOUNDRY,.flags=17};
    strike_net_event_list events={0};
    for(int i=0;i<130;i++)sl_duel_step(&g,true,&peer,&events,.05f);
    assert(g.runtime.enemy_count==1 && g.runtime.match.phase==STRIKE_MATCH_LIVE);
    strike_player_reset(&g.runtime.player,(mv_vec3){0,0,26});
    events.items[0]=(strike_net_event){.kind=1,.weapon_idx=2,.sound=1,.from_y=1.6f,.from_z=20,.to_y=1.6f,.to_z=26};
    events.count=1;
    /* network_crouch_test — луч на высоте стоящей головы. */
    g.runtime.player.crouching=true;
    peer.flags|=4;
    sl_duel_step(&g,true,&peer,&events,.01f);
    assert(g.runtime.player.hp==100 && g.runtime.enemies[0].crouching);
    g.runtime.player.crouching=false;
    peer.flags=17;
    /* network_hit_validation_test — бетон и неверная точка выстрела. */
    size_t count=g.runtime.level.box_count;
    assert(strike_level_add_box(&g.runtime.level,0,23,2,1,3,STRIKE_MAT_CONCRETE,(mv_vec3){0}));
    sl_duel_step(&g,true,&peer,&events,.01f);
    assert(g.runtime.player.hp==100 && !g.runtime.enemies[0].crouching);
    g.runtime.level.box_count=count;
    events.items[0].from_z=25;
    sl_duel_step(&g,true,&peer,&events,.01f);
    assert(g.runtime.player.hp==100);
    events.items[0].from_z=20;
    sl_duel_step(&g,true,&peer,&events,.01f);
    assert(g.runtime.match.score_defend==1 && !strike_player_alive(&g.runtime.player));
    events.count=0;
    for(int i=0;i<50;i++)sl_duel_step(&g,true,&peer,&events,.05f);
    assert(g.runtime.match.round_no==2 && g.runtime.player.hp==100);
    peer.round_generation=2;
    for(int i=0;i<130;i++)sl_duel_step(&g,true,&peer,&events,.05f);
    strike_player_reset(&g.runtime.player,(mv_vec3){0,0,26});
    events.count=1;
    sl_duel_step(&g,true,&peer,&events,.01f);
    assert(g.runtime.player.hp==100);
    assert(strike_match_runtime_apply_damage(&g.runtime,1,200,0,g.runtime.player.pos,1));
    sl_duel_step(&g,true,&peer,&events,.01f);
    assert(g.runtime.match.score_attack==1);
    sl_duel_begin(&g,false);
    peer.armor=55;peer.score_defend=2;peer.phase=STRIKE_MATCH_LIVE;
    sl_duel_step(&g,false,&peer,&events,.01f);
    assert(g.runtime.player.hp==55 && g.runtime.match.score_defend==2 && !g.runtime.player.frozen);
    strike_game_loop_destroy(&g);
    puts("duel: guest shot, round reset, stale event, host win and sync passed");
}
