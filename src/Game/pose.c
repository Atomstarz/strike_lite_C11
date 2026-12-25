#include "Game/pose.h"
#include <math.h>

static float ease(float a,float b,float t)
{
    float u=fminf(1,fmaxf(0,(t-a)/(b-a)));
    return u*u*(3-2*u);
}
static float hold(float t,float a,float b,float c,float d)
{
    return ease(a,b,t)-ease(c,d,t);
}

strike_pose strike_pose_sample(const strike_weapon *w,bool ct,float time,
                               float phase,float stride,float fall)
{
    strike_pose p={0};
    float e=1-strike_weapon_equip_progress(w);
    float i=strike_weapon_inspect_progress(w);
    float r=strike_weapon_reload_progress(w);
    float inspect=hold(i,0,.24f,.75f,1);
    float reload=hold(r,0,.2f,.78f,1);
    float kick=expf(-w->since_shot*21);
    float sway=(ct?.68f:1)*stride;
    float slash=w->def.melee?hold(w->since_shot,0,.11f,.14f,.38f):0;
    float lift=e*e*(3-2*e);
    float power=(w->def.sound==2?1.7f:1)*w->def.kick_scale;
    p.x=13+sinf(phase)*sway-7*inspect-3*reload-23*slash+e*(ct?3:12);
    p.y=-13+.33f*sinf(time*1.9f)+.52f*cosf(2*phase)*sway-23*lift
        +4*inspect+3*reload+2*slash-.22f*fall;
    p.z=-37+kick*power*(w->def.melee?3:3.6f)-5*slash-6*inspect;
    p.pitch=4+(w->def.melee?kick*5:0)-36*lift+7*reload-11*inspect+15*slash;
    p.yaw=9+inspect*(ct?36:48)+reload*18-42*slash;
    p.roll=(ct?-3:-11)+sway*2*cosf(phase)+(ct?22:-55)*lift+
        inspect*((ct?20:36)*cosf(i*6.283f))+reload*(ct?-30:-48)+slash*70;
    p.drop=hold(r,.22f,.43f,.51f,.69f);
    p.reach=hold(r,.02f,.21f,.7f,.96f);
    p.bolt=kick+(w->empty_reload?hold(r,.72f,.81f,.82f,.9f):0);
    if(w->def.zoom_fov>0 && w->def.interval>0)
        p.bolt=fmaxf(p.bolt,hold(w->since_shot/w->def.interval,.1f,.36f,.51f,.86f));
    if(w->def.melee && !(w->swings%2)){
        p.x+=slash*29;
        p.yaw+=slash*57;
        p.z-=slash*14;
        p.roll-=slash*95;
    }
    if(w->inspections && w->inspections%5==0){
        p.roll+=inspect*68*sinf(i*6.283185f);
        p.y+=inspect*2;
    }
    p.flash=(!w->def.melee && w->since_shot<.045f)?1-w->since_shot/.045f:0;
    p.spin=(ct?360:-360)*ease(0,1,strike_weapon_trick_spin_progress(w));
    return p;
}
