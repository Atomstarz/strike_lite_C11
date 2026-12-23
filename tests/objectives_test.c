#include "Game/objectives.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "Engine/settings.h"
#include "Movement/movement_config.h"

struct event_log {
    int counts[7];
    float last_value;
};

static void record_objective(void *context, const strike_objective_event *event)
{
    struct event_log *log = (struct event_log *)context;
    ++log->counts[(int)event->type];
    log->last_value = event->value;
}

typedef struct fixture {
    strike_settings settings;
    strike_match_rules rules;
    strike_match_session match;
    strike_level level;
    strike_player player;
    strike_economy wallet;
    strike_enemy enemies[1];
    strike_objectives objectives;
    struct event_log events;
} fixture;

static void fixture_init(fixture *f, strike_game_mode mode)
{
    mv_config movement = mv_config_default();
    memset(f, 0, sizeof(*f));
    strike_settings_default(&f->settings);
    assert(strike_match_rules_from_settings(&f->rules, &f->settings, false));
    f->rules.freeze_time = 0.1f;
    f->rules.plant_time = 1.0f;
    f->rules.bomb_time = 20.0f;
    f->rules.defuse_time = 1.0f;
    f->rules.defuse_kit_time = 0.5f;
    f->rules.capture_time = 1.0f;
    f->rules.core_max = 600.0f;

    strike_match_session_init(&f->match);
    assert(strike_match_session_start(&f->match, mode, STRIKE_TEAM_ATTACK, 1, &f->rules));
    assert(strike_level_init(&f->level, 0, 12345));
    strike_player_init(&f->player, &movement);
    strike_player_reset(&f->player, f->level.site_a.pos);
    strike_economy_init(&f->wallet, 800);
    strike_enemy_init(&f->enemies[0], f->level.defense_spawn[4], 1.0f,
                      STRIKE_TEAM_DEFEND, 1, 9876);
    f->enemies[0].money = 800;

    assert(strike_objectives_init(&f->objectives, &f->match, &f->level,
                                  &f->player, &f->wallet, f->enemies, 1,
                                  321, record_objective, &f->events));
    strike_objectives_start_round(&f->objectives);
    strike_objectives_assign_goals(&f->objectives);
    (void)strike_match_session_update(&f->match, f->rules.freeze_time);
    assert(f->match.phase == STRIKE_MATCH_LIVE);
}

static void fixture_destroy(fixture *f)
{
    strike_level_destroy(&f->level);
}

static void test_bomb_plant_and_defuse(void)
{
    fixture f;
    fixture_init(&f, STRIKE_MODE_DEFUSAL);
    f.objectives.bomb_state = STRIKE_BOMB_CARRIED;
    f.objectives.bomb_carrier = 0;
    f.player.pos = f.level.site_a.pos;
    f.player.on_ground = true;
    f.enemies[0].kit = true;
    f.enemies[0].state = STRIKE_ENEMY_IDLE;

    strike_objectives_update(&f.objectives, 0.5f, true, false);
    assert(f.objectives.plant_progress > 0.49f);
    strike_objectives_update(&f.objectives, 0.5f, true, false);
    assert(f.objectives.bomb_state == STRIKE_BOMB_PLANTED);
    assert(f.match.bomb_was_planted);
    assert(f.wallet.money == 1100);
    assert(f.events.counts[STRIKE_OBJECTIVE_BOMB_PLANTED] == 1);

    f.enemies[0].pos = f.objectives.bomb_position;
    f.enemies[0].state = STRIKE_ENEMY_IDLE;
    strike_objectives_update(&f.objectives, 0.5f, false, false);
    assert(f.objectives.bomb_state == STRIKE_BOMB_DEFUSED);
    assert(f.match.phase == STRIKE_MATCH_ROUND_END);
    assert(f.match.round_winner == STRIKE_TEAM_DEFEND);
    assert(f.enemies[0].money == 1100);
    assert(f.events.counts[STRIKE_OBJECTIVE_BOMB_DEFUSED] == 1);
    assert(f.events.counts[STRIKE_OBJECTIVE_BOMB_BEEP] >= 1);
    fixture_destroy(&f);
}

static void test_dropped_bomb_pickup(void)
{
    fixture f;
    fixture_init(&f, STRIKE_MODE_DEFUSAL);
    f.objectives.bomb_state = STRIKE_BOMB_DROPPED;
    f.objectives.bomb_carrier = -1;
    f.objectives.bomb_position = f.level.site_a.pos;
    f.player.pos = f.level.site_a.pos;
    strike_objectives_update(&f.objectives, 0.05f, false, false);
    assert(f.objectives.bomb_state == STRIKE_BOMB_CARRIED);
    assert(f.objectives.bomb_carrier == 0);
    assert(f.events.counts[STRIKE_OBJECTIVE_BOMB_PICKED_UP] == 1);
    fixture_destroy(&f);
}

static void test_bomb_explosion(void)
{
    fixture f;
    fixture_init(&f, STRIKE_MODE_DEFUSAL);
    f.objectives.bomb_state = STRIKE_BOMB_PLANTED;
    f.objectives.bomb_timer = 0.1f;
    f.objectives.bomb_position = f.level.site_a.pos;
    f.objectives.defuser = -1;
    f.enemies[0].pos = f.level.defense_spawn[4];
    strike_objectives_update(&f.objectives, 0.2f, false, false);
    assert(f.objectives.bomb_state == STRIKE_BOMB_EXPLODED);
    assert(f.match.phase == STRIKE_MATCH_ROUND_END);
    assert(f.match.round_winner == STRIKE_TEAM_ATTACK);
    assert(f.events.counts[STRIKE_OBJECTIVE_BOMB_EXPLODED] == 1);
    fixture_destroy(&f);
}

static void test_push_capture(void)
{
    fixture f;
    fixture_init(&f, STRIKE_MODE_PUSH);
    f.player.pos = f.level.push_zone.pos;
    f.enemies[0].pos = f.level.defense_spawn[4];
    strike_objectives_update(&f.objectives, 1.0f, false, false);
    assert(f.objectives.capture_progress >= 100.0f);
    assert(f.match.phase == STRIKE_MATCH_ROUND_END);
    assert(f.match.round_winner == STRIKE_TEAM_ATTACK);
    assert(f.events.counts[STRIKE_OBJECTIVE_ZONE_CAPTURED] == 1);
    fixture_destroy(&f);
}

static void test_core_damage(void)
{
    fixture f;
    fixture_init(&f, STRIKE_MODE_DEFENSE);
    assert(fabsf(strike_objectives_damage_core(&f.objectives, 150.0f, 0) - 150.0f) < 0.001f);
    assert(fabsf(f.objectives.core_hp - 450.0f) < 0.001f);
    assert(fabsf(strike_objectives_damage_core(&f.objectives, 1000.0f, 0) - 450.0f) < 0.001f);
    assert(f.objectives.core_hp == 0.0f);
    strike_objectives_update(&f.objectives, 0.01f, false, false);
    assert(f.match.phase == STRIKE_MATCH_ROUND_END);
    assert(f.match.round_winner == STRIKE_TEAM_ATTACK);
    assert(f.events.counts[STRIKE_OBJECTIVE_CORE_DAMAGED] == 2);
    fixture_destroy(&f);
}

int main(void)
{
    test_bomb_plant_and_defuse();
    test_dropped_bomb_pickup();
    test_bomb_explosion();
    test_push_capture();
    test_core_damage();
    puts("objectives_test: all checks passed");
    return 0;
}
