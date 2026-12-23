#ifndef STRIKE_ENGINE_MATCH_RULES_H
#define STRIKE_ENGINE_MATCH_RULES_H

#include <stdbool.h>

#include "Engine/settings.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum strike_game_mode {
    STRIKE_MODE_DEFUSAL = 0,
    STRIKE_MODE_PUSH = 1,
    STRIKE_MODE_DEFENSE = 2
} strike_game_mode;

typedef struct strike_match_rules {
    float freeze_time;
    float round_end_time;
    float round_time;       /* 0 means use the mode's default. */
    float plant_time;
    float bomb_time;
    float defuse_time;
    float defuse_kit_time;
    float capture_time;
    float core_max;
    int start_money;
    float reward_mul;
} strike_match_rules;

/* Translate the original Settings fields to active match rules.
   Returns false only when an output or settings pointer is null. */
bool strike_match_rules_from_settings(strike_match_rules *out,
                                      const strike_settings *settings,
                                      bool multiplayer);

/* Default round duration used by the original Game/GameMatch implementation. */
float strike_match_round_duration(const strike_match_rules *rules,
                                  strike_game_mode mode,
                                  bool multiplayer);

/* Original reward calculation: round(base * rewardMul) to the nearest integer. */
int strike_match_reward(const strike_match_rules *rules, int base_reward);

#ifdef __cplusplus
}
#endif
#endif
