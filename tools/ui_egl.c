#include "interface.h"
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
#ifndef W
#define W 960
#define H 600
#endif
int main(int argc,char **argv){
 (void)argc;(void)argv;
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
 assert(strike_game_loop_init(&game,&settings,&list,NULL,NULL,42,NULL,NULL));
 sl_ui u;
 sl_ui_init(&u,&game);
 assert(u.font.glyphCount>150);
 const int clicks[][2]={{0,0},{870,60},{440,277},{516,178},{712,175},{198,410},{355,410},{521,410},{779,380},{700,60},{0,0},{140,270},
    {0,0},{470,60},{336,381},{247,570},{0,0},{565,162},{0,0},
    {870,60},{740,568},{0,0},{450,160},{0,0},{720,410},{450,340},{720,525},
    {1000,605},{730,568},{190,604},{705,605},{230,635}};
 for(int i=0;i<32;i++){
    if(i==31){game.state=STRIKE_GAME_LOOP_MENU;u.page=0;}
    if(i==19){strike_game_loop_set_paused(&game,true);u.tab=0;}
    rlClearColor(139,186,215,255);rlClearScreenBuffers();
    rlEnableDepthTest();
    rlMatrixMode(RL_MODELVIEW);
    rlSetMatrixProjection(MatrixPerspective(39*DEG2RAD,(double)W/H,.01,100));
    Vector3 eye={0,1.33f,27},target={0,1.08f,23};
    rlSetMatrixModelview(MatrixLookAt(eye,target,(Vector3){0,1,0}));
    strike_draw_level(&game.runtime.level,scene);
    BeginShaderMode(scene);
    sl_operator((Vector3){.71f,.03f,23.65f},3.6f,game.settings.side==1,.4f,0,true,SKYBLUE);
    EndShaderMode();
    rlDrawRenderBatchActive();
    rlDisableDepthTest();
    rlSetMatrixProjection(MatrixOrtho(0,W,H,0,0,1));
    rlSetMatrixModelview(MatrixIdentity());
    float scale=(float)W/1280;
    Vector2 mouse={(float)clicks[i][0]*scale,(float)clicks[i][1]*scale+((float)H-720*scale)/2};
    sl_ui_draw(&u,&game,weapon,W,H,mouse,mouse.x>0,mouse.x>0,1);
    rlDrawRenderBatchActive();
    assert(glGetError()==0);
    if(i==2)assert(game.settings.sensitivity>4);
    if(i==3)assert(u.tab==1);
    if(i==5)assert(game.settings.max_fps==60);
    if(i==6)assert(game.settings.max_fps==120);
    if(i==7)assert(game.settings.max_fps==0);
    if(i==8)assert(game.settings.max_fps==120 && !game.settings.vsync);
    if(i==12)assert(u.page==2);
    if(i==15)assert(game.buy_open && game.runtime.level.map_id==STRIKE_MAP_RANGE);
    if(i==17)assert(!game.buy_open && game.runtime.player.current==6);
    if(i==21)assert(u.page==3 && u.listen==-1);
    if(i==22){
        assert(u.listen==STRIKE_ACT_FORWARD);
        sl_bind_event(&u,KEY_F3);
        assert(u.listen==STRIKE_ACT_FORWARD);
        sl_bind_event(&u,KEY_S);
        assert(u.conflict==STRIKE_ACT_BACK);
    }
    if(i==24)assert(u.draft[0]==KEY_S && u.draft[1]==KEY_W);
    if(i==25){
        assert(u.listen==STRIKE_ACT_JUMP);
        sl_bind_event(&u,STRIKE_MOUSE_WHEEL_UP);
    }
    if(i==27){
        strike_settings saved;
        assert(strike_settings_load(&saved,"settings.cfg"));
        assert(saved.keys[STRIKE_ACT_FORWARD]==KEY_S && !saved.wheel_cycle);
        assert(game.input.bindings[STRIKE_ACT_JUMP]==STRIKE_MOUSE_WHEEL_UP);
        assert(!game.input.wheel_cycle && u.page==1);
    }
    if(i==29)assert(u.draft[0]==KEY_W && u.cycle);
    if(i==31)assert(game.runtime.level.map_id==STRIKE_MAP_BOXES && game.runtime.enemy_count==9);
    if(i==30)assert(u.page==1 && game.settings.keys[0]==KEY_S);
    static unsigned char pixels[H][W*3];
    glReadPixels(0,0,W,H,0x1907,0x1401,pixels);
    char name[64];sprintf(name,"build/ui%02d.ppm",i);
    FILE *f=fopen(name,"wb");assert(f);fprintf(f,"P6\n%d %d\n255\n",W,H);
    for(int y=H-1;y>=0;y--)fwrite(pixels[y],1,3*W,f);
    fclose(f);
 }
 puts("UI mouse route, settings, inventory, practice and free selection passed");
 UnloadFont(u.font);
 strike_game_loop_destroy(&game);
 UnloadShader(weapon);
 UnloadShader(scene);
 rlglClose();
 return 0;
}
