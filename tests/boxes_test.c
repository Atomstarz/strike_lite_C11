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
/* Сравниваем отдачу в реальном цикле полигона в момент выстрела.
   Выше 64 FPS каждый кадр содержит не более одного тика. */
static bool trigger(void *ctx,int button){return button==0 && *(bool*)ctx;}
static void spray_run(int fps,int id,float reference[20][2])
{
    bool firing=false;
    strike_input_backend input={.context=&firing,.mouse_down=trigger};
    strike_game_loop g;
    start(&g,0,&input);
    strike_game_loop_set_buy_open(&g,true);
    assert(strike_game_loop_try_buy(&g,id));
    strike_game_loop_set_buy_open(&g,false);
    float dt=1.f/(float)fps;
    for(int i=0;i<7*fps;i++)strike_game_loop_update(&g,dt);
    assert(g.runtime.match.phase==STRIKE_MATCH_LIVE);
    firing=true;
    strike_player *p=&g.runtime.player;
    strike_weapon *w=strike_player_weapon(p);
    assert(w->def.automatic && p->current==id);
    for(int frame=0;frame<3*fps && g.combat.shots_fired<20;frame++){
        int n=(int)g.combat.shots_fired;
        strike_game_loop_update(&g,dt);
        if(g.combat.shots_fired==(unsigned long)n)continue;
        assert(w->spray_index==n+1);
        assert(fabsf(g.practice.shot_spread-(w->def.base_spread+
            fminf((float)n*w->def.spray_inc,w->def.max_spray)))<.00001f);
        if(fps==64){
            reference[n][0]=p->punch_pitch;
            reference[n][1]=p->punch_yaw;
            printf("Серия %s %d %.5f %.5f %.4f\n",w->def.id,n+1,
                   (double)p->punch_pitch*57.29578,(double)p->punch_yaw*57.29578,
                   (double)g.practice.shot_spread);
        }else{
            assert(reference[n][0]==p->punch_pitch);
            assert(reference[n][1]==p->punch_yaw);
        }
    }
    assert(g.combat.shots_fired==20);
    firing=false;
    for(int i=0;i<fps/2;i++)strike_game_loop_update(&g,dt);
    assert(w->spray_index==0);
    firing=true;
    for(int i=0;i<fps/16 && g.combat.shots_fired==20;i++)strike_game_loop_update(&g,dt);
    assert(g.combat.shots_fired==21 && w->last_recoil.x==w->def.pattern[0].x);
    assert(g.practice.shot_spread==w->def.base_spread);
    strike_game_loop_destroy(&g);
}

static void test_spray(void)
{
    const int fps[]={64,120,144,240,300,360,400};
    for(int id=0;id<2;id++){
        float ref[20][2]={0};
        for(size_t i=0;i<sizeof fps/sizeof *fps;i++)spray_run(fps[i],id,ref);
    }
}
static void paid_match(void)
{
    strike_game_loop g;
    strike_settings s;
    strike_settings_default(&s);
    s.map=STRIKE_MAP_BOXES;
    assert(strike_game_loop_init(&g,&s,NULL,NULL,NULL,42,NULL,NULL));
    strike_match_runtime *r=&g.runtime;
    r->box_economy=r->compact=true;
    assert(strike_game_loop_start_match(&g));
    assert(fabsf(r->player.pos.z-16.8f)<.01f);
    for(int i=0;i<5;i++)for(int j=0;j<5;j++){
        mv_vec3 from=r->level.attack_spawn[i], to=r->level.defense_spawn[j],path[128];
        assert(!strike_level_overlaps_any(&r->level,strike_make_body(from,.35f,1.8f)));
        assert(!strike_level_overlaps_any(&r->level,strike_make_body(to,.35f,1.8f)));
        assert(strike_nav_find_path(&r->nav,from,to,path,128)>0);
        mv_vec3 delta=mv_vec3_sub(to,from);
        from.y=1.65f;
        float hit;
        assert(strike_level_raycast(&r->level,from,mv_vec3_normalize(delta),mv_vec3_length(delta),&hit));
    }
    assert(r->player_wallet.money==800 && !r->player.owned[0] && !r->player.armor);
    strike_game_loop_set_buy_open(&g,true);
    assert(!strike_game_loop_try_buy(&g,0));
    assert(strike_game_loop_try_buy(&g,STRIKE_BUY_ARMOR));
    assert(r->player_wallet.money==150);
    strike_game_loop_set_buy_open(&g,false);
    for(int i=0;i<12;i++){
        strike_match_runtime_update(r,6,false,false,false);
        assert(strike_match_session_end_round(&r->match,STRIKE_TEAM_ATTACK,"test"));
        strike_match_runtime_update(r,2,false,false,false);
        if(!i){
            strike_game_loop_set_buy_open(&g,true);
            int balance=r->player_wallet.money;
            assert(strike_game_loop_try_buy(&g,0));
            assert(r->player_wallet.money==balance-2700);
            strike_game_loop_set_buy_open(&g,false);
        }
    }
    assert(r->match.round_no==13 && r->player_wallet.money==800);
    assert(!r->player.owned[0] && !r->player.armor && !r->enemies[0].rifle);
    strike_game_loop_destroy(&g);
}

int main(void)
{
    paid_match();
    input_test();
    test_spray();
    full_match();
    score(true);score(false);
    unsigned int result=replay(30);
    assert(result==replay(60));
    assert(result==replay(144));
    assert(result==replay(120));
    assert(result==replay(240));
    assert(result==replay(360));
}
