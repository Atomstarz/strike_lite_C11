#ifndef SL_INTERFACE_H
#define SL_INTERFACE_H
#include "surfaces.h"
#include "Game/game_loop.h"
#include "Game/armory.h"
typedef struct {
    int draft[STRIKE_ACTION_COUNT],listen,conflict;
    bool cycle;
    int page,tab,selected,focus;
    float angle;
    Font font;
    sl_inventory bag;
    bool network;
    char message[100];
    float message_time;
} sl_ui;
void sl_bind_event(sl_ui *ui,int code);
void sl_ui_init(sl_ui *ui,strike_game_loop *game);
void sl_ui_draw(sl_ui *ui,strike_game_loop *game,Shader hand,int width,int height,
                Vector2 mouse,bool pressed,bool held,float time);
void sl_reticle(const strike_settings *s,int x,int y,float spread);
void sl_fallen(const sl_fall *body,bool ct,Color band);
void sl_operator(Vector3 pos,float facing,bool ct,float gait,float breath,bool detail,Color band);
#endif
