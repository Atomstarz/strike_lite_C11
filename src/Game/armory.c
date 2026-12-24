#include "Game/armory.h"
#include <stdio.h>
#include <string.h>

typedef struct {
    const char *id,*name,*base;
    int price,team,mag,damage;
    float interval,reload,speed,spread;
} variant;
static const variant additions[]={
    {"glock","Glock","pistol",200,1,20,30,.15f,2.1f,240,.29f},
    {"usp","USP-S","pistol",200,2,12,35,.17f,2.2f,240,.13f},
    {"deagle","Desert Eagle","pistol",700,0,7,61,.28f,2.3f,230,.16f},
    {"p250","P250","pistol",300,0,13,38,.16f,2.2f,240,.23f},
    {"m4s","M4A1-S","m4",2900,2,20,38,.10f,3.1f,225,.18f},
    {"galil","Galil","ak47",1800,1,35,30,.09f,3,215,.39f},
    {"famas","FAMAS","m4",2050,2,25,30,.09f,3.3f,220,.32f},
    {"awp","AWP","mosin",4750,0,5,115,1.45f,3.7f,200,.015f},
    {"ssg","SSG 08","mosin",1700,0,10,88,1.22f,3.5f,230,.04f},
    {"butterfly","Butterfly","knife",0,0,1,40,.55f,0,250,0},
    {"bayonet","Bayonet","knife",0,0,1,40,.55f,0,250,0},
    {"hunter","Huntsman","knife",0,0,1,40,.55f,0,250,0}
};
void sl_expand(strike_weapon_catalog *c)
{
    for(size_t i=0;i<sizeof additions/sizeof *additions;i++){
        const variant *v=&additions[i];
        const strike_weapon_def *base=strike_weapon_find(c,v->base);
        if(!base || strike_weapon_find(c,v->id) || c->count>=STRIKE_WEAPON_MAX_DEFS)continue;
        strike_weapon_def *d=&c->items[c->count++];
        *d=*base;
        snprintf(d->id,sizeof d->id,"%s",v->id);
        snprintf(d->visual,sizeof d->visual,"%s",v->id);
        snprintf(d->name,sizeof d->name,"%s",v->name);
        d->team=v->team; d->price=v->price; d->damage=(float)v->damage;
        d->mag_size=v->mag; d->reserve=d->melee?0:v->mag*3;
        d->interval=v->interval; d->max_speed=v->speed; d->base_spread=v->spread;
        /* Производные модели сохраняют самостоятельный баланс при правке базы. */
        if(!strcmp(d->id,"galil")){d->armor_pen=.70f;d->move_spread=5;}
        if(!strcmp(d->id,"m4s"))d->armor_pen=.64f;
        if(!strcmp(d->id,"deagle"))d->pen_power=1.05f;
        if(!strcmp(d->id,"ssg"))d->pen_power=1.55f;
        if(!d->melee){
            d->reload_time=v->reload;
            for(size_t j=0;j<d->pattern_count;j++){
                d->pattern[j].x*=d->damage/base->damage;
                d->pattern[j].y*=1+.04f*(float)i;
            }
        }
    }
    for(size_t i=0;i<c->count;i++)if(!strcmp(c->items[i].id,"m4"))
        snprintf(c->items[i].name,sizeof c->items[i].name,"M4A4");
}
void sl_inventory_load(sl_inventory *bag,const strike_weapon_catalog *c,const char *path)
{
    *bag=(sl_inventory){.knife=-1};
    for(size_t i=0;i<c->count;i++)if(c->items[i].melee){bag->knife=(int)i;break;}
    FILE *f=fopen(path,"r");
    if(!f)return;
    char line[128],id[32]; int a,b,d;
    while(fgets(line,sizeof line,f)){
        if(sscanf(line,"%31s %d %d %d",id,&a,&b,&d)!=4)continue;
        if(!strcmp(id,"gloves") && a>=0 && a<4)bag->gloves=a;
        for(size_t i=0;i<c->count;i++)if(!strcmp(id,c->items[i].id)){
            if(a>=0 && a<7 && b>=0 && b<=4 && d>=0 && d<4)
                bag->item[i]=(sl_style){a,b,d};
            if(c->items[i].melee && strstr(line," equipped"))bag->knife=(int)i;
        }
    }
    fclose(f);
}
bool sl_inventory_save(const sl_inventory *bag,const strike_weapon_catalog *c,const char *path)
{
    char tmp[512];
    if(snprintf(tmp,sizeof tmp,"%s.tmp",path)>=(int)sizeof tmp)return false;
    FILE *f=fopen(tmp,"w");
    if(!f)return false;
    fprintf(f,"gloves %d 0 0\n",bag->gloves);
    for(size_t i=0;i<c->count;i++){
        sl_style v=bag->item[i];
        fprintf(f,"%s %d %d %d%s\n",c->items[i].id,v.finish,v.wear,v.emblem,
                (int)i==bag->knife?" equipped":"");
    }
    bool ok=!ferror(f);
    if(fclose(f)!=0 || !ok || rename(tmp,path)){remove(tmp);return false;}
    return true;
}
