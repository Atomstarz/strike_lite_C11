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
    assert(p->punch_pitch==pitch);
    strike_match_runtime_apply_damage(&g.runtime,0,15,1,p->pos,1);
    assert(p->punch_pitch>pitch);
    g.runtime.duel=true;
    assert(!strike_command(&g,"recoil 0",out,sizeof out) && p->recoil_scale==1);
    strike_game_loop_destroy(&g);
}
int main(void)
{
    exercise(STRIKE_MAP_RANGE);
    exercise(STRIKE_MAP_BOXES);
    puts("Консоль, точность, короткий клик и реакция на урон проверены");
}
