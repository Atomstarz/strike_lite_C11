#include "Game/game_loop.h"
#include <assert.h>
#include <stdio.h>
#include "Game/armory.h"
#include <string.h>

static bool press(void *ctx,int key){return *(int *)ctx==key;}
static int count(const strike_match_runtime *r)
{
    int n=0;
    for(int i=0;i<STRIKE_DROP_CAP;i++)if(r->drops[i].active)n++;
    return n;
}
static void test_shop(void)
{
    strike_weapon_catalog list;
    strike_weapon_catalog_default(&list);
    sl_expand(&list);
    int ak=(int)(strike_weapon_find(&list,"ak47")-list.items);
    int awp=(int)(strike_weapon_find(&list,"awp")-list.items);
    strike_settings s;
    strike_settings_default(&s);
    s.map=STRIKE_MAP_BOXES;
    s.side=0;
    strike_game_loop g;
    assert(strike_game_loop_init(&g,&s,&list,NULL,NULL,42,NULL,NULL));
    strike_match_runtime *r=&g.runtime;
    strike_player *p=&r->player;
    r->box_economy=true;
    assert(strike_game_loop_start_match(&g));
    r->player_wallet.money=10000;
    strike_game_loop_set_buy_open(&g,true);
    assert(strike_game_loop_try_buy(&g,ak));
    strike_game_loop_set_buy_open(&g,false);
    strike_match_runtime_update(r,6,false,false,false);
    assert(!strike_match_runtime_sell(r,ak));
    strike_enemy *foe=&r->enemies[4];
    assert(strike_match_runtime_apply_damage(r,foe->id,1000,0,p->pos,1));
    assert(!strike_match_runtime_apply_damage(r,foe->id,1000,0,p->pos,1));
    assert(r->kills==1 && r->round_kills==1);
    assert(strike_match_session_end_round(&r->match,STRIKE_TEAM_ATTACK,"test"));
    strike_match_runtime_update(r,2,false,false,false);
    assert(r->kills==1 && r->round_kills==0 && !count(r));
    assert(p->owned[ak] && !strike_match_runtime_sell(r,ak));
    strike_game_loop_set_buy_open(&g,true);
    int cash=r->player_wallet.money;
    p->weapons[ak].mag=17;
    p->weapons[ak].reserve=44;
    assert(strike_game_loop_try_buy(&g,awp));
    assert(p->current==awp && p->owned[awp] && !p->owned[ak]);
    assert(count(r)==1 && strike_near_drop(r)==0 && r->drops[0].id==ak);
    assert(r->player_wallet.money==cash-4750);
    assert(strike_match_runtime_sell(r,awp));
    assert(!strike_match_runtime_sell(r,awp) && !p->owned[awp] && p->current!=awp);
    assert(r->player_wallet.money==cash && count(r)==1);
    strike_game_loop_set_buy_open(&g,false);
    assert(strike_pickup_weapon(r) && p->current==ak && !count(r));
    assert(p->weapons[ak].mag==17 && p->weapons[ak].reserve==44);
    assert(!strike_match_runtime_sell(r,ak));
    strike_game_loop_set_buy_open(&g,true);
    strike_player_select_slot(p,1);
    int pistol=p->current;
    r->player_wallet.money=10;
    assert(!strike_game_loop_try_buy(&g,awp) && !count(r) && p->owned[ak]);
    r->player_wallet.money=cash;
    for(int i=0;i<STRIKE_DROP_CAP;i++)r->drops[i].active=true;
    assert(!strike_game_loop_try_buy(&g,awp) && r->player_wallet.money==cash && p->owned[ak]);
    memset(r->drops,0,sizeof r->drops);
    assert(strike_game_loop_try_buy(&g,awp) && p->owned[pistol] && !p->owned[ak]);
    assert(strike_pickup_weapon(r) && p->current==ak);
    assert(strike_pickup_weapon(r) && p->current==awp);
    assert(!strike_match_runtime_sell(r,awp));
    assert(strike_game_loop_start_match(&g) && !r->kills && !r->round_kills);
    r->player_wallet.money=10000;
    strike_game_loop_set_buy_open(&g,true);
    int deagle=(int)(strike_weapon_find(&list,"deagle")-list.items);
    assert(strike_game_loop_try_buy(&g,deagle));
    assert(strike_game_loop_try_buy(&g,awp));
    assert(strike_match_runtime_sell(r,deagle) && p->current==awp);
    assert(strike_match_runtime_sell(r,awp) && r->player_wallet.money==10000);
    assert(!strike_match_runtime_sell(r,STRIKE_BUY_ARMOR));
    assert(!strike_match_runtime_sell(r,9999));
    r->box_economy=false;
    assert(strike_game_loop_start_match(&g));
    strike_game_loop_set_buy_open(&g,true);
    assert(strike_game_loop_try_buy(&g,awp) && count(r)==1);
    assert(!strike_match_runtime_sell(r,awp));
    strike_game_loop_destroy(&g);
}

int main(void)
{
    test_shop();
    int key=0;
    strike_input_backend b={.context=&key,.key_pressed=press};
    strike_settings s;
    strike_settings_default(&s);
    assert(s.keys[STRIKE_ACT_DROP]=='G' && s.keys[STRIKE_ACT_PICKUP]=='X');
    s.map=STRIKE_MAP_FOUNDRY;
    strike_game_loop g;
    assert(strike_game_loop_init(&g,&s,NULL,NULL,&b,42,NULL,NULL));
    assert(strike_game_loop_start_match(&g));
    strike_match_runtime *r=&g.runtime;
    strike_player *p=&r->player;
    strike_player_reset(p,mv_vec3_make(0,0,26));
    p->yaw=0;
    strike_player_give_weapon(p,0);
    strike_weapon *w=&p->weapons[0];
    w->mag=7;w->reserve=31;
    assert(strike_weapon_start_reload(w));
    key='G';
    strike_game_loop_update(&g,1.f/60);
    assert(count(r)==1 && !p->owned[0] && p->current!=0 && !w->reloading);
    assert(strike_near_drop(r)==0 && r->drops[0].mag==7 && r->drops[0].reserve==31);
    key='X';
    strike_game_loop_update(&g,1.f/60);
    assert(count(r)==0 && p->current==0 && w->mag==7 && w->reserve==31);
    assert(!strike_pickup_weapon(r));
    assert(strike_drop_weapon(r,false));
    strike_player_give_weapon(p,1);
    p->weapons[1].mag=3;
    for(int i=0;i<20;i++){
        assert(strike_pickup_weapon(r));
        assert(count(r)==1 && (p->owned[1]!=p->owned[0]));
        assert(strike_player_weapon(p)->mag+r->drops[0].mag==10);
    }
    assert(strike_level_add_box(&r->level,0,25.3f,3,.1f,3,STRIKE_MAT_METAL,mv_vec3_make(1,1,1)));
    assert(strike_near_drop(r)==-1 && !strike_pickup_weapon(r));
    assert(strike_drop_weapon(r,false));
    assert(r->drops[1].pos.z>25.35f && strike_near_drop(r)==1);
    strike_player_select_slot(p,2);
    assert(!strike_drop_weapon(r,false));
    r->duel=true;
    assert(!strike_pickup_weapon(r));
    r->duel=false;
    assert(strike_game_loop_start_match(&g) && !count(r));
    r->enemies[0].rifle=true;
    r->bot_shots[0]=4;
    assert(strike_match_runtime_apply_damage(r,r->enemies[0].id,1000,0,p->pos,1));
    assert(count(r)==1 && r->drops[0].mag==26);
    strike_player_give_weapon(p,0);
    w->mag=13;
    strike_player_select_slot(p,2);
    assert(strike_match_runtime_apply_damage(r,0,1000,2,p->pos,1));
    assert(count(r)==2 && r->drops[1].mag==13 && !p->owned[0]);
    assert(!strike_pickup_weapon(r));
    strike_game_loop_destroy(&g);
    puts("Проверены сброс, обмен, патроны, препятствия, смерть и перезапуск");
}
