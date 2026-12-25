#include "interface.h"
#include "Engine/profile.h"
#include "rlgl.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static const Color ink={12,20,30,248},field={34,47,63,246},light={232,240,246,255},
                   accent={244,183,68,255},muted={169,190,204,255};
typedef struct {sl_ui *ui; Vector2 m; bool click,held;} canvas;
static void label(canvas *c,int x,int y,int size,Color color,const char *s)
{
    DrawTextEx(c->ui->font,s,(Vector2){(float)x,(float)y},(float)size,.45f,color);
}
static bool over(canvas *c,int x,int y,int w,int h)
{
    return c->m.x>=(float)x && c->m.y>=(float)y && c->m.x<(float)(x+w) && c->m.y<(float)(y+h);
}
static bool button(canvas *c,int x,int y,int w,int h,const char *text,bool active)
{
    bool hot=over(c,x,y,w,h);
    DrawRectangle(x,y,w,h,active?accent:hot?(Color){59,84,103,255}:field);
    if(hot) DrawRectangle(x,y,4,h,accent);
    int size=21;
    while(size>12 && MeasureTextEx(c->ui->font,text,(float)size,.45f).x>(float)(w-22))size--;
    label(c,x+12,y+(h-size)/2,size,active?ink:light,text);
    if(hot && c->click){c->click=false;return true;}
    return false;
}
static float slider(canvas *c,int x,int y,const char *name,float val,float lo,float hi,float step)
{
    label(c,x,y,20,light,name);
    if(c->held && over(c,x-7,y+24,452,31))
        val=lo+roundf(fminf(1,fmaxf(0,(c->m.x-(float)x)/438))*(hi-lo)/step)*step;
    int pos=(int)(438*(val-lo)/(hi-lo));
    DrawRectangle(x,y+36,438,5,field);
    DrawRectangle(x,y+36,pos,5,accent);
    DrawCircle(x+pos,y+38,8,light);
    label(c,x+371,y,19,accent,TextFormat(step<1?"%.2f":"%.0f",(double)val));
    return val;
}
void sl_reticle(const strike_settings *s,int x,int y,float spread)
{
    const Color colors[]={GREEN,SKYBLUE,WHITE,YELLOW,RED,MAGENTA};
    Color paint=colors[s->cross_color];
    paint.a=(unsigned char)s->cross_alpha;
    int t=s->cross_thick,g=s->cross_gap+(s->cross_dynamic?(int)fminf(24,spread*3):0);
    int l=s->cross_size;
    for(int o=s->cross_outline?1:0;o>=0;o--){
        Color col=o?BLACK:paint;
        if(l){
            DrawRectangle(x+g-o,y-t/2-o,l+2*o,t+2*o,col);
            DrawRectangle(x-g-l-o,y-t/2-o,l+2*o,t+2*o,col);
            DrawRectangle(x-t/2-o,y+g-o,t+2*o,l+2*o,col);
            if(!s->cross_t)DrawRectangle(x-t/2-o,y-g-l-o,t+2*o,l+2*o,col);
        }
        if(s->cross_dot)DrawRectangle(x-t/2-o,y-t/2-o,t+2*o,t+2*o,col);
    }
}
void sl_ui_init(sl_ui *ui,strike_game_loop *game)
{
    *ui=(sl_ui){0};
    int glyph[165],n=0;
    for(int i=32;i<127;i++)glyph[n++]=i;
    for(int i=1040;i<=1103;i++)glyph[n++]=i;
    glyph[n++]=1025;glyph[n++]=1105;
    ui->font=LoadFontEx("assets/fonts/DejaVuSans-Bold.ttf",48,glyph,n);
    SetTextureFilter(ui->font.texture,TEXTURE_FILTER_BILINEAR);
    sl_inventory_load(&ui->bag,&game->runtime.weapons,sl_profile_path(SL_INVENTORY));
    game->runtime.preferred_knife=ui->bag.knife+1;
    if(game->settings.map<0 || game->settings.map>=STRIKE_MAP_RANGE)game->settings.map=0;
}
static void notice(sl_ui *ui,const char *s)
{
    snprintf(ui->message,sizeof ui->message,"%s",s);
    ui->message_time=1.6f;
}
static void launch(canvas *c,strike_game_loop *g,int mode)
{
    g->runtime.settings=g->settings;
    bool range=mode==STRIKE_MAP_RANGE;
    if(range || mode==STRIKE_MAP_BOXES)g->runtime.settings.map=mode;
    g->buy_open=false;
    g->jump_latch=false;
    g->fixed_accumulator=0;
    if(!strike_game_loop_start_match(g)){g->quit_requested=true;return;}
    if(range)strike_game_loop_set_buy_open(g,true);
    c->ui->page=0;
    c->ui->message_time=0;
}
static const char *const action_ru[STRIKE_ACTION_COUNT]={
    "Вперёд","Назад","Влево","Вправо","Прыжок","Присесть","Тихий шаг","Перезарядка",
    "Использовать","Магазин","Осмотр","Стрельба","Прицеливание","Следующее оружие",
    "Основное оружие","Пистолет","Нож","Выбросить оружие","Подобрать оружие"
};

static const char *sl_button_name(int code,char buf[32])
{
    switch(code){
        case STRIKE_MOUSE_BUTTON_BASE:return "ЛКМ";
        case STRIKE_MOUSE_BUTTON_BASE+1:return "ПКМ";
        case STRIKE_MOUSE_BUTTON_BASE+2:return "СКМ";
        case STRIKE_MOUSE_WHEEL_UP:return "Колесо вверх";
        case STRIKE_MOUSE_WHEEL_DOWN:return "Колесо вниз";
        case KEY_SPACE:return "Пробел";
        default:return strike_input_key_name(code,buf,32);
    }
}

static void bind_begin(sl_ui *u,const strike_settings *s)
{
    memcpy(u->draft,s->keys,sizeof u->draft);
    u->cycle=s->wheel_cycle;
    u->page=3;
    u->listen=u->conflict=-1;
    u->message_time=0;
}

static bool allowed(int action,int code)
{
    /* ЛКМ в магазине всегда должна выбирать товар. */
    return code!=KEY_F3 && code!=KEY_ESCAPE && code!=KEY_GRAVE &&
        !(action==STRIKE_ACT_BUY && code==STRIKE_MOUSE_BUTTON_BASE);
}

void sl_bind_event(sl_ui *u,int code)
{
    int a=u->listen;
    if(u->page!=3)return;
    if(code==KEY_ESCAPE){
        if(a<0)u->page=1;
        u->listen=u->conflict=-1;
        u->message_time=0;
        return;
    }
    if(a<0 || u->conflict>=0 || !code)return;
    if(!allowed(a,code)){notice(u,"Эта клавиша зарезервирована");return;}
    for(int i=0;i<STRIKE_ACTION_COUNT;i++){
        if(i==a || u->draft[i]!=code)continue;
        if(!allowed(i,u->draft[a])){notice(u,"Сначала смените ЛКМ");return;}
        u->message_time=0;
        u->conflict=i;
        return;
    }
    u->draft[a]=code;
    u->listen=-1;
    u->message_time=0;
}

static void bindings(canvas *c,strike_game_loop *g)
{
    sl_ui *u=c->ui;
    static const int order[]={
        STRIKE_ACT_FORWARD,STRIKE_ACT_BACK,STRIKE_ACT_LEFT,STRIKE_ACT_RIGHT,
        STRIKE_ACT_JUMP,STRIKE_ACT_CROUCH,STRIKE_ACT_QUIET,STRIKE_ACT_USE,STRIKE_ACT_BUY,STRIKE_ACT_PICKUP,
        STRIKE_ACT_FIRE,STRIKE_ACT_AIM,STRIKE_ACT_RELOAD,STRIKE_ACT_INSPECT,
        STRIKE_ACT_PRIMARY,STRIKE_ACT_SECONDARY,STRIKE_ACT_MELEE,STRIKE_ACT_NEXT,STRIKE_ACT_DROP
    };
    _Static_assert(sizeof order/sizeof *order==STRIKE_ACTION_COUNT,"bindings");
    DrawRectangle(47,30,1186,641,ink);
    DrawRectangle(47,30,6,66,accent);
    label(c,80,45,33,light,"Управление");
    label(c,680,55,17,muted,"Нажмите на клавишу и выберите новое назначение");
    label(c,82,112,17,accent,"ДВИЖЕНИЕ И ДЕЙСТВИЯ");
    label(c,661,112,17,accent,"ОРУЖИЕ");
    bool click=c->click;
    if(u->listen>=0)c->click=false;
    for(int i=0;i<STRIKE_ACTION_COUNT;i++){
        int a=order[i],x=i<10?82:661,y=145+41*(i%10);
        char name[32];
        DrawRectangle(x,y,534,40,(Color){25,38,53,255});
        label(c,x+14,y+8,20,light,action_ru[a]);
        if(button(c,x+310,y,224,40,sl_button_name(u->draft[a],name),u->listen==a)){
            u->listen=a;
            click=false;
        }
    }
    if(button(c,661,514,534,40,u->cycle?"Смена оружия колесом    /    Вкл":"Смена оружия колесом    /    Выкл",u->cycle))
        u->cycle=!u->cycle;
    DrawLine(82,565,1195,565,field);
    if(button(c,82,589,250,51,"Сбросить клавиши",false)){
        strike_settings defaults;
        strike_settings_default(&defaults);
        bind_begin(u,&defaults);
    }
    if(button(c,661,589,206,51,"Отмена",false))u->page=1;
    if(button(c,880,589,315,51,"Сохранить управление",true)){
        strike_settings next=g->settings;
        memcpy(next.keys,u->draft,sizeof next.keys);
        next.wheel_cycle=u->cycle;
        if(strike_settings_save(&next,sl_profile_path(SL_SETTINGS))){
            g->settings=next;
            strike_input_set_bindings(&g->input,next.keys);
            g->input.wheel_cycle=next.wheel_cycle;
            strike_input_reset_latches(&g->input);
            u->page=1;
            notice(u,"Управление сохранено");
        }else notice(u,"Не удалось сохранить настройки");
    }
    if(u->listen<0)return;
    DrawRectangle(0,0,1280,720,(Color){3,9,16,190});
    DrawRectangle(317,240,646,234,ink);
    DrawRectangle(317,240,646,4,accent);
    label(c,351,269,29,light,action_ru[u->listen]);
    if(u->conflict<0){
        label(c,351,334,20,light,"Нажмите клавишу, кнопку мыши или прокрутите колесо");
        label(c,351,411,18,muted,"Esc  /  отменить назначение");
        return;
    }
    int a=u->listen,b=u->conflict;
    char old_key[32],new_key[32];
    label(c,351,316,19,light,TextFormat("%s   /   %s",sl_button_name(u->draft[b],new_key),action_ru[b]));
    label(c,351,346,18,muted,TextFormat("После обмена это действие получит %s",sl_button_name(u->draft[a],old_key)));
    c->click=click;
    if(button(c,351,389,200,49,"Отмена",false))sl_bind_event(u,KEY_ESCAPE);
    if(button(c,564,389,365,49,"Поменять местами",true)){
        int old=u->draft[a];
        u->draft[a]=u->draft[b];
        u->draft[b]=old;
        u->listen=u->conflict=-1;
    }
}

static void options(canvas *c,strike_game_loop *g)
{
    sl_ui *u=c->ui;
    strike_settings *s=&g->settings;
    DrawRectangle(96,118,1088,535,ink);
    const char *names[]={"Управление и звук","Прицел","Графика","Матч"};
    for(int k=0;k<4;k++)if(button(c,132+256*k,151,247,49,names[k],u->tab==k))u->tab=k;
    if(u->tab==0){
        if(button(c,679,544,436,52,"Назначить клавиши",true))bind_begin(u,s);
        s->sensitivity=slider(c,155,242,"Чувствительность",s->sensitivity,.1f,8,.05f);
        s->zoom_sens=slider(c,155,331,"В прицеле",s->zoom_sens,.2f,2,.05f);
        s->volume=slider(c,155,420,"Громкость",s->volume,0,1,.01f);
        if(IsAudioDeviceReady())SetMasterVolume(s->volume);
        if(button(c,679,241,436,52,"Инверсия мыши",s->invert_y))s->invert_y=!s->invert_y;
        if(button(c,679,315,436,52,s->toggle_aim?"Зум по клику · 2 ступени":"Зум при удержании",s->toggle_aim))s->toggle_aim=!s->toggle_aim;
        if(button(c,679,389,436,52,"Приседание по нажатию",s->toggle_crouch))s->toggle_crouch=!s->toggle_crouch;
        if(button(c,679,463,436,52,"Подсказки",s->show_hints))s->show_hints=!s->show_hints;
    }else if(u->tab==1){
        s->cross_size=(int)slider(c,155,235,"Размер",(float)s->cross_size,0,20,1);
        s->cross_thick=(int)slider(c,155,308,"Толщина",(float)s->cross_thick,1,6,1);
        s->cross_gap=(int)slider(c,155,381,"Зазор",(float)s->cross_gap,-4,12,1);
        s->cross_alpha=(int)slider(c,155,454,"Непрозрачность",(float)s->cross_alpha,50,255,1);
        DrawRectangle(664,234,468,120,(Color){83,99,108,255});
        sl_reticle(s,898,294,0);
        if(button(c,664,371,225,47,"Цвет",false))s->cross_color=(s->cross_color+1)%6;
        if(button(c,904,371,228,47,"Точка",s->cross_dot))s->cross_dot=!s->cross_dot;
        if(button(c,664,429,225,47,"Динамический",s->cross_dynamic))s->cross_dynamic=!s->cross_dynamic;
        if(button(c,904,429,228,47,"Обводка",s->cross_outline))s->cross_outline=!s->cross_outline;
        if(button(c,664,487,225,47,"Т-образный",s->cross_t))s->cross_t=!s->cross_t;
    }else if(u->tab==2){
        s->fov=slider(c,155,235,"Угол обзора",s->fov,60,110,1);
        int limit=(int)slider(c,155,320,"Лимит FPS (0 без лимита)",(float)s->max_fps,0,1000,1);
        if(limit!=s->max_fps){s->max_fps=limit==0?0:limit<30?30:limit;SetTargetFPS(s->max_fps);}
        const int caps[]={60,120,0};
        const char *titles[]={"60 FPS","120 FPS","Без лимита"};
        for(int i=0;i<3;i++){
            if(button(c,155+148*i,389,142,40,titles[i],s->max_fps==caps[i])){
                s->max_fps=caps[i];
                SetTargetFPS(s->max_fps);
            }
        }
        if(button(c,155,442,438,45,"Показывать FPS",s->show_fps))s->show_fps=!s->show_fps;
        if(button(c,155,499,438,45,"Сглаживание 4x",s->msaa))s->msaa=!s->msaa;
        if(button(c,675,232,444,49,"Вертикальная синхронизация",s->vsync))s->vsync=!s->vsync;
        if(button(c,675,295,444,49,TextFormat("Разрешение   %d x %d",s->res_w,s->res_h),false)){
            int next=s->res_w==1280?1600:s->res_w==1600?1920:s->res_w==1920?960:1280;
            s->res_w=next;s->res_h=next*9/16;
            if(next==960)s->res_h=600;
        }
        if(button(c,675,358,444,49,"Для ноутбука   /   720p   120 FPS",false)){
            s->res_w=1280;s->res_h=720;s->msaa=false;s->vsync=false;s->max_fps=120;s->quality=0;SetTargetFPS(s->max_fps);
        }
        if(button(c,675,421,444,49,"Лёгкий режим освещения и моделей",s->quality==0))s->quality=s->quality?0:2;
        label(c,675,488,16,muted,"Разрешение, VSync и MSAA после перезапуска");
    }else{
        s->ally_bots=(int)slider(c,155,235,"Союзники",(float)s->ally_bots,0,4,1);
        s->enemy_bots=(int)slider(c,155,320,"Соперники",(float)s->enemy_bots,2,5,1);
        s->rounds_to_win=(int)slider(c,155,405,"Раундов для победы",(float)s->rounds_to_win,1,15,1);
        const char *diff[]={"Легко","Средне","Сложно"};
        for(int i=0;i<3;i++)if(button(c,675,235+70*i,440,54,diff[i],s->difficulty==i))s->difficulty=i;
        label(c,675,468,18,muted,"Изменения вступят в силу в новом матче");
    }
    if(button(c,155,564,275,54,"Сохранить и выйти",true)){
        if(strike_settings_save(s,sl_profile_path(SL_SETTINGS)))u->page=0;
        else notice(u,"Не удалось сохранить настройки");
    }
}
static void inventory(canvas *c,strike_game_loop *g)
{
    sl_ui *u=c->ui;
    strike_weapon_catalog *weapons=&g->runtime.weapons;

    const char *finishes[]={"Командный","Полевой","Графит","Полярный","Магма","Золото","Хром"};
    const char *rarity[]={"Стандарт","Стандарт","Стандарт","Редкий","Редкий","Элитный","Элитный"};
    const char *gloves[]={"Командные","Песок","Графит","Хвоя"};
    DrawRectangle(47,113,397,570,ink);
    label(c,75,139,17,muted,"СНАРЯЖЕНИЕ");
    if(button(c,72,177,49,52,"<",false) || IsKeyPressed(KEY_LEFT))u->selected=(u->selected+(int)weapons->count-1)%(int)weapons->count;
    if(button(c,363,177,49,52,">",false) || IsKeyPressed(KEY_RIGHT))u->selected=(u->selected+1)%(int)weapons->count;
    sl_style *style=&u->bag.item[u->selected];
    const strike_weapon_def *def=&weapons->items[u->selected];
    label(c,135,191,21,light,def->name);
    if(button(c,72,247,340,46,TextFormat("Отделка    %s",finishes[style->finish]),false))
        style->finish=(style->finish+1)%7;
    label(c,75,306,17,accent,rarity[style->finish]);
    style->wear=(int)slider(c,493,587,"Износ",(float)style->wear,0,4,1);
    if(!def->melee && button(c,72,345,340,46,TextFormat("Наклейка    %d / 3",style->emblem),false))
        style->emblem=(style->emblem+1)%4;
    if(button(c,72,406,340,46,TextFormat("Перчатки    %s",gloves[u->bag.gloves]),false))
        u->bag.gloves=(u->bag.gloves+1)%4;
    if(def->melee && button(c,72,467,340,46,"Выбрать нож",u->bag.knife==u->selected)){
        u->bag.knife=u->selected;
        g->runtime.preferred_knife=u->selected+1;
    }
    if(def->melee)label(c,75,533,16,muted,"Наклейки доступны на огнестрельном оружии");
    if(button(c,72,596,340,55,"Сохранить комплект",true)){
        if(sl_inventory_save(&u->bag,weapons,sl_profile_path(SL_INVENTORY))){
            notice(u,"Комплект сохранён");
            if(g->state==STRIKE_GAME_LOOP_PAUSED && u->bag.knife>=0){
                int old=g->runtime.player.current;
                strike_player_give_weapon(&g->runtime.player,u->bag.knife);
                if(old>=0)strike_player_switch_to(&g->runtime.player,old);
            }
        }else notice(u,"Ошибка записи");
    }
    u->angle=slider(c,493,516,"Поворот",u->angle,-65,65,1);
}
static bool shop_pressed(const strike_game_loop *g,int key)
{
    return g->settings.keys[STRIKE_ACT_BUY]!=key && IsKeyPressed(key);
}

static void buy(canvas *c,strike_game_loop *g)
{
    sl_ui *u=c->ui;
    strike_match_runtime *r=&g->runtime;
    bool range=r->level.map_id==STRIKE_MAP_RANGE || (r->level.map_id==STRIKE_MAP_BOXES && !r->box_economy) || r->duel;
    DrawRectangle(54,47,1172,625,ink);
    label(c,90,78,33,light,range?"Оружие для тренировки":"Закупка");
    label(c,734,83,24,accent,range?"БЕСПЛАТНО":TextFormat("$%d    /    %.1f сек.",r->player_wallet.money,(double)r->match.phase_time));
    int sell=-1;
    int pick=-100,count=(int)r->weapons.count;
    if(shop_pressed(g,KEY_DOWN))u->focus=(u->focus+1)%count;
    if(shop_pressed(g,KEY_UP))u->focus=(u->focus+count-1)%count;
    if(shop_pressed(g,KEY_ENTER))pick=u->focus;
    for(int i=0;i<count && i<18;i++){
        strike_weapon_def *w=&r->weapons.items[i];
        bool unavailable=!range && (!w->price || (w->team && w->team!=(int)r->match.player_team+1));
        const char *price=range?"":r->player.owned[i]?"в руках":unavailable?"-":TextFormat("$%d",w->price);
        int x=90+372*(i/6),y=147+61*(i%6);
        if(button(c,x,y,355,51,TextFormat("%s    %s",w->name,price),u->focus==i))pick=i;
        int refund=strike_refund_price(r,i);
        if(refund>0 && w->slot>=0 && w->slot<2){
            if(button(c,90+372*w->slot,602,355,49,
                      TextFormat("Продать %s   +$%d",w->name,refund),true))sell=i;
        }
    }
    if(!range){
        int vest=strike_gear_cost(&r->player,STRIKE_BUY_ARMOR);
        int full=strike_gear_cost(&r->player,STRIKE_BUY_FULL);
        const char *text=vest?TextFormat("H  %s $%d",r->player.armor>0?"Ремонт":"Жилет",vest):"Жилет 100";
        if(button(c,90,536,183,51,text,false)||shop_pressed(g,KEY_H))pick=STRIKE_BUY_ARMOR;
        if(button(c,282,536,163,51,r->player.helmet?"Шлем есть":"Шлем $350",false))pick=STRIKE_BUY_HELMET;
        if(button(c,834,602,355,49,full?TextFormat("Жилет + шлем   $%d",full):"Комплект есть",false))pick=STRIKE_BUY_FULL;
        if(r->level.map_id!=STRIKE_MAP_BOXES && (button(c,462,536,355,51,"Набор КТ    $400    K",false)||shop_pressed(g,KEY_K)))pick=STRIKE_BUY_DEFUSE_KIT;
    }
    for(int k=0;k<9 && k<count;k++)if(shop_pressed(g,KEY_ONE+k))pick=k;
    if(sell>=0){
        int refund=strike_refund_price(r,sell);
        if(strike_match_runtime_sell(r,sell))
            notice(u,TextFormat("Продано    %s    +$%d",r->weapons.items[sell].name,refund));
        else notice(u,"Возврат недоступен");
    }else if(pick!=-100){
        bool ok=strike_game_loop_try_buy(g,pick);
        if(pick>=0)u->focus=pick;
        if(ok && range)strike_game_loop_set_buy_open(g,false);
        else notice(u,ok?"Куплено":"Недоступно для команды, уже куплено или мало денег");
    }
    if(button(c,834,536,355,51,"Закрыть    Esc",true))strike_game_loop_set_buy_open(g,false);
}
void sl_ui_draw(sl_ui *u,strike_game_loop *g,Shader hand,int width,int height,
                Vector2 mouse,bool pressed,bool held,float time)
{
    if(width<=0 || height<=0)return;
    float scale=fminf((float)width/1280,(float)height/720);
    Vector2 offset={((float)width-1280*scale)/2,((float)height-720*scale)/2};
    canvas c={u,{(mouse.x-offset.x)/scale,(mouse.y-offset.y)/scale},pressed,held};
    bool paused=g->state==STRIKE_GAME_LOOP_PAUSED;
    bool ended=g->state==STRIKE_GAME_LOOP_MATCH_OVER;
    if(!g->buy_open && !paused && !ended && g->state!=STRIKE_GAME_LOOP_MENU)return;
    if(u->page==2 && !g->buy_open){
        ClearBackground((Color){23,35,48,255});
        strike_weapon w;
        strike_weapon_init(&w,&g->runtime.weapons.items[u->selected],1);
        strike_pose p={.x=41,.y=3,.z=-82,.pitch=-6,.yaw=68+u->angle,.roll=5*sinf(time)};
        if(w.def.slot==1){p.x=22;p.z=-42;}
        if(w.def.melee){p.x=20;p.z=-42;p.y=0;p.yaw=u->angle;}
        float ratio=(float)width/(float)height;
        if(ratio<1.6f)p.z*=1.6f/ratio;
        sl_style_view(u->bag.item[u->selected],u->bag.gloves,true);
        strike_viewmodel(hand,&w,p,g->settings.side==1,(float)width/(float)height);
    }else DrawRectangle(0,0,width,height,(Color){5,12,22,(unsigned char)(paused||g->buy_open?155:42)});
    rlPushMatrix();
    rlTranslatef(offset.x,offset.y,0);
    rlScalef(scale,scale,1);
    if(u->page==3)bindings(&c,g);
    else if(g->buy_open)buy(&c,g);
    else{
        DrawRectangle(47,30,1186,67,ink);
        DrawRectangle(47,30,6,67,accent);
        label(&c,74,45,33,light,"STRIKE LITE");
        if(button(&c,440,40,179,47,paused?"Пауза":"Играть",u->page==0))u->page=0;
        if(button(&c,630,40,184,47,"Инвентарь",u->page==2))u->page=2;
        if(button(&c,825,40,183,47,"Настройки",u->page==1))u->page=1;
        if(button(&c,1107,40,107,47,"Выход",false))g->quit_requested=true;
        if(u->page==1)options(&c,g);
        else if(u->page==2)inventory(&c,g);
        else if(paused || ended){
            DrawRectangle(47,160,490,378,ink);
            if(ended && g->runtime.level.map_id==STRIKE_MAP_BOXES){
                const strike_match_session *m=&g->runtime.match;
                bool attack=m->player_team==STRIKE_TEAM_ATTACK;
                const char *result=m->match_winner<0?"Ничья":m->match_winner==(int)m->player_team?"Победа":"Поражение";
                label(&c,82,199,34,light,TextFormat("%s    %d : %d",result,
                    attack?m->score_attack:m->score_defend,attack?m->score_defend:m->score_attack));
                label(&c,320,246,18,light,TextFormat("Убийства   %d",g->runtime.kills));
                if(g->rating.active)label(&c,82,246,16,accent,g->rating.save_error?
                    "Ошибка записи rating.cfg":TextFormat("Elo %d   (%+d)",g->rating.points,g->rating.delta));
            }else label(&c,82,199,34,light,ended?"Матч завершён":"Пауза");
            if(button(&c,82,283,415,64,ended?"Сыграть снова":"Продолжить",true)){
                if(ended)launch(&c,g,g->runtime.level.map_id);
                else strike_game_loop_set_paused(g,false);
            }
            if(!u->network && button(&c,82,364,415,59,"Главное меню",false)){
                strike_leave_ranked(g);
                g->state=STRIKE_GAME_LOOP_MENU;
                strike_input_set_captured(&g->input,false);
            }
        }else{
            int *map=&g->settings.map;
            DrawRectangle(47,142,485,536,ink);
            label(&c,82,176,17,accent,"ОДИНОЧНАЯ ИГРА");
            label(&c,79,210,41,light,"Матч с ботами");
            if(button(&c,82,288,54,55,"<",false))*map=(*map+STRIKE_MAP_RANGE-1)%STRIKE_MAP_RANGE;
            if(button(&c,439,288,54,55,">",false))*map=(*map+1)%STRIKE_MAP_RANGE;
            label(&c,163,299,28,light,strike_level_map_name(*map));
            if(button(&c,82,364,198,54,"Атака",!g->settings.side))g->settings.side=0;
            if(button(&c,295,364,198,54,"КТ",g->settings.side==1))g->settings.side=1;
            if(button(&c,82,455,411,65,"Начать матч",true))launch(&c,g,-1);
            if(button(&c,82,538,411,60,"Тренировка стрельбы",false))launch(&c,g,STRIKE_MAP_RANGE);
            if(button(&c,82,609,411,54,"Полигон 5 на 5    /    MR12",false))launch(&c,g,STRIKE_MAP_BOXES);
            DrawRectangle(552,142,412,230,ink);
            label(&c,574,166,19,accent,"ПОЛИГОН 5 НА 5");
            if(button(&c,574,204,367,59,g->runtime.box_economy?"Покупка за деньги":"Бесплатная закупка",g->runtime.box_economy))
                g->runtime.box_economy=!g->runtime.box_economy;
            if(button(&c,574,280,367,59,g->runtime.compact?"Короткая карта":"Обычная карта",g->runtime.compact))
                g->runtime.compact=!g->runtime.compact;
            DrawRectangle(552,389,412,158,ink);
            label(&c,574,405,18,accent,"ЛОКАЛЬНЫЙ РЕЙТИНГ С БОТАМИ");
            if(button(&c,574,445,367,59,g->rating.invalid?"Проверьте rating.cfg":
                    TextFormat("Матч 5 на 5    /    Elo %d",g->rating.points),false) && !g->rating.invalid){
                g->rating.active=true;
                launch(&c,g,STRIKE_MAP_BOXES);
            }
            label(&c,574,514,15,light,"Короткая карта, платная закупка");
        }
    }
    if(u->message_time>0){
        DrawRectangle(453,657,724,46,ink);
        label(&c,470,669,18,accent,u->message);
    }
    rlPopMatrix();
}
