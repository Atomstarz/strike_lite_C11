#include "Game/game_loop.h"
#include <assert.h>
#include <stdio.h>
#include <time.h>
#include <string.h>

static void start(strike_game_loop *g,int side,strike_input_backend *b)
{
    strike_settings s;
    strike_settings_default(&s);
    s.map=STRIKE_MAP_BOXES;
    s.side=side;
    s.ally_bots=0;s.enemy_bots=2;s.rounds_to_win=2;
    assert(strike_game_loop_init(g,&s,NULL,NULL,b,42,NULL,NULL));
    assert(strike_game_loop_start_match(g));
    strike_match_runtime *r=&g->runtime;
    assert(r->enemy_count==9 && r->match.rounds_to_win==13);
    assert(strike_match_runtime_alive_count(r,STRIKE_TEAM_ATTACK)==5);
    assert(strike_match_runtime_alive_count(r,STRIKE_TEAM_DEFEND)==5);
    assert(!strcmp(strike_player_weapon(&r->player)->def.id,"ak47"));
    assert(g->settings.ally_bots==0 && g->settings.rounds_to_win==2);
    for(int i=0;i<5;i++)for(int j=0;j<5;j++){
        mv_vec3 o=r->level.attack_spawn[i],v=mv_vec3_sub(r->level.defense_spawn[j],o);
        o.y=1.65f;
        float hit;
        assert(strike_level_raycast(&r->level,o,mv_vec3_normalize(v),mv_vec3_length(v),&hit));
    }
}
static void score(bool tie)
{
    strike_game_loop g;
    start(&g,0,NULL);
    strike_match_runtime *r=&g.runtime;
    strike_match_session *m=&r->match;
    strike_game_loop_set_buy_open(&g,true);
    assert(strike_game_loop_try_buy(&g,1));
    strike_game_loop_set_buy_open(&g,false);
    for(int i=1;i<=(tie?24:13);i++){
        assert(m->round_no==i && m->phase==STRIKE_MATCH_FREEZE);
        assert(m->player_team==(i<=12?STRIKE_TEAM_ATTACK:STRIKE_TEAM_DEFEND));
        assert(r->player.current==1);
        assert(strike_match_runtime_alive_count(r,m->player_team)==5);
        strike_match_runtime_update(r,6,false,false,false);
        assert(m->phase==STRIKE_MATCH_LIVE);
        assert(strike_match_session_end_round(m,tie ? STRIKE_TEAM_ATTACK : m->player_team,"test"));
        strike_match_runtime_update(r,2,false,false,false);
    }
    assert(m->phase==STRIKE_MATCH_OVER);
    if(tie)assert(m->score_attack==12 && m->score_defend==12 && m->match_winner==-1);
    else assert(m->match_winner==STRIKE_TEAM_DEFEND && m->score_defend==13);
    strike_game_loop_destroy(&g);
}
static bool click(void *ctx,int button){return button==0 && *(bool*)ctx;}
static unsigned int replay(int fps)
{
    strike_game_loop g;
    bool shot=false;
    strike_input_backend b={.context=&shot,.mouse_pressed=click};
    start(&g,1,&b);
    strike_match_runtime *r=&g.runtime;
    clock_t start_time=clock();
    for(int i=0;i<25*fps;i++){
        shot=i==7*fps;
        strike_game_loop_update(&g,1.f/(float)fps);
    }
    int rounds=r->match.round_no;
    printf("%d FPS: %lu тиков, раунд %d, счёт %d:%d, %lu выстрелов, %.3f мс/тик\n",
        fps,g.simulation_ticks,rounds,r->match.score_attack,r->match.score_defend,g.combat.shots_fired,
        1000.*(double)(clock()-start_time)/CLOCKS_PER_SEC/1600);
    assert(g.combat.shots_fired==1 && g.simulation_ticks==1600);
    unsigned int result=(unsigned int)(r->match.score_attack*1000+r->match.score_defend*100);
    for(int i=0;i<9;i++)result+=(unsigned int)r->bot_shots[i];
    assert(result>0);
    strike_game_loop_destroy(&g);
    return result;
}
static void full_match(void)
{
    strike_game_loop g;
    start(&g,0,NULL);
    clock_t t=clock();
    int ticks=0,shots=0,last=0,eliminations=0;
    while(g.state==STRIKE_GAME_LOOP_PLAYING && ticks<64*1700){
        strike_game_loop_update(&g,1.f/64);
        ++ticks;
        if(g.runtime.match.phase==STRIKE_MATCH_ROUND_END && g.runtime.match.round_no!=last){
            if(!strcmp(g.runtime.match.round_reason,"elimination"))++eliminations;
            last=g.runtime.match.round_no;
            for(int j=0;j<9;j++)shots+=g.runtime.bot_shots[j];
            printf("Раунд %d %d:%d %s\n",last,g.runtime.match.score_attack,g.runtime.match.score_defend,g.runtime.match.round_reason);
        }
    }
    printf("Матч %d тиков, %d выстрелов ботов, %.4f мс/тик\n",ticks,shots,
        (double)(clock()-t)*1000/CLOCKS_PER_SEC/ticks);
    assert(g.state==STRIKE_GAME_LOOP_MATCH_OVER && last>=13 && last<=24 && shots>0 && eliminations>0);
    strike_game_loop_destroy(&g);
}
static void mouse(void *ctx,float *x,float *y)
{
    *x=*(float*)ctx;*y=0;
}
static void input_test(void)
{
    strike_game_loop g;
    float dx=0;
    strike_input_backend b={.context=&dx,.mouse_delta=mouse};
    start(&g,0,&b);
    for(int i=0;i<8;i++)strike_game_loop_update(&g,1.f/64);
    unsigned long ticks=g.simulation_ticks;
    dx=4;
    strike_game_loop_update(&g,1.f/256);
    float yaw=g.runtime.player.yaw;
    assert(yaw>0 && ticks==g.simulation_ticks);
    dx=0;
    for(int i=0;i<3;i++)strike_game_loop_update(&g,1.f/256);
    assert(g.runtime.player.yaw==yaw && g.simulation_ticks==ticks+1);
    strike_game_loop_set_buy_open(&g,true);
    for(int i=0;i<384;i++)strike_game_loop_update(&g,1.f/64);
    assert(!g.buy_open && g.runtime.match.phase==STRIKE_MATCH_LIVE);
    assert(!strike_game_loop_try_buy(&g,1));
    strike_game_loop_destroy(&g);
}
int main(void)
{
    input_test();
    full_match();
    score(true);score(false);
    unsigned int result=replay(30);
    assert(result==replay(60));
    assert(result==replay(144));
    assert(result==replay(240));
}
