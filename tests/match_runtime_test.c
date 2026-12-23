#include "Game/match_runtime.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

struct runtime_log { int rounds_started; int rounds_ended; int bot_shots; int deaths; };

static void record_runtime_event(void *context, const strike_runtime_event *event)
{
    struct runtime_log *log = (struct runtime_log *)context;
    if (event->type == STRIKE_RUNTIME_ROUND_STARTED) ++log->rounds_started;
    else if (event->type == STRIKE_RUNTIME_ROUND_ENDED) ++log->rounds_ended;
    else if (event->type == STRIKE_RUNTIME_BOT_SHOT) ++log->bot_shots;
    else if (event->type == STRIKE_RUNTIME_BOT_DIED ||
             event->type == STRIKE_RUNTIME_PLAYER_DIED) ++log->deaths;
}

int main(void)
{
    strike_settings settings;
    strike_match_runtime runtime;
    struct runtime_log log;
    int opponent_id;
    bool killed;

    memset(&log, 0, sizeof(log));
    strike_settings_default(&settings);
    settings.enemy_bots = 2;
    settings.ally_bots = 1;
    settings.rounds_to_win = 2;
    settings.difficulty = 2; /* The original hard preset is 1.35, not 1.0. */
    settings.mode = STRIKE_MODE_DEFUSAL;
    settings.side = 0;

    assert(strike_match_runtime_init(&runtime, &settings, NULL, NULL, 24680,
                                     record_runtime_event, &log));
    assert(strike_match_runtime_load_map(&runtime, 1));
    assert(runtime.level.map_id == STRIKE_MAP_DEPOT);
    assert(strike_match_runtime_load_map(&runtime, 2));
    assert(runtime.level.map_id == STRIKE_MAP_SILO);
    assert(strike_match_runtime_load_map(&runtime, 3));
    assert(runtime.level.map_id == STRIKE_MAP_OBELISK);
    assert(strike_match_runtime_start(&runtime));
    assert(runtime.started);
    assert(runtime.enemy_count == 3);
    assert(runtime.enemies[0].skill > 1.34f && runtime.enemies[0].skill < 1.36f);
    assert(runtime.match.round_no == 1);
    assert(runtime.match.phase == STRIKE_MATCH_FREEZE);
    assert(runtime.player.frozen);
    assert(runtime.player_wallet.money == runtime.rules.start_money);
    assert(strike_match_runtime_alive_count(&runtime, STRIKE_TEAM_ATTACK) == 2);
    assert(strike_match_runtime_alive_count(&runtime, STRIKE_TEAM_DEFEND) == 2);
    assert(strike_match_runtime_team_of(&runtime, 0) == STRIKE_TEAM_ATTACK);
    assert(strike_match_runtime_team_of(&runtime, 1) == STRIKE_TEAM_ATTACK);
    assert(strike_match_runtime_team_of(&runtime, 2) == STRIKE_TEAM_DEFEND);
    assert(log.rounds_started == 1);

    /* A buy request is accepted in freeze and rejected after the live transition. */
    assert(strike_match_runtime_try_buy(&runtime, STRIKE_BUY_ARMOR) == STRIKE_BUY_OK);
    assert(runtime.player_wallet.money == runtime.rules.start_money - 650);
    strike_match_runtime_update(&runtime, runtime.rules.freeze_time + 0.01f,
                                false, false, false);
    assert(runtime.match.phase == STRIKE_MATCH_LIVE);
    assert(!runtime.player.frozen);
    assert(strike_match_runtime_try_buy(&runtime, STRIKE_BUY_ARMOR) == STRIKE_BUY_NOT_FREEZE);

    opponent_id = runtime.enemies[1].id;
    killed = strike_match_runtime_apply_damage(&runtime, opponent_id, 200.0f,
                                                0, runtime.player.pos, 0.5f);
    assert(killed);
    assert(!strike_enemy_alive(&runtime.enemies[1]));
    assert(strike_match_runtime_alive_count(&runtime, STRIKE_TEAM_DEFEND) == 1);
    assert(log.deaths == 1);

    /* The next round respawns the eliminated bot; the second win ends the match. */
    assert(strike_match_session_end_round(&runtime.match, STRIKE_TEAM_ATTACK,
                                          "runtime test round one"));
    strike_match_runtime_update(&runtime, runtime.rules.round_end_time + 0.01f,
                                false, false, false);
    assert(runtime.match.phase == STRIKE_MATCH_FREEZE);
    assert(runtime.match.round_no == 2);
    assert(strike_enemy_alive(&runtime.enemies[1]));
    assert(strike_match_runtime_alive_count(&runtime, STRIKE_TEAM_DEFEND) == 2);

    strike_match_runtime_update(&runtime, runtime.rules.freeze_time + 0.01f,
                                false, false, false);
    assert(runtime.match.phase == STRIKE_MATCH_LIVE);
    assert(strike_match_session_end_round(&runtime.match, STRIKE_TEAM_ATTACK,
                                          "runtime test round two"));
    strike_match_runtime_update(&runtime, runtime.rules.round_end_time + 0.01f,
                                false, false, false);
    assert(runtime.match.phase == STRIKE_MATCH_OVER);
    assert(runtime.match.match_winner == STRIKE_TEAM_ATTACK);
    assert(strike_match_runtime_alive_count(&runtime, STRIKE_TEAM_DEFEND) == 2);

    strike_match_runtime_destroy(&runtime);
    puts("match_runtime_test: all checks passed");
    return 0;
}
