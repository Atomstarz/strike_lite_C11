#include "raylib.h"
#include "rlgl.h"
#include "interface.h"
#include "Engine/profile.h"
#include "frame_meter.h"
#include "Game/duel.h"
#include "Game/console.h"

#include "Engine/input.h"
#include "Game/game_loop.h"
#include "audio_raylib.h"
#include "Net/net_udp.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define APP_TITLE "Strike Lite C11"
#define APP_DEFAULT_WIDTH 1280
#define APP_DEFAULT_HEIGHT 720

static bool ray_key_down(void *context, int key)
{
    (void)context;
    return key >= 0 && key <= KEY_KB_MENU && IsKeyDown(key);
}

static bool ray_key_pressed(void *context, int key)
{
    (void)context;
    return key >= 0 && key <= KEY_KB_MENU && IsKeyPressed(key);
}

static bool ray_mouse_down(void *context, int button)
{
    (void)context;
    return button >= 0 && button < 8 && IsMouseButtonDown(button);
}

static bool ray_mouse_pressed(void *context, int button)
{
    (void)context;
    return button >= 0 && button < 8 && IsMouseButtonPressed(button);
}

static void ray_mouse_delta(void *context, float *x, float *y)
{
    Vector2 delta;
    (void)context;
    delta = GetMouseDelta();
    *x = delta.x;
    *y = delta.y;
}

static float ray_mouse_wheel(void *context)
{
    (void)context;
    return GetMouseWheelMove();
}

static void ray_set_cursor_captured(void *context, bool captured)
{
    (void)context;
    if (captured) DisableCursor();
    else EnableCursor();
}

static int binding_event(void)
{
    if(IsKeyPressed(KEY_ESCAPE))return KEY_ESCAPE;
    for(int key=KEY_SPACE;key<=KEY_KB_MENU;key++)
        if(IsKeyPressed(key))return key;
    for(int b=0;b<=MOUSE_BUTTON_BACK;b++)
        if(IsMouseButtonPressed(b))return STRIKE_MOUSE_BUTTON_BASE+b;
    float wheel=GetMouseWheelMove();
    return wheel>0 ? STRIKE_MOUSE_WHEEL_UP : wheel<0 ? STRIKE_MOUSE_WHEEL_DOWN : 0;
}

static Vector3 to_vector3(mv_vec3 value)
{
    Vector3 result = {value.x, value.y, value.z};
    return result;
}

static const char *phase_name(strike_match_phase phase)
{
    switch (phase) {
        case STRIKE_MATCH_FREEZE: return "BUY / FREEZE";
        case STRIKE_MATCH_LIVE: return "LIVE";
        case STRIKE_MATCH_ROUND_END: return "ROUND OVER";
        case STRIKE_MATCH_OVER: return "MATCH OVER";
        default: return "UNKNOWN";
    }
}

static void on_runtime_event(void *context, const strike_runtime_event *event)
{
    (void)context;
    if (event == NULL) return;
    if (event->type == STRIKE_RUNTIME_ROUND_STARTED)
        TraceLog(LOG_INFO, "Round %d started", (int)event->value);
    else if (event->type == STRIKE_RUNTIME_ROUND_ENDED)
        TraceLog(LOG_INFO, "Round ended: %s", event->text != NULL ? event->text : "result");
    else if (event->type == STRIKE_RUNTIME_PLAYER_DIED)
        TraceLog(LOG_INFO, "Player died");
    else if (event->type == STRIKE_RUNTIME_BOT_DIED)
        TraceLog(LOG_INFO, "Bot %d died", event->target_id);
}

/* Устойчивый порядок по слоту. После гибели союзника берём следующего. */
static const strike_enemy *follow_ally(const strike_match_runtime *r)
{
    if(r->level.map_id!=STRIKE_MAP_BOXES || strike_player_alive(&r->player))return NULL;
    for(size_t i=0;i<r->enemy_count;i++){
        const strike_enemy *e=&r->enemies[i];
        if(e->team==(int)r->match.player_team && strike_enemy_alive(e))return e;
    }
    return NULL;
}

static Camera3D make_camera(const strike_game_loop *game)
{
    const strike_player *player = &game->runtime.player;
    const strike_enemy *ally=follow_ally(&game->runtime);
    const mv_vec3 eye=ally ? strike_enemy_eye_position(ally) : strike_player_eye_position(player);
    const mv_vec3 direction=ally ? strike_enemy_forward(ally) : strike_player_aim_direction(player);
    Camera3D camera;
    memset(&camera, 0, sizeof(camera));
    camera.position = to_vector3(eye);
    camera.target = to_vector3(mv_vec3_add(eye, mv_vec3_scale(direction, 2.0f)));
    camera.up = (Vector3){0.0f, 1.0f, 0.0f};
    camera.fovy = ally ? game->settings.fov : game->current_fov;
    camera.projection = CAMERA_PERSPECTIVE;
    return camera;
}

static void draw_world(Shader surface, const strike_game_loop *game, const strike_net_state *remote,
                       const strike_net_event_list *network_events)
{
    const strike_match_runtime *runtime = &game->runtime;
    const strike_level *level = &runtime->level;
    size_t i;
    strike_draw_level(level,surface);
    if(level->map_id==STRIKE_MAP_BOXES){
        BeginShaderMode(surface);
        const strike_enemy *spectated=follow_ally(runtime);
        int near=strike_near_drop(runtime);
        for(int j=0;j<STRIKE_DROP_CAP;j++){
            const strike_drop *d=&runtime->drops[j];
            if(d->active)DrawCube(to_vector3(d->pos),.64f,.12f,.15f,j==near?WHITE:DARKGRAY);
        }
        for(i=0;i<runtime->enemy_count;i++){
            const strike_enemy *e=&runtime->enemies[i];
            if(e==spectated || !strike_enemy_alive(e))continue;
            bool ally=e->team==(int)runtime->match.player_team;
            rlPushMatrix();
            rlTranslatef(e->pos.x,e->pos.y,e->pos.z);
            rlRotatef(-e->yaw*RAD2DEG,0,1,0);
            for(int part=0;part<HIT_ZONE_COUNT;part++){
                strike_aabb box=strike_zone_box((strike_hitgroup)part,e->crouching);
                mv_vec3 size=strike_aabb_size(box);
                bool head=part==HIT_HEAD;
                Color tint=ally?(head?SKYBLUE:BLUE):(head?ORANGE:RED);
                DrawCube(to_vector3(strike_aabb_center(box)),size.x,size.y,size.z,tint);
            }
            rlPopMatrix();
        }
        EndShaderMode();
        return;
    }
    int near_item=strike_near_drop(runtime);
    for(int j=0;j<STRIKE_DROP_CAP;j++){
        const strike_drop *d=&runtime->drops[j];
        if(!d->active || mv_vec3_length(mv_vec3_sub(d->pos,runtime->player.pos))>18)continue;
        sl_ground_gun(&runtime->weapons.items[d->id],to_vector3(d->pos),d->yaw,j==near_item);
    }

    if(runtime->duel){ /* No objective markers in duels. */ }else if(level->map_id==STRIKE_MAP_RANGE){
        for(int j=0;j<5;j++){
            float z=13-7*(float)j;
            DrawCube((Vector3){0,.008f,z},26,.01f,.06f,(Color){233,185,69,255});
        }
    }else     if (runtime->match.mode == STRIKE_MODE_DEFUSAL) {
        const strike_zone zones[2] = {level->site_a, level->site_b};
        for (i = 0; i < 2; ++i) {
            DrawCylinder((Vector3){zones[i].pos.x, 0.025f, zones[i].pos.z},
                         zones[i].radius, zones[i].radius, 0.05f, 28,
                         (Color){220, 154, 52, 48});
            DrawCylinderWires((Vector3){zones[i].pos.x, 0.025f, zones[i].pos.z},
                              zones[i].radius, zones[i].radius, 0.05f, 28,
                              (Color){240, 178, 70, 210});
        }
        if (runtime->objectives.bomb_state == STRIKE_BOMB_DROPPED ||
            runtime->objectives.bomb_state == STRIKE_BOMB_PLANTED) {
            const mv_vec3 p = runtime->objectives.bomb_position;
            DrawCube((Vector3){p.x, p.y + 0.12f, p.z}, 0.28f, 0.20f, 0.22f,
                     (Color){220, 48, 42, 255});
            DrawCubeWires((Vector3){p.x, p.y + 0.12f, p.z}, 0.28f, 0.20f, 0.22f,
                          (Color){255, 220, 210, 255});
        }
    } else if (runtime->match.mode == STRIKE_MODE_PUSH) {
        const strike_zone zone = level->push_zone;
        DrawCylinder((Vector3){zone.pos.x, 0.02f, zone.pos.z}, zone.radius,
                     zone.radius, 0.04f, 32, (Color){60, 170, 210, 55});
        DrawCylinderWires((Vector3){zone.pos.x, 0.02f, zone.pos.z}, zone.radius,
                          zone.radius, 0.04f, 32, (Color){90, 210, 245, 220});
    } else if (level->has_core) {
        const strike_level_box *core = &level->boxes[level->core_index];
        const mv_vec3 center = strike_aabb_center(core->box);
        const mv_vec3 size = strike_aabb_size(core->box);
        DrawCube(to_vector3(center), size.x, size.y, size.z, (Color){75, 120, 175, 255});
        DrawCubeWires(to_vector3(center), size.x, size.y, size.z, (Color){145, 210, 255, 255});
    }

    mv_vec3 eye=strike_player_eye_position(&runtime->player);
    mv_vec3 forward=strike_player_aim_direction(&runtime->player);
    BeginShaderMode(surface);
    for (i = 0; i < runtime->enemy_count; ++i) {
        const strike_enemy *enemy = &runtime->enemies[i];
        const Color team_color = enemy->team == (int)runtime->match.player_team ?
            (Color){49, 201, 255, 255} : (Color){255, 91, 40, 255};
        if(runtime->duel && !remote)continue;
        if(!strike_enemy_alive(enemy)){
            const sl_fall *f=&game->fallen[i];
            if(f->active && mv_vec3_dot(mv_vec3_sub(f->p[SL_HIP],eye),forward)>-2)
                sl_fallen(f,enemy->team==STRIKE_TEAM_DEFEND,team_color);
            continue;
        }
        mv_vec3 delta=mv_vec3_sub(enemy->pos,eye);
        if(mv_vec3_dot(delta,forward)<-2.2f)continue;
        float step=sinf((float)game->simulation_ticks*.17f+(float)i)*fminf(1,enemy->speed_now*.35f);
        rlPushMatrix();
        rlTranslatef(enemy->pos.x,enemy->pos.y,enemy->pos.z);
        if(enemy->crouching)rlScalef(1,1.35f/1.85f,1);
        sl_operator((Vector3){0},enemy->yaw,enemy->team==STRIKE_TEAM_DEFEND,step,
                    sinf((float)game->simulation_ticks*.04f+(float)i),game->settings.quality>0 && mv_vec3_dot(delta,delta)<625,
                    enemy->hit_flash>0?WHITE:team_color);
        rlPopMatrix();
    }

    EndShaderMode();
    if (network_events != NULL) {
        for (i = 0; i < network_events->count; ++i) {
            const strike_net_event *event = &network_events->items[i];
            if (event->kind == 1u) {
                DrawLine3D((Vector3){event->from_x, event->from_y, event->from_z},
                           (Vector3){event->to_x, event->to_y, event->to_z},
                           (Color){255, 215, 125, 225});
            }
        }
    }

    for (i = 0; i < game->combat.impact_count; ++i) {
        const strike_combat_impact *impact = &game->combat.impacts[i];
        DrawSphere(to_vector3(impact->position), 0.045f, (Color){244, 202, 130, 210});
    }
}

static void range_feedback(const strike_game_loop *game,Font font)
{
    const strike_player *p=&game->runtime.player;
    const strike_weapon *w=strike_player_weapon_const(p);
    if(!w || w->def.melee || p->scoped || !game->settings.show_hints)return;
    if(game->climbing)return;
    const strike_range_feedback *f=&game->practice;
    mv_weapon_speed spec=strike_weapon_movement_speed(&w->def);
    bool steady=mv_system_is_accurate(&p->movement,&p->movement_state,&spec,p->scoped);
    float speed=mv_speed2d(p->movement_state.vel);
    const Color teal={93,225,182,255},amber={255,190,92,255};
    const Color status=steady?teal:amber;
    DrawRectangle(18,70,308,130,(Color){9,18,28,219});
    DrawRectangle(18,70,3,130,status);
    DrawTextEx(font,!p->on_ground?"В ВОЗДУХЕ":steady?"БЕЗ ШТРАФА ЗА СКОРОСТЬ":"В ДВИЖЕНИИ",
               (Vector2){33,82},16,.4f,status);
    DrawRectangle(34,110,274,5,(Color){65,79,94,255});
    float ratio=spec.max_speed>0 ? speed/spec.max_speed : 0;
    DrawRectangle(34,110,(int)(274*fminf(1,ratio)),5,status);
    DrawRectangle(34+(int)(274*p->movement.config.accuracy_threshold),106,2,13,WHITE);
    DrawTextEx(font,TextFormat("%.2f м/с    /    порог %.2f м/с",(double)strike_player_speed2d(p),
        (double)(spec.max_speed*p->movement.config.accuracy_threshold/STRIKE_PLAYER_UNITS_PER_METER)),
        (Vector2){33,124},15,.3f,RAYWHITE);
    const char *stop=f->last_stop_ms>0?TextFormat("%s   %.0f мс",
        f->last_counter?"Контрстрейф":"Отпускание",(double)f->last_stop_ms):"Разгонитесь и остановитесь";
    DrawTextEx(font,stop,(Vector2){33,148},16,.3f,RAYWHITE);
    DrawTextEx(font,!f->has_shot?"Первый выстрел не сделан":f->moving_shot?
        "Выстрел со штрафом движения":"Выстрел без штрафа движения",
        (Vector2){33,173},15,.3f,!f->has_shot?LIGHTGRAY:f->moving_shot?amber:teal);
}

typedef struct {
    bool open;
    char line[52], last[52], message[256];
} training_console;

static bool console_input(training_console *c,strike_game_loop *g)
{
    if(IsKeyPressed(KEY_GRAVE) || (c->open && IsKeyPressed(KEY_ESCAPE))){
        c->open=!c->open;
        g->pending=(strike_input_frame){0};
        g->wait_release=true;
        strike_input_set_captured(&g->input,!c->open);
        while(GetCharPressed()){}
        return true;
    }
    if(!c->open)return false;
    if(IsKeyPressed(KEY_UP))strcpy(c->line,c->last);
    size_t len=strlen(c->line);
    for(int ch=GetCharPressed();ch;ch=GetCharPressed()){
        /* Физические буквы команды в русской раскладке ЙЦУКЕН. */
        static const char keys[]="f,dult;pbqrvykjghcnea[wxio]sm'.z";
        if(ch>=0x410 && ch<=0x42f)ch+=32;
        if(ch>=0x430 && ch<=0x44f)ch=keys[ch-0x430];
        if(ch>=32 && ch<=126 && len+1<sizeof c->line){
            if(ch>='A' && ch<='Z')ch+='a'-'A';
            c->line[len++]=(char)ch;
            c->line[len]=0;
        }
    }
    if(len && (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)))
        c->line[len-1]=0;
    if(IsKeyPressed(KEY_ENTER) && *c->line){
        int old=g->settings.max_fps;
        strike_command(g,c->line,c->message,sizeof c->message);
        if(g->settings.max_fps!=old)SetTargetFPS(g->settings.max_fps);
        strcpy(c->last,c->line);
        c->line[0]=0;
    }
    return true;
}

static void console_draw(const training_console *c,const strike_game_loop *g,Font font)
{
    if(g->show_ballistics && !c->open && g->state==STRIKE_GAME_LOOP_PLAYING && !g->buy_open){
        const strike_player *p=&g->runtime.player;
        const strike_weapon *w=strike_player_weapon_const(p);
        if(!w || w->def.melee)return;
        int x=GetScreenWidth()-286;
        DrawRectangle(x,104,270,91,(Color){8,16,24,235});
        DrawText(TextFormat("%s   %.2f m/s",w->def.name,(double)strike_player_speed2d(p)),x+12,115,17,WHITE);
        DrawText(TextFormat("SPREAD %.3f   N %d",(double)strike_player_spread_degrees(p),w->spray_index),x+12,141,16,SKYBLUE);
        DrawText(TextFormat("PITCH %.2f   YAW %.2f",(double)p->punch_pitch*RAD2DEG,
                 (double)p->punch_yaw*RAD2DEG),x+12,166,16,ORANGE);
    }
    if(!c->open)return;
    const char *rows[]={
        "Тренировка    /    Enter - выполнить    /    Esc - продолжить",
        "recoil 0..2     spread 0..2     move 0..3     punch 0..1",
        "stats 0/1     skill 0.5..2     fps_max 0 или 30..1000",
        "help - значения    motion - движение    reset - сброс    Вверх - повтор",
        c->message,TextFormat("> %s_",c->line)
    };
    int width=GetScreenWidth()-44;
    DrawRectangle(22,28,width,216,(Color){9,18,28,246});
    DrawRectangle(22,28,4,216,(Color){82,222,193,255});
    for(int i=0;i<6;i++){
        float len=MeasureTextEx(font,rows[i],19,0).x;
        float size=19*fminf(1,((float)width-42)/fmaxf(1,len));
        DrawTextEx(font,rows[i],(Vector2){42,45+32*(float)i},size,0,
                   i==4?ORANGE:i==5?SKYBLUE:RAYWHITE);
    }
}

static void draw_scope(int width, int height)
{
    if (width<2 || height<2) return;
    const Vector2 center={(float)width*.5f,(float)height*.5f};
    const float radius=.92f*fminf(center.x,center.y);
    const Color ink={8,10,12,255};
    DrawRing(center,radius,hypotf(center.x,center.y)+2,0,360,128,BLACK);
    DrawRing(center,radius-3,radius,0,360,128,(Color){0,0,0,145});
    /* Ось камеры проходит между пикселями при чётном размере окна. */
    int dx=2-width%2, dy=2-height%2;
    int x=(width-dx)/2, y=(height-dy)/2, r=(int)radius;
    DrawRectangle(x,height/2-r,dx,2*r+height%2,ink);
    DrawRectangle(width/2-r,y,2*r+width%2,dy,ink);
}

static void draw_hud(const strike_game_loop *game, const strike_net *network)
{
    const strike_match_runtime *runtime = &game->runtime;
    const strike_player *player = &runtime->player;
    const strike_weapon *weapon = strike_player_weapon_const(player);
    const int width = GetScreenWidth();
    const int height = GetScreenHeight();
    const int money = runtime->player_wallet.money;
    const int attack_score = runtime->match.score_attack;
    const int defend_score = runtime->match.score_defend;
    const int timer = (int)ceilf(runtime->match.phase == STRIKE_MATCH_FREEZE ?
        runtime->match.phase_time : runtime->match.round_time);
    char line[256],buy[32],use[32],quiet[32],duck[32];
    const int *keys=game->settings.keys;

    if (player->scoped) draw_scope(width,height);
    DrawRectangle(0, 0, width, 54, (Color){7, 10, 15, 190});
    (void)snprintf(line, sizeof(line), "STRIKE LITE   %s   %d : %d   ROUND %d",
        phase_name(runtime->match.phase), attack_score, defend_score, runtime->match.round_no);
    bool boxes=runtime->level.map_id==STRIKE_MAP_BOXES;
    if(boxes){
        bool attack=runtime->match.player_team==STRIKE_TEAM_ATTACK;
        int us=strike_match_runtime_alive_count(runtime,runtime->match.player_team);
        int them=strike_match_runtime_alive_count(runtime,attack?STRIKE_TEAM_DEFEND:STRIKE_TEAM_ATTACK);
        DrawText(TextFormat("5v5   %s   %d : %d    R%d    %s    %02d:%02d",
            attack?"T":"CT",attack?attack_score:defend_score,attack?defend_score:attack_score,
            runtime->match.round_no,phase_name(runtime->match.phase),timer/60,timer%60),20,16,19,WHITE);
        DrawRectangle(width/2-61,56,122,36,(Color){20,24,30,225});
        DrawText(TextFormat("%d",us),width/2-41,64,21,SKYBLUE);
        DrawText("vs",width/2-10,65,18,WHITE);
        DrawText(TextFormat("%d",them),width/2+27,64,21,ORANGE);
        if(game->rating.active)
            DrawText(TextFormat("ELO %d   /   BOTS %d",game->rating.points,game->rating.opponent),20,92,16,ORANGE);
        if(runtime->match.phase==STRIKE_MATCH_FREEZE)
            DrawText(TextFormat("[%s] LOADOUT   /   64 TICK",strike_input_key_name(keys[STRIKE_ACT_BUY],buy,sizeof buy)),20,67,16,DARKGRAY);
        if(runtime->match.phase==STRIKE_MATCH_LIVE && game->settings.show_hints && player->hp>0 && weapon && !weapon->def.melee){
            mv_weapon_speed speed=strike_weapon_movement_speed(&weapon->def);
            bool stable=mv_system_is_accurate(&player->movement,&player->movement_state,&speed,player->scoped);
            DrawRectangle(18,height-109,310,31,(Color){7,10,15,200});
            DrawText(TextFormat("%.2f m/s    %s",(double)strike_player_speed2d(player),
                !player->on_ground?"AIR":stable?"STEADY":"MOVING"),30,height-103,17,stable?LIME:ORANGE);
        }
        if(runtime->match.phase==STRIKE_MATCH_ROUND_END)
            DrawText(runtime->match.round_winner==(int)runtime->match.player_team?"ROUND WON":"ROUND LOST",width/2-74,104,22,WHITE);
    }else if(runtime->level.map_id==STRIKE_MAP_RANGE){
        DrawText(TextFormat("RANGE    %s   LOADOUT      SHOTS  %lu      HITS  %lu      HS  %lu     %.0f%%",
            strike_input_key_name(keys[STRIKE_ACT_BUY],buy,sizeof buy),
            game->combat.shots_fired,game->combat.hits,game->combat.headshots,
            game->combat.shots_fired?100.*(double)game->combat.hits/(double)game->combat.shots_fired:0.),22,16,19,RAYWHITE);
    }else{
        DrawText(line, 22, 16, 20, RAYWHITE);
        (void)snprintf(line, sizeof(line), "%02d:%02d", timer / 60, timer % 60);
        DrawText(line, width / 2 - 32, 68, 24, (Color){245, 220, 165, 255});
    }

    int kill_y=height-(boxes && strike_player_alive(player)?142:109);
    DrawRectangle(18,kill_y,310,31,(Color){7,10,15,222});
    DrawRectangle(18,kill_y,4,31,(Color){244,183,68,255});
    DrawText(TextFormat("KILLS   ROUND %d    MATCH %d",runtime->round_kills,runtime->kills),
             30,kill_y+7,17,RAYWHITE);
    if(boxes && !strike_player_alive(player)){
        const strike_enemy *ally=follow_ally(runtime);
        DrawRectangle(width/2-170,height-64,340,44,(Color){7,10,15,222});
        DrawText(ally ? TextFormat("SPECTATING    ALLY %d    HP %d",ally->id,(int)ceilf(ally->hp)) :
            "TEAM ELIMINATED",width/2-149,height-51,18,SKYBLUE);
        return;
    }
    DrawRectangle(18, height - 76, 310, 58, (Color){7, 10, 15, 200});
    (void)snprintf(line, sizeof(line), "HP %3d   ARMOR %3d%s", (int)fmaxf(player->hp, 0.0f), (int)player->armor,player->helmet && player->armor>0?" +H":"");
    DrawText(line, 30, height - 66, 20, (Color){230, 240, 235, 255});
    (void)snprintf(line, sizeof(line), "$%d", money);
    if(boxes && !runtime->box_economy)snprintf(line,sizeof line,"HITS %lu / %lu",game->combat.hits,game->combat.shots_fired);
    DrawText(line, 30, height - 39, 18, (Color){235, 194, 100, 255});

    if (weapon != NULL) {
        if(boxes)DrawRectangle(width-274,height-82,256,66,(Color){7,10,15,200});
        (void)snprintf(line, sizeof(line), "%s", weapon->def.name);
        DrawText(line, width - 260, height - 74, 20, RAYWHITE);
        if (weapon->def.melee) (void)snprintf(line, sizeof(line), "MELEE");
        else (void)snprintf(line, sizeof(line), "%d / %d", weapon->mag, weapon->reserve);
        DrawText(line, width - 260, height - 44, 22, (Color){240, 220, 170, 255});
    }

    if (!player->scoped && weapon && weapon->def.zoom_fov<=0) {
        sl_reticle(&game->settings,width/2,height/2,strike_player_spread_degrees(player));
    }

    if (!boxes && game->settings.show_hints && runtime->match.phase == STRIKE_MATCH_FREEZE && player->hp > 0.0f)
        DrawText(TextFormat("%s: BUY   %s: USE / PLANT / DEFUSE   %s: WALK   %s: CROUCH   ESC: PAUSE",
            strike_input_key_name(keys[STRIKE_ACT_BUY],buy,sizeof buy),
            strike_input_key_name(keys[STRIKE_ACT_USE],use,sizeof use),
            strike_input_key_name(keys[STRIKE_ACT_QUIET],quiet,sizeof quiet),
            strike_input_key_name(keys[STRIKE_ACT_CROUCH],duck,sizeof duck)),
                 22, 102, 16, (Color){226, 230, 220, 240});
    if (!strike_player_alive(player))
        DrawText("YOU ARE DOWN — WAIT FOR THE ROUND TO END", width / 2 - 220, height / 2 + 45,
                 20, (Color){255, 165, 130, 255});
    if (network != NULL && strike_net_active(network)) {
        const strike_net_state *peer=strike_net_remote_state(network);
        if(strike_net_connected(network) && peer && peer->map_id!=runtime->level.map_id)
            DrawText("MAP MISMATCH",width/2-90,108,20,ORANGE);
        if (strike_net_connected(network))
            DrawText(TextFormat("1v1  PING %d ms", strike_net_ping_ms(network)),
                     width - 220, 16, 16, (Color){135, 225, 175, 255});
        else
            DrawText(strike_net_timed_out(network) ? "1v1  DISCONNECTED" : "1v1  CONNECTING...",
                     width - 220, 16, 16, (Color){235, 190, 115, 255});
    }
}

int main(int argc, char **argv)
{
    strike_game_loop game;
    strike_settings settings;
    strike_weapon_catalog weapons;
    strike_input_backend input_backend;
    strike_raylib_audio audio;
    strike_net network = {0};
    strike_net_event_list network_events;
    bool network_enabled = false;
    sl_ui ui;
    bool running = true;


#if defined(__linux__)
    if (!getenv("DISPLAY") && !getenv("WAYLAND_DISPLAY")) {
        TraceLog(LOG_WARNING,"No desktop display available. Run Strike Lite in a desktop session.");
        return 1;
    }
#endif
    if(!sl_profile_init()){
        fprintf(stderr,"Не удалось открыть профиль Strike Lite. Проверьте права на каталог конфигурации.\n");
        return 1;
    }
    strike_settings_default(&settings);
    (void)strike_settings_load(&settings, sl_profile_path(SL_SETTINGS));
    strike_weapon_catalog_default(&weapons);
    memset(&network_events, 0, sizeof(network_events));
    if (argc >= 2 && (strcmp(argv[1], "--host") == 0 || strcmp(argv[1], "--join") == 0)) {
        char net_error[256] = "";
        if (strike_net_init(&network)) {
            if (strcmp(argv[1], "--host") == 0) {
                unsigned long parsed_port = 27015ul;
                if (argc >= 3) {
                    char *end = NULL;
                    parsed_port = strtoul(argv[2], &end, 10);
                    if (end == argv[2] || *end != '\0' || parsed_port > 65535ul)
                        parsed_port = 0ul;
                }
                network_enabled = parsed_port > 0ul &&
                    strike_net_host(&network, (uint16_t)parsed_port, net_error, sizeof(net_error));
            } else if (argc >= 3) {
                network_enabled = strike_net_join(&network, argv[2], net_error, sizeof(net_error));
            } else {
                (void)snprintf(net_error, sizeof(net_error), "Usage: strike_lite --join host:port");
            }
            if (!network_enabled)
                TraceLog(LOG_WARNING, "1v1 networking disabled: %s", net_error[0] != '\0' ? net_error : "invalid arguments");
        }
    }
    (void)strike_weapon_catalog_load(&weapons, "assets/weapons/default_weapons.cfg");
    sl_expand(&weapons);
    strike_weapon_profiles(&weapons,"assets/weapons/gunplay.cfg");
    memset(&input_backend, 0, sizeof(input_backend));
    input_backend.key_down = ray_key_down;
    input_backend.key_pressed = ray_key_pressed;
    input_backend.mouse_down = ray_mouse_down;
    input_backend.mouse_pressed = ray_mouse_pressed;
    input_backend.mouse_delta = ray_mouse_delta;
    input_backend.mouse_wheel = ray_mouse_wheel;
    input_backend.set_cursor_captured = ray_set_cursor_captured;


    SetConfigFlags((settings.msaa?FLAG_MSAA_4X_HINT:0) | (settings.vsync ? FLAG_VSYNC_HINT : 0));
    InitWindow(settings.res_w > 0 ? settings.res_w : APP_DEFAULT_WIDTH,
               settings.res_h > 0 ? settings.res_h : APP_DEFAULT_HEIGHT, APP_TITLE);
    if (!IsWindowReady()) return 1;
    SetTargetFPS(settings.max_fps);
    SetExitKey(KEY_NULL);
    memset(&audio, 0, sizeof(audio));
    if (!strike_raylib_audio_init(&audio, settings.volume))
        TraceLog(LOG_WARNING, "Audio device unavailable; continuing without sound");

    int saved_map=settings.map, saved_side=settings.side;
    if(network_enabled){
        settings.map=STRIKE_MAP_FOUNDRY;
        settings.side=strike_net_is_host(&network)?0:1;
    }
    if (argc>1 && strcmp(argv[1],"--foundry")==0) {
        settings.map=STRIKE_MAP_FOUNDRY;
        if (argc>2 && strcmp(argv[2],"ct")==0) settings.side=1;
        if (argc>2 && strcmp(argv[2],"t")==0) settings.side=0;
    }
    if (!strike_game_loop_init(&game, &settings, &weapons, NULL, &input_backend,
                               UINT64_C(0x51A7E11E), on_runtime_event, NULL)) {
        TraceLog(LOG_ERROR, "Could not initialize the C11 game runtime");
        strike_raylib_audio_destroy(&audio);
        CloseWindow();
        return 1;
    }
    strike_game_loop_set_audio_callback(&game, strike_raylib_audio_play, &audio);
    TraceLog(LOG_INFO, "Offline: ./strike_lite | Host: ./strike_lite --host [port] | Join: ./strike_lite --join host:port");
    sl_ui_init(&ui,&game);
    ui.network=network_enabled;
    strike_rating_load(&game.rating,sl_profile_path(SL_RATING));
    game.rating.active=argc>1 && !strcmp(argv[1],"--ranked");
    if(game.rating.active && game.rating.invalid)
        TraceLog(LOG_ERROR,"Cannot read rating.cfg");
    bool start_boxes=game.rating.active || (argc>1 && strcmp(argv[1],"--boxes")==0);
    if(start_boxes){
        game.runtime.settings.map=STRIKE_MAP_BOXES;
        for(int i=2;i<argc;i++){
            if(!strcmp(argv[i],"--economy"))game.runtime.box_economy=true;
            if(!strcmp(argv[i],"--compact"))game.runtime.compact=true;
        }
    }
    bool direct=start_boxes || network_enabled || (argc>1 && strcmp(argv[1],"--foundry")==0);
    if (direct && !strike_game_loop_start_match(&game)) {
        TraceLog(LOG_ERROR, "Could not start the match");
        strike_game_loop_destroy(&game);
        strike_raylib_audio_destroy(&audio);
        CloseWindow();
        return 1;
    }

    if(network_enabled)sl_duel_begin(&game,strike_net_is_host(&network));
    Shader block_surface=strike_box_shader(false),block_hand=strike_box_shader(true);
    Shader full_surface=strike_surface_shader(false), fast_surface=strike_fast_surface(), hand=strike_surface_shader(true);
    float clock_time=0, phase=0, stride=0;
    float turn=0,tilt=0,land=0,previous_y=0;
    training_console console={0};
    sl_meter meter;
    sl_meter_open(&meter,getenv("SL_FRAME_CSV"));
    while (running && !WindowShouldClose() && !game.quit_requested) {
        double frame_start = GetTime();
        const float dt = GetFrameTime();
        const unsigned long shots_before_update = game.combat.shots_fired;
        strike_net_state local_network_state;
        const strike_net_state *remote_network_state = NULL;
        ui.message_time-=dt;
        bool consumed=false;
        if(!network_enabled && !game.rating.active && !ui.page && !game.buy_open &&
           game.state==STRIKE_GAME_LOOP_PLAYING && console_input(&console,&game)){
            consumed=true;
        }else if(ui.page==3){
            if(IsKeyPressed(KEY_ESCAPE) || (ui.listen>=0 && ui.conflict<0)){
                sl_bind_event(&ui,binding_event());
                consumed=true;
            }
        }else if(ui.page && IsKeyPressed(KEY_ESCAPE))ui.page=0;
        else if(game.state!=STRIKE_GAME_LOOP_MENU && !ui.page)strike_game_loop_update(&game, dt);
        if(game.state==STRIKE_GAME_LOOP_MATCH_OVER){
            strike_input_set_captured(&game.input,false);
            if(game.rating.active && !game.rating.settled){
                const strike_match_session *m=&game.runtime.match;
                float score=m->match_winner<0?.5f:m->match_winner==(int)m->player_team?1.f:0.f;
                if(!strike_rating_finish(&game.rating,sl_profile_path(SL_RATING),score))
                    TraceLog(LOG_ERROR,"Cannot save rating.cfg");
            }
        }
        if (network_enabled) {
            const strike_player *local_player = &game.runtime.player;
            const strike_match_session *match = &game.runtime.match;
            strike_net_state_default(&local_network_state);
            local_network_state.x = local_player->pos.x;
            local_network_state.y = local_player->pos.y;
            local_network_state.z = local_player->pos.z;
            local_network_state.yaw = local_player->yaw;
            local_network_state.pitch = local_player->pitch;
            local_network_state.hp = local_player->hp;
            local_network_state.armor = game.runtime.enemies[0].hp;
            local_network_state.flags = (uint8_t)(16u | (strike_player_alive(local_player) ? 1u : 0u) |
                (local_player->crouching ? 4u : 0u) | (local_player->scoped ? 8u : 0u));
            local_network_state.weapon_idx = (uint8_t)(local_player->current < 0 ? 0 : local_player->current);
            local_network_state.round_no = (uint8_t)(match->round_no < 0 ? 0 : match->round_no);
            local_network_state.phase = (uint8_t)match->phase;
            local_network_state.phase_t = match->phase_time;
            local_network_state.round_time = match->round_time;
            local_network_state.score_attack = (uint8_t)(match->score_attack < 0 ? 0 : match->score_attack);
            local_network_state.score_defend = (uint8_t)(match->score_defend < 0 ? 0 : match->score_defend);
            local_network_state.round_winner = (uint8_t)(match->round_winner < 0 ? 255 : match->round_winner);
            local_network_state.match_winner = (uint8_t)(match->match_winner < 0 ? 255 : match->match_winner);
            local_network_state.rounds_to_win = (uint8_t)(match->rounds_to_win < 1 ? 1 : match->rounds_to_win);
            local_network_state.connected = 1u;
            local_network_state.round_generation = (uint32_t)(match->round_no < 0 ? 0 : match->round_no);
            local_network_state.map_id = (uint8_t)settings.map;
            local_network_state.reward_percent = (uint8_t)(game.runtime.rules.reward_mul * 100.0f);
            local_network_state.start_money_100 = (uint8_t)(game.runtime.rules.start_money / 100);
            strike_net_poll(&network, dt, &local_network_state, &network_events);
            if (game.combat.shots_fired > shots_before_update && game.combat.tracer_count > 0u) {
                const strike_combat_tracer *tracer =
                    &game.combat.tracers[game.combat.tracer_count - 1u];
                strike_net_event event;
                memset(&event, 0, sizeof(event));
                event.kind = 1u;
                event.flags = (uint8_t)((tracer->headshot ? 1u : 0u) |
                                        (tracer->wallbang ? 2u : 0u));
                event.weapon_idx = local_network_state.weapon_idx;
                mv_vec3 eye=strike_player_eye_position(local_player);
                event.from_x = eye.x; event.from_y = eye.y; event.from_z = eye.z;
                event.sound=(uint8_t)match->round_no;
                event.to_x = tracer->to.x; event.to_y = tracer->to.y; event.to_z = tracer->to.z;
                strike_net_send_event(&network, &event);
            }
            if (strike_net_connected(&network) && !strike_net_timed_out(&network)){
                remote_network_state = strike_net_remote_state(&network);
                sl_duel_step(&game,strike_net_is_host(&network),remote_network_state,&network_events,fminf(dt,.05f));
            }
        }

        if (!consumed && ui.page!=3 && IsKeyPressed(KEY_F3)) game.settings.show_fps=!game.settings.show_fps;
        if (!ui.page && game.state==STRIKE_GAME_LOOP_PAUSED && IsKeyPressed(KEY_Q)) running=false;
        if (!ui.page && game.state==STRIKE_GAME_LOOP_MATCH_OVER && IsKeyPressed(KEY_R))
            running=strike_game_loop_start_match(&game);
        if(game.state==STRIKE_GAME_LOOP_MENU && game.runtime.level.map_id!=(strike_map_id)game.settings.map)
            if(!strike_match_runtime_load_map(&game.runtime,game.settings.map))break;
        double render = GetTime();
        BeginDrawing();
        bool boxes=game.runtime.level.map_id==STRIKE_MAP_BOXES;
        bool lite=boxes || game.settings.quality==0;
        Shader surface=boxes ? block_surface : lite ? fast_surface : full_surface;
        ClearBackground(boxes ? (Color){222,224,226,255} : lite ? (Color){132,198,246,255} : (Color){213,237,253,255});
        float pitch=game.state==STRIKE_GAME_LOOP_MENU ? 0 : strike_player_view_pitch(&game.runtime.player);
        float sky=fmaxf(.14f,fminf(1.45f,.54f+.82f*pitch));
        if(!lite)DrawRectangleGradientV(0,0,GetScreenWidth(),(int)(sky*(float)GetScreenHeight()),
                               (Color){60,149,226,255},(Color){213,237,253,255});
        if(game.state==STRIKE_GAME_LOOP_MENU){
            Camera3D cam={{0,1.33f,27},{0,1.08f,23},{0,1,0},39,CAMERA_PERSPECTIVE};
            BeginMode3D(cam);
            strike_draw_level(&game.runtime.level,surface);
            BeginShaderMode(surface);
            sl_operator((Vector3){.71f,.03f,23.65f},3.60f+.1f*sinf((float)GetTime()),game.settings.side==1,
                .4f,sinf((float)GetTime()*2),true,game.settings.side?SKYBLUE:ORANGE);
            EndShaderMode();
            EndMode3D();
        }else{
        Camera3D camera=make_camera(&game);
        BeginMode3D(camera);
        draw_world(surface,&game,remote_network_state,network_enabled?&network_events:NULL);
        const strike_player *player=&game.runtime.player;
        const strike_weapon *active=strike_player_weapon_const(player);
        if(!console.open && game.state==STRIKE_GAME_LOOP_PLAYING && !game.buy_open){
            float speed=hypotf(player->vel.x,player->vel.z);
            float step=fminf(dt,.05f);
            clock_time+=step;
            phase+=speed*step*2.35f;
            stride+=(fminf(speed/5,1)-stride)*step*13;
        }
        bool visible=active && strike_player_alive(player) && !player->scoped && GetScreenHeight()>0;
        bool ct=game.runtime.match.player_team==STRIKE_TEAM_DEFEND;
        strike_pose pose={0};
        if(visible){
            pose=strike_pose_sample(active,ct,clock_time,phase,stride,
                                                fminf(8,fmaxf(-8,player->vel.y)));
            if(!console.open && game.state==STRIKE_GAME_LOOP_PLAYING && !game.buy_open){
                const strike_input_frame *f=strike_game_loop_input(&game);
                float blend=1-expf(-dt*12);
                turn+=(fminf(4,fmaxf(-4,f->look_x*.09f))-turn)*blend;
                tilt+=(fminf(3,fmaxf(-3,f->look_y*.09f))-tilt)*blend;
                if(previous_y<-2 && player->on_ground)land=fminf(3,-previous_y*.45f);
                previous_y=player->vel.y;
                land*=expf(-dt*9);
            }
            pose.yaw+=turn;pose.roll+=turn;pose.pitch+=tilt;pose.y-=land;
            Vector3 start;
            if(game.combat.tracer_count && active->since_shot<.061f &&
               active->since_equip>=active->since_shot && sl_muzzle_world(active,pose,camera,&start)){
                const strike_combat_tracer *shot=&game.combat.tracers[game.combat.tracer_count-1];
                Color color=shot->headshot?GOLD:shot->hit?ORANGE:(Color){255,231,173,255};
                DrawLine3D(start,to_vector3(shot->to),Fade(color,fminf(1,shot->life*30)));
            }
        }
        EndMode3D();
        if(visible){
            sl_style_view(ui.bag.item[player->current],ui.bag.gloves,false);
            if(boxes)sl_box_weapon(block_hand,active,pose,(float)GetScreenWidth()/(float)GetScreenHeight());
            else strike_viewmodel(hand,active,pose,ct,(float)GetScreenWidth()/(float)GetScreenHeight());
        }
        draw_hud(&game, network_enabled ? &network : NULL);
        if(game.state==STRIKE_GAME_LOOP_PLAYING && !game.buy_open && strike_player_alive(player) &&
           (game.runtime.match.phase==STRIKE_MATCH_LIVE || game.runtime.match.phase==STRIKE_MATCH_FREEZE)){
            if(game.runtime.level.map_id==STRIKE_MAP_RANGE)range_feedback(&game,ui.font);
            int at=strike_near_drop(&game.runtime);
            if(at>=0){
                const strike_drop *d=&game.runtime.drops[at];
                const strike_weapon_def *def=&game.runtime.weapons.items[d->id];
                char key[32];
                const char *action="Подобрать";
                for(size_t j=0;j<player->weapon_count;j++)
                    if(player->owned[j] && player->weapons[j].def.slot==def->slot)action="Заменить на";
                const char *name=strike_input_key_name(game.settings.keys[STRIKE_ACT_PICKUP],key,sizeof key);
                const char *msg=TextFormat("[%s]  %s  %s     %d / %d",name,action,def->name,d->mag,d->reserve);
                int w=(int)MeasureTextEx(ui.font,msg,18,0.5f).x+36;
                int x=(GetScreenWidth()-w)/2,y=GetScreenHeight()/2+64;
                DrawRectangle(x,y,w,40,(Color){8,16,24,226});
                DrawRectangle(x,y,4,40,(Color){244,183,68,255});
                DrawTextEx(ui.font,msg,(Vector2){(float)x+18,(float)y+10},18,0.5f,RAYWHITE);
            }
        }
        }
        sl_meter_draw(&meter,&game,ui.page,GetScreenWidth(),render);
        sl_ui_draw(&ui,&game,hand,GetScreenWidth(),GetScreenHeight(),GetMousePosition(),
                   !consumed && IsMouseButtonPressed(MOUSE_BUTTON_LEFT),!consumed && IsMouseButtonDown(MOUSE_BUTTON_LEFT),(float)GetTime());
        console_draw(&console,&game,ui.font);
        double present = GetTime();
        EndDrawing();
        sl_meter_finish(&meter,frame_start,render,present,GetTime());
    }

    strike_input_set_captured(&game.input, false);
    sl_meter_close(&meter);
    UnloadShader(block_surface);
    UnloadShader(block_hand);
    UnloadShader(full_surface);
    UnloadShader(fast_surface);
    UnloadShader(hand);
    UnloadFont(ui.font);
    if(direct){game.settings.map=saved_map;game.settings.side=saved_side;}
    if(!strike_settings_save(&game.settings, sl_profile_path(SL_SETTINGS)))
        fprintf(stderr,"Не удалось сохранить %s\n",sl_profile_path(SL_SETTINGS));
    strike_game_loop_destroy(&game);
    strike_raylib_audio_destroy(&audio);
    if (network_enabled) strike_net_close(&network);
    strike_net_destroy(&network);
    CloseWindow();
    return 0;
}
