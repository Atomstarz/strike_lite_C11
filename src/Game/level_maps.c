#include "Game/level.h"

#include <math.h>
#include <stddef.h>

#define V(x, y, z) mv_vec3_make((float)(x), (float)(y), (float)(z))
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

typedef struct strike_doors {
    const float *north; size_t north_count;
    const float *south; size_t south_count;
    const float *west;  size_t west_count;
    const float *east;  size_t east_count;
} strike_doors;

static void box(strike_level *l, float cx, float cz, float sx, float sz, float h,
                strike_material m, mv_vec3 c)
{ (void)strike_level_add_box(l, cx, cz, sx, sz, h, m, c); }
static void box_y(strike_level *l, float x0, float y0, float z0, float x1, float y1, float z1,
                  strike_material m, mv_vec3 c)
{ (void)strike_level_add_box_y(l, x0, y0, z0, x1, y1, z1, m, c); }
static void platform(strike_level *l, float x0, float z0, float x1, float z1, float h,
                     strike_material m, mv_vec3 c)
{ box_y(l, x0, 0.0f, z0, x1, h, z1, m, c); }
static void pillar(strike_level *l, float cx, float cz, float s, float h,
                   strike_material m, mv_vec3 c)
{ box(l, cx, cz, s, s, h, m, c); }
static void wall_z(strike_level *l, float z, float x0, float x1, float th, float h,
                   strike_material m, mv_vec3 c)
{ box_y(l, x0, 0.0f, z-th*0.5f, x1, h, z+th*0.5f, m, c); }
static void wall_x(strike_level *l, float x, float z0, float z1, float th, float h,
                   strike_material m, mv_vec3 c)
{ box_y(l, x-th*0.5f, 0.0f, z0, x+th*0.5f, h, z1, m, c); }

static void gaps_z(strike_level *l, float z, float x0, float x1,
                   const float *g, size_t n, float th, float h,
                   strike_material m, mv_vec3 c, float lintel_y)
{
    size_t i; float cur = x0;
    for (i=0; i+1<n; i+=2) {
        if (g[i] > cur) wall_z(l,z,cur,g[i],th,h,m,c);
        if (h > lintel_y) box_y(l,g[i],lintel_y,z-th*0.5f,g[i+1],h,z+th*0.5f,m,c);
        cur=g[i+1];
    }
    if (x1 > cur) wall_z(l,z,cur,x1,th,h,m,c);
}
static void gaps_x(strike_level *l, float x, float z0, float z1,
                   const float *g, size_t n, float th, float h,
                   strike_material m, mv_vec3 c, float lintel_y)
{
    size_t i; float cur = z0;
    for (i=0; i+1<n; i+=2) {
        if (g[i] > cur) wall_x(l,x,cur,g[i],th,h,m,c);
        if (h > lintel_y) box_y(l,x-th*0.5f,lintel_y,g[i],x+th*0.5f,h,g[i+1],m,c);
        cur=g[i+1];
    }
    if (z1 > cur) wall_x(l,x,cur,z1,th,h,m,c);
}
static void side_z(strike_level *l, float z, float x0, float x1,
                   const float *g, size_t n, float th, float h,
                   strike_material m, mv_vec3 c, float lintel_y)
{ gaps_z(l,z,x0,x1,g,n,th,h,m,c,lintel_y); }
static void side_x(strike_level *l, float x, float z0, float z1,
                   const float *g, size_t n, float th, float h,
                   strike_material m, mv_vec3 c, float lintel_y)
{ gaps_x(l,x,z0,z1,g,n,th,h,m,c,lintel_y); }
static void room(strike_level *l, float x0,float z0,float x1,float z1,float th,float h,
                 strike_material m,mv_vec3 c,float lintel_y,strike_doors d,
                 bool roof,mv_vec3 roof_color)
{
    side_z(l,z0,x0,x1,d.north,d.north_count,th,h,m,c,lintel_y);
    side_z(l,z1,x0,x1,d.south,d.south_count,th,h,m,c,lintel_y);
    side_x(l,x0,z0,z1,d.west,d.west_count,th,h,m,c,lintel_y);
    side_x(l,x1,z0,z1,d.east,d.east_count,th,h,m,c,lintel_y);
    if (roof) box_y(l,x0-th*0.5f,h,z0-th*0.5f,x1+th*0.5f,h+0.4f,z1+th*0.5f,STRIKE_MAT_CONCRETE,roof_color);
}
static void stairs_z(strike_level *l,float x0,float x1,float z,float dir,int steps,
                     strike_material m,mv_vec3 c)
{ (void)strike_level_add_stairs(l,x0,x1,z,dir,steps,m,c); }
static void stairs_x(strike_level *l,float z0,float z1,float x,float dir,int steps,
                     strike_material m,mv_vec3 c)
{
    const float run=0.75f,rise=0.4f; float end=x+dir*(float)steps*run; int i;
    for (i=0;i<steps;++i) {
        float xi=x+dir*(float)i*run;
        box_y(l,fminf(xi,end),0.0f,z0,fmaxf(xi,end),rise*(float)(i+1),z1,m,c);
    }
}
static void outer(strike_level *l,strike_material m,mv_vec3 c,float h)
{
    const float half=STRIKE_LEVEL_HALF_SIZE;
    wall_z(l,-half-0.5f,-half-1.0f,half+1.0f,1.0f,h,m,c);
    wall_z(l, half+0.5f,-half-1.0f,half+1.0f,1.0f,h,m,c);
    wall_x(l,-half-0.5f,-half,half,1.0f,h,m,c);
    wall_x(l, half+0.5f,-half,half,1.0f,h,m,c);
}
static void set_core(strike_level *l,float x,float z,mv_vec3 c)
{
    box(l,x,z,2.0f,2.0f,2.4f,STRIKE_MAT_METAL,c);
    if (l->box_count>0) { l->core_index=l->box_count-1; l->has_core=true; }
}
static void spawns(strike_level *l,float ax0,float adx,float az,float dx0,float ddx,float dz)
{
    int i; for(i=0;i<5;++i) {
        l->attack_spawn[i]=V(ax0+adx*(float)i,0,az);
        l->defense_spawn[i]=V(dx0+ddx*(float)i,0,dz);
    }
}
static void zones(strike_level *l,mv_vec3 a,float ra,mv_vec3 b,float rb,mv_vec3 p,float rp)
{
    l->site_a.pos=V(a.x,0,a.z); l->site_a.radius=ra;
    l->site_b.pos=V(b.x,0,b.z); l->site_b.radius=rb;
    l->push_zone.pos=V(p.x,0,p.z); l->push_zone.radius=rp;
}
static void holds(strike_level *l,const mv_vec3 defuse[5],const mv_vec3 push[5],
                  const mv_vec3 core[5],const mv_vec3 attack[3])
{
    size_t i; for(i=0;i<5;++i) { l->hold_defuse[i]=defuse[i]; l->hold_push[i]=push[i]; l->hold_core[i]=core[i]; }
    for(i=0;i<3;++i) l->attack_core[i]=attack[i];
}
static void atmosphere(strike_level *l,mv_vec3 sun,mv_vec3 fog,mv_vec3 sky,float near_d,float far_d)
{
    l->atmosphere.sun=sun;
    l->atmosphere.fog=mv_vec3_scale(fog,1.0f/255.0f);
    l->atmosphere.sky_top=mv_vec3_scale(sky,1.0f/255.0f);
    l->atmosphere.fog_near=near_d; l->atmosphere.fog_far=far_d;
}

static void build_citadel(strike_level *l)
{
    const mv_vec3 STN=V(128,124,118),STNd=V(98,94,90),STNl=V(158,152,140),MOSS=V(86,112,78),WOOD=V(150,108,64),WOODd=V(116,82,50),SAND=V(186,166,128),SANDd=V(160,138,104),RED=V(140,52,48);
    const strike_material C=STRIKE_MAT_CONCRETE,P=STRIKE_MAT_PLASTER,W=STRIKE_MAT_WOOD;
    static const float g1[]={-30,-24,-5,3,17,25};
    static const float g2[]={9,12};
    static const float g3[]={-3,1,10.5f,14.5f};
    static const float g4[]={-30,-24,-20,-15,-3,3,17,23,26.5f,30.5f};
    static const float g5[]={-26,-21,-15,-12};
    static const float g6[]={-27,-22,-19,-15};
    atmosphere(l,V(-.50f,-.72f,-.38f),V(198,206,216),V(92,132,196),30,95); outer(l,C,STNd,5);
    gaps_z(l,17,-32,32,g1,COUNT(g1),1.2f,4.5f,C,STN,3.3f);
    pillar(l,-6.2f,17,2.4f,5.8f,C,STNd); pillar(l,4.2f,17,2.4f,5.8f,C,STNd);
    box(l,-27,28.5f,8,5,3.6f,P,SAND); box(l,27,28,9,6,3.6f,P,SANDd);
    box(l,-22,21.5f,2.4f,2.4f,1.2f,W,WOOD); box(l,-9,22,2.4f,1.2f,1.2f,W,WOODd);
    box(l,8,22.5f,1.2f,2.4f,1.2f,W,WOOD); box(l,14,28,1.6f,1.6f,1.4f,W,WOODd);
    gaps_x(l,-23,-8,17,g2,COUNT(g2),1,4.2f,C,STN,3); box(l,-28.5f,12,1.8f,1.8f,1.2f,W,WOOD); box(l,-27,2.5f,2.2f,1.4f,1.2f,W,WOODd); box(l,-29.5f,-3,1.6f,1.6f,1.4f,W,WOOD);
    gaps_x(l,-12,-8,17,g3,COUNT(g3),1,4.2f,C,STN,3); wall_x(l,-17.5f,-3,5.5f,.8f,1.1f,C,MOSS); wall_z(l,5.5f,-22,-20.5f,.8f,1.1f,C,MOSS);
    box(l,-17.5f,10,3,3,1,C,STNl); box(l,-17.5f,10,.9f,.9f,2.4f,C,STN); box(l,-20,-4.5f,2.2f,2.2f,1.4f,W,WOODd);
    gaps_x(l,12,-8,17,g3,COUNT(g3),1,4.2f,C,STN,3); box(l,0,10,3.2f,3.2f,1,C,STNl); box(l,0,10,1,1,2.6f,C,STN);
    pillar(l,-6,11,1.2f,3.6f,C,STN); pillar(l,6,11,1.2f,3.6f,C,STN); pillar(l,-6,-2.5f,1.2f,3.6f,C,STN); pillar(l,6,-2.5f,1.2f,3.6f,C,STN);
    box(l,-3,2,2.4f,1.2f,1.2f,W,WOOD); box(l,3.5f,4.5f,1.2f,2.4f,1.2f,W,WOODd);
    { static const float n[]={16.5f,20.5f},s[]={16.5f,20.5f}; strike_doors d={n,2,s,2,NULL,0,NULL,0}; room(l,15,1,22,11,.7f,3.8f,P,SAND,2.7f,d,false,V(80,84,92)); }
    box(l,14,14,2.4f,1.2f,1.2f,W,WOOD); box(l,22,14.5f,2,2,1.4f,W,WOODd); box(l,28,12,2.4f,3.4f,2.2f,W,WOOD); box(l,27,4,2,2,1.3f,W,WOODd); box(l,29,-3,2.4f,2.4f,1.2f,W,WOOD);
    gaps_z(l,-8,-32,32,g4,COUNT(g4),1.2f,4.5f,C,STN,3.2f); gaps_x(l,-10,-32,-8,g5,COUNT(g5),1,4.5f,C,STN,3.2f);
    platform(l,-31.5f,-31.5f,-22,-26,2.4f,C,STNl); stairs_z(l,-30,-27.5f,-21.5f,-1,6,C,STNl);
    box_y(l,-31.5f,2.4f,-26.3f,-30,3.1f,-26,C,STN); box_y(l,-27.5f,2.4f,-26.3f,-22,3.1f,-26,C,STN);
    box(l,-23.5f,-14.5f,2.4f,2.4f,1.2f,W,WOOD); box(l,-17,-13,2,2,1.4f,W,WOODd); box(l,-20.5f,-21,3,1.2f,1.1f,C,STNl); box(l,-14,-19,1.6f,1.6f,1.2f,W,WOOD);
    pillar(l,-27,-14,1.4f,4,C,STN); pillar(l,-14,-24.5f,1.4f,3.6f,C,STN);
    gaps_x(l,10,-32,-8,g6,COUNT(g6),1,4.5f,C,STN,3.2f); pillar(l,-4.5f,-14,1.2f,4.5f,C,STN); pillar(l,4.5f,-14,1.2f,4.5f,C,STN);
    box(l,-3.6f,-21.5f,.6f,3.4f,1.2f,C,STN); box(l,3.6f,-21.5f,.6f,3.4f,1.2f,C,STN); box(l,-8,-30,2,1,1,W,WOODd); box(l,8,-30,2,1,1,W,WOODd);
    box(l,27.5f,-27,8,8,7,C,STNd); platform(l,11,-31.5f,19,-27.25f,2.8f,C,STNl); stairs_z(l,13,15.5f,-22,-1,7,C,STNl);
    box(l,18,-14,2.4f,2.4f,1.2f,W,WOOD); box(l,23,-20,1.6f,1.6f,1.4f,W,WOODd); box(l,21.5f,-11.5f,3,1.2f,1.1f,C,STNl); box(l,15,-12,1.4f,1.4f,1,W,WOODd); pillar(l,26,-15,1.2f,3.8f,C,RED);
    set_core(l,0,-25,V(88,102,116)); spawns(l,-18,5,27,-6,3,-29.5f); zones(l,V(-20,0,-18),5.5f,V(20,0,-17.5f),5,V(0,0,3),6.5f);
    holds(l,(mv_vec3[]){V(-26,0,-11),V(-16,0,-22),V(25,0,-13),V(17.5f,0,-23),V(0,0,-18)},(mv_vec3[]){V(-8,0,-5),V(-4,0,-6),V(0,0,-6.5f),V(4,0,-6),V(8,0,-5)},(mv_vec3[]){V(-6,0,-24),V(6,0,-24),V(-5,0,-28),V(5,0,-28),V(0,0,-21)},(mv_vec3[]){V(-2,0,-14),V(0,0,-16),V(2,0,-14)});
}

static void build_depot(strike_level *l)
{
    const mv_vec3 CON=V(112,118,126),CONd=V(86,92,100),CORR=V(86,108,134),CRATE=V(152,114,68),CRATEd=V(120,88,52),CGRN=V(68,116,92),CRED=V(150,60,52),CBLU=V(62,96,146),HAZ=V(204,164,40),MET=V(88,102,116);
    const strike_material C=STRIKE_MAT_CONCRETE,P=STRIKE_MAT_PLASTER,W=STRIKE_MAT_WOOD,M=STRIKE_MAT_METAL;
    static const float g1[]={-28,-21,-5.5f,5.5f,20,27}; static const float g2[]={-9,-5,-3,0,1,5,6,9,10,14};
    static const float g3[]={-9,-5,-3,1,7,11,12,16};
    static const float g5[]={-27,-22,-17,-13.5f}; static const float g6[]={13,16.5f,25,29.5f}; static const float g7[]={-25,-20,-14,-10.5f};
    atmosphere(l,V(-.22f,-.90f,-.28f),V(170,180,194),V(110,128,152),26,82); outer(l,C,CONd,5);
    gaps_z(l,18,-32,32,g1,COUNT(g1),1,4,C,CON,3.2f); box(l,-24,26,6,2.6f,2.6f,M,CRED); box(l,24,25,6,2.6f,2.6f,M,CBLU);
    box(l,-12,23,2.4f,1.2f,1.2f,W,CRATE); box(l,12,23,1.2f,2.4f,1.2f,W,CRATEd); box(l,-16,30,1.6f,1.6f,1.4f,W,CRATE);
    gaps_x(l,-5.5f,-12,18,g2,COUNT(g2),.6f,4.2f,P,CORR,2.2f); box_y(l,-5.8f,0,-3,-5.2f,1,0,P,CORR); box_y(l,-5.8f,0,6,-5.2f,1,9,P,CORR);
    gaps_x(l,5.5f,-12,18,g3,COUNT(g3),.6f,4.2f,P,CORR,2.2f); box_y(l,5.2f,0,-9,5.8f,1,-5,P,CORR); box_y(l,5.2f,0,12,5.8f,1,16,P,CORR);
    box(l,-2,8,2.4f,2.4f,1.2f,W,CRATE); box(l,2.5f,-2,2.4f,2.4f,1.4f,W,CRATEd); box(l,-1,-7,2,2,1.2f,W,CRATE); box(l,3,13,1.6f,1.6f,1.4f,W,CRATE);
    { static const float n[]={-11.5f,-8.5f},e[]={10,14}; strike_doors d={n,2,NULL,0,NULL,0,e,2}; room(l,-12,8,-7,16,.6f,3.6f,P,CORR,2.6f,d,false,V(80,84,92)); }
    box(l,-17,4,9,2.8f,3.2f,M,CGRN); box(l,-26,9,2.4f,2.4f,1.2f,W,CRATE); box(l,-20,13,1.6f,1.6f,1.4f,W,CRATEd); box(l,-29,3,2.8f,5,2.6f,M,HAZ);
    box(l,18,12,10,2.8f,3.2f,M,CBLU); box(l,24,4,2.8f,8,3.2f,M,CRED); box(l,12,5,2.4f,2.4f,1.2f,W,CRATEd); box(l,29,13,1.8f,1.8f,1.4f,W,CRATE); box(l,15,0,1.6f,1.6f,1.2f,W,CRATE);
    gaps_z(l,-5,-31.5f,-9.5f,(float[]){-28,-19,-14,-10.5f},4,1,5,C,CON,3); gaps_x(l,-9.5f,-32,-5,g5,COUNT(g5),1,5,C,CON,3);
    pillar(l,-24,-14,1.2f,5,C,CONd); pillar(l,-17,-14,1.2f,5,C,CONd); pillar(l,-24,-22,1.2f,5,C,CONd); pillar(l,-17,-22,1.2f,5,C,CONd);
    platform(l,-31.5f,-31.5f,-24,-22.5f,2.4f,M,MET); stairs_x(l,-29.5f,-27,-19.5f,-1,6,M,MET);
    box(l,-28,-10,3,3,1.2f,W,CRATE); box(l,-20,-18,2.4f,2.4f,1.4f,W,CRATEd); box(l,-13,-12,2,2,1.2f,W,CRATE); box(l,-22,-27,3,1.4f,1.2f,W,CRATE);
    gaps_z(l,-3,9.5f,31.5f,g6,COUNT(g6),1,5,C,CON,3); gaps_x(l,9.5f,-32,-3,g7,COUNT(g7),1,5,C,CON,3);
    box(l,15,-26,7,2.8f,3,M,CRED); box(l,26,-27,2.8f,6,3,M,CGRN); box(l,16,-8,2.8f,5,3,M,CBLU);
    box(l,21,-12,2.4f,2.4f,1.2f,W,CRATE); box(l,24.5f,-18,1.8f,1.8f,1.4f,W,CRATEd); box(l,18,-18.5f,1.6f,1.6f,1.2f,W,CRATE);
    platform(l,27,-31.5f,31.5f,-21,2.4f,M,MET); stairs_z(l,28,30.5f,-15.5f,-1,7,M,MET);
    { static const float s[]={-3,3},w[]={-28,-24},e[]={-28,-24}; strike_doors d={NULL,0,s,2,w,2,e,2}; room(l,-5,-31,5,-21,.6f,3.6f,P,CON,2.6f,d,false,V(80,84,92)); }
    pillar(l,-6.5f,-15,1.2f,4,C,CONd); pillar(l,6.5f,-15,1.2f,4,C,CONd); box(l,-7,-18.5f,2,2,1.2f,W,CRATE); box(l,7,-18.5f,2,2,1.2f,W,CRATEd);
    set_core(l,0,-26,V(88,102,116)); spawns(l,-8,4,28,-4,2,-29.5f); zones(l,V(-19,0,-16),6,V(21,0,-16),5,V(0,0,2),6.5f);
    holds(l,(mv_vec3[]){V(-26,0,-13),V(-13,0,-19),V(26,0,-9),V(14,0,-15),V(0,0,-17)},(mv_vec3[]){V(-4,0,-9),V(0,0,-10.5f),V(4,0,-9),V(-3,0,-14),V(3,0,-14)},(mv_vec3[]){V(-6,0,-25),V(6,0,-25),V(-3,0,-29),V(3,0,-29),V(0,0,-19.5f)},(mv_vec3[]){V(-3,0,-16),V(0,0,-17),V(3,0,-16)});
}

static void build_silo(strike_level *l)
{
    const mv_vec3 CON=V(116,120,124),CONd=V(84,88,94),STEEL=V(92,106,120),GRN=V(80,140,96),HAZ=V(204,164,40),TEAL=V(60,120,130),CRED=V(150,60,52),CBLU=V(62,96,146),CRATE=V(150,112,66);
    const strike_material C=STRIKE_MAT_CONCRETE,P=STRIKE_MAT_PLASTER,W=STRIKE_MAT_WOOD,M=STRIKE_MAT_METAL;
    static const float n[]={-7,-3,3,7},s[]={-3,3},w[]={-20,-16,-3,1},e[]={-20,-16,-3,1};
    static const float g1[]={-19,-14,-8,-4,1,5},g2[]={-18,-13,-7,-2.5f,2,5.5f};
    atmosphere(l,V(-.35f,-.55f,-.50f),V(150,168,186),V(66,94,130),18,64); outer(l,C,CONd,5);
    box(l,-24,24,6,2.6f,2.6f,M,CRED); box(l,25,22,6,2.6f,2.6f,M,CBLU); box(l,-12,18,4.4f,4.4f,5,C,CONd); box(l,13,19,4.4f,4.4f,5,C,CON);
    box(l,0,13.5f,4,3,2.8f,P,CON); box(l,-7,22,3,1,1,C,CON); box(l,7,23,3,1,1,C,CON); box(l,-18,29,1.8f,1.8f,1.4f,W,CRATE); box(l,18,30,1.8f,1.8f,1.4f,W,CRATE);
    { strike_doors d={n,COUNT(n),s,COUNT(s),w,COUNT(w),e,COUNT(e)}; room(l,-17,-24,17,6,1.2f,6,C,CON,3.4f,d,true,CONd); }
    gaps_x(l,-8.6f,-24,6,g1,COUNT(g1),.8f,5.5f,C,CON,3.2f); gaps_x(l,8.6f,-24,6,g2,COUNT(g2),.8f,5.5f,C,CON,3.2f);
    box(l,0,-12,5.5f,5.5f,3.8f,C,GRN); box(l,0,-12,2,2,5.4f,M,STEEL); pillar(l,-5,-5,1.2f,5.5f,C,CONd); pillar(l,5,-5,1.2f,5.5f,C,CONd); pillar(l,-5,-17,1.2f,5.5f,C,CONd); pillar(l,5,-17,1.2f,5.5f,C,CONd);
    box(l,-4,1,3,1.4f,1.3f,M,HAZ); box(l,4,-9.5f,1.4f,3,1.3f,M,HAZ);
    platform(l,-16.4f,-23.4f,-12.5f,-18.5f,2.8f,M,STEEL); stairs_z(l,-16.2f,-13.2f,-13.25f,-1,7,M,STEEL); box_y(l,-13.2f,2.8f,-18.8f,-12.5f,3.5f,-18.5f,M,STEEL);
    box(l,-13,-2,3,3,1.4f,M,TEAL); box(l,-10.5f,-9,1.6f,1.6f,1.2f,W,CRATE); box(l,-15,-7,2,2,1.4f,W,CRATE); pillar(l,-14.2f,-9.5f,1.2f,5.5f,C,CONd);
    platform(l,9.5f,-23.5f,16.4f,-18.6f,2.4f,M,STEEL); stairs_z(l,13.5f,16,-14.1f,-1,6,M,STEEL); box(l,14.8f,-8,2.2f,2.2f,1.2f,W,CRATE); box(l,15.2f,-3.5f,1.8f,3,1.3f,M,TEAL);
    box(l,-24,-8,4.6f,4.6f,6,C,CONd); box(l,-24,-16,4.6f,4.6f,6,C,CON); box(l,-28.5f,2,2.4f,5,2.6f,M,CRED); box(l,-22,10,2,2,1.2f,W,CRATE); box_y(l,-31.5f,3,-12.5f,-18.2f,3.6f,-11,M,TEAL); box(l,-30,-22,2.2f,2.2f,1.4f,W,CRATE);
    box(l,26,6,6,2.6f,2.6f,M,CBLU); box(l,22,-7,2.8f,6,2.8f,M,CRED); box(l,27,-18,5,5,4.6f,C,CONd); box(l,29.5f,-6,1.8f,1.8f,1.4f,W,CRATE); box(l,23,13,2.4f,1.2f,1.2f,W,CRATE); box_y(l,18.2f,3,-3,31.5f,3.6f,-1.5f,M,TEAL);
    box(l,-12,-31,3,1.2f,1.2f,W,CRATE); box(l,12,-31,3,1.2f,1.2f,W,CRATE); box(l,-26,-31,3,1.4f,2.6f,M,CRED);
    set_core(l,0,-20,V(88,102,116)); spawns(l,-8,4,28,-6,3,-29.5f); zones(l,V(-12.5f,0,-8),5.5f,V(12.5f,0,-9.5f),4.5f,V(0,0,-1),6.5f);
    holds(l,(mv_vec3[]){V(-14,0,-4),V(-10.5f,0,-12),V(14,0,-6),V(11.5f,0,-12.5f),V(0,0,-17)},(mv_vec3[]){V(-5,0,-9),V(-3,0,-14),V(0,0,-17),V(3,0,-9.5f),V(5,0,-14)},(mv_vec3[]){V(-6.5f,0,-21.5f),V(6.5f,0,-21.5f),V(-2.5f,0,-16),V(2.5f,0,-16),V(0,0,-23)},(mv_vec3[]){V(-2,0,-6),V(0,0,-7.5f),V(2,0,-6)});
}

static void build_obelisk(strike_level *l)
{
    const mv_vec3 SAND=V(200,176,128),SANDd=V(166,138,98),LIME=V(214,196,160),GOLD=V(210,170,60),DRED=V(140,60,50),WATER=V(48,118,160),WOOD=V(150,108,64),WOODd=V(116,82,50),PALM=V(78,120,70);
    const strike_material C=STRIKE_MAT_CONCRETE,P=STRIKE_MAT_PLASTER,W=STRIKE_MAT_WOOD,F=STRIKE_MAT_FLOOR;
    static const float g1[]={-27,-20,-6,6,20,27},g2[]={-3,1,8,12},g3[]={-5,-1,6,10};
    static const float g4[]={-28,-22,-16,-11,-6,6,18,24,27,30.5f},g5[]={-27,-22,-16,-12},g6[]={-26,-21,-17,-13};
    atmosphere(l,V(-.30f,-.62f,-.55f),V(226,200,156),V(120,160,210),34,110); outer(l,C,SANDd,5);
    gaps_z(l,18,-32,32,g1,COUNT(g1),1,4.2f,C,SAND,3.2f); pillar(l,-14,24,.8f,3.6f,W,WOODd); box_y(l,-15.4f,3.6f,22.6f,-12.6f,4,25.4f,P,PALM); pillar(l,14,24,.8f,3.6f,W,WOODd); box_y(l,12.6f,3.6f,22.6f,15.4f,4,25.4f,P,PALM); pillar(l,-27,28,.8f,3.6f,W,WOODd); box_y(l,-28.4f,3.6f,26.6f,-25.6f,4,29.4f,P,PALM); pillar(l,27,28,.8f,3.6f,W,WOODd); box_y(l,25.6f,3.6f,26.6f,28.4f,4,29.4f,P,PALM);
    box(l,-11,21.5f,2.4f,1.2f,1.2f,W,WOOD); box(l,11,21.5f,1.2f,2.4f,1.2f,W,WOODd); box(l,-22,23,3,1.4f,1.1f,C,LIME); box(l,22,24,3,1.4f,1.1f,C,LIME);
    box_y(l,-3.5f,0,-8,3.5f,.02f,18,F,WATER); gaps_x(l,-7,-8,18,g2,COUNT(g2),.8f,3.4f,C,LIME,2.6f); gaps_x(l,7,-8,18,g3,COUNT(g3),.8f,3.4f,C,LIME,2.6f);
    pillar(l,-4.5f,13,1,6.5f,C,GOLD); pillar(l,4.5f,13,1,6.5f,C,GOLD); pillar(l,-4.5f,-3,1,6.5f,C,GOLD); pillar(l,4.5f,-3,1,6.5f,C,GOLD); box(l,0,7,3,5,1.6f,C,LIME);
    { static const float n[]={-24.5f,-21.5f},s[]={-24.5f,-21.5f}; strike_doors d={n,2,s,2,NULL,0,NULL,0}; room(l,-27,3,-19,12,.7f,3.6f,P,SAND,2.6f,d,false,V(80,84,92)); }
    { static const float n[]={-14,-11},e[]={0,3}; strike_doors d={n,2,NULL,0,NULL,0,e,2}; room(l,-15,-3,-10,5,.7f,3.6f,P,SANDd,2.6f,d,false,V(80,84,92)); }
    box(l,-24,-4,3,1.4f,1.2f,W,WOOD); box(l,-12,10.5f,2.4f,1.2f,1.2f,W,WOODd); box(l,-30,8,1.8f,1.8f,1.4f,W,WOOD); box(l,-16,14,2,2,1.3f,W,WOODd); box(l,-29.5f,-3,2,3,2.4f,P,DRED);
    { static const float n[]={16,22},s[]={15,19},w[]={2,6}; strike_doors d={n,2,s,2,w,2,NULL,0}; room(l,14,-2,24,8,.8f,3.4f,C,LIME,2.6f,d,false,V(80,84,92)); }
    pillar(l,11,13,1.2f,3.8f,C,LIME); pillar(l,11,4.5f,1.2f,3.8f,C,LIME); pillar(l,28,9,1.2f,3.8f,C,LIME); pillar(l,28,1,1.2f,3.8f,C,LIME); wall_x(l,27,11,16,.8f,1.2f,C,SAND); wall_z(l,12.5f,17.5f,25,.8f,1.2f,C,SAND); platform(l,24,14,31.5f,17.5f,1.2f,P,SAND); box(l,20,12.5f,2.2f,2.2f,1.2f,W,WOOD); box(l,30,-5,2,2,1.3f,W,WOODd);
    gaps_z(l,-8,-32,32,g4,COUNT(g4),1,4.5f,C,SAND,3.2f); gaps_x(l,-9,-32,-8,g5,COUNT(g5),1,4.5f,C,SAND,3.2f);
    { int i,j; const float xs[]={-27,-20.5f,-14},zs[]={-13,-19,-25}; for(i=0;i<3;++i) for(j=0;j<3;++j) pillar(l,xs[i],zs[j],1.4f,4.2f,C,LIME); }
    platform(l,-31.5f,-31.5f,-24,-28,1.6f,C,GOLD); stairs_z(l,-30,-27.5f,-25,-1,4,C,GOLD); box(l,-23,-9.5f,2.4f,1.2f,1.2f,W,WOOD); box(l,-30,-16,1.8f,1.8f,1.4f,W,WOODd); box(l,-17,-22,2,2,1.2f,W,WOOD);
    platform(l,-4,-23,4,-13,1.2f,C,LIME); platform(l,-2,-21,2,-15,2.4f,C,SANDd); pillar(l,-7,-11,1.2f,3.8f,C,LIME); pillar(l,7,-11,1.2f,3.8f,C,LIME); box(l,-6.5f,-27,2,1,1,W,WOODd); box(l,6.5f,-27,2,1,1,W,WOODd);
    gaps_x(l,9,-32,-8,g6,COUNT(g6),1,4.5f,C,SAND,3.2f); box(l,26,-26,5.6f,5.6f,.8f,C,LIME); box(l,26,-26,3.2f,3.2f,8.5f,C,GOLD); box(l,18,-12,2.4f,2.4f,1.2f,W,WOOD); box(l,24,-19,1.8f,1.8f,1.4f,W,WOODd); box(l,21.5f,-13,3,1.2f,1.1f,C,LIME); pillar(l,14,-20,1.4f,4.2f,C,LIME); pillar(l,29,-13,1.4f,4.2f,C,LIME); box(l,15,-28,4,2,1.6f,C,LIME); wall_z(l,-23,17,22,.8f,1.3f,C,SAND);
    set_core(l,0,-27,V(88,102,116)); spawns(l,-8,4,28,-6,3,-30.5f); zones(l,V(-20.5f,0,-17),5.5f,V(21,0,-16),5,V(0,0,3),6);
    holds(l,(mv_vec3[]){V(-25,0,-10),V(-12.5f,0,-17),V(26,0,-10),V(15,0,-15),V(0,0,-10)},(mv_vec3[]){V(-5,0,-6),V(5,0,-6),V(-2,0,-5),V(2,0,-5),V(0,0,-6.5f)},(mv_vec3[]){V(-7,0,-22),V(7,0,-22),V(-6,0,-29),V(6,0,-29),V(0,0,-24.5f)},(mv_vec3[]){V(-6,0,-12),V(0,0,-10.5f),V(6,0,-12)});
}

/* A ruined western keep, a freight yard and the turbine hall. */
static void build_foundry(strike_level *l)
{
    const mv_vec3 stone=V(176,161,136), slate=V(107,114,122), teal=V(54,116,124);
    const mv_vec3 zinc=V(166,185,189), rust=V(192,78,40), oak=V(168,117,64);
    const strike_material c=STRIKE_MAT_CONCRETE,m=STRIKE_MAT_METAL,w=STRIKE_MAT_WOOD;
    static const float entry[]={-26,-20,-3,3,18,24}, cross[]={-7,-3,7,11};
    static const float gates[]={-28,-24,-17,-13,-5,2,14,19,25,29};
    static const float back[]={-26,-22,-15,-11};
    atmosphere(l,V(-.5f,-.8f,-.3f),V(205,219,222),V(81,146,193),22,75);
    outer(l,c,slate,6);
    gaps_z(l,17,-32,32,entry,COUNT(entry),1,5,c,stone,3.8f);
    gaps_z(l,-9,-32,32,gates,COUNT(gates),1,5,c,stone,3.6f);
    gaps_x(l,-10,-9,17,cross,COUNT(cross),1,6,c,stone,3.5f);
    gaps_x(l,10,-9,17,cross,COUNT(cross),1,6,m,teal,3.5f);
    gaps_x(l,-9,-32,-9,back,COUNT(back),1,5,c,stone,3.6f);
    gaps_x(l,9,-32,-9,back,COUNT(back),1,5,m,zinc,3.6f);
    for(int i=0;i<2;i++){
        float s=i?1:-1;
        box(l,14*s,23,6,2.4f,2.5f,m,i?teal:rust);
        box(l,27*s,26,4,5,4,c,stone);
        box(l,6*s,14,2,2,1.3f,w,oak);
        pillar(l,s*3.6f,17,1.4f,6.6f,c,slate);
        box(l,5*s,-19,2,4,2,m,teal);
        box(l,6*s,-26,2,2,1.2f,w,oak);
    }
    /* Raised west gallery and a staggered pair of ruined walls. */
    platform(l,-32,-27,-27,-17,2.4f,c,stone);
    stairs_z(l,-31,-28,-12.5f,-1,6,c,stone);
    wall_x(l,-27,-26,-20,.6f,3.2f,c,slate);
    for(int i=0;i<10;i++) pillar(l,-31.6f,-26+5*(float)i,.9f,8,c,stone);
    for(int i=0;i<16;i++) pillar(l,-31+2*(float)i,17,.85f,5.9f,c,stone);
    box(l,-23,10,7,1,1.55f,c,stone);
    box(l,-17,2,1,7,3.5f,c,stone);
    box(l,-24,-4,3,3,1.3f,w,oak);
    pillar(l,-23,-17,2,5,c,stone);
    box(l,-16,-20,3,2,1.4f,w,oak);
    box(l,-21,-25,4,2,2.5f,c,stone);
    box(l,-3,7,7,2.5f,2.6f,m,rust);
    box(l,4,-3,6,2.4f,2.5f,m,teal);
    box(l,-5,-5,2,2,1.25f,w,oak);
    box(l,6,6,2,2,1.25f,w,oak);
    /* East loading bay, overhead gantries and turbine housings. */
    box_y(l,10,6,-29,32,6.4f,12,m,zinc);
    for(int i=0;i<6;i++){
        float z=10-7*(float)i;
        pillar(l,30,z,1,6,m,rust);
        box_y(l,10,5.3f,z,31,6,z+.5f,m,rust);
    }
    box(l,18,9,2.5f,6,2.6f,m,teal);
    box(l,25,2,6,2.5f,2.6f,m,rust);
    box(l,15,-3,2,2,1.4f,w,oak);
    box(l,15,-17,3,4,4,m,teal);
    box(l,25,-21,4,4,4,m,teal);
    box(l,21,-14,2,2,1.2f,w,oak);
    set_core(l,0,-24,teal);
    spawns(l,-8,4,28,-6,3,-29);
    zones(l,V(-19,0,-17),5,V(20,0,-19),5,V(0,0,1),4.5f);
    holds(l,(mv_vec3[]){V(-25,0,-15),V(-13,0,-23),V(27,0,-16),V(18,0,-24),V(0,0,-16)},
        (mv_vec3[]){V(-7,0,-2),V(-3,0,-6),V(0,0,-4),V(4,0,-7),V(7,0,0)},
        (mv_vec3[]){V(-6,0,-23),V(6,0,-23),V(-4,0,-28),V(4,0,-28),V(0,0,-21)},
        (mv_vec3[]){V(-2,0,-17),V(0,0,-15),V(2,0,-17)});
}

/* Each arena shares the same spawn and objective conventions. */
static void arena(strike_level *l,int id)
{
    const mv_vec3 steel=V(65,118,132),ochre=V(188,92,42),oak=V(159,119,76);
    const mv_vec3 stone=V(175,162,136),slate=V(102,110,118),zinc=V(165,180,185);
    const strike_material m=STRIKE_MAT_METAL,c=STRIKE_MAT_CONCRETE,w=STRIKE_MAT_WOOD;
    bool keep=id==STRIKE_MAP_BASTION,plant=id==STRIKE_MAP_RELAY;
    outer(l,keep?c:m,keep?stone:steel,7);
    spawns(l,-8,4,28,-8,4,-28);
    zones(l,V(-20,0,-16),5,V(20,0,-16),5,V(0,0,0),4);
    set_core(l,0,-24,steel);
    holds(l,(mv_vec3[]){V(-21,0,-19),V(-16,0,-15),V(24,0,-17),V(18,0,-20),V(0,0,-13)},
        (mv_vec3[]){V(-4,0,-2),V(-2,0,-4),V(0,0,-3),V(2,0,-4),V(4,0,-2)},
        (mv_vec3[]){V(-6,0,-23),V(6,0,-23),V(-4,0,-28),V(4,0,-28),V(0,0,-21)},
        (mv_vec3[]){V(-2,0,-17),V(0,0,-15),V(2,0,-17)});
    if(id==STRIKE_MAP_RANGE){
        for(int i=0;i<6;i++)for(int s=-1;s<=1;s+=2){
            float z=21-8*(float)i;
            pillar(l,15*(float)s,z,1,5,m,ochre);
            box(l,21*(float)s,z,10,1,2,m,steel);
        }
        box_y(l,-16,5,19,16,5.3f,31,m,zinc);
        platform(l,6,14,14,17,2.4f,m,steel);
        stairs_z(l,6,8.5f,21.5f,-1,6,c,slate);
        l->ladder=(strike_ladder){13,17,2.4f};
        if(!strike_level_add_ramp(l,9,11.5f,17,22.5f,2.4f,m,zinc))l->build_failed=true;
        return;
    }
    for(int j=-1;j<=1;j+=2){
        float s=(float)j;
        box(l,24*s,-12,3,2,1.35f,w,oak);
        box(l,17*s,-21,4,2,2.4f,keep?c:m,keep?slate:ochre);
        box(l,8*s,-15,2,5,2.8f,keep?c:m,keep?stone:steel);
        if(keep){
            for(int i=0;i<10;i++)pillar(l,s*31.3f,-26+5*(float)i,1.5f,8,c,slate);
            pillar(l,s*15,14,6,9,c,stone);
            pillar(l,s*13,-5,4,7,c,stone);
            wall_x(l,22*s,-6,9,1,3.8f,c,slate);
            wall_z(l,4,7*s-3,7*s+3,1,2,c,stone);
            box(l,s*26,18,3,3,1.2f,w,oak);
        }else if(plant){
            box_y(l,s*19-10,6,-24,s*19+10,6.4f,17,m,zinc);
            for(int i=0;i<5;i++){
                float z=15-9*(float)i;
                pillar(l,s*10,z,1,6,m,steel);
                pillar(l,s*28,z,1,6,m,steel);
                box_y(l,19*s-9,5.2f,z,19*s+9,6,z+.6f,m,ochre);
            }
            box(l,18*s,5,5,5,4,m,steel);
            box(l,24*s,13,3,3,2,m,zinc);
            box(l,13*s,-6,4,2,2,m,ochre);
        }else{
            for(int i=0;i<3;i++){
                float z=18-10*(float)i;
                box(l,(i==1?23:14)*s,z,8,2.4f,2.6f,m,i==1?ochre:steel);
                box(l,7*s,z-3,2,2,1.4f,w,oak);
            }
            box(l,25*s,23,4,6,5,m,zinc);
            box(l,16*s,-8,2.4f,5,2.5f,m,ochre);
        }
    }
    if(keep){
        static const float gates[]={-26,-21,-4,4,21,26};
        gaps_z(l,16,-32,32,gates,COUNT(gates),1,6,c,stone,4);
        for(int i=0;i<21;i++)pillar(l,-30+3*(float)i,16,1,7,c,stone);
        platform(l,-32,-23,-27,-12,2.4f,c,slate);
        stairs_z(l,-31,-28,-7.5f,-1,6,c,stone);
        box(l,0,9,4,2,1.2f,c,slate);
    }else if(plant){
        box_y(l,-11,3.2f,6,11,3.6f,10,m,steel);
        stairs_z(l,-10,-6,16.75f,-1,9,c,slate);
        box_y(l,3.35f,0,9.86f,4.65f,3.2f,10,m,steel);
        l->ladder=(strike_ladder){4,10,3.6f};
        if(!strike_level_add_ramp(l,-5.5f,-2.5f,10,17.5f,3.6f,m,zinc))l->build_failed=true;
        stairs_z(l,6,10,-.75f,1,9,c,slate);
        box(l,2,16,5,3,2,m,ochre);
        box(l,-2,-7,7,3,2,m,steel);
    }else{
        box(l,1,10,2.5f,8,2.6f,m,ochre);
        box(l,-2,-7,8,2.4f,2.6f,m,zinc);
        box_y(l,-29,6,0,29,6.8f,2,m,ochre);
    }
}
/* Полигон с поворотной симметрией. На старте нет прямой линии огня. */
static void boxes_map(strike_level *l)
{
    const mv_vec3 grey=V(142,146,150),light=V(177,181,185);
    const strike_material m=STRIKE_MAT_CONCRETE;
    const float slots[]={8,-4,4,-8,0};
    for(int i=0;i<5;i++){
        l->attack_spawn[i]=V(slots[i],0,21);
        l->defense_spawn[i]=V(-slots[i],0,-21);
    }
    zones(l,V(-14,0,0),2,V(14,0,0),2,V(0,0,4),2);
    set_core(l,0,0,grey);
    for(int i=-1;i<=1;i+=2){
        float s=(float)i;
        wall_z(l,24.5f*s,-21,21,1,6,m,grey);
        wall_x(l,20.5f*s,-24,24,1,6,m,grey);
        for(int j=-2;j<=2;j++)box(l,4*(float)j,15*s,4,4,4,m,light);
        box(l,14*s,12*s,3,3,3,m,grey);
        box(l,-16*s,7*s,3,3,3,m,light);
        box(l,8*s,5*s,4,4,4,m,grey);
        box(l,-4*s,8*s,3,3,3,m,grey);
        box(l,11*s,-2*s,2,2,2,m,light);
        box(l,-5*s,-2*s,1.1f,1.1f,1.1f,m,light);
    }
}
bool strike_level_build_map(strike_level *level, int map_id)
{
    if (level == NULL) return false;
    switch (map_id) {
        case STRIKE_MAP_BOXES: boxes_map(level);break;
        case STRIKE_MAP_FREIGHT: case STRIKE_MAP_BASTION: case STRIKE_MAP_RELAY: case STRIKE_MAP_RANGE: arena(level,map_id); break;
        case STRIKE_MAP_FOUNDRY: build_foundry(level); break;
        case STRIKE_MAP_DEPOT: build_depot(level); break;
        case STRIKE_MAP_SILO: build_silo(level); break;
        case STRIKE_MAP_OBELISK: build_obelisk(level); break;
        case STRIKE_MAP_CITADEL:
        default: build_citadel(level); break;
    }
    return !level->build_failed;
}
