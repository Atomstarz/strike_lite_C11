#include "Engine/match_rules.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>

static int nearf(float a, float b)
{
    return fabsf(a - b) < 0.0001f;
}

int main(void)
{
    strike_settings settings;
    strike_match_rules rules;

    strike_settings_default(&settings);
    assert(strike_match_rules_from_settings(&rules, &settings, false));
    assert(nearf(rules.freeze_time, 10.0f));
    assert(nearf(rules.round_end_time, 5.0f));
    assert(nearf(rules.round_time, 0.0f));
    assert(rules.start_money == 800);
    assert(nearf(rules.reward_mul, 1.0f));
    assert(nearf(rules.plant_time, 3.0f));
    assert(nearf(rules.bomb_time, 40.0f));
    assert(nearf(rules.defuse_time, 5.0f));
    assert(nearf(rules.defuse_kit_time, 3.0f));
    assert(nearf(rules.capture_time, 14.0f));
    assert(nearf(rules.core_max, 600.0f));

    assert(nearf(strike_match_round_duration(&rules, STRIKE_MODE_DEFUSAL, false), 115.0f));
    assert(nearf(strike_match_round_duration(&rules, STRIKE_MODE_PUSH, false), 120.0f));
    assert(nearf(strike_match_round_duration(&rules, STRIKE_MODE_DEFENSE, false), 150.0f));
    assert(nearf(strike_match_round_duration(&rules, STRIKE_MODE_DEFENSE, true), 120.0f));
    assert(nearf(strike_match_round_duration(NULL, STRIKE_MODE_PUSH, false), 120.0f));

    settings.rule_freeze = 7;
    settings.rule_round_time = 95;
    settings.rule_start_money = 4200;
    settings.rule_reward_pct = 125;
    settings.rule_defuse_time = 7;
    assert(strike_match_rules_from_settings(&rules, &settings, true));
    assert(nearf(rules.freeze_time, 7.0f));
    assert(nearf(rules.round_time, 95.0f));
    assert(rules.start_money == 4200);
    assert(nearf(rules.reward_mul, 1.25f));
    assert(nearf(rules.defuse_kit_time, 4.0f));
    assert(nearf(strike_match_round_duration(&rules, STRIKE_MODE_DEFUSAL, true), 95.0f));
    assert(strike_match_reward(&rules, 3250) == 4063);
    assert(strike_match_reward(&rules, -100) == -125);

    settings.rule_freeze = 0;
    settings.rule_start_money = 0;
    assert(strike_match_rules_from_settings(&rules, &settings, true));
    assert(nearf(rules.freeze_time, 6.0f));
    assert(rules.start_money == 3500);

    assert(!strike_match_rules_from_settings(NULL, &settings, false));
    assert(!strike_match_rules_from_settings(&rules, NULL, false));

    puts("match_rules_test: all checks passed");
    return 0;
}
