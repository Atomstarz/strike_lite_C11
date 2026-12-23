#ifndef STRIKE_ENGINE_MATCH_SESSION_H
#define STRIKE_ENGINE_MATCH_SESSION_H

#include <stdbool.h>
#include <stddef.h>

#include "Engine/match_rules.h"
#include "Game/economy.h"

#ifdef __cplusplus
extern "C" {
#endif

#define STRIKE_MATCH_REASON_CAP 96

typedef enum strike_match_phase {
    STRIKE_MATCH_FREEZE = 0,
    STRIKE_MATCH_LIVE,
    STRIKE_MATCH_ROUND_END,
    STRIKE_MATCH_OVER
} strike_match_phase;

typedef enum strike_match_update_event {
    STRIKE_MATCH_UPDATE_NONE = 0,
    STRIKE_MATCH_UPDATE_LIVE_STARTED,
    STRIKE_MATCH_UPDATE_NEXT_ROUND,
    STRIKE_MATCH_UPDATE_MATCH_OVER
} strike_match_update_event;

typedef void (*strike_match_payout_fn)(void *context, strike_team team, int amount);

typedef struct strike_match_session {
    strike_match_rules rules;
    strike_game_mode mode;
    strike_team player_team;
    strike_match_phase phase;

    int score_attack;
    int score_defend;
    int round_no;
    int rounds_to_win;
    int round_winner;
    int match_winner;
    int loss_streak[2];

    float phase_time;
    float round_time;
    bool bomb_was_planted;
    bool active;
    char round_reason[STRIKE_MATCH_REASON_CAP];

    strike_match_payout_fn payout;
    void *payout_context;
} strike_match_session;

void strike_match_session_init(strike_match_session *session);
void strike_match_session_set_payout(strike_match_session *session,
                                     strike_match_payout_fn payout,
                                     void *context);

/* Starts a fresh offline match and immediately creates round 1 in freeze phase. */
bool strike_match_session_start(strike_match_session *session,
                                strike_game_mode mode,
                                strike_team player_team,
                                int rounds_to_win,
                                const strike_match_rules *rules);

/* Starts another round. Normally called by update after the round-end timer. */
bool strike_match_session_start_round(strike_match_session *session);

/* Advances freeze/live/round-end timers. Objective resolution is a separate step. */
strike_match_update_event strike_match_session_update(strike_match_session *session,
                                                       float dt);

/* Ends a live round, updates score and loss bonuses, and invokes the team payout hook. */
bool strike_match_session_end_round(strike_match_session *session,
                                    strike_team winner,
                                    const char *reason);
void strike_match_session_mark_bomb_planted(strike_match_session *session);

#ifdef __cplusplus
}
#endif
#endif
