#include "Game/objectives.h"

#include <math.h>
#include <string.h>

#include "Math/geometry.h"

#define STRIKE_OBJECTIVE_PI STRIKE_PI
#define STRIKE_OBJECTIVE_MAX_MONEY 16000

static float flat_distance(mv_vec3 a, mv_vec3 b)
{
    const float dx = a.x - b.x;
    const float dz = a.z - b.z;
    return sqrtf(dx * dx + dz * dz);
}

static float distance3(mv_vec3 a, mv_vec3 b)
{
    return mv_vec3_length(mv_vec3_sub(a, b));
}

static float yaw_to(mv_vec3 direction)
{
    return atan2f(direction.x, -direction.z);
}

static mv_vec3 random_around(strike_objectives *objectives, mv_vec3 center, float radius)
{
    const float angle = strike_rng_range(&objectives->rng, 0.0f,
                                          2.0f * STRIKE_OBJECTIVE_PI);
    const float distance = radius * sqrtf(strike_rng_range(&objectives->rng, 0.0f, 1.0f));
    return mv_vec3_make(center.x + distance * cosf(angle), 0.0f,
                        center.z + distance * sinf(angle));
}

static strike_enemy *enemy_by_id(strike_objectives *objectives, int id)
{
    size_t i;
    if (objectives == NULL || id <= 0) return NULL;
    for (i = 0; i < objectives->enemy_count; ++i)
        if (objectives->enemies[i].id == id) return &objectives->enemies[i];
    return NULL;
}

static void emit_event(strike_objectives *objectives,
                       strike_objective_event_type type,
                       int actor_id, float value, mv_vec3 from, mv_vec3 to)
{
    strike_objective_event event;
    if (objectives == NULL || objectives->event_callback == NULL) return;
    event.type = type;
    event.actor_id = actor_id;
    event.value = value;
    event.from = from;
    event.to = to;
    objectives->event_callback(objectives->event_context, &event);
}

static void add_money(strike_objectives *objectives, int id, int amount)
{
    strike_enemy *enemy;
    if (id == 0) {
        strike_economy_add(objectives->player_wallet, amount);
        return;
    }
    enemy = enemy_by_id(objectives, id);
    if (enemy != NULL) {
        long long value = (long long)enemy->money + (long long)amount;
        if (value < 0) value = 0;
        if (value > STRIKE_OBJECTIVE_MAX_MONEY) value = STRIKE_OBJECTIVE_MAX_MONEY;
        enemy->money = (int)value;
    }
}

static int alive_count(const strike_objectives *objectives, strike_team team)
{
    int count = 0;
    size_t i;
    if (objectives->match->player_team == team && strike_player_alive(objectives->player))
        ++count;
    for (i = 0; i < objectives->enemy_count; ++i) {
        const strike_enemy *enemy = &objectives->enemies[i];
        if (enemy->team == (int)team && strike_enemy_alive(enemy)) ++count;
    }
    return count;
}

static mv_vec3 core_center(const strike_level *level)
{
    if (level != NULL && level->has_core && level->core_index < level->box_count)
        return strike_aabb_center(level->boxes[level->core_index].box);
    return mv_vec3_make(0.0f, 0.0f, 0.0f);
}

bool strike_objectives_init(strike_objectives *objectives,
                            strike_match_session *match,
                            strike_level *level,
                            strike_player *player,
                            strike_economy *player_wallet,
                            strike_enemy *enemies,
                            size_t enemy_count,
                            uint64_t random_seed,
                            strike_objective_event_fn event_callback,
                            void *event_context)
{
    if (objectives == NULL || match == NULL || level == NULL || player == NULL ||
        player_wallet == NULL || (enemy_count > 0 && enemies == NULL)) return false;

    memset(objectives, 0, sizeof(*objectives));
    objectives->match = match;
    objectives->level = level;
    objectives->player = player;
    objectives->player_wallet = player_wallet;
    objectives->enemies = enemies;
    objectives->enemy_count = enemy_count;
    objectives->event_callback = event_callback;
    objectives->event_context = event_context;
    strike_rng_seed(&objectives->rng, random_seed);
    objectives->bomb_carrier = -1;
    objectives->defuser = -1;
    objectives->bomb_state = STRIKE_BOMB_CARRIED;
    objectives->core_hp = match->rules.core_max;
    return true;
}

void strike_objectives_start_round(strike_objectives *objectives)
{
    int candidates[1 + 64];
    size_t candidate_count = 0;
    size_t i;
    if (objectives == NULL || objectives->match == NULL) return;

    objectives->bomb_state = STRIKE_BOMB_CARRIED;
    objectives->bomb_carrier = -1;
    objectives->bomb_site = 0;
    objectives->defuser = -1;
    objectives->bomb_position = mv_vec3_make(0.0f, 0.0f, 0.0f);
    objectives->bomb_timer = 0.0f;
    objectives->plant_progress = 0.0f;
    objectives->defuse_progress = 0.0f;
    objectives->beep_timer = 0.0f;
    objectives->capture_progress = 0.0f;
    objectives->core_hp = objectives->match->rules.core_max;

    if (objectives->match->mode != STRIKE_MODE_DEFUSAL) return;

    if (objectives->match->player_team == STRIKE_TEAM_ATTACK)
        candidates[candidate_count++] = 0;
    for (i = 0; i < objectives->enemy_count && candidate_count < 65; ++i) {
        if (objectives->enemies[i].team == STRIKE_TEAM_ATTACK)
            candidates[candidate_count++] = objectives->enemies[i].id;
    }
    if (candidate_count > 0) {
        const int chosen = strike_rng_range_int(&objectives->rng, 0,
                                                (int)candidate_count - 1);
        objectives->bomb_carrier = candidates[chosen];
    }
    objectives->bomb_site = strike_rng_range_int(&objectives->rng, 0, 1);
}

void strike_objectives_assign_goals(strike_objectives *objectives)
{
    int attack_index = 0;
    int defend_index = 0;
    size_t i;
    mv_vec3 site;
    if (objectives == NULL || objectives->level == NULL || objectives->match == NULL) return;
    site = objectives->bomb_site == 0 ? objectives->level->site_a.pos :
                                        objectives->level->site_b.pos;

    for (i = 0; i < objectives->enemy_count; ++i) {
        strike_enemy *enemy = &objectives->enemies[i];
        mv_vec3 goal;
        mv_vec3 look;
        enemy->hold = false;
        if (enemy->team == STRIKE_TEAM_ATTACK) {
            if (objectives->match->mode == STRIKE_MODE_DEFUSAL) {
                if (objectives->bomb_state == STRIKE_BOMB_PLANTED) {
                    goal = random_around(objectives, objectives->bomb_position, 4.0f);
                    look = objectives->bomb_position;
                } else if (enemy->id == objectives->bomb_carrier) {
                    goal = site;
                    look = site;
                } else if (attack_index == 0 && objectives->enemy_count > 4) {
                    goal = mv_vec3_make(0.0f, 0.0f, -2.0f);
                    look = mv_vec3_make(0.0f, 0.0f, -20.0f);
                } else {
                    goal = random_around(objectives, site, 3.5f);
                    look = site;
                }
            } else if (objectives->match->mode == STRIKE_MODE_PUSH) {
                goal = random_around(objectives, objectives->level->push_zone.pos, 3.0f);
                look = objectives->level->push_zone.pos;
            } else {
                goal = objectives->level->attack_core[attack_index % 3];
                goal.x += strike_rng_range(&objectives->rng, -1.5f, 1.5f);
                look = core_center(objectives->level);
            }
            enemy->goal = goal;
            enemy->has_goal = true;
            enemy->look_yaw = yaw_to(mv_vec3_sub(look, goal));
            ++attack_index;
        } else {
            if (objectives->match->mode == STRIKE_MODE_DEFUSAL) {
                goal = objectives->bomb_state == STRIKE_BOMB_PLANTED ?
                    objectives->bomb_position :
                    objectives->level->hold_defuse[defend_index % 5];
            } else if (objectives->match->mode == STRIKE_MODE_PUSH) {
                goal = objectives->level->hold_push[defend_index % 5];
            } else {
                goal = objectives->level->hold_core[defend_index % 5];
            }
            enemy->goal = goal;
            enemy->has_goal = true;
            enemy->look_yaw = STRIKE_OBJECTIVE_PI +
                strike_rng_range(&objectives->rng, -0.4f, 0.4f);
            ++defend_index;
        }
    }
}

void strike_objectives_drop_bomb(strike_objectives *objectives, int victim_id,
                                 mv_vec3 position)
{
    if (objectives == NULL) return;
    if (objectives->bomb_state == STRIKE_BOMB_CARRIED &&
        objectives->bomb_carrier == victim_id) {
        objectives->bomb_state = STRIKE_BOMB_DROPPED;
        objectives->bomb_position = mv_vec3_make(position.x, 0.0f, position.z);
        objectives->bomb_carrier = -1;
        objectives->plant_progress = 0.0f;
    }
}

static void finish_round(strike_objectives *objectives, strike_team winner,
                         const char *reason)
{
    (void)strike_match_session_end_round(objectives->match, winner, reason);
}

static void update_defusal(strike_objectives *objectives, float dt,
                           bool player_live, bool player_still, bool use_held)
{
    strike_player *player = objectives->player;
    strike_match_session *match = objectives->match;
    size_t i;

    if (objectives->bomb_state == STRIKE_BOMB_DROPPED) {
        int picked = -1;
        strike_enemy *nearest = NULL;
        float nearest_distance = 1.0e9f;
        if (match->player_team == STRIKE_TEAM_ATTACK && player_live &&
            flat_distance(player->pos, objectives->bomb_position) < 1.4f) {
            picked = 0;
        }
        for (i = 0; i < objectives->enemy_count; ++i) {
            strike_enemy *enemy = &objectives->enemies[i];
            float distance;
            if (enemy->team != STRIKE_TEAM_ATTACK || !strike_enemy_alive(enemy)) continue;
            distance = flat_distance(enemy->pos, objectives->bomb_position);
            if (distance < 1.4f && picked < 0) picked = enemy->id;
            if (distance < nearest_distance) {
                nearest_distance = distance;
                nearest = enemy;
            }
        }
        if (nearest != NULL) {
            nearest->goal = objectives->bomb_position;
            nearest->has_goal = true;
        }
        if (picked >= 0) {
            objectives->bomb_state = STRIKE_BOMB_CARRIED;
            objectives->bomb_carrier = picked;
            objectives->plant_progress = 0.0f;
            emit_event(objectives, STRIKE_OBJECTIVE_BOMB_PICKED_UP, picked, 0.0f,
                       objectives->bomb_position, objectives->bomb_position);
            strike_objectives_assign_goals(objectives);
        }
    }

    if (objectives->bomb_state == STRIKE_BOMB_CARRIED &&
        objectives->bomb_carrier >= 0) {
        mv_vec3 carrier_position = mv_vec3_make(0.0f, 0.0f, 0.0f);
        bool carrier_alive = false;
        bool planting = false;
        bool in_a = false;
        bool in_b = false;
        if (objectives->bomb_carrier == 0) {
            if (strike_player_alive(player)) {
                carrier_position = player->pos;
                carrier_alive = true;
            }
        } else {
            strike_enemy *carrier = enemy_by_id(objectives, objectives->bomb_carrier);
            if (carrier != NULL && strike_enemy_alive(carrier)) {
                carrier_position = carrier->pos;
                carrier_alive = true;
            }
        }
        if (carrier_alive) {
            in_a = flat_distance(carrier_position, objectives->level->site_a.pos) <
                   objectives->level->site_a.radius;
            in_b = flat_distance(carrier_position, objectives->level->site_b.pos) <
                   objectives->level->site_b.radius;
            if (objectives->bomb_carrier == 0) {
                planting = (in_a || in_b) && player_live && player_still && use_held;
            } else {
                strike_enemy *carrier = enemy_by_id(objectives, objectives->bomb_carrier);
                if (carrier != NULL) {
                    planting = (in_a || in_b) && carrier->state != STRIKE_ENEMY_ATTACK;
                    carrier->hold = planting;
                }
            }
            if (planting) objectives->plant_progress += dt;
            else objectives->plant_progress = 0.0f;

            if (objectives->plant_progress >= match->rules.plant_time) {
                const int old_carrier = objectives->bomb_carrier;
                objectives->bomb_state = STRIKE_BOMB_PLANTED;
                objectives->bomb_position = mv_vec3_make(carrier_position.x, 0.0f,
                                                          carrier_position.z);
                objectives->bomb_timer = match->rules.bomb_time;
                objectives->bomb_site = in_a ? 0 : 1;
                objectives->bomb_carrier = -1;
                objectives->plant_progress = 0.0f;
                objectives->beep_timer = 0.0f;
                strike_match_session_mark_bomb_planted(match);
                add_money(objectives, old_carrier, 300);
                emit_event(objectives, STRIKE_OBJECTIVE_BOMB_PLANTED, old_carrier,
                           objectives->bomb_timer, objectives->bomb_position,
                           objectives->bomb_position);
                strike_objectives_assign_goals(objectives);
            }
        }
    }

    if (objectives->bomb_state == STRIKE_BOMB_PLANTED) {
        int candidate = -1;
        bool candidate_kit = false;
        objectives->bomb_timer -= dt;
        objectives->beep_timer -= dt;
        if (objectives->beep_timer <= 0.0f) {
            const float distance = distance3(player->pos, objectives->bomb_position);
            float volume = 1.0f - distance / 45.0f;
            if (volume < 0.25f) volume = 0.25f;
            if (volume > 1.0f) volume = 1.0f;
            emit_event(objectives, STRIKE_OBJECTIVE_BOMB_BEEP, -1, volume,
                       player->pos, objectives->bomb_position);
            if (objectives->bomb_timer > 10.0f) objectives->beep_timer = 1.0f;
            else if (objectives->bomb_timer > 5.0f) objectives->beep_timer = 0.5f;
            else objectives->beep_timer = 0.25f;
        }

        if (match->player_team == STRIKE_TEAM_DEFEND && player_live && player_still &&
            use_held && flat_distance(player->pos, objectives->bomb_position) < 2.3f) {
            candidate = 0;
            candidate_kit = player->kit;
        } else {
            for (i = 0; i < objectives->enemy_count; ++i) {
                strike_enemy *enemy = &objectives->enemies[i];
                if (enemy->team == STRIKE_TEAM_DEFEND && strike_enemy_alive(enemy) &&
                    flat_distance(enemy->pos, objectives->bomb_position) < 2.0f &&
                    enemy->state != STRIKE_ENEMY_ATTACK) {
                    candidate = enemy->id;
                    candidate_kit = enemy->kit;
                    enemy->hold = true;
                    break;
                }
            }
        }

        if (candidate != objectives->defuser) {
            objectives->defuser = candidate;
            objectives->defuse_progress = 0.0f;
        }
        if (candidate >= 0) {
            const float required = candidate_kit ? match->rules.defuse_kit_time :
                                                   match->rules.defuse_time;
            objectives->defuse_progress += dt;
            if (objectives->defuse_progress >= required) {
                objectives->bomb_state = STRIKE_BOMB_DEFUSED;
                add_money(objectives, candidate, 300);
                emit_event(objectives, STRIKE_OBJECTIVE_BOMB_DEFUSED, candidate, 0.0f,
                           objectives->bomb_position, objectives->bomb_position);
                finish_round(objectives, STRIKE_TEAM_DEFEND, "Bomb defused");
                return;
            }
        } else {
            objectives->defuse_progress = 0.0f;
        }
    }

    {
        const int attackers_alive = alive_count(objectives, STRIKE_TEAM_ATTACK);
        const int defenders_alive = alive_count(objectives, STRIKE_TEAM_DEFEND);
        if (objectives->bomb_state == STRIKE_BOMB_PLANTED && objectives->bomb_timer <= 0.0f) {
            objectives->bomb_state = STRIKE_BOMB_EXPLODED;
            emit_event(objectives, STRIKE_OBJECTIVE_BOMB_EXPLODED, -1, 0.0f,
                       objectives->bomb_position, objectives->bomb_position);
            finish_round(objectives, STRIKE_TEAM_ATTACK, "The bomb exploded");
        } else if (defenders_alive == 0) {
            finish_round(objectives, STRIKE_TEAM_ATTACK, "Defenders eliminated");
        } else if (attackers_alive == 0 && objectives->bomb_state != STRIKE_BOMB_PLANTED) {
            finish_round(objectives, STRIKE_TEAM_DEFEND, "Attackers eliminated");
        } else if (match->round_time <= 0.0f && objectives->bomb_state != STRIKE_BOMB_PLANTED) {
            finish_round(objectives, STRIKE_TEAM_DEFEND, "Time ran out");
        }
    }
}

static void update_push(strike_objectives *objectives, float dt)
{
    int attackers = 0;
    int defenders = 0;
    int attackers_alive;
    int defenders_alive;
    size_t i;
    const strike_zone *zone = &objectives->level->push_zone;

    if (objectives->match->player_team == STRIKE_TEAM_ATTACK &&
        strike_player_alive(objectives->player) &&
        flat_distance(objectives->player->pos, zone->pos) < zone->radius) ++attackers;
    else if (objectives->match->player_team == STRIKE_TEAM_DEFEND &&
             strike_player_alive(objectives->player) &&
             flat_distance(objectives->player->pos, zone->pos) < zone->radius) ++defenders;

    for (i = 0; i < objectives->enemy_count; ++i) {
        const strike_enemy *enemy = &objectives->enemies[i];
        if (!strike_enemy_alive(enemy) ||
            flat_distance(enemy->pos, zone->pos) >= zone->radius) continue;
        if (enemy->team == STRIKE_TEAM_ATTACK) ++attackers;
        else ++defenders;
    }

    if (attackers > 0 && defenders == 0) {
        objectives->capture_progress += 100.0f / objectives->match->rules.capture_time * dt;
    } else if (attackers == 0) {
        objectives->capture_progress = fmaxf(0.0f, objectives->capture_progress - 4.0f * dt);
    }

    attackers_alive = alive_count(objectives, STRIKE_TEAM_ATTACK);
    defenders_alive = alive_count(objectives, STRIKE_TEAM_DEFEND);
    if (objectives->capture_progress >= 100.0f) {
        emit_event(objectives, STRIKE_OBJECTIVE_ZONE_CAPTURED, -1,
                   objectives->capture_progress, zone->pos, zone->pos);
        finish_round(objectives, STRIKE_TEAM_ATTACK, "Zone captured");
    } else if (defenders_alive == 0) {
        finish_round(objectives, STRIKE_TEAM_ATTACK, "Defenders eliminated");
    } else if (attackers_alive == 0) {
        finish_round(objectives, STRIKE_TEAM_DEFEND, "Attackers eliminated");
    } else if (objectives->match->round_time <= 0.0f) {
        finish_round(objectives, STRIKE_TEAM_DEFEND, "Zone held");
    }
}

static void update_defense(strike_objectives *objectives, float dt)
{
    const mv_vec3 center = core_center(objectives->level);
    size_t i;
    const int attackers_alive_before = alive_count(objectives, STRIKE_TEAM_ATTACK);
    const int defenders_alive_before = alive_count(objectives, STRIKE_TEAM_DEFEND);

    for (i = 0; i < objectives->enemy_count; ++i) {
        strike_enemy *enemy = &objectives->enemies[i];
        mv_vec3 eye;
        mv_vec3 direction;
        float distance;
        float hit_distance = 0.0f;
        bool blocked;
        if (enemy->team != STRIKE_TEAM_ATTACK || !strike_enemy_alive(enemy) ||
            enemy->state == STRIKE_ENEMY_ATTACK || enemy->state == STRIKE_ENEMY_CHASE)
            continue;
        eye = strike_enemy_eye_position(enemy);
        direction = mv_vec3_sub(center, eye);
        distance = mv_vec3_length(direction);
        if (distance < 0.001f || distance > 16.0f) continue;
        direction = mv_vec3_scale(direction, 1.0f / distance);
        blocked = strike_level_raycast(objectives->level, eye, direction,
                                       distance, &hit_distance);
        if (blocked && hit_distance < distance - 1.8f) continue;

        enemy->hold = true;
        enemy->act_t += dt;
        if (enemy->act_t >= 0.5f) {
            enemy->act_t = 0.0f;
            objectives->core_hp -= 8.0f;
            emit_event(objectives, STRIKE_OBJECTIVE_CORE_DAMAGED, enemy->id, 8.0f,
                       strike_enemy_gun_position(enemy), center);
        }
    }

    if (objectives->core_hp <= 0.0f) {
        finish_round(objectives, STRIKE_TEAM_ATTACK, "The core was destroyed");
    } else if (defenders_alive_before == 0) {
        finish_round(objectives, STRIKE_TEAM_ATTACK, "Defenders eliminated");
    } else if (attackers_alive_before == 0) {
        finish_round(objectives, STRIKE_TEAM_DEFEND, "Attackers eliminated");
    } else if (objectives->match->round_time <= 0.0f) {
        finish_round(objectives, STRIKE_TEAM_DEFEND, "The core was defended");
    }
}

void strike_objectives_update(strike_objectives *objectives, float dt,
                              bool use_held, bool buy_open)
{
    size_t i;
    bool player_live;
    bool player_still;
    if (objectives == NULL || objectives->match == NULL || objectives->level == NULL ||
        objectives->player == NULL || !isfinite(dt) || dt <= 0.0f ||
        objectives->match->phase != STRIKE_MATCH_LIVE) return;

    for (i = 0; i < objectives->enemy_count; ++i) objectives->enemies[i].hold = false;
    player_live = strike_player_alive(objectives->player) && !buy_open;
    player_still = strike_player_speed2d(objectives->player) < 1.0f &&
                   objectives->player->on_ground;

    switch (objectives->match->mode) {
        case STRIKE_MODE_DEFUSAL:
            update_defusal(objectives, dt, player_live, player_still, use_held);
            break;
        case STRIKE_MODE_PUSH:
            update_push(objectives, dt);
            break;
        case STRIKE_MODE_DEFENSE:
            update_defense(objectives, dt);
            break;
        default:
            break;
    }
}

float strike_objectives_damage_core(strike_objectives *objectives, float damage,
                                    int attacker_id)
{
    float applied;
    mv_vec3 center;
    if (objectives == NULL || objectives->match == NULL ||
        objectives->match->phase != STRIKE_MATCH_LIVE ||
        objectives->match->mode != STRIKE_MODE_DEFENSE ||
        objectives->match->player_team != STRIKE_TEAM_ATTACK ||
        !isfinite(damage) || damage <= 0.0f || objectives->core_hp <= 0.0f)
        return 0.0f;
    applied = fminf(damage, objectives->core_hp);
    objectives->core_hp -= applied;
    center = core_center(objectives->level);
    emit_event(objectives, STRIKE_OBJECTIVE_CORE_DAMAGED, attacker_id, applied,
               mv_vec3_make(0.0f, 0.0f, 0.0f), center);
    return applied;
}

bool strike_objectives_bomb_planted(const strike_objectives *objectives)
{
    return objectives != NULL && objectives->bomb_state == STRIKE_BOMB_PLANTED;
}
