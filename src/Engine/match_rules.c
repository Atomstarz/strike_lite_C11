#include "Engine/match_rules.h"

#include <math.h>
#include <stddef.h>

bool strike_match_rules_from_settings(strike_match_rules *out,
                                      const strike_settings *settings,
                                      bool multiplayer)
{
    if (out == NULL || settings == NULL) return false;

    out->freeze_time = settings->rule_freeze > 0
        ? (float)settings->rule_freeze : (multiplayer ? 6.0f : 10.0f);
    out->round_end_time = 5.0f;
    out->round_time = (float)settings->rule_round_time;
    out->start_money = settings->rule_start_money > 0
        ? settings->rule_start_money : (multiplayer ? 3500 : 800);
    out->reward_mul = (float)settings->rule_reward_pct / 100.0f;
    out->plant_time = (float)settings->rule_plant_time;
    out->bomb_time = (float)settings->rule_bomb_time;
    out->defuse_time = (float)settings->rule_defuse_time;
    out->defuse_kit_time = fmaxf(1.0f, roundf(out->defuse_time * 0.6f));
    out->capture_time = (float)settings->rule_capture_time;
    out->core_max = (float)settings->rule_core_hp;
    return true;
}

float strike_match_round_duration(const strike_match_rules *rules,
                                  strike_game_mode mode,
                                  bool multiplayer)
{
    if (rules != NULL && rules->round_time > 0.0f) return rules->round_time;
    if (multiplayer) return 120.0f;

    switch (mode) {
        case STRIKE_MODE_DEFUSAL: return 115.0f;
        case STRIKE_MODE_PUSH: return 120.0f;
        case STRIKE_MODE_DEFENSE: return 150.0f;
        default: return 115.0f;
    }
}

int strike_match_reward(const strike_match_rules *rules, int base_reward)
{
    float multiplier = rules != NULL ? rules->reward_mul : 1.0f;
    return (int)lroundf((float)base_reward * multiplier);
}
