#include "Game/console.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool reply(char *out,size_t cap,const char *msg)
{
    snprintf(out,cap,"%s",msg);
    return false;
}

bool strike_command(strike_game_loop *g,const char *line,char *out,size_t cap)
{
    if(!out || !cap)return false;
    *out=0;
    if(!g || !line || g->rating.active || g->runtime.duel || g->state!=STRIKE_GAME_LOOP_PLAYING)
        return reply(out,cap,"Доступно только в локальной игре");
    char key[32],arg[32],extra;
    int n=sscanf(line,"%31s %31s %c",key,arg,&extra);
    if(n<1 || n>2)return reply(out,cap,"Формат команды — имя и одно значение");
    strike_player *p=&g->runtime.player;
    if(n==1){
        if(!strcmp(key,"velocity"))
            snprintf(out,cap,"XZ %.3f m/s    Y %.3f m/s",strike_player_speed2d(p),p->vel.y);
        else if(!strcmp(key,"acceleration"))
            snprintf(out,cap,"XZ %.3f m/s^2",p->acceleration);
        else if(!strcmp(key,"ground_state"))
            snprintf(out,cap,"%s",p->on_ground?"ground":"air");
        else if(!strcmp(key,"jump_height"))
            snprintf(out,cap,"%.3f m",p->jump_height);
        else if(!strcmp(key,"accuracy"))
            snprintf(out,cap,"%.3f deg",strike_player_spread_degrees(p));
        else if(!strcmp(key,"counter_strafe_time")){
            if(g->practice.last_counter_ms>0)snprintf(out,cap,"%.3f ms",g->practice.last_counter_ms);
            else snprintf(out,cap,"Сначала выполните контрстрейф");
        }else if(!strcmp(key,"landing_penalty")){
            const strike_weapon *w=strike_player_weapon_const(p);
            snprintf(out,cap,"%.3f deg",w && !w->def.melee?p->landing*w->def.landing_spread:0);
        }else if(!strcmp(key,"simulation_tick"))
            snprintf(out,cap,"%lu   %.2f Hz",g->simulation_ticks,1.0/strike_player_tick_dt(p));
        else if(!strcmp(key,"motion"))
            snprintf(out,cap,"velocity acceleration ground_state jump_height accuracy counter_strafe_time landing_penalty simulation_tick");
        if(*out)return true;
    }
    if(n==1 && !strcmp(key,"reset")){
        p->base_scale=p->move_scale=p->recoil_scale=1;
        p->hurt_scale=.15f;
        snprintf(out,cap,"Параметры стрельбы восстановлены");
        return true;
    }
    if(n==1 && (!strcmp(key,"help") || !strcmp(key,"status"))){
        snprintf(out,cap,"recoil %.2f   spread %.2f   move %.2f   punch %.2f   fps_max %d",
                 p->recoil_scale,p->base_scale,p->move_scale,p->hurt_scale,g->settings.max_fps);
        return true;
    }
    float value=0;
    if(n==2){
        char *end;
        for(char *s=arg;*s;s++)if(*s==',')*s='.';
        value=strtof(arg,&end);
        if(*end || !isfinite(value))return reply(out,cap,"Ожидается число");
    }
    struct option {const char *name;float *target;float min,max;};
    const struct option options[]={
        {"recoil",&p->recoil_scale,0,2},{"move",&p->move_scale,0,3},
        {"spread",&p->base_scale,0,2},{"punch",&p->hurt_scale,0,1}
    };
    for(size_t i=0;i<sizeof options/sizeof *options;i++){
        const struct option *o=&options[i];
        if(strcmp(key,o->name))continue;
        if(n==2 && (value<o->min || value>o->max))
            return reply(out,cap,"Значение вне диапазона");
        if(n==2)*o->target=value;
        snprintf(out,cap,"%s = %.3f   [%.0f .. %.0f]",key,*o->target,o->min,o->max);
        return true;
    }
    if(!strcmp(key,"fps_max")){
        if(n==2 && value!=0 && (value<30 || value>1000 || value!=floorf(value)))
            return reply(out,cap,"Допустимо 0 или целое число от 30 до 1000");
        if(n==2)g->settings.max_fps=(int)value;
        snprintf(out,cap,"fps_max = %d",g->settings.max_fps);
        return true;
    }
    if(!strcmp(key,"stats")){
        if(n==2 && value!=0 && value!=1)return reply(out,cap,"stats 0 / 1");
        if(n==2)g->show_ballistics=value!=0;
        snprintf(out,cap,"stats = %d",g->show_ballistics);
        return true;
    }
    if(!strcmp(key,"skill")){
        if(!g->runtime.enemy_count || g->runtime.level.map_id==STRIKE_MAP_RANGE)
            return reply(out,cap,"В тире нет боевых ботов");
        if(n==2 && (value<.5f || value>2))return reply(out,cap,"skill 0.5 .. 2");
        if(n==2)for(size_t i=0;i<g->runtime.enemy_count;i++)
            strike_enemy_set_skill(&g->runtime.enemies[i],value);
        snprintf(out,cap,"skill = %.2f",g->runtime.enemies[0].skill);
        return true;
    }
    return reply(out,cap,"Неизвестная команда. Введите help");
}
