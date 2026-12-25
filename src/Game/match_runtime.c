#include "Game/match_runtime.h"

#include <math.h>
#include <string.h>

#include "Math/geometry.h"
#include "Movement/movement_config.h"

#define RUNTIME_PI STRIKE_PI
#define RUNTIME_MONEY_CAP 16000

static float clamp_float(float value, float low, float high)
{
    return fminf(fmaxf(value, low), high);
}

static strike_enemy *runtime_enemy_by_id(strike_match_runtime *runtime, int id)
{
    size_t i;
    if (runtime == NULL || id <= 0) return NULL;
    for (i = 0; i < runtime->enemy_count; ++i)
        if (runtime->enemies[i].id == id) return &runtime->enemies[i];
    return NULL;
}

static const strike_enemy *runtime_enemy_by_id_const(const strike_match_runtime *runtime,
                                                       int id)
{
    size_t i;
    if (runtime == NULL || id <= 0) return NULL;
    for (i = 0; i < runtime->enemy_count; ++i)
        if (runtime->enemies[i].id == id) return &runtime->enemies[i];
    return NULL;
}

static void emit_runtime_event(strike_match_runtime *runtime,
                               strike_runtime_event_type type,
                               int actor_id, int target_id, int team,
                               float value, bool hit,
                               mv_vec3 from, mv_vec3 to,
                               const char *text)
{
    strike_runtime_event event;
    if (runtime == NULL || runtime->event_callback == NULL) return;
    memset(&event, 0, sizeof(event));
    event.type = type;
    event.actor_id = actor_id;
    event.target_id = target_id;
    event.team = team;
    event.value = value;
    event.hit = hit;
    event.from = from;
    event.to = to;
    event.text = text;
    runtime->event_callback(runtime->event_context, &event);
}

static void runtime_objective_event(void *context,
                                    const strike_objective_event *objective_event)
{
    strike_match_runtime *runtime = (strike_match_runtime *)context;
    strike_runtime_event event;
    if (runtime == NULL || objective_event == NULL || runtime->event_callback == NULL)
        return;
    memset(&event, 0, sizeof(event));
    event.type = STRIKE_RUNTIME_OBJECTIVE;
    event.actor_id = objective_event->actor_id;
    event.value = objective_event->value;
    event.from = objective_event->from;
    event.to = objective_event->to;
    event.objective = *objective_event;
    runtime->event_callback(runtime->event_context, &event);
}

static void runtime_payout(void *context, strike_team team, int amount)
{
    strike_match_runtime *runtime = (strike_match_runtime *)context;
    size_t i;
    if (runtime == NULL) return;
    if (runtime->match.player_team == team)
        strike_economy_add(&runtime->player_wallet, amount);
    for (i = 0; i < runtime->enemy_count; ++i) {
        strike_enemy *enemy = &runtime->enemies[i];
        if (enemy->team == (int)team) {
            long long value = (long long)enemy->money + (long long)amount;
            if (value < 0) value = 0;
            if (value > RUNTIME_MONEY_CAP) value = RUNTIME_MONEY_CAP;
            enemy->money = (int)value;
        }
    }
}

static void runtime_start_world_round(strike_match_runtime *runtime)
{
    int spawn_slot[2] = {0, 0};
    size_t i;
    mv_vec3 player_spawn;

    const bool boxes=runtime->level.map_id==STRIKE_MAP_BOXES;
    const bool paid=boxes && runtime->box_economy;
    if(paid && (runtime->match.round_no==1 || runtime->match.round_no==13)){
        strike_economy_init(&runtime->player_wallet,800);
        runtime->match.loss_streak[0]=runtime->match.loss_streak[1]=0;
        runtime->player_died_last_round=true;
        for(i=0;i<runtime->enemy_count;i++){
            strike_enemy *e=&runtime->enemies[i];
            e->money=800;
            e->armor=0;e->helmet=false;
            e->rifle=e->kit=false;
        }
    }
    runtime->round_kills=0;
    memset(runtime->refund,0,sizeof runtime->refund);
    memset(runtime->drops,0,sizeof runtime->drops);
    memset(runtime->bot_shots,0,sizeof runtime->bot_shots);
    if (runtime->player_died_last_round)
        strike_player_reset_loadout(&runtime->player);
    runtime->player_died_last_round = false;

    player_spawn = runtime->match.player_team == STRIKE_TEAM_ATTACK ?
        runtime->level.attack_spawn[0] : runtime->level.defense_spawn[0];
    if(runtime->preferred_knife>0){
        int id=runtime->preferred_knife-1;
        for(size_t n=0;n<runtime->player.weapon_count;n++)
            if(runtime->player.weapons[n].def.melee)runtime->player.owned[n]=(int)n==id;
    }
    strike_player_reset(&runtime->player, player_spawn);
    runtime->player.hp = 100.0f;
    runtime->player.yaw = runtime->match.player_team == STRIKE_TEAM_ATTACK ?
        0.0f : RUNTIME_PI;
    runtime->player.frozen = true;

    spawn_slot[STRIKE_TEAM_ATTACK] = 0;
    spawn_slot[STRIKE_TEAM_DEFEND] = 0;
    spawn_slot[runtime->match.player_team] = 1;
    for (i = 0; i < runtime->enemy_count; ++i) {
        strike_enemy *enemy = &runtime->enemies[i];
        const bool was_dead = !strike_enemy_alive(enemy);
        mv_vec3 spawn;
        if (enemy->team == STRIKE_TEAM_ATTACK) {
            spawn = runtime->level.attack_spawn[spawn_slot[STRIKE_TEAM_ATTACK]++ % 5];
        } else {
            spawn = runtime->level.defense_spawn[spawn_slot[STRIKE_TEAM_DEFEND]++ % 5];
        }
        strike_enemy_respawn(enemy, spawn,
            enemy->team == STRIKE_TEAM_ATTACK ? 0.0f : RUNTIME_PI);
        if (was_dead) {
            enemy->armor = 0.0f;
            enemy->helmet = false;
            enemy->rifle = false;
            enemy->kit = false;
        }
        (void)strike_economy_bot_buy(enemy, boxes ? STRIKE_MODE_PUSH : runtime->match.mode, &runtime->rng);
    }

    if(boxes && !paid){
        strike_player_reset_loadout(&runtime->player);
        for(int slot=2;slot>=0;--slot){
            int id=runtime->box_loadout[slot]-1;
            if(id>=0)strike_player_give_weapon(&runtime->player,id);
        }
        strike_player_select_slot(&runtime->player,0);
        runtime->player.armor=100;
        runtime->player.helmet=true;
    }
    if(boxes){
        for(i=0;i<runtime->enemy_count;i++){
            strike_enemy *e=&runtime->enemies[i];
            float dir=e->team==STRIKE_TEAM_ATTACK ? 1.f : -1.f;
            const float lanes[]={-16,-11,0,11,16};
            e->goal=mv_vec3_make(dir*lanes[(i+(size_t)runtime->match.round_no)%5],0,-dir*10);
            e->has_goal=true;
            e->hold=false;
            if(!paid){e->rifle=true;e->armor=100;e->helmet=true;}
            if(runtime->compact)e->goal.z*=.8f;
        }
    }else{
        strike_objectives_start_round(&runtime->objectives);
        strike_objectives_assign_goals(&runtime->objectives);
    }
    emit_runtime_event(runtime, STRIKE_RUNTIME_ROUND_STARTED, -1, -1, -1,
                       (float)runtime->match.round_no, false,
                       player_spawn, player_spawn, NULL);
}

static void runtime_on_kill(strike_match_runtime *runtime, int killer_id, int victim_id,
                            mv_vec3 victim_position)
{
    int reward = 300;
    if (killer_id == 0) {
        const strike_weapon *weapon = strike_player_weapon_const(&runtime->player);
        if (weapon != NULL) reward = weapon->def.kill_reward;
        if(victim_id>0 && strike_match_runtime_team_of(runtime,victim_id)!=(int)runtime->match.player_team){
            ++runtime->kills;
            ++runtime->round_kills;
        }
    }
    strike_match_runtime_add_money(runtime, killer_id, reward);
    if(runtime->level.map_id!=STRIKE_MAP_BOXES)strike_match_runtime_drop_bomb(runtime, victim_id, victim_position);

    if (victim_id == 0) {
        strike_drop_weapon(runtime,true);
        runtime->player_died_last_round = true;
        emit_runtime_event(runtime, STRIKE_RUNTIME_PLAYER_DIED, killer_id, 0,
                           (int)runtime->match.player_team, 0.0f, false,
                           victim_position, victim_position, NULL);
    } else {
        strike_enemy *victim = runtime_enemy_by_id(runtime, victim_id);
        if (victim != NULL) {
            strike_drop_bot(runtime,(size_t)(victim-runtime->enemies));
            victim->armor = 0.0f;
            victim->helmet = false;
            victim->rifle = false;
            victim->kit = false;
            emit_runtime_event(runtime, STRIKE_RUNTIME_BOT_DIED, killer_id, victim_id,
                               victim->team, 0.0f, false,
                               victim_position, victim_position, NULL);
        }
    }
}

static void runtime_update_bots(strike_match_runtime *runtime, float dt,
                                bool player_shot_noise)
{
    strike_enemy_world world;
    size_t i;
    world.context = &runtime->nav;
    world.raycast = strike_nav_raycast_callback;
    world.move_character = strike_nav_move_callback;
    world.find_path = strike_nav_find_path_callback;

    for (i = 0; i < runtime->enemy_count; ++i) {
        strike_enemy *enemy = &runtime->enemies[i];
        strike_target_info targets[1 + STRIKE_MATCH_MAX_BOTS];
        size_t target_count = 0;
        size_t j;
        strike_enemy_event result;
        if (!strike_enemy_alive(enemy)) continue;

        if (enemy->team != (int)runtime->match.player_team &&
            strike_player_alive(&runtime->player)) {
            float noise = runtime->player.noise;
            if (player_shot_noise && noise < 35.0f) noise = 35.0f;
            targets[target_count].id = 0;
            targets[target_count].pos = runtime->player.pos;
            targets[target_count].eye = strike_player_eye_position(&runtime->player);
            targets[target_count].yaw = runtime->player.yaw;
            targets[target_count].crouching = runtime->player.crouching;
            targets[target_count].noise = noise;
            ++target_count;
        }
        for (j = 0; j < runtime->enemy_count; ++j) {
            const strike_enemy *other = &runtime->enemies[j];
            if (other->team == enemy->team || !strike_enemy_alive(other)) continue;
            if (target_count >= sizeof(targets) / sizeof(targets[0])) break;
            targets[target_count].id = other->id;
            targets[target_count].pos = other->pos;
            targets[target_count].eye = strike_enemy_eye_position(other);
            targets[target_count].yaw = other->yaw;
            targets[target_count].crouching = other->crouching;
            targets[target_count].noise = strike_enemy_noise(other);
            ++target_count;
        }

        /* Проверяем следующий сектор, когда боту некого преследовать.
           Патруль идёт по заранее известным точкам, без подсказки позиции врага. */
        const bool boxes=runtime->level.map_id==STRIKE_MAP_BOXES;
        if(boxes && !enemy->have_last && mv_vec3_length(mv_vec3_sub(enemy->goal,enemy->pos))<1.6f){
            float side=enemy->team==STRIKE_TEAM_ATTACK ? 1.f : -1.f;
            const float scale=runtime->compact?.8f:1;
            if(enemy->goal.z*side< -14*scale){
                enemy->goal=mv_vec3_make(-enemy->goal.x,0,10*side*scale);
            }else if(enemy->goal.z*side>0){
                enemy->goal=mv_vec3_make(enemy->goal.x,0,-10*side*scale);
            }else{
                enemy->goal=mv_vec3_make(enemy->goal.x>0 ? 8.f : -8.f,0,-21*side*scale);
            }
            enemy->repath_timer=0;
        }
        result = strike_enemy_update(enemy, dt, &world, targets, target_count);
        if (!result.fired) continue;
        const char *id=enemy->rifle?(enemy->team==STRIKE_TEAM_ATTACK?"ak47":"m4"):"pistol";
        const strike_weapon_def *gun=strike_weapon_find(&runtime->weapons,id);
        if(gun && result.target_distance>0){
            float d=result.target_distance;
            float retained=1;
            if(!result.hit){
                mv_vec3 dir=mv_vec3_normalize(mv_vec3_sub(result.to,result.from));
                retained=strike_cover_retention(&runtime->level,result.from,dir,d,gun->pen_power);
                if(retained>0)result.to=mv_vec3_add(result.from,mv_vec3_scale(dir,d));
            }
            result.hit=d<=gun->range && retained>0;
            result.damage=strike_hit_damage(gun,result.group,d)*retained;
        }
        ++runtime->bot_shots[i];
        emit_runtime_event(runtime, STRIKE_RUNTIME_BOT_SHOT, enemy->id,
                           result.target_id, enemy->team, result.damage,
                           result.hit, result.from, result.to, NULL);
        if (result.hit) {
            (void)strike_match_runtime_apply_hit(runtime, result.target_id,
                result.damage, enemy->id, enemy->pos, gun?gun->armor_pen:.5f,result.group);
        }
    }
}

bool strike_match_runtime_init(strike_match_runtime *runtime,
                               const strike_settings *settings,
                               const strike_weapon_catalog *catalog,
                               const mv_config *movement_config,
                               uint64_t random_seed,
                               strike_runtime_event_fn event_callback,
                               void *event_context)
{
    mv_config default_movement;
    const mv_config *selected_movement = movement_config;
    if (runtime == NULL || settings == NULL) return false;
    memset(runtime, 0, sizeof(*runtime));
    runtime->settings = *settings;
    strike_settings_clamp(&runtime->settings);
    runtime->event_callback = event_callback;
    runtime->event_context = event_context;
    strike_rng_seed(&runtime->rng, random_seed);

    if (catalog != NULL) runtime->weapons = *catalog;
    else strike_weapon_catalog_default(&runtime->weapons);

    if (selected_movement == NULL) {
        default_movement = mv_config_default();
        selected_movement = &default_movement;
    }

    if (!strike_level_init(&runtime->level, runtime->settings.map, random_seed))
        return false;
    if (!strike_nav_init(&runtime->nav, &runtime->level)) {
        strike_level_destroy(&runtime->level);
        return false;
    }

    strike_player_init(&runtime->player, selected_movement);
    strike_player_set_loadout(&runtime->player, &runtime->weapons, random_seed ^
                              UINT64_C(0xD1B54A32D192ED03));
    strike_economy_init(&runtime->player_wallet, 0);
    strike_match_rules_from_settings(&runtime->rules, &runtime->settings, false);
    strike_match_session_init(&runtime->match);
    strike_match_session_set_payout(&runtime->match, runtime_payout, runtime);

    runtime->initialized = true;
    if (!strike_objectives_init(&runtime->objectives, &runtime->match,
                                &runtime->level, &runtime->player,
                                &runtime->player_wallet, runtime->enemies, 0,
                                random_seed ^ UINT64_C(0x94D049BB133111EB),
                                runtime_objective_event, runtime)) {
        strike_match_runtime_destroy(runtime);
        return false;
    }
    return true;
}

void strike_match_runtime_destroy(strike_match_runtime *runtime)
{
    if (runtime == NULL) return;
    if (runtime->initialized) {
        strike_nav_destroy(&runtime->nav);
        strike_level_destroy(&runtime->level);
    }
    memset(runtime, 0, sizeof(*runtime));
}

bool strike_match_runtime_load_map(strike_match_runtime *runtime, int map_id)
{
    if (runtime == NULL || !runtime->initialized) return false;
    strike_level_destroy(&runtime->level);
    if (!strike_level_init(&runtime->level, map_id, strike_rng_next(&runtime->rng)))
        return false;
    /* Укороченная площадка сохраняет ширину проходов и высоту укрытий. */
    if(map_id==STRIKE_MAP_BOXES && runtime->compact){
        strike_level *l=&runtime->level;
        for(size_t i=0;i<l->box_count;i++){
            l->boxes[i].box.min.z*=.8f;
            l->boxes[i].box.max.z*=.8f;
        }
        for(int i=0;i<5;i++){
            l->attack_spawn[i].z*=.8f;
            l->defense_spawn[i].z*=.8f;
        }
        l->push_zone.pos.z*=.8f;
    }
    if (!strike_nav_rebuild(&runtime->nav)) return false;
    runtime->settings.map = (int)runtime->level.map_id;
    runtime->objectives.level = &runtime->level;
    return true;
}

static void target_tick(strike_match_runtime *r,float dt)
{
    r->training_time+=dt;
    for(int i=0;i<5;i++){
        strike_enemy *e=&r->enemies[i];
        float t=r->training_time+(float)i;
        mv_vec3 p=mv_vec3_make((float)(i-2)*4+(i%2?1.8f*sinf(t*1.65f):0),0,13-(float)i*7);
        if(!strike_enemy_alive(e)){
            r->respawn[i]+=dt;
            if(r->respawn[i]<.65f)continue;
            strike_enemy_respawn(e,p,RUNTIME_PI);
            r->respawn[i]=0;
        }
        e->pos=p;
        e->armor=0;e->helmet=false;
        e->hit_flash=fmaxf(0,e->hit_flash-dt);
    }
    strike_weapon *w=strike_player_weapon(&r->player);
    if(w && !w->def.melee)w->reserve=w->def.mag_size*3;
}

bool strike_match_runtime_start(strike_match_runtime *runtime)
{
    static const float difficulty_skill[3] = {0.7f, 1.0f, 1.35f};
    size_t i;
    int id = 1;
    const bool boxes=runtime && runtime->settings.map==STRIKE_MAP_BOXES;
    const int ally_bots = boxes ? 4 : runtime != NULL ? runtime->settings.ally_bots : 0;
    const int enemy_bots = boxes ? 5 : runtime != NULL ? runtime->settings.enemy_bots : 0;
    const float skill = runtime != NULL ?
        difficulty_skill[(runtime->settings.difficulty < 0 || runtime->settings.difficulty > 2) ?
                         1 : runtime->settings.difficulty] : 1.0f;
    if (runtime == NULL || !runtime->initialized) return false;
    if ((size_t)(ally_bots + enemy_bots) > STRIKE_MATCH_MAX_BOTS) return false;
    if (!strike_match_runtime_load_map(runtime, runtime->settings.map)) return false;

    runtime->enemy_count = 0;
    for (i = 0; i < (size_t)ally_bots; ++i) {
        strike_enemy_init(&runtime->enemies[runtime->enemy_count],
                          mv_vec3_make(0.0f, 0.0f, 0.0f), skill,
                          runtime->settings.side == 0 ? STRIKE_TEAM_ATTACK : STRIKE_TEAM_DEFEND,
                          id++, strike_rng_next(&runtime->rng));
        ++runtime->enemy_count;
    }
    for (i = 0; i < (size_t)enemy_bots; ++i) {
        strike_enemy_init(&runtime->enemies[runtime->enemy_count],
                          mv_vec3_make(0.0f, 0.0f, 0.0f), skill,
                          runtime->settings.side == 0 ? STRIKE_TEAM_DEFEND : STRIKE_TEAM_ATTACK,
                          id++, strike_rng_next(&runtime->rng));
        ++runtime->enemy_count;
    }

    strike_match_rules rules=runtime->rules;
    if(boxes){
        rules.freeze_time=6;
        rules.round_time=60;
        rules.round_end_time=2;
        memset(runtime->box_loadout,0,sizeof runtime->box_loadout);
        for(i=0;i<runtime->weapons.count;i++){
            if(!strcmp(runtime->weapons.items[i].id,"ak47"))runtime->box_loadout[0]=(int)i+1;
        }
        runtime->box_loadout[2]=runtime->preferred_knife;
    }
    runtime->match.payout_context = runtime;
    if (!strike_match_session_start(&runtime->match,
            boxes ? STRIKE_MODE_DEFUSAL : (strike_game_mode)runtime->settings.mode,
            runtime->settings.side == 0 ? STRIKE_TEAM_ATTACK : STRIKE_TEAM_DEFEND,
            boxes ? 13 : runtime->settings.rounds_to_win, &rules)) return false;

    strike_economy_init(&runtime->player_wallet, runtime->rules.start_money);
    strike_player_reset_loadout(&runtime->player);
    runtime->kills = 0;
    runtime->player_died_last_round = true;
    runtime->started = true;
    runtime->objectives.enemies = runtime->enemies;
    runtime->objectives.enemy_count = runtime->enemy_count;
    runtime_start_world_round(runtime);
    if(runtime->level.map_id==STRIKE_MAP_RANGE){
        runtime->match.phase=STRIKE_MATCH_LIVE;
        runtime->training_time=0;
        strike_player_reset(&runtime->player,mv_vec3_make(0,0,23));
        runtime->player.yaw=0;
        runtime->enemy_count=5;
        for(i=0;i<5;i++){
            strike_enemy_init(&runtime->enemies[i],mv_vec3_make(0,0,0),1,
                 runtime->match.player_team==STRIKE_TEAM_ATTACK?STRIKE_TEAM_DEFEND:STRIKE_TEAM_ATTACK,
                 (int)i+1,strike_rng_next(&runtime->rng));
            runtime->respawn[i]=0;
        }
        target_tick(runtime,0);
    }
    return true;
}

void strike_match_runtime_update(strike_match_runtime *runtime, float dt,
                                 bool use_held, bool buy_open,
                                 bool player_shot_noise)
{
    strike_match_phase phase_before;
    strike_match_update_event update_event;
    if (runtime == NULL || !runtime->started || !isfinite(dt) || dt <= 0.0f)
        return;

    if(runtime->level.map_id==STRIKE_MAP_RANGE){
        if(!buy_open)target_tick(runtime,dt);
        return;
    }
    if(runtime->duel)return;
    const bool boxes=runtime->level.map_id==STRIKE_MAP_BOXES;
    strike_match_session *m=&runtime->match;
    if(boxes && m->phase==STRIKE_MATCH_ROUND_END && m->round_no==24 &&
       m->match_winner<0 && m->phase_time<=dt){
        m->phase=STRIKE_MATCH_OVER;
        m->phase_time=0;
        return;
    }
    phase_before = runtime->match.phase;
    update_event = strike_match_session_update(&runtime->match, dt);
    if (update_event == STRIKE_MATCH_UPDATE_NEXT_ROUND) {
        if(boxes && m->round_no==13){
            int old=m->score_attack;
            m->score_attack=m->score_defend;
            m->score_defend=old;
            m->player_team=m->player_team==STRIKE_TEAM_ATTACK ? STRIKE_TEAM_DEFEND : STRIKE_TEAM_ATTACK;
            for(size_t i=0;i<runtime->enemy_count;i++)runtime->enemies[i].team=1-runtime->enemies[i].team;
        }
        runtime_start_world_round(runtime);
        return;
    }
    if (update_event == STRIKE_MATCH_UPDATE_MATCH_OVER) return;
    if (update_event == STRIKE_MATCH_UPDATE_LIVE_STARTED) {
        runtime->player.frozen = false;
        return;
    }

    if (runtime->match.phase == STRIKE_MATCH_LIVE && phase_before == STRIKE_MATCH_LIVE) {
        runtime_update_bots(runtime, dt, player_shot_noise);
        if(boxes){
            int a=strike_match_runtime_alive_count(runtime,STRIKE_TEAM_ATTACK);
            int d=strike_match_runtime_alive_count(runtime,STRIKE_TEAM_DEFEND);
            if(!a || !d || m->round_time<=0){
                strike_match_session_end_round(m,a>d ? STRIKE_TEAM_ATTACK : STRIKE_TEAM_DEFEND,
                    a && d ? "time" : "elimination");
            }
        }else strike_objectives_update(&runtime->objectives, dt, use_held, buy_open);
        if (runtime->match.phase == STRIKE_MATCH_ROUND_END) {
            runtime->player.frozen = false;
            emit_runtime_event(runtime, STRIKE_RUNTIME_ROUND_ENDED, -1, -1,
                               runtime->match.round_winner,
                               (float)runtime->match.round_winner, false,
                               runtime->player.pos, runtime->player.pos,
                               runtime->match.round_reason);
        }
    }
}

int strike_match_runtime_team_of(const strike_match_runtime *runtime, int actor_id)
{
    const strike_enemy *enemy;
    if (runtime == NULL) return -1;
    if (actor_id == 0) return (int)runtime->match.player_team;
    enemy = runtime_enemy_by_id_const(runtime, actor_id);
    return enemy != NULL ? enemy->team : -1;
}

int strike_match_runtime_alive_count(const strike_match_runtime *runtime, strike_team team)
{
    int count = 0;
    size_t i;
    if (runtime == NULL || !runtime->started) return 0;
    if (runtime->match.player_team == team && strike_player_alive(&runtime->player)) ++count;
    for (i = 0; i < runtime->enemy_count; ++i)
        if (runtime->enemies[i].team == (int)team &&
            strike_enemy_alive(&runtime->enemies[i])) ++count;
    return count;
}

void strike_match_runtime_add_money(strike_match_runtime *runtime,
                                    int actor_id, int amount)
{
    strike_enemy *enemy;
    if (runtime == NULL) return;
    if (actor_id == 0) {
        strike_economy_add(&runtime->player_wallet, amount);
        return;
    }
    enemy = runtime_enemy_by_id(runtime, actor_id);
    if (enemy != NULL) {
        long long value = (long long)enemy->money + (long long)amount;
        if (value < 0) value = 0;
        if (value > RUNTIME_MONEY_CAP) value = RUNTIME_MONEY_CAP;
        enemy->money = (int)value;
    }
}

bool strike_match_runtime_apply_damage(strike_match_runtime *runtime,
                                       int victim_id, float damage,
                                       int attacker_id, mv_vec3 from,
                                       float armor_penetration)
{
    return strike_match_runtime_apply_hit(runtime,victim_id,damage,attacker_id,from,
                                          armor_penetration,HIT_CHEST);
}

float strike_hit_damage(const strike_weapon_def *w,strike_hitgroup group,float distance)
{
    float mul=w->chest_mul;
    switch(group){
        case HIT_HEAD: mul=w->head_mul; break;
        case HIT_STOMACH: mul=w->stomach_mul; break;
        case HIT_ARM_L: case HIT_ARM_R: mul=w->arm_mul; break;
        case HIT_LEG_L: case HIT_LEG_R: mul=w->leg_mul; break;
        default: break;
    }
    return w->damage*mul*(w->melee?1:powf(w->range_mod,distance/12.5f));
}

static float absorb(float *armor,bool helmet,strike_hitgroup group,float damage,float pen)
{
    if(*armor<=0 || (group==HIT_HEAD && !helmet) ||
       group==HIT_LEG_L || group==HIT_LEG_R)return damage;
    float used=fminf(*armor,damage*(1-pen));
    *armor-=used;
    return damage-used;
}

/* Потеря до 40% предельной скорости с восстановлением за 0,2 с, повторный удар не складывает штрафы. */
static float hit_slow(float current,float hp_loss)
{
    return fmaxf(current,fminf(.4f,.01f*hp_loss));
}

bool strike_match_runtime_apply_hit(strike_match_runtime *runtime,int victim_id,float damage,
                                    int attacker_id,mv_vec3 from,float armor_penetration,
                                    strike_hitgroup group)
{
    bool killed = false;
    if (runtime == NULL || !runtime->started || !isfinite(armor_penetration) || !isfinite(damage) || damage <= 0.0f)
        return false;
    armor_penetration = clamp_float(armor_penetration, 0.0f, 1.0f);

    if (victim_id == 0) {
        float applied = damage;
        if (!strike_player_alive(&runtime->player)) return false;
        applied=absorb(&runtime->player.armor,runtime->player.helmet,group,damage,armor_penetration);
        strike_player_take_damage(&runtime->player, applied);
        if (!runtime->duel && applied>0 && strike_player_alive(&runtime->player)) {
            runtime->player.slow=hit_slow(runtime->player.slow,applied);
            float angle=runtime->player.hurt_scale*fminf(1,applied/30.0f);
            strike_player_add_punch(&runtime->player,(strike_vec2){angle,0});
        }
        emit_runtime_event(runtime, STRIKE_RUNTIME_PLAYER_HURT, attacker_id, 0,
                           (int)runtime->match.player_team, applied, false,
                           from, runtime->player.pos, NULL);
        if (!strike_player_alive(&runtime->player)) {
            killed = true;
            runtime_on_kill(runtime, attacker_id, 0, runtime->player.pos);
        }
        return killed;
    }

    {
        strike_enemy *victim = runtime_enemy_by_id(runtime, victim_id);
        if (victim == NULL || !strike_enemy_alive(victim)) return false;
        damage=absorb(&victim->armor,victim->helmet,group,damage,armor_penetration);
        killed = strike_enemy_take_damage(victim, damage, from);
        if(!runtime->duel && !killed && damage>0)victim->slow=hit_slow(victim->slow,damage);
        if (killed) runtime_on_kill(runtime, attacker_id, victim_id, victim->pos);
        return killed;
    }
}

void strike_match_runtime_drop_bomb(strike_match_runtime *runtime,
                                    int victim_id, mv_vec3 position)
{
    if (runtime == NULL) return;
    strike_objectives_drop_bomb(&runtime->objectives, victim_id, position);
}
