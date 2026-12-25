#include "Game/game_loop.h"
#include "Game/armory.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>
#include <string.h>

static bool mouse(void *ctx,int button){return button==1 || *(bool *)ctx;}
static void first_bullet_accuracy_test(void)
{
    strike_weapon_catalog c;
    strike_weapon_catalog_default(&c);
    sl_expand(&c);
    strike_settings s;
    strike_settings_default(&s);
    s.map=STRIKE_MAP_RANGE;
    s.toggle_aim=false;
    for(size_t i=0;i<c.count;i++){
        const strike_weapon_def *d=&c.items[i];
        if(d->melee)continue;
        bool fire=false;
        strike_input_backend b={.context=&fire,.mouse_pressed=mouse,.mouse_down=mouse};
        strike_game_loop g;
        assert(strike_game_loop_init(&g,&s,&c,NULL,&b,42,NULL,NULL));
        assert(strike_game_loop_start_match(&g));
        strike_game_loop_set_buy_open(&g,true);
        assert(strike_game_loop_try_buy(&g,(int)i));
        strike_game_loop_set_buy_open(&g,false);
        for(int k=0;k<64;k++)strike_game_loop_update(&g,1.f/64);
        fire=true;
        strike_game_loop_update(&g,1.f/64);
        assert(g.combat.shots_fired==1 && g.practice.shot_spread==d->base_spread);
        printf("%s %.3f\n",d->id,g.practice.shot_spread);
        strike_game_loop_destroy(&g);
    }
}
static void spray_recovery_test(void)
{
    strike_weapon_catalog c;
    strike_weapon_catalog_default(&c);
    sl_expand(&c);
    int fps[]={30,60,120,144,240,360};
    for(size_t i=0;i<c.count;i++){
        const strike_weapon_def *d=&c.items[i];
        if(!d->automatic)continue;
        for(int k=0;k<6;k++){
            strike_weapon w;
            strike_weapon_init(&w,d,1);
            assert(strike_weapon_fire(&w));
            float peak=strike_weapon_bloom(&w),last=peak;
            bool partial=false;
            for(int j=0;j<fps[k];j++){
                strike_weapon_update(&w,1.f/(float)fps[k]);
                float next=strike_weapon_bloom(&w);
                assert(next<=last && next>=0);
                if(next>0 && next<peak)partial=true;
                last=next;
            }
            assert(partial && last==0 && w.spray_index==0);
        }
    }
}
static void recoil_pattern_test(void)
{
    strike_weapon_catalog c;
    strike_weapon_catalog_default(&c);
    sl_expand(&c);
    for(size_t i=0;i<c.count;i++){
        strike_weapon_def *d=&c.items[i];
        if(!d->automatic)continue;
        assert(d->pattern_count==(size_t)d->mag_size);
        for(size_t j=0;j<i;j++)if(c.items[j].automatic)
            assert(memcmp(d->pattern,c.items[j].pattern,8*sizeof(strike_vec2)));
    }
    FILE *f=fopen("probe.cfg","w");
    assert(f);fputs("[ak47]\npitch=1 2\nyaw=-1 1\nvisual=0.25\n",f);fclose(f);
    strike_weapon_profiles(&c,"probe.cfg");
    assert(c.items[0].pattern[29].x==2 && c.items[0].pattern[0].y==-1 && c.items[0].kick_scale==.25f);
    remove("probe.cfg");
}
static void armor_depletion_test(strike_match_runtime *r)
{
    strike_player *p=&r->player;
    strike_enemy *e=r->enemies;
    float armor[]={0,1,39,40,100};
    for(size_t i=0;i<5;i++){
        p->hp=e->hp=100;
        p->armor=e->armor=armor[i];
        assert(!strike_match_runtime_apply_hit(r,0,80,1,e->pos,.5f,HIT_CHEST));
        assert(!strike_match_runtime_apply_hit(r,e->id,80,0,p->pos,.5f,HIT_CHEST));
        assert(p->hp==20+fminf(armor[i],40) && e->hp==p->hp);
        assert(p->armor==fmaxf(0,armor[i]-40) && e->armor==p->armor);
    }
    const strike_weapon_def *ak=strike_weapon_find(&r->weapons,"ak47");
    for(int i=0;i<3;i++){
        p->hp=200;
        p->armor=i==2?100:(float)i;
        p->helmet=true;
        float raw=strike_hit_damage(ak,HIT_HEAD,10);
        assert(!strike_match_runtime_apply_hit(r,0,raw,1,e->pos,ak->armor_pen,HIT_HEAD));
        printf("АК 10 м, шлем, броня %.0f, урон %.3f\n",i==2?100.0:(double)i,200-p->hp);
        assert(fabsf(200-p->hp-(i==2?raw*ak->armor_pen:raw-(float)i))<.001f);
    }
}
static void helmet_damage_test(strike_match_runtime *r)
{
    strike_player *p=&r->player;
    for(int i=0;i<HIT_ZONE_COUNT;i++)for(int h=0;h<2;h++){
        p->hp=p->armor=100;
        p->helmet=h!=0;
        bool protected=i!=HIT_LEG_L && i!=HIT_LEG_R && (i!=HIT_HEAD || h);
        assert(!strike_match_runtime_apply_hit(r,0,60,1,p->pos,.5f,(strike_hitgroup)i));
        assert(p->hp==(protected?70:40) && p->armor==(protected?70:100));
    }
}
static void hitgroup_damage_test(strike_match_runtime *r)
{
    const strike_weapon_def *w=strike_weapon_find(&r->weapons,"ak47");
    float expected[]={1,4,1.25f,1,1,.75f,.75f};
    for(int i=0;i<HIT_ZONE_COUNT;i++){
        float base=strike_hit_damage(w,(strike_hitgroup)i,0);
        assert(base==expected[i]*w->damage);
        assert(strike_hit_damage(w,(strike_hitgroup)i,25)<base);
    }
    float wood=strike_wall_retention(STRIKE_MAT_WOOD,.2f,w->pen_power);
    assert(wood>strike_wall_retention(STRIKE_MAT_WOOD,.4f,w->pen_power));
    assert(wood>strike_wall_retention(STRIKE_MAT_METAL,.2f,w->pen_power));
    assert(!strike_wall_retention(STRIKE_MAT_CONCRETE,.1f,w->pen_power));
    strike_level level={0};
    assert(strike_level_add_box(&level,0,2,2,.2f,3,STRIKE_MAT_WOOD,(mv_vec3){0}));
    assert(strike_level_add_box(&level,0,3,2,.2f,3,STRIKE_MAT_WOOD,(mv_vec3){0}));
    float through=strike_cover_retention(&level,(mv_vec3){0,1,0},(mv_vec3){0,0,1},4,w->pen_power);
    assert(fabsf(through-wood*wood)<.00001f);
    strike_level_destroy(&level);
}
static void crouch_hitbox_test(void)
{
    mv_vec3 feet={1,0,2},dir={0,0,1};
    strike_hitgroup group;
    for(int duck=0;duck<2;duck++){
        for(int i=0;i<HIT_ZONE_COUNT;i++){
            mv_vec3 origin=mv_vec3_add(feet,strike_aabb_center(strike_zone_box((strike_hitgroup)i,duck!=0)));
            origin.z-=5;
            float t;
            assert(strike_trace_body(feet,0,duck!=0,origin,dir,6,&t,&group));
            assert(group==(strike_hitgroup)i && t>4.7f && t<5);
            assert(!strike_trace_body(feet,0,duck!=0,origin,dir,4,&t,&group));
        }
    }
    assert(!strike_trace_body(feet,0,true,(mv_vec3){1,1.6f,0},dir,6,NULL,NULL));
    assert(strike_trace_body(feet,0,true,(mv_vec3){1,1.2f,0},dir,6,NULL,&group) && group==HIT_HEAD);
    assert(strike_trace_body(feet,STRIKE_PI*.5f,false,(mv_vec3){1,1.2f,0},dir,6,NULL,&group));
    assert(group==HIT_ARM_L);
}
static void gear_test(strike_match_runtime *r)
{
    strike_player *p=&r->player;
    p->armor=0;p->hp=100;p->helmet=false;
    r->player_wallet.money=999;
    assert(strike_match_runtime_try_buy(r,STRIKE_BUY_FULL)==STRIKE_BUY_NOT_ENOUGH_MONEY);
    assert(!p->helmet && !p->armor && r->player_wallet.money==999);
    r->player_wallet.money=1000;
    assert(strike_match_runtime_try_buy(r,STRIKE_BUY_HELMET)==STRIKE_BUY_INVALID_ITEM);
    assert(strike_match_runtime_try_buy(r,STRIKE_BUY_ARMOR)==STRIKE_BUY_OK);
    assert(strike_match_runtime_try_buy(r,STRIKE_BUY_HELMET)==STRIKE_BUY_OK);
    assert(p->helmet && p->armor==100 && !r->player_wallet.money);
    strike_match_runtime_update(r,6,false,false,false);
    assert(!strike_match_runtime_apply_hit(r,0,80,1,p->pos,.5f,HIT_CHEST));
    assert(strike_match_session_end_round(&r->match,STRIKE_TEAM_ATTACK,"test"));
    strike_match_runtime_update(r,2,false,false,false);
    assert(p->helmet && p->armor==60 && p->hp==100);
    int balance=r->player_wallet.money;
    assert(strike_match_runtime_try_buy(r,STRIKE_BUY_FULL)==STRIKE_BUY_OK);
    assert(p->armor==100 && p->helmet && r->player_wallet.money==balance-260);
    strike_match_runtime_update(r,6,false,false,false);
    assert(strike_match_runtime_apply_damage(r,0,200,1,p->pos,1));
    assert(strike_match_session_end_round(&r->match,STRIKE_TEAM_DEFEND,"test"));
    strike_match_runtime_update(r,2,false,false,false);
    assert(!p->helmet && !p->armor);
}
static void equipment_and_damage(void)
{
    strike_settings s;
    strike_settings_default(&s);
    s.map=STRIKE_MAP_BOXES;
    strike_match_runtime r;
    assert(strike_match_runtime_init(&r,&s,NULL,NULL,42,NULL,NULL));
    r.box_economy=true;
    assert(strike_match_runtime_start(&r));
    armor_depletion_test(&r);
    helmet_damage_test(&r);
    hitgroup_damage_test(&r);
    crouch_hitbox_test();
    gear_test(&r);
    strike_match_runtime_destroy(&r);
}

int main(void){
    equipment_and_damage();
    first_bullet_accuracy_test();
    spray_recovery_test();
    recoil_pattern_test();
    puts("Проверены первая пуля, восстановление и рисунки отдачи");
}
