#include "Game/economy.h"

#include <assert.h>
#include <stdio.h>

static void setup_player(strike_player *player, strike_weapon_catalog *catalog)
{
    strike_weapon_catalog_default(catalog);
    strike_player_init(player, NULL);
    strike_player_set_loadout(player, catalog, 1234u);
    strike_player_reset(player, mv_vec3_make(0.0f, 0.0f, 0.0f));
}

static void test_wallet(void)
{
    strike_economy wallet;
    strike_economy_init(&wallet, 20000);
    assert(wallet.money == STRIKE_ECONOMY_MAX_MONEY);
    strike_economy_add(&wallet, -17000);
    assert(wallet.money == 0);
    strike_economy_add(&wallet, 600);
    assert(wallet.money == 600);
    assert(!strike_economy_spend(&wallet, 601));
    assert(strike_economy_spend(&wallet, 600));
    assert(wallet.money == 0);
    assert(!strike_economy_spend(&wallet, -1));
    strike_economy_add(NULL, 10);
    assert(!strike_economy_spend(NULL, 1));
}

static void test_weapon_purchase(void)
{
    strike_player player;
    strike_weapon_catalog catalog;
    strike_economy wallet;
    setup_player(&player, &catalog);

    strike_economy_init(&wallet, 4000);
    assert(strike_economy_try_buy(&wallet, &player, &catalog, 0, true, false,
                                  STRIKE_TEAM_ATTACK, STRIKE_MODE_DEFUSAL) == STRIKE_BUY_OK);
    assert(wallet.money == 1300);
    assert(player.owned[0]);
    assert(player.weapons[player.current].def.id[0] != '\0');

    /* Original Game::tryBuy checks funds before the owned flag. */
    assert(strike_economy_try_buy(&wallet, &player, &catalog, 0, true, false,
                                  STRIKE_TEAM_ATTACK, STRIKE_MODE_DEFUSAL) == STRIKE_BUY_NOT_ENOUGH_MONEY);
    strike_economy_add(&wallet, 2200);
    assert(strike_economy_try_buy(&wallet, &player, &catalog, 0, true, false,
                                  STRIKE_TEAM_ATTACK, STRIKE_MODE_DEFUSAL) == STRIKE_BUY_ALREADY_OWNED);
    assert(wallet.money == 3500);

    /* The second default rifle is defender-only in offline matches. */
    assert(strike_economy_try_buy(&wallet, &player, &catalog, 1, true, false,
                                  STRIKE_TEAM_ATTACK, STRIKE_MODE_DEFUSAL) == STRIKE_BUY_NOT_ALLOWED_FOR_TEAM);
    assert(strike_economy_try_buy(&wallet, &player, &catalog, 1, true, true,
                                  STRIKE_TEAM_ATTACK, STRIKE_MODE_DEFUSAL) == STRIKE_BUY_OK);
    assert(player.owned[1]);
    assert(!player.owned[0]); /* Same primary slot is replaced. */

    assert(strike_economy_try_buy(&wallet, &player, &catalog, 99, true, true,
                                  STRIKE_TEAM_ATTACK, STRIKE_MODE_DEFUSAL) == STRIKE_BUY_INVALID_ITEM);
    assert(strike_economy_try_buy(&wallet, &player, &catalog, 0, false, true,
                                  STRIKE_TEAM_ATTACK, STRIKE_MODE_DEFUSAL) == STRIKE_BUY_NOT_FREEZE);
    player.hp = 0.0f;
    assert(strike_economy_try_buy(&wallet, &player, &catalog, 2, true, true,
                                  STRIKE_TEAM_ATTACK, STRIKE_MODE_DEFUSAL) == STRIKE_BUY_PLAYER_DEAD);
}

static void test_armor_and_kit(void)
{
    strike_player player;
    strike_weapon_catalog catalog;
    strike_economy wallet;
    setup_player(&player, &catalog);
    strike_economy_init(&wallet, 1000);

    assert(strike_economy_try_buy(&wallet, &player, &catalog, STRIKE_BUY_ARMOR, true, false,
                                  STRIKE_TEAM_DEFEND, STRIKE_MODE_DEFUSAL) == STRIKE_BUY_OK);
    assert(player.armor == 100.0f && wallet.money == 350);
    assert(strike_economy_try_buy(&wallet, &player, &catalog, STRIKE_BUY_ARMOR, true, false,
                                  STRIKE_TEAM_DEFEND, STRIKE_MODE_DEFUSAL) == STRIKE_BUY_NOT_ENOUGH_MONEY);
    strike_economy_add(&wallet, 1000);
    assert(strike_economy_try_buy(&wallet, &player, &catalog, STRIKE_BUY_ARMOR, true, false,
                                  STRIKE_TEAM_DEFEND, STRIKE_MODE_DEFUSAL) == STRIKE_BUY_ALREADY_HAS_ARMOR);

    assert(strike_economy_try_buy(&wallet, &player, &catalog, STRIKE_BUY_DEFUSE_KIT, true, false,
                                  STRIKE_TEAM_ATTACK, STRIKE_MODE_DEFUSAL) == STRIKE_BUY_INVALID_ITEM);
    assert(strike_economy_try_buy(&wallet, &player, &catalog, STRIKE_BUY_DEFUSE_KIT, true, true,
                                  STRIKE_TEAM_DEFEND, STRIKE_MODE_DEFUSAL) == STRIKE_BUY_INVALID_ITEM);
    assert(strike_economy_try_buy(&wallet, &player, &catalog, STRIKE_BUY_DEFUSE_KIT, true, false,
                                  STRIKE_TEAM_DEFEND, STRIKE_MODE_PUSH) == STRIKE_BUY_INVALID_ITEM);
    assert(strike_economy_try_buy(&wallet, &player, &catalog, STRIKE_BUY_DEFUSE_KIT, true, false,
                                  STRIKE_TEAM_DEFEND, STRIKE_MODE_DEFUSAL) == STRIKE_BUY_OK);
    assert(player.kit);
    assert(strike_economy_try_buy(&wallet, &player, &catalog, STRIKE_BUY_DEFUSE_KIT, true, false,
                                  STRIKE_TEAM_DEFEND, STRIKE_MODE_DEFUSAL) == STRIKE_BUY_ALREADY_HAS_KIT);
}

static void test_bot_purchase(void)
{
    strike_enemy bot;
    strike_rng rng;
    unsigned bought;

    strike_rng_seed(&rng, 1u);
    strike_enemy_init(&bot, mv_vec3_make(0.0f, 0.0f, 0.0f), 1.0f,
                      STRIKE_TEAM_ATTACK, 1, 2u);
    bot.money = 4000;
    bought = strike_economy_bot_buy(&bot, STRIKE_MODE_DEFUSAL, &rng);
    assert((bought & STRIKE_BOT_BOUGHT_RIFLE) != 0u);
    assert((bought & STRIKE_BOT_BOUGHT_ARMOR) != 0u);
    assert((bought & STRIKE_BOT_BOUGHT_KIT) == 0u);
    assert(bot.money == 650);
    assert(bot.rifle && bot.armor == 100.0f && !bot.kit);

    strike_enemy_init(&bot, mv_vec3_make(0.0f, 0.0f, 0.0f), 1.0f,
                      STRIKE_TEAM_DEFEND, 2, 3u);
    bot.money = 4500;
    bought = strike_economy_bot_buy(&bot, STRIKE_MODE_DEFUSAL, &rng);
    assert((bought & STRIKE_BOT_BOUGHT_RIFLE) != 0u);
    assert((bought & STRIKE_BOT_BOUGHT_ARMOR) != 0u);
    assert(bot.money == 350 || bot.money == 750);
    assert(bot.rifle && bot.armor == 100.0f);
    if ((bought & STRIKE_BOT_BOUGHT_KIT) != 0u) assert(bot.kit);

    assert(strike_economy_bot_buy(NULL, STRIKE_MODE_DEFUSAL, &rng) == 0u);
}

int main(void)
{
    test_wallet();
    test_weapon_purchase();
    test_armor_and_kit();
    test_bot_purchase();
    puts("economy_test: all checks passed");
    return 0;
}
