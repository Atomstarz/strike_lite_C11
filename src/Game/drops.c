#include "Game/match_runtime.h"
#include <math.h>
#include <string.h>

/* Предметы принадлежат раунду. Храним индекс каталога, а не указатель
   на оружие владельца, который может сменить комплект. Расстояния в метрах. */
static mv_vec3 landing(const strike_level *level,mv_vec3 feet,float yaw,float reach)
{
    mv_vec3 origin=feet,dir={sinf(yaw),0,-cosf(yaw)};
    origin.y+=.85f;
    float wall;
    if(strike_level_raycast(level,origin,dir,reach+.2f,&wall))
        reach=fmaxf(0,wall-.2f);
    mv_vec3 pos=mv_vec3_add(origin,mv_vec3_scale(dir,reach));
    float height;
    if(strike_level_raycast(level,pos,mv_vec3_make(0,-1,0),pos.y+1,&height))
        pos.y-=height;
    pos.y+=.045f;
    return pos;
}

static int free_index(const strike_match_runtime *r)
{
    for(int i=0;i<STRIKE_DROP_CAP;i++)if(!r->drops[i].active)return i;
    return -1;
}

static void detach(strike_match_runtime *r,int id)
{
    strike_player *p=&r->player;
    r->refund[id]=0;
    strike_weapon *w=&p->weapons[id];
    strike_weapon_cancel_reload(w);
    strike_weapon_cancel_inspect(w);
    w->mag=w->reserve=0;
    p->owned[id]=false;
}

bool strike_drop_weapon(strike_match_runtime *r,bool death)
{
    strike_player *p=&r->player;
    if(r->duel || !r->started || (!death && !strike_player_alive(p)))return false;
    int id=p->current,at=free_index(r);
    if(death){
        id=-1;
        for(int slot=0;slot<=1 && id<0;slot++)
            for(size_t j=0;j<p->weapon_count;j++)
                if(p->owned[j] && p->weapons[j].def.slot==slot){id=(int)j;break;}
    }
    if(id<0 || (size_t)id>=p->weapon_count || !p->owned[id] || at<0)return false;
    strike_weapon *w=&p->weapons[id];
    if(w->def.melee)return false;
    r->drops[at]=(strike_drop){true,id,w->mag,w->reserve,
        landing(&r->level,p->pos,p->yaw,death?0:1.35f),p->yaw};
    detach(r,id);
    if(p->current==id){
        p->scoped=false;
        strike_player_next_owned(p);
    }
    return true;
}

void strike_drop_bot(strike_match_runtime *r,size_t index)
{
    if(r->duel || r->level.map_id==STRIKE_MAP_RANGE || index>=r->enemy_count)return;
    const strike_enemy *bot=&r->enemies[index];
    const char *name=bot->rifle?(bot->team==STRIKE_TEAM_ATTACK?"ak47":"m4"):"pistol";
    const strike_weapon_def *def=strike_weapon_find(&r->weapons,name);
    int at=free_index(r);
    if(!def || at<0 || def->mag_size<=0)return;
    /* У ИИ нет отдельного магазина. Вычитаем реальные выстрелы из
       стандартного комплекта и учитываем смену полных магазинов. */
    int left=def->mag_size+def->reserve-r->bot_shots[index];
    if(left<0)left=0;
    int mag=def->mag_size-r->bot_shots[index]%def->mag_size;
    if(mag>left)mag=left;
    r->drops[at]=(strike_drop){true,(int)(def-r->weapons.items),mag,left-mag,
        landing(&r->level,bot->pos,0,0),0};
}

int strike_near_drop(const strike_match_runtime *r)
{
    if(r->duel || !strike_player_alive(&r->player))return -1;
    const strike_player *p=&r->player;
    mv_vec3 eye=strike_player_eye_position(p);
    float best=1.85f;
    int at=-1;
    for(int i=0;i<STRIKE_DROP_CAP;i++){
        const strike_drop *d=&r->drops[i];
        if(!d->active)continue;
        float dist=mv_vec3_length(mv_vec3_sub(d->pos,p->pos));
        if(dist>=best || fabsf(d->pos.y-p->pos.y)>1.05f)continue;
        mv_vec3 ray=mv_vec3_sub(d->pos,eye);
        if(strike_level_raycast(&r->level,eye,mv_vec3_normalize(ray),mv_vec3_length(ray),NULL))continue;
        best=dist;
        at=i;
    }
    return at;
}

bool strike_pickup_weapon(strike_match_runtime *r)
{
    int at=strike_near_drop(r);
    if(at<0)return false;
    strike_drop item=r->drops[at];
    strike_player *p=&r->player;
    int id=item.id;
    strike_weapon *w=&p->weapons[id];
    /* Обмен в той же ячейке работает и при полном списке предметов. */
    r->drops[at].active=false;
    for(size_t j=0;j<p->weapon_count;j++){
        strike_weapon *old=&p->weapons[j];
        if(!p->owned[j] || old->def.slot!=w->def.slot)continue;
        r->drops[at]=(strike_drop){true,(int)j,old->mag,old->reserve,item.pos,item.yaw};
        detach(r,(int)j);
        break;
    }
    r->refund[id]=0;
    p->owned[id]=true;
    p->scoped=false;
    strike_weapon_refill(w);
    w->mag=item.mag;
    w->reserve=item.reserve;
    if(p->current==id)strike_weapon_equip(w);
    else strike_player_switch_to(p,id);
    return true;
}

int strike_refund_price(const strike_match_runtime *r,int item)
{
    if(!r || !r->started || r->duel || r->match.phase!=STRIKE_MATCH_FREEZE ||
       !strike_player_alive(&r->player) || item<0 || (size_t)item>=r->player.weapon_count ||
       !r->player.owned[item])return 0;
    return r->refund[item];
}

bool strike_match_runtime_sell(strike_match_runtime *r,int item)
{
    int price=strike_refund_price(r,item);
    if(price<=0 || r->player_wallet.money>STRIKE_ECONOMY_MAX_MONEY-price)return false;
    strike_player *p=&r->player;
    detach(r,item);
    if(p->current==item){
        p->scoped=false;
        strike_player_next_owned(p);
    }
    strike_economy_add(&r->player_wallet,price);
    return true;
}

/* Сначала резервируем место под прежний ствол. До подтверждения покупки
   не меняем ни баланс, ни содержимое слота, ни предметы на земле. */
strike_buy_result strike_match_runtime_try_buy(strike_match_runtime *r,int item)
{
    if(!r || !r->started || r->match.phase!=STRIKE_MATCH_FREEZE)return STRIKE_BUY_NOT_FREEZE;
    strike_player *p=&r->player;
    if(!strike_player_alive(p))return STRIKE_BUY_PLAYER_DEAD;
    bool boxes=r->level.map_id==STRIKE_MAP_BOXES;
    bool training=boxes && !r->box_economy;
    if(boxes && item==STRIKE_BUY_DEFUSE_KIT)return STRIKE_BUY_INVALID_ITEM;
    int old=-1,at=-1,slot=-1;
    if(item>=0){
        if((size_t)item>=r->weapons.count || (size_t)item>=p->weapon_count)
            return STRIKE_BUY_INVALID_ITEM;
        slot=p->weapons[item].def.slot;
        if(slot<0 || slot>2)return STRIKE_BUY_INVALID_ITEM;
        for(size_t j=0;j<p->weapon_count;j++){
            if(!p->owned[j] || p->weapons[j].def.slot!=slot || p->weapons[j].def.melee ||
               (int)j==item)continue;
            old=(int)j;
            at=free_index(r);
            if(at<0)return STRIKE_BUY_NO_DROP_SPACE;
            break;
        }
    }
    if(training){
        if(item<0)return STRIKE_BUY_INVALID_ITEM;
        r->box_loadout[slot]=item+1;
        strike_player_give_weapon(p,item);
    }else{
        strike_buy_result result=strike_economy_try_buy(&r->player_wallet,p,&r->weapons,
            item,true,false,r->match.player_team,r->match.mode);
        if(result!=STRIKE_BUY_OK || item<0)return result;
        r->refund[item]=r->weapons.items[item].price;
    }
    if(old>=0){
        const strike_weapon *w=&p->weapons[old];
        r->drops[at]=(strike_drop){true,old,w->mag,w->reserve,
            landing(&r->level,p->pos,p->yaw,1.35f),p->yaw};
        detach(r,old);
    }
    p->scoped=false;
    return STRIKE_BUY_OK;
}
