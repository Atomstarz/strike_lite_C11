#include "Game/duel.h"
#include <math.h>

static void reset(strike_match_runtime *r,bool host)
{
    r->match.player_team=host?STRIKE_TEAM_ATTACK:STRIKE_TEAM_DEFEND;
    r->match.phase=STRIKE_MATCH_FREEZE;
    r->match.phase_time=6;
    r->match.round_time=120;
    strike_player_reset(&r->player,host?r->level.attack_spawn[0]:r->level.defense_spawn[0]);
    r->player.yaw=host?0:3.14159265f;
    r->player.frozen=true;
    strike_enemy_init(r->enemies,host?r->level.defense_spawn[0]:r->level.attack_spawn[0],
                      1,host?STRIKE_TEAM_DEFEND:STRIKE_TEAM_ATTACK,1,7);
    r->enemies[0].armor=0;
}
void sl_duel_begin(strike_game_loop *g,bool host)
{
    strike_match_runtime *r=&g->runtime;
    r->duel=true;
    r->enemy_count=1;
    r->objectives.enemy_count=1;
    r->match.round_no=1;
    reset(r,host);
    strike_player_give_weapon(&r->player,host?0:1);
}
/* Remote shot direction includes the client's spread. Recheck the target and
   cover on the host. This is a trusted LAN mode, with no lag compensation. */
static void guest_shot(strike_match_runtime *r,const strike_net_event *shot)
{
    if(shot->kind!=1 || shot->weapon_idx>=r->weapons.count ||
       shot->sound!=(uint8_t)r->match.round_no)return;
    const strike_weapon_def *w=&r->weapons.items[shot->weapon_idx];
    mv_vec3 eye={shot->from_x,shot->from_y,shot->from_z};
    mv_vec3 end={shot->to_x,shot->to_y,shot->to_z};
    float offset=mv_vec3_length(mv_vec3_sub(eye,r->enemies[0].pos));
    if(!isfinite(offset)||offset>3)return;
    mv_vec3 dir=mv_vec3_normalize(mv_vec3_sub(end,eye));
    if(!isfinite(dir.x)||!isfinite(dir.y)||!isfinite(dir.z)||mv_vec3_length(dir)<.9f)return;
    strike_hitgroup group;
    float d;
    if(!strike_trace_body(r->player.pos,r->player.yaw,r->player.crouching,
                          eye,dir,w->range,&d,&group))return;
    float retention=strike_cover_retention(&r->level,eye,dir,d,w->melee?0:w->pen_power);
    float damage=strike_hit_damage(w,group,d)*retention;
    if(w->melee){
        mv_vec3 flat=mv_vec3_normalize(mv_vec3_make(dir.x,0,dir.z));
        if(flat.x*sinf(r->player.yaw)-flat.z*cosf(r->player.yaw)>.5f)damage*=w->backstab;
    }
    strike_match_runtime_apply_hit(r,0,damage,1,eye,w->armor_pen,group);
}
void sl_duel_step(strike_game_loop *g,bool host,const strike_net_state *peer,
                  const strike_net_event_list *events,float dt)
{
    strike_match_runtime *r=&g->runtime;
    strike_match_session *m=&r->match;
    if(!peer || !(peer->flags&16) || peer->map_id!=r->level.map_id ||
       !isfinite(peer->x)||!isfinite(peer->y)||!isfinite(peer->z)||
       fabsf(peer->x)>34 || fabsf(peer->z)>34 || fabsf(peer->y)>34 ||
       !isfinite(peer->yaw) || !isfinite(peer->hp)|| !isfinite(peer->armor))return;
    if(!host){
        if(peer->round_generation<(unsigned)m->round_no || peer->round_generation>65535 ||
           peer->phase>STRIKE_MATCH_ROUND_END)return;
        if(peer->round_generation!=(unsigned)m->round_no){
            m->round_no=(int)peer->round_generation;
            reset(r,false);
        }
        m->phase=(strike_match_phase)peer->phase;
        m->phase_time=peer->phase_t;
        m->round_time=peer->round_time;
        m->score_attack=peer->score_attack;
        m->score_defend=peer->score_defend;
        r->player.hp=peer->armor;
        r->enemies[0].hp=peer->hp;
        r->enemies[0].state=peer->hp>0?STRIKE_ENEMY_IDLE:STRIKE_ENEMY_DEAD;
    }else if(peer->round_generation!=(unsigned)m->round_no)return;
    r->enemies[0].pos=mv_vec3_make(peer->x,peer->y,peer->z);
    r->enemies[0].yaw=peer->yaw;
    r->enemies[0].crouching=(peer->flags&4u)!=0;
    if(host){
        if(m->phase==STRIKE_MATCH_LIVE){
            for(size_t i=0;i<events->count && strike_player_alive(&r->player);i++)
                guest_shot(r,&events->items[i]);
            m->round_time-=dt;
            if(!strike_player_alive(&r->player)||!strike_enemy_alive(r->enemies)||m->round_time<=0){
                if(!strike_player_alive(&r->player))++m->score_defend;
                else if(!strike_enemy_alive(r->enemies))++m->score_attack;
                m->phase=STRIKE_MATCH_ROUND_END;
                m->phase_time=2;
            }
        }else if((m->phase_time-=dt)<=0){
            if(m->phase==STRIKE_MATCH_FREEZE)m->phase=STRIKE_MATCH_LIVE;
            else{
                ++m->round_no;
                reset(r,true);
            }
        }
    }
    r->player.frozen=m->phase!=STRIKE_MATCH_LIVE;
    if(m->phase!=STRIKE_MATCH_FREEZE && g->buy_open)strike_game_loop_set_buy_open(g,false);
}
