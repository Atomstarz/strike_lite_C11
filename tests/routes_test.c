#include "Game/game_loop.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static bool down(void *ctx,int key){return ((bool*)ctx)[key];}
static void wedge(void)
{
    strike_level l={0};
    mv_vec3 white={255,255,255};
    assert(!strike_level_add_ramp(&l,0,2,1,1,1,STRIKE_MAT_METAL,white));
    assert(strike_level_add_ramp(&l,0,2,0,4,2,STRIKE_MAT_METAL,white));
    mv_vec3 o={1,3,2},v={0,-1,0};
    float t;
    strike_ray_box_hit hit;
    assert(strike_level_raycast(&l,o,v,5,&t) && fabsf(t-2)<.0001f);
    assert(strike_level_ray_boxes(&l,o,v,5,&hit,1)==1);
    assert(hit.t_in==t && hit.t_out==3);
    o=mv_vec3_make(1,1,5);v=mv_vec3_make(0,0,-1);
    assert(strike_level_ray_boxes(&l,o,v,8,&hit,1)==1);
    assert(hit.t_in==3 && hit.t_out==5);
    assert(!strike_level_raycast(&l,o,v,2.9f,&t));
    assert(!strike_level_overlaps_any(&l,strike_make_body((mv_vec3){1,1.3f,2},.35f,1.8f)));
    assert(strike_level_overlaps_any(&l,strike_make_body((mv_vec3){1,1,2},.35f,1.8f)));
    strike_level_destroy(&l);
}
static void route(int map,float x,float start,float height,int fps)
{
    bool keys[512]={0};
    strike_input_backend b={.context=keys,.key_down=down};
    strike_game_loop g;
    strike_settings s;
    strike_settings_default(&s);
    s.map=map;
    assert(strike_game_loop_init(&g,&s,NULL,NULL,&b,42,NULL,NULL));
    assert(strike_game_loop_start_match(&g));
    strike_player *p=&g.runtime.player;
    strike_player_reset(p,(mv_vec3){x,0,start});
    p->yaw=0;
    p->frozen=false;
    float dt=1.f/(float)fps;
    for(int pass=0;pass<2;pass++){
        keys['W']=!pass;keys['S']=pass!=0;
        for(int i=0;i<fps*3;i++){
            strike_game_loop_update(&g,dt);
            assert(p->on_ground && fabsf(p->pos.x-x)<.001f);
            if(pass ? p->pos.z>=start : p->pos.y>=height-.001f)break;
        }
        assert(pass ? p->pos.y<.001f : fabsf(p->pos.y-height)<.001f);
    }
    strike_game_loop_destroy(&g);
}
int main(void)
{
    wedge();
    int fps[]={30,60,120,144,240};
    for(size_t i=0;i<5;i++){
        route(STRIKE_MAP_RANGE,10,23.5f,2.4f,fps[i]);
        route(STRIKE_MAP_RANGE,7,23.5f,2.4f,fps[i]);
        route(STRIKE_MAP_RELAY,-4,19,3.6f,fps[i]);
        route(STRIKE_MAP_RELAY,-8,18,3.6f,fps[i]);
    }
    puts("Пандусы и ступени — 20 маршрутов туда и обратно");
}
