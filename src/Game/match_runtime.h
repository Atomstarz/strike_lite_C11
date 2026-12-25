#ifndef STRIKE_GAME_MATCH_RUNTIME_H
#define STRIKE_GAME_MATCH_RUNTIME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "Engine/match_session.h"
#include "Engine/settings.h"
#include "Game/economy.h"
#include "Game/nav.h"
#include "Game/objectives.h"

#ifdef __cplusplus
extern "C" {
#endif

#define STRIKE_MATCH_MAX_BOTS 9
#define STRIKE_DROP_CAP 32
typedef struct strike_drop {
    bool active;
    int id,mag,reserve;
    mv_vec3 pos;
    float yaw;
} strike_drop;

typedef enum strike_runtime_event_type {
    STRIKE_RUNTIME_ROUND_STARTED = 0,
    STRIKE_RUNTIME_ROUND_ENDED,
    STRIKE_RUNTIME_BOT_SHOT,
    STRIKE_RUNTIME_PLAYER_HURT,
    STRIKE_RUNTIME_PLAYER_DIED,
    STRIKE_RUNTIME_BOT_DIED,
    STRIKE_RUNTIME_OBJECTIVE
} strike_runtime_event_type;

typedef struct strike_runtime_event {
    strike_runtime_event_type type;
    int actor_id;
    int target_id;
    int team;
    float value;
    bool hit;
    mv_vec3 from;
    mv_vec3 to;
    const char *text;
    strike_objective_event objective;
} strike_runtime_event;

typedef void (*strike_runtime_event_fn)(void *context,
                                        const strike_runtime_event *event);

typedef struct strike_match_runtime {
    strike_settings settings;
    strike_match_rules rules;
    strike_match_session match;
    strike_objectives objectives;

    strike_player player;
    strike_economy player_wallet;
    strike_enemy enemies[STRIKE_MATCH_MAX_BOTS];
    size_t enemy_count;
    strike_weapon_catalog weapons;

    strike_level level;
    strike_nav nav;
    strike_rng rng;

    bool initialized;
    bool started;
    bool player_died_last_round;
    int preferred_knife; /* index + 1, zero uses the default */
    bool duel;
    float training_time, respawn[5];
    strike_drop drops[STRIKE_DROP_CAP];
    int bot_shots[STRIKE_MATCH_MAX_BOTS];
    int kills,round_kills;
    int refund[STRIKE_PLAYER_MAX_WEAPONS]; /* Цена только своей покупки текущего раунда. */
    bool box_economy, compact;
    int box_loadout[3]; /* индекс оружия + 1 для каждого слота */
    strike_runtime_event_fn event_callback;
    void *event_context;
} strike_match_runtime;

bool strike_match_runtime_sell(strike_match_runtime *runtime,int item);
int strike_refund_price(const strike_match_runtime *runtime,int item);
bool strike_drop_weapon(strike_match_runtime *runtime,bool death);
void strike_drop_bot(strike_match_runtime *runtime,size_t index);
int strike_near_drop(const strike_match_runtime *runtime);
bool strike_pickup_weapon(strike_match_runtime *runtime);

/*
 * Initializes the headless C11 match runtime. It owns its Level/Nav buffers,
 * player, bot roster, economy and objective state. Renderer/audio/input remain
 * external systems and communicate through event_callback.
 * Passing NULL for catalog or movement_config selects built-in defaults.
 */
bool strike_match_runtime_init(strike_match_runtime *runtime,
                               const strike_settings *settings,
                               const strike_weapon_catalog *catalog,
                               const mv_config *movement_config,
                               uint64_t random_seed,
                               strike_runtime_event_fn event_callback,
                               void *event_context);
void strike_match_runtime_destroy(strike_match_runtime *runtime);

bool strike_match_runtime_start(strike_match_runtime *runtime);
bool strike_match_runtime_load_map(strike_match_runtime *runtime, int map_id);

/* One match tick. Bots update before objective resolution, like GameMatch.cpp. */
void strike_match_runtime_update(strike_match_runtime *runtime, float dt,
                                 bool use_held, bool buy_open,
                                 bool player_shot_noise);

/* Economy, roster lookup and damage entry points for the input/weapon layer. */
strike_buy_result strike_match_runtime_try_buy(strike_match_runtime *runtime,
                                                int item);
int strike_match_runtime_team_of(const strike_match_runtime *runtime, int actor_id);
int strike_match_runtime_alive_count(const strike_match_runtime *runtime,
                                     strike_team team);
void strike_match_runtime_add_money(strike_match_runtime *runtime,
                                    int actor_id, int amount);
float strike_hit_damage(const strike_weapon_def *weapon,strike_hitgroup group,float distance);
bool strike_match_runtime_apply_hit(strike_match_runtime *runtime,int victim_id,float damage,
                                    int attacker_id,mv_vec3 from,float penetration,strike_hitgroup group);
bool strike_match_runtime_apply_damage(strike_match_runtime *runtime,
                                       int victim_id, float damage,
                                       int attacker_id, mv_vec3 from,
                                       float armor_penetration);
void strike_match_runtime_drop_bomb(strike_match_runtime *runtime,
                                    int victim_id, mv_vec3 position);

#ifdef __cplusplus
}
#endif
#endif
