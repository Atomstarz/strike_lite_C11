#include "surfaces.h"
#include "Game/game_loop.h"
#include "raymath.h"
#include "rlgl.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
typedef void *E;
extern E eglGetDisplay(E),eglCreateContext(E,E,E,int*),eglCreatePbufferSurface(E,E,int*),eglGetProcAddress(const char*);
extern int eglInitialize(E,int*,int*),eglBindAPI(int),eglChooseConfig(E,int*,E*,int,int*),eglMakeCurrent(E,E,E,E);
extern void glReadPixels(int,int,int,int,int,int,void*);
extern int glGetError(void);
#define W 960
#define H 540
/* Compare the projected start with the actual flash pixels, without using the
   renderer's muzzle offsets in the test. Exercise both team poses and FOVs. */
static void check_muzzles(const strike_weapon_catalog *list,Shader shader)
{
    int checked=0;
    rlMatrixMode(RL_MODELVIEW);
    for(size_t n=0;n<list->count;n++)for(int k=0;k<2;k++){
        strike_weapon w;
        strike_weapon_init(&w,&list->items[n],7);
        w.since_shot=.012f;
        strike_pose pose=strike_pose_sample(&w,k==0,1.1f,2,.75f,0);
        Camera3D cam={{13,1.7f,14},{21,k?8.f:-1.f,0},{0,1,0},k?110.f:60.f,CAMERA_PERSPECTIVE};
        Vector3 start;
        if(w.def.melee){assert(!sl_muzzle_world(&w,pose,cam,&start));continue;}
        assert(sl_muzzle_world(&w,pose,cam,&start));
        Matrix view=MatrixLookAt(cam.position,cam.target,cam.up);
        Matrix projection=MatrixPerspective(cam.fovy*DEG2RAD,(double)W/H,.01,100);
        Vector3 v=Vector3Transform(start,view);
        int x=(int)((1-v.x*projection.m0/v.z)*W*.5f);
        int y=(int)((1-v.y*projection.m5/v.z)*H*.5f);
        assert(x>32 && x<W-32 && y>32 && y<H-32);
        unsigned char patch[2][64*64*3];
        for(int pass=0;pass<2;pass++){
            rlClearColor(14,26,38,255);rlClearScreenBuffers();
            rlSetMatrixProjection(projection);
            rlSetMatrixModelview(view);
            pose.flash=pass?.8f:0;
            strike_viewmodel(shader,&w,pose,k==0,(float)W/H);
            rlDrawRenderBatchActive();
            glReadPixels(x-32,y-32,64,64,0x1907,0x1401,patch[pass]);
        }
        int changed=0;float nearest=100;
        for(int j=0;j<64*64*3;j++)if(abs(patch[0][j]-patch[1][j])>30){
            ++changed;
            nearest=fminf(nearest,hypotf((float)((j/3)%64)-31.5f,(float)(j/192)-31.5f));
        }
        /* The barrel occludes the flash center. Even the widest pistol
           slide leaves visible flash within 14 pixels at 960 x 540. */
        assert(changed>0 && nearest<14.f);
        if(!changed)fprintf(stderr,"No flash at %s %d (%d %d)\n",w.def.id,k,x,y);
        assert(glGetError()==0);
        ++checked;
    }
    printf("Muzzle alignment: %d flash positions checked\n",checked);
}
int main(int argc,char **argv){
 (void)argv;
 E d=eglGetDisplay(NULL),cfg;
 int n;
 assert(eglInitialize(d,0,0));assert(eglBindAPI(0x30a2));
 int attr[]={0x3033,1,0x3040,8,0x3025,24,0x3024,8,0x3038};
 assert(eglChooseConfig(d,attr,&cfg,1,&n)&&n);
 E ctx=eglCreateContext(d,cfg,0,NULL);
 int size[]={0x3057,W,0x3056,H,0x3038};
 E surf=eglCreatePbufferSurface(d,cfg,size);
 assert(eglMakeCurrent(d,surf,surf,ctx));
 union { E (*fn)(const char *); void *ptr; } loader={eglGetProcAddress};
 rlLoadExtensions(loader.ptr);rlglInit(W,H);rlViewport(0,0,W,H);
 Shader scene=strike_surface_shader(false),weapon=strike_surface_shader(true);
 assert(scene.id!=rlGetShaderIdDefault()&&weapon.id!=rlGetShaderIdDefault());
 strike_game_loop game;
 strike_settings settings;
 strike_settings_default(&settings);
 settings.map=STRIKE_MAP_FOUNDRY;
 strike_weapon_catalog list;
 strike_weapon_catalog_default(&list);sl_expand(&list);
 check_muzzles(&list,weapon);
 assert(strike_game_loop_init(&game,&settings,&list,NULL,NULL,42,NULL,NULL));
 assert(strike_game_loop_start_match(&game));
 assert(game.runtime.level.map_id==STRIKE_MAP_FOUNDRY);
 for(int i=0;i<(argc>1?408:34);i++){
 strike_game_loop_update(&game,1.f/30);
 int id=argc>1?i/24:i%17;
 bool ct=argc>1?(id==1||id==3||id==6||id==9||id==11||id==14||id==16):i<17;
 strike_weapon w;
 strike_weapon_init(&w,&list.items[id],1);
 float t=argc>1?(float)(i%24)/24:0;
 if(argc>1){
    if(w.def.melee){
        w.trick_spin_timer=fminf(.42f,fmaxf(0,t*2.4f-.35f));
        if(t>.5f) w.since_shot=(t-.5f)*2.4f;
    }else if(id==1){
        w.reloading=true;
        w.reload_timer=(1-t)*w.def.reload_time;
    }else if(id==3){
        w.since_equip=t*2.4f;
        if(t>.4f) w.since_shot=fmodf((t-.4f)*2.4f,.43f);
    }else w.inspect_timer=t*w.inspect_duration;
 }
 rlClearColor(139,186,215,255);rlClearScreenBuffers();
 rlEnableDepthTest();
 rlMatrixMode(RL_MODELVIEW);
 rlSetMatrixProjection(MatrixPerspective(70*DEG2RAD,(double)W/H,.01,100));
 Vector3 eye={-2,1.7f,27},target={0,2.45f,14};
 if(!ct){eye=(Vector3){13,1.7f,14};target=(Vector3){21,2,0};}
 rlSetMatrixModelview(MatrixLookAt(eye,target,(Vector3){0,1,0}));
 strike_draw_level(&game.runtime.level,scene);
 sl_style_view((sl_style){id<5?0:1+id%6,id%3,id%4},id%4,false);
 strike_pose pp=strike_pose_sample(&w,ct,t,0,0,0);
 if(argc==1){
    w.since_shot=.025f;
    pp=strike_pose_sample(&w,ct,t,0,0,0);
    Vector3 start;
    if(sl_muzzle_world(&w,pp,(Camera3D){eye,target,{0,1,0},70,CAMERA_PERSPECTIVE},&start))
        DrawLine3D(start,target,(Color){255,231,173,255});
 }
 strike_viewmodel(weapon,&w,pp,ct,(float)W/H);
 rlDrawRenderBatchActive();
 static unsigned char pixels[H][W*3];
 glReadPixels(0,0,W,H,0x1907,0x1401,pixels);
 assert(glGetError()==0);
 char name[64];sprintf(name,"build/frame%03d.ppm",i);
 FILE *f=fopen(name,"wb");assert(f);fprintf(f,"P6\n%d %d\n255\n",W,H);
 for(int y=H-1;y>=0;y--)fwrite(pixels[y],1,3*W,f);
 fclose(f);
 }
 printf("Foundry simulation ticks %lu, GL checks passed\n",game.simulation_ticks);
 assert(game.simulation_ticks>0);
 strike_game_loop_destroy(&game);
 UnloadShader(weapon);
 UnloadShader(scene);
 rlglClose();
 return 0;
}
