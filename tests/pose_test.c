#include "Game/pose.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
int main(void)
{
    strike_weapon_catalog list;
    strike_weapon_catalog_default(&list);
    assert(list.count>=5);
    for(size_t n=0;n<list.count;n++){
        strike_weapon w;
        strike_weapon_init(&w,&list.items[n],1);
        strike_pose a=strike_pose_sample(&w,true,0,0,0,0);
        strike_pose b=strike_pose_sample(&w,false,0,0,0,0);
        assert(a.roll!=b.roll);
        strike_weapon_equip(&w);
        assert(strike_pose_sample(&w,true,0,0,0,0).y<a.y);
        strike_weapon_update(&w,2);
        strike_weapon_start_inspect(&w);
        strike_weapon_update(&w,w.inspect_duration*.5f);
        assert(strike_pose_sample(&w,true,0,0,0,0).yaw>a.yaw+20);
        strike_weapon_cancel_inspect(&w);
        assert(strike_weapon_fire(&w));
        if(w.def.melee){
            strike_weapon_update(&w,1);
            strike_weapon_start_trick_spin(&w);
            strike_weapon_update(&w,.21f);
            assert(fabsf(strike_pose_sample(&w,true,0,0,0,0).spin-180)<.1f);
        } else {
            strike_pose kick=strike_pose_sample(&w,true,0,0,0,0);
            assert(kick.flash>0 && kick.z>a.z);
            assert(kick.pitch==a.pitch && kick.y==a.y);
            strike_weapon_update(&w,.15f);
            assert(strike_pose_sample(&w,true,0,0,0,0).z<kick.z);
            strike_weapon_update(&w,2);
            assert(strike_weapon_start_reload(&w));
            strike_weapon_update(&w,w.def.reload_time*.5f);
            assert(strike_pose_sample(&w,true,0,0,0,0).drop>.99f);
            strike_weapon_update(&w,w.def.reload_time);
            assert(strike_pose_sample(&w,true,0,0,0,0).drop==0);
        }
    }
    puts("pose_test: ok");
}
