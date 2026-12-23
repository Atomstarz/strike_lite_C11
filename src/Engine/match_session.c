#include "Engine/match_session.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int clamp_int(int value, int low, int high)
{
    if (value < low) return low;
    if (value > high) return high;
    return value;
}

void strike_match_session_init(strike_match_session *session)
{
    if (session == NULL) return;
    memset(session, 0, sizeof(*session));
    session->mode = STRIKE_MODE_DEFUSAL;
    session->player_team = STRIKE_TEAM_ATTACK;
    session->phase = STRIKE_MATCH_OVER;
    session->round_winner = -1;
    session->match_winner = -1;
}

void strike_match_session_set_payout(strike_match_session *session,
                                     strike_match_payout_fn payout,
                                     void *context)
{
    if (session == NULL) return;
    session->payout = payout;
    session->payout_context = context;
}

bool strike_match_session_start_round(strike_match_session *session)
{
    if (session == NULL || !session->active) return false;

    ++session->round_no;
    session->phase = STRIKE_MATCH_FREEZE;
    session->phase_time = session->rules.freeze_time;
    session->round_time = strike_match_round_duration(&session->rules,
                                                      session->mode, false);
    session->round_winner = -1;
    session->bomb_was_planted = false;
    session->round_reason[0] = '\0';
    return true;
}

bool strike_match_session_start(strike_match_session *session,
                                strike_game_mode mode,
                                strike_team player_team,
                                int rounds_to_win,
                                const strike_match_rules *rules)
{
    strike_match_payout_fn payout;
    void *payout_context;
    if (session == NULL || rules == NULL) return false;
    if (mode < STRIKE_MODE_DEFUSAL || mode > STRIKE_MODE_DEFENSE) return false;
    if (player_team != STRIKE_TEAM_ATTACK && player_team != STRIKE_TEAM_DEFEND) return false;

    payout = session->payout;
    payout_context = session->payout_context;
    memset(session, 0, sizeof(*session));
    session->payout = payout;
    session->payout_context = payout_context;
    session->rules = *rules;
    session->mode = mode;
    session->player_team = player_team;
    session->rounds_to_win = clamp_int(rounds_to_win, 1, 20);
    session->round_winner = -1;
    session->match_winner = -1;
    session->phase = STRIKE_MATCH_FREEZE;
    session->active = true;
    return strike_match_session_start_round(session);
}

strike_match_update_event strike_match_session_update(strike_match_session *session,
                                                       float dt)
{
    if (session == NULL || !session->active || !isfinite(dt) || dt <= 0.0f)
        return STRIKE_MATCH_UPDATE_NONE;

    switch (session->phase) {
        case STRIKE_MATCH_FREEZE:
            session->phase_time -= dt;
            if (session->phase_time <= 0.0f) {
                session->phase_time = 0.0f;
                session->phase = STRIKE_MATCH_LIVE;
                return STRIKE_MATCH_UPDATE_LIVE_STARTED;
            }
            break;

        case STRIKE_MATCH_LIVE:
            session->round_time -= dt;
            break;

        case STRIKE_MATCH_ROUND_END:
            session->phase_time -= dt;
            if (session->phase_time <= 0.0f) {
                session->phase_time = 0.0f;
                if (session->match_winner >= 0) {
                    session->phase = STRIKE_MATCH_OVER;
                    return STRIKE_MATCH_UPDATE_MATCH_OVER;
                }
                if (strike_match_session_start_round(session))
                    return STRIKE_MATCH_UPDATE_NEXT_ROUND;
            }
            break;

        case STRIKE_MATCH_OVER:
        default:
            break;
    }
    return STRIKE_MATCH_UPDATE_NONE;
}

bool strike_match_session_end_round(strike_match_session *session,
                                    strike_team winner,
                                    const char *reason)
{
    int team;
    if (session == NULL || !session->active || session->phase != STRIKE_MATCH_LIVE)
        return false;
    if (winner != STRIKE_TEAM_ATTACK && winner != STRIKE_TEAM_DEFEND) return false;

    session->phase = STRIKE_MATCH_ROUND_END;
    session->phase_time = session->rules.round_end_time;
    session->round_winner = (int)winner;
    if (reason != NULL) {
        (void)snprintf(session->round_reason, sizeof(session->round_reason), "%s", reason);
    } else {
        session->round_reason[0] = '\0';
    }

    if (winner == STRIKE_TEAM_ATTACK) ++session->score_attack;
    else ++session->score_defend;

    for (team = 0; team < 2; ++team) {
        int reward;
        int streak = session->loss_streak[team];
        if (team == (int)winner) {
            reward = strike_match_reward(&session->rules, 3250);
            session->loss_streak[team] = streak > 0 ? streak - 1 : 0;
        } else {
            int base_reward = 1400 + 500 * streak;
            if (base_reward > 3400) base_reward = 3400;
            reward = strike_match_reward(&session->rules, base_reward);
            if (session->mode == STRIKE_MODE_DEFUSAL &&
                team == (int)STRIKE_TEAM_ATTACK && session->bomb_was_planted) {
                reward += strike_match_reward(&session->rules, 800);
            }
            if (streak < 1000000) ++session->loss_streak[team];
        }
        if (session->payout != NULL)
            session->payout(session->payout_context, (strike_team)team, reward);
    }

    if (session->score_attack >= session->rounds_to_win)
        session->match_winner = STRIKE_TEAM_ATTACK;
    else if (session->score_defend >= session->rounds_to_win)
        session->match_winner = STRIKE_TEAM_DEFEND;
    return true;
}

void strike_match_session_mark_bomb_planted(strike_match_session *session)
{
    if (session != NULL) session->bomb_was_planted = true;
}
