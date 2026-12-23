#include "Engine/match_session.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "Engine/settings.h"

struct payout_log { int amount[2]; int calls; };

static void record_payout(void *context, strike_team team, int amount)
{
    struct payout_log *log = (struct payout_log *)context;
    log->amount[(int)team] += amount;
    ++log->calls;
}

int main(void)
{
    strike_settings settings;
    strike_match_rules rules;
    strike_match_session match;
    struct payout_log log;

    memset(&log, 0, sizeof(log));
    strike_settings_default(&settings);
    assert(strike_match_rules_from_settings(&rules, &settings, false));
    strike_match_session_init(&match);
    strike_match_session_set_payout(&match, record_payout, &log);

    assert(strike_match_session_start(&match, STRIKE_MODE_DEFUSAL,
                                      STRIKE_TEAM_ATTACK, 2, &rules));
    assert(match.round_no == 1);
    assert(match.phase == STRIKE_MATCH_FREEZE);
    assert(match.round_time == 115.0f);
    assert(match.phase_time == 10.0f);
    assert(strike_match_session_update(&match, 4.0f) == STRIKE_MATCH_UPDATE_NONE);
    assert(match.phase == STRIKE_MATCH_FREEZE);
    assert(!strike_match_session_end_round(&match, STRIKE_TEAM_ATTACK, "too early"));
    assert(strike_match_session_update(&match, 6.0f) == STRIKE_MATCH_UPDATE_LIVE_STARTED);
    assert(match.phase == STRIKE_MATCH_LIVE);

    assert(strike_match_session_end_round(&match, STRIKE_TEAM_ATTACK, "Attackers win"));
    assert(match.score_attack == 1 && match.score_defend == 0);
    assert(match.phase == STRIKE_MATCH_ROUND_END);
    assert(match.round_winner == STRIKE_TEAM_ATTACK);
    assert(strcmp(match.round_reason, "Attackers win") == 0);
    assert(log.amount[STRIKE_TEAM_ATTACK] == 3250);
    assert(log.amount[STRIKE_TEAM_DEFEND] == 1400);
    assert(match.loss_streak[STRIKE_TEAM_ATTACK] == 0);
    assert(match.loss_streak[STRIKE_TEAM_DEFEND] == 1);

    assert(strike_match_session_update(&match, 5.0f) == STRIKE_MATCH_UPDATE_NEXT_ROUND);
    assert(match.round_no == 2 && match.phase == STRIKE_MATCH_FREEZE);
    (void)strike_match_session_update(&match, 10.0f);
    assert(match.phase == STRIKE_MATCH_LIVE);
    strike_match_session_mark_bomb_planted(&match);
    assert(strike_match_session_end_round(&match, STRIKE_TEAM_DEFEND, "Bomb defused"));
    assert(match.score_attack == 1 && match.score_defend == 1);
    /* Losing attackers receive the normal 1,400 + planted-bomb 800 reward. */
    assert(log.amount[STRIKE_TEAM_ATTACK] == 3250 + 2200);
    assert(log.amount[STRIKE_TEAM_DEFEND] == 1400 + 3250);

    /* A one-round match transitions to MATCH_OVER after the round-end delay. */
    strike_match_session_init(&match);
    memset(&log, 0, sizeof(log));
    strike_match_session_set_payout(&match, record_payout, &log);
    assert(strike_match_session_start(&match, STRIKE_MODE_PUSH,
                                      STRIKE_TEAM_DEFEND, 1, &rules));
    (void)strike_match_session_update(&match, 10.0f);
    assert(strike_match_session_end_round(&match, STRIKE_TEAM_DEFEND, "Zone held"));
    assert(match.match_winner == STRIKE_TEAM_DEFEND);
    assert(strike_match_session_update(&match, 4.9f) == STRIKE_MATCH_UPDATE_NONE);
    assert(strike_match_session_update(&match, 0.1f) == STRIKE_MATCH_UPDATE_MATCH_OVER);
    assert(match.phase == STRIKE_MATCH_OVER);

    /* Invalid dt and invalid winner values are ignored safely. */
    assert(strike_match_session_update(&match, -1.0f) == STRIKE_MATCH_UPDATE_NONE);
    assert(!strike_match_session_end_round(&match, (strike_team)9, "bad"));

    puts("match_session_test: all checks passed");
    return 0;
}
