#include "Game/game_loop.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>
#include <time.h>

static void check_fall(int fps,bool wall)
{
    strike_enemy e;
    strike_level level={0};
    sl_fall f={0};
    strike_enemy_init(&e,(mv_vec3){0},1,1,1,12);
    if(wall)assert(strike_level_add_box_y(&level,-3,0,.7f,3,3,.8f,STRIKE_MAT_METAL,(mv_vec3){0}));
    assert(strike_enemy_take_damage(&e,500,(mv_vec3){0,1,-2}));
    for(int i=0;i<fps*3;i++){
        sl_fall_update(&f,&e,&level,1.f/(float)fps);
        for(int j=0;j<SL_JOINTS;j++){
            assert(isfinite(f.p[j].x) && isfinite(f.p[j].z) && f.p[j].y>=0);
            if(wall)assert(f.p[j].z<.7f);
        }
        if(f.tick==8)assert(f.p[SL_HEAD].z>.05f);
    }
    printf("%d FPS, стена %d, высота головы %.3f м\n",fps,wall,(double)f.p[SL_HEAD].y);
    assert(f.tick==120 && f.p[SL_HEAD].y<.65f);
    assert(mv_vec3_length(mv_vec3_sub(f.p[SL_HIP],f.p[SL_CHEST]))<.52f);
    strike_enemy_respawn(&e,(mv_vec3){0},0);
    sl_fall_update(&f,&e,&level,.01f);
    assert(!f.active);
    strike_level_destroy(&level);
}
int main(void)
{
    for(int fps=30;fps<=240;fps*=2){
        check_fall(fps,false);
        check_fall(fps,true);
    }
    strike_game_loop g;
    strike_settings s;
    strike_settings_default(&s);
    s.map=STRIKE_MAP_RANGE;
    assert(strike_game_loop_init(&g,&s,NULL,NULL,NULL,17,NULL,NULL));
    assert(strike_game_loop_start_match(&g));
    for(int i=0;i<5;i++)assert(strike_enemy_take_damage(&g.runtime.enemies[i],500,g.runtime.player.pos));
    clock_t start=clock();
    for(int i=0;i<30;i++)strike_game_loop_update(&g,1.f/60);
    printf("Пять падений, мс на шаг игры %.3f\n",1000.*(double)(clock()-start)/CLOCKS_PER_SEC/30.);
    for(int i=0;i<5;i++)assert(g.fallen[i].active);
    for(int i=0;i<20;i++)strike_game_loop_update(&g,1.f/60);
    for(int i=0;i<5;i++)assert(!g.fallen[i].active);
    assert(strike_enemy_take_damage(&g.runtime.enemies[0],500,g.runtime.player.pos));
    g.state=STRIKE_GAME_LOOP_MATCH_OVER;
    for(int i=0;i<130;i++)strike_game_loop_update(&g,1.f/60);
    assert(g.fallen[0].tick==120);
    strike_game_loop_destroy(&g);
}
