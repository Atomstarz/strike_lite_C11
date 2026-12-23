#ifndef STRIKE_GAME_OBJECTIVES_H
#define STRIKE_GAME_OBJECTIVES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "Engine/match_session.h"
#include "Game/enemy.h"
#include "Game/level.h"
#include "Game/player.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum strike_bomb_state {
    STRIKE_BOMB_CARRIED = 0,
    STRIKE_BOMB_DROPPED,
    STRIKE_BOMB_PLANTED,
    STRIKE_BOMB_DEFUSED,
    STRIKE_BOMB_EXPLODED
} strike_bomb_state;

typedef enum strike_objective_event_type {
    STRIKE_OBJECTIVE_BOMB_PICKED_UP = 0,
    STRIKE_OBJECTIVE_BOMB_PLANTED,
    STRIKE_OBJECTIVE_BOMB_BEEP,
    STRIKE_OBJECTIVE_BOMB_DEFUSED,
    STRIKE_OBJECTIVE_BOMB_EXPLODED,
    STRIKE_OBJECTIVE_ZONE_CAPTURED,
    STRIKE_OBJECTIVE_CORE_DAMAGED
} strike_objective_event_type;

typedef struct strike_objective_event {
    strike_objective_event_type type;
    int actor_id;
    float value;
    mv_vec3 from;
    mv_vec3 to;
} strike_objective_event;

typedef void (*strike_objective_event_fn)(void *context,
                                          const strike_objective_event *event);

typedef struct strike_objectives {
    strike_match_session *match;
    strike_level *level;
    strike_player *player;
    strike_economy *player_wallet;
    strike_enemy *enemies;
    size_t enemy_count;

    strike_rng rng;
    strike_bomb_state bomb_state;
    int bomb_carrier;
    int bomb_site;
    int defuser;
    mv_vec3 bomb_position;
    float bomb_timer;
    float plant_progress;
    float defuse_progress;
    float beep_timer;
    float capture_progress;
    float core_hp;

    strike_objective_event_fn event_callback;
    void *event_context;
} strike_objectives;

bool strike_objectives_init(strike_objectives *objectives,
                            strike_match_session *match,
                            strike_level *level,
                            strike_player *player,
                            strike_economy *player_wallet,
                            strike_enemy *enemies,
                            size_t enemy_count,
                            uint64_t random_seed,
                            strike_objective_event_fn event_callback,
                            void *event_context);

/* Resets per-round objective state and selects the initial attacker bomb carrier. */
void strike_objectives_start_round(strike_objectives *objectives);
void strike_objectives_assign_goals(strike_objectives *objectives);

/* use_held mirrors the original E/use hold; buy_open disables player interactions. */
void strike_objectives_update(strike_objectives *objectives, float dt,
                              bool use_held, bool buy_open);

/* Used by the player weapon/raycast layer when a shot hits the base core. */
float strike_objectives_damage_core(strike_objectives *objectives, float damage,
                                    int attacker_id);

/* Called when the current bomb carrier dies. */
void strike_objectives_drop_bomb(strike_objectives *objectives, int victim_id,
                                 mv_vec3 position);

bool strike_objectives_bomb_planted(const strike_objectives *objectives);

#ifdef __cplusplus
}
#endif
#endif
