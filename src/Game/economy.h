#ifndef STRIKE_GAME_ECONOMY_H
#define STRIKE_GAME_ECONOMY_H

#include <stdbool.h>
#include <stdint.h>

#include "Engine/match_rules.h"
#include "Game/enemy.h"
#include "Game/player.h"

#ifdef __cplusplus
extern "C" {
#endif

#define STRIKE_ECONOMY_MAX_MONEY 16000
#define STRIKE_BUY_ARMOR (-1)
#define STRIKE_BUY_DEFUSE_KIT (-2)
#define STRIKE_BUY_HELMET (-3)
#define STRIKE_BUY_FULL (-4)

int strike_gear_cost(const strike_player *player,int item);

typedef enum strike_team {
    STRIKE_TEAM_ATTACK = 0,
    STRIKE_TEAM_DEFEND = 1
} strike_team;

typedef enum strike_buy_result {
    STRIKE_BUY_OK = 0,
    STRIKE_BUY_NOT_FREEZE,
    STRIKE_BUY_PLAYER_DEAD,
    STRIKE_BUY_INVALID_ITEM,
    STRIKE_BUY_ALREADY_OWNED,
    STRIKE_BUY_NOT_ALLOWED_FOR_TEAM,
    STRIKE_BUY_NOT_ENOUGH_MONEY,
    STRIKE_BUY_ALREADY_HAS_ARMOR,
    STRIKE_BUY_ALREADY_HAS_KIT,
    STRIKE_BUY_NO_DROP_SPACE
} strike_buy_result;

enum {
    STRIKE_BOT_BOUGHT_RIFLE = 1u << 0,
    STRIKE_BOT_BOUGHT_HELMET = 1u << 3,
    STRIKE_BOT_BOUGHT_ARMOR = 1u << 1,
    STRIKE_BOT_BOUGHT_KIT = 1u << 2
};

typedef struct strike_economy {
    int money;
} strike_economy;

void strike_economy_init(strike_economy *economy, int initial_money);
void strike_economy_add(strike_economy *economy, int amount);
bool strike_economy_spend(strike_economy *economy, int amount);

/* Mirrors Game::tryBuy. item >= 0 is a weapon index, -1 armor, -2 defuse kit. */
strike_buy_result strike_economy_try_buy(strike_economy *economy,
                                         strike_player *player,
                                         const strike_weapon_catalog *catalog,
                                         int item,
                                         bool freeze_phase,
                                         bool multiplayer,
                                         strike_team team,
                                         strike_game_mode mode);

/* Mirrors Game::botBuy. The RNG controls the original 60% defender kit chance. */
unsigned strike_economy_bot_buy(strike_enemy *enemy,
                               strike_game_mode mode,
                               strike_rng *rng);

#ifdef __cplusplus
}
#endif
#endif
