#include "Game/console.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static bool click(void *ctx,int button){return button==0 && *(bool *)ctx;}
static void exercise(int map)
{
    strike_settings s;
    strike_settings_default(&s);
    s.map=map;
    bool pressed=false;
    strike_input_backend b={.context=&pressed,.mouse_pressed=click};
    strike_game_loop g;
    char out[256];
    assert(strike_game_loop_init(&g,&s,NULL,NULL,&b,42,NULL,NULL));
    assert(strike_game_loop_start_match(&g));
    strike_game_loop_set_buy_open(&g,true);
    assert(strike_game_loop_try_buy(&g,0));
    strike_game_loop_set_buy_open(&g,false);
    strike_player *p=&g.runtime.player;
    const char *names[]={"motion","velocity","acceleration","ground_state",
        "jump_height","accuracy","counter_strafe_time","landing_penalty","simulation_tick"};
    for(size_t i=0;i<sizeof names/sizeof *names;i++){
        assert(strike_command(&g,names[i],out,sizeof out) && *out);
    }
    assert(strstr(out,"64.00 Hz"));
    assert(!strike_command(&g,"jump_height 3",out,sizeof out));
    assert(strike_command(&g,"help",out,sizeof out) && strstr(out,"recoil"));
    assert(!strike_command(&g,"recoil nan",out,sizeof out));
    assert(!strike_command(&g,"move 1 2",out,sizeof out));
    assert(!strike_command(&g,"spread -1",out,sizeof out));
    assert(!strike_command(&g,"fps_max 15",out,sizeof out));
    assert(strike_command(&g,"fps_max 350",out,sizeof out) && g.settings.max_fps==350);
    assert(strike_command(&g,"skill 1.2",out,sizeof out)==(map==STRIKE_MAP_BOXES));
    assert(strike_command(&g,"stats 1",out,sizeof out) && g.show_ballistics);
    assert(strike_command(&g,"recoil 0,5",out,sizeof out) && p->recoil_scale==.5f);
    assert(strike_command(&g,"spread 0",out,sizeof out));
    assert(strike_command(&g,"move 1.1",out,sizeof out));
    for(int i=0;i<400;i++)strike_game_loop_update(&g,1.f/64);
    assert(strike_player_spread_degrees(p)==0);
    p->movement_state.vel.x=215;
    assert(fabsf(strike_player_spread_degrees(p)-7.26f)<.001f);
    p->movement_state.vel.x=0;
    assert(p->punch_pitch==0);
    pressed=true;
    strike_game_loop_update(&g,1.f/512);
    pressed=false;
    for(int i=0;i<7;i++)strike_game_loop_update(&g,1.f/512);
    assert(g.combat.shots_fired==1 && g.practice.shot_spread==0);
    assert(p->punch_pitch>0 && strike_player_spread_degrees(p)>0);
    assert(strike_command(&g,"reset",out,sizeof out) && p->recoil_scale==1 && p->base_scale==1);
    float pitch=p->punch_pitch;
    strike_match_runtime_apply_damage(&g.runtime,0,0,1,p->pos,1);
    assert(p->punch_pitch==pitch && p->slow==0);
    strike_match_runtime_apply_damage(&g.runtime,0,15,1,p->pos,1);
    assert(p->punch_pitch>pitch && fabsf(p->slow-.15f)<.00001f);
    strike_match_runtime_apply_damage(&g.runtime,0,1,1,p->pos,1);
    assert(fabsf(p->slow-.15f)<.00001f);
    for(int i=0;i<16;i++)strike_game_loop_update(&g,1.f/64);
    assert(p->slow==0);
    g.runtime.duel=true;
    assert(!strike_command(&g,"recoil 0",out,sizeof out) && p->recoil_scale==1);
    strike_game_loop_destroy(&g);
}
static void test_rating(void)
{
    const char *path="test-local-elo.cfg";
    strike_game_loop g;
    strike_settings s;
    strike_settings_default(&s);
    s.map=STRIKE_MAP_BOXES;
    assert(strike_game_loop_init(&g,&s,NULL,NULL,NULL,42,NULL,NULL));
    strike_rating *r=&g.rating;
    strike_rating_load(r,path);
    assert(r->points==1000 && !r->invalid);
    assert(!strike_rating_finish(r,path,1));
    g.runtime.player.recoil_scale=.75f;
    r->active=true;
    assert(strike_game_loop_start_match(&g));
    assert(g.runtime.compact && g.runtime.box_economy && r->opponent==1000);
    char out[64];
    assert(!strike_command(&g,"spread 0",out,sizeof out));
    assert(strike_elo(1000,1000,1)==1016);
    assert(strike_elo(1000,1000,0)==984);
    assert(strike_elo(1000,1000,.5f)==1000);
    assert(strike_elo(3499,3500,1)==3500);
    assert(strike_elo(1,0,0)==0);
    int ticks=0;
    while(g.state==STRIKE_GAME_LOOP_PLAYING && ticks<110000){
        strike_game_loop_update(&g,1.f/64);
        ++ticks;
    }
    assert(g.state==STRIKE_GAME_LOOP_MATCH_OVER);
    int winner=g.runtime.match.match_winner;
    float score=winner<0?.5f:winner==(int)g.runtime.match.player_team?1.f:0.f;
    assert(strike_rating_finish(r,path,score));
    assert(!strike_rating_finish(r,path,score));
    int result=r->points;
    assert(g.runtime.player.recoil_scale==1);
    strike_leave_ranked(&g);
    assert(g.runtime.player.recoil_scale==.75f && !g.runtime.box_economy);
    strike_rating_load(r,path);
    assert(r->points==result && !r->invalid);
    printf("Рейтинг с ботами, %d тиков, итог %d Elo\n",ticks,result);
    FILE *f=fopen(path,"w");
    assert(f);
    fputs("SL1 3501",f);
    fclose(f);
    strike_rating_load(r,path);
    assert(r->invalid);
    assert(remove(path)==0);
    strike_game_loop_destroy(&g);
}

int main(void)
{
    test_rating();
    exercise(STRIKE_MAP_RANGE);
    exercise(STRIKE_MAP_BOXES);
    puts("Консоль, точность, короткий клик и реакция на урон проверены");
}
