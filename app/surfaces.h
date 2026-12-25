#ifndef STRIKE_SURFACES_H
#define STRIKE_SURFACES_H
#include "raylib.h"
#include "Game/level.h"
#include "Game/pose.h"
#include "Game/armory.h"
void sl_style_view(sl_style style,int gloves,bool preview);
void sl_box_weapon(Shader shader,const strike_weapon *w,strike_pose p,float aspect);
Shader strike_box_shader(bool weapon);
Shader strike_fast_surface(void);
Shader strike_surface_shader(bool weapon);
void strike_draw_level(const strike_level *level,Shader shader);
bool sl_muzzle_world(const strike_weapon *w,strike_pose pose,Camera3D camera,Vector3 *start);
void sl_ground_gun(const strike_weapon_def *def,Vector3 pos,float yaw,bool selected);
void strike_viewmodel(Shader shader,const strike_weapon *w,strike_pose pose,bool ct,float aspect);
#endif
