#include "Game/economy.h"

#include <stddef.h>
#include <math.h>

/* Цена ремонта округляется вверх до целого доллара. */
int strike_gear_cost(const strike_player *p,int item)
{
    int repair=(int)ceilf(6.5f*(100-fminf(100,fmaxf(0,p->armor))));
    int helmet=p->helmet?0:350;
    if(item==STRIKE_BUY_ARMOR)return repair;
    if(item==STRIKE_BUY_HELMET)return helmet;
    if(item==STRIKE_BUY_FULL)return repair+helmet;
    return 0;
}

void strike_economy_init(strike_economy *economy, int initial_money)
{
    if (economy == NULL) return;
    economy->money = initial_money;
    if (economy->money < 0) economy->money = 0;
    if (economy->money > STRIKE_ECONOMY_MAX_MONEY)
        economy->money = STRIKE_ECONOMY_MAX_MONEY;
}

void strike_economy_add(strike_economy *economy, int amount)
{
    long long value;
    if (economy == NULL) return;
    value = (long long)economy->money + (long long)amount;
    if (value < 0) value = 0;
    if (value > STRIKE_ECONOMY_MAX_MONEY) value = STRIKE_ECONOMY_MAX_MONEY;
    economy->money = (int)value;
}

bool strike_economy_spend(strike_economy *economy, int amount)
{
    if (economy == NULL || amount < 0 || economy->money < amount) return false;
    economy->money -= amount;
    return true;
}

static bool weapon_allowed_for_team(const strike_weapon_def *definition,
                                    strike_team team)
{
    if (definition->team == 1 && team != STRIKE_TEAM_ATTACK) return false;
    if (definition->team == 2 && team != STRIKE_TEAM_DEFEND) return false;
    return true;
}

strike_buy_result strike_economy_try_buy(strike_economy *economy,
                                         strike_player *player,
                                         const strike_weapon_catalog *catalog,
                                         int item,
                                         bool freeze_phase,
                                         bool multiplayer,
                                         strike_team team,
                                         strike_game_mode mode)
{
    if (economy == NULL || player == NULL || catalog == NULL)
        return STRIKE_BUY_INVALID_ITEM;
    if (!freeze_phase) return STRIKE_BUY_NOT_FREEZE;
    if (!strike_player_alive(player)) return STRIKE_BUY_PLAYER_DEAD;

    if (item >= 0) {
        const strike_weapon_def *definition;
        if ((size_t)item >= catalog->count ||
            (size_t)item >= player->weapon_count) return STRIKE_BUY_INVALID_ITEM;
        definition = &catalog->items[item];
        if (definition->price <= 0) return STRIKE_BUY_INVALID_ITEM;
        if (economy->money < definition->price)
            return STRIKE_BUY_NOT_ENOUGH_MONEY;
        if (player->owned[item]) return STRIKE_BUY_ALREADY_OWNED;
        if (!multiplayer && !weapon_allowed_for_team(definition, team))
            return STRIKE_BUY_NOT_ALLOWED_FOR_TEAM;

        if (!strike_economy_spend(economy, definition->price))
            return STRIKE_BUY_NOT_ENOUGH_MONEY;
        strike_player_give_weapon(player, item);
        return STRIKE_BUY_OK;
    }

    if (item==STRIKE_BUY_ARMOR || item==STRIKE_BUY_HELMET || item==STRIKE_BUY_FULL) {
        if(item==STRIKE_BUY_HELMET && player->armor<=0)return STRIKE_BUY_INVALID_ITEM;
        int cost=strike_gear_cost(player,item);
        if(!cost){
            if(item==STRIKE_BUY_ARMOR && economy->money<650)return STRIKE_BUY_NOT_ENOUGH_MONEY;
            return STRIKE_BUY_ALREADY_HAS_ARMOR;
        }
        if(!strike_economy_spend(economy,cost))return STRIKE_BUY_NOT_ENOUGH_MONEY;
        if(item!=STRIKE_BUY_HELMET)player->armor=100;
        if(item!=STRIKE_BUY_ARMOR)player->helmet=true;
        return STRIKE_BUY_OK;
    }

    if (item != STRIKE_BUY_DEFUSE_KIT || multiplayer ||
        mode != STRIKE_MODE_DEFUSAL || team != STRIKE_TEAM_DEFEND)
        return STRIKE_BUY_INVALID_ITEM;
    if (economy->money < 400) return STRIKE_BUY_NOT_ENOUGH_MONEY;
    if (player->kit) return STRIKE_BUY_ALREADY_HAS_KIT;
    if (!strike_economy_spend(economy, 400))
        return STRIKE_BUY_NOT_ENOUGH_MONEY;
    player->kit = true;
    return STRIKE_BUY_OK;
}

unsigned strike_economy_bot_buy(strike_enemy *enemy,
                               strike_game_mode mode,
                               strike_rng *rng)
{
    unsigned purchases = 0u;
    int rifle_cost;
    if (enemy == NULL) return 0u;

    rifle_cost = enemy->team == STRIKE_TEAM_ATTACK ? 2700 : 3100;
    if (!enemy->rifle && enemy->money >= rifle_cost) {
        enemy->money -= rifle_cost;
        enemy->rifle = true;
        purchases |= STRIKE_BOT_BOUGHT_RIFLE;
    }
    if (enemy->armor <= 0.0f &&
        enemy->money >= 650 + (enemy->rifle ? 0 : 400)) {
        enemy->money -= 650;
        enemy->armor = 100.0f;
        purchases |= STRIKE_BOT_BOUGHT_ARMOR;
    }
    if (mode == STRIKE_MODE_DEFUSAL &&
        enemy->team == STRIKE_TEAM_DEFEND && !enemy->kit &&
        enemy->money >= 400 && rng != NULL &&
        strike_rng_range(rng, 0.0f, 1.0f) < 0.6f) {
        enemy->money -= 400;
        enemy->kit = true;
        purchases |= STRIKE_BOT_BOUGHT_KIT;
    }
    if(enemy->armor>0 && !enemy->helmet && enemy->money>=800){
        enemy->money-=350;
        enemy->helmet=true;
        purchases|=STRIKE_BOT_BOUGHT_HELMET;
    }
    return purchases;
}
