#include "Game/combat.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "Math/geometry.h"

#define COMBAT_EPSILON 1.0e-4f
#define COMBAT_MAX_FLOOR_T 1.0e9f

typedef struct combat_enemy_hit {
    float distance;
    size_t enemy_index;
    strike_hitgroup group;
} combat_enemy_hit;

static float maxf_local(float a, float b) { return a > b ? a : b; }
static float minf_local(float a, float b) { return a < b ? a : b; }

static void add_tracer(strike_combat *combat, mv_vec3 from, mv_vec3 to,
                       bool hit, bool head, bool wallbang, int target_id)
{
    strike_combat_tracer *tracer;
    size_t at;
    if (combat == NULL) return;
    if (combat->tracer_count < STRIKE_COMBAT_MAX_TRACERS) at = combat->tracer_count++;
    else {
        memmove(&combat->tracers[0], &combat->tracers[1],
                (STRIKE_COMBAT_MAX_TRACERS - 1u) * sizeof(combat->tracers[0]));
        at = STRIKE_COMBAT_MAX_TRACERS - 1u;
    }
    tracer = &combat->tracers[at];
    tracer->from = from;
    tracer->to = to;
    tracer->life = 0.06f;
    tracer->hit = hit;
    tracer->headshot = head;
    tracer->wallbang = wallbang;
    tracer->target_id = target_id;
}

static void add_impact(strike_combat *combat, mv_vec3 position, strike_material material)
{
    size_t at;
    if (combat == NULL) return;
    if (combat->impact_count < STRIKE_COMBAT_MAX_IMPACTS) at = combat->impact_count++;
    else {
        memmove(&combat->impacts[0], &combat->impacts[1],
                (STRIKE_COMBAT_MAX_IMPACTS - 1u) * sizeof(combat->impacts[0]));
        at = STRIKE_COMBAT_MAX_IMPACTS - 1u;
    }
    combat->impacts[at].position = position;
    combat->impacts[at].material = material;
    combat->impacts[at].life = 0.25f;
}

void strike_combat_init(strike_combat *combat, uint64_t random_seed)
{
    if (combat == NULL) return;
    memset(combat, 0, sizeof(*combat));
    strike_rng_seed(&combat->rng, random_seed);
}

void strike_combat_update(strike_combat *combat, float dt)
{
    size_t read_index, write_index = 0;
    if (combat == NULL || !isfinite(dt) || dt <= 0.0f) return;
    for (read_index = 0; read_index < combat->tracer_count; ++read_index) {
        strike_combat_tracer tracer = combat->tracers[read_index];
        tracer.life -= dt;
        if (tracer.life > 0.0f) combat->tracers[write_index++] = tracer;
    }
    combat->tracer_count = write_index;
    write_index = 0;
    for (read_index = 0; read_index < combat->impact_count; ++read_index) {
        strike_combat_impact impact = combat->impacts[read_index];
        impact.life -= dt;
        if (impact.life > 0.0f) combat->impacts[write_index++] = impact;
    }
    combat->impact_count = write_index;
}

static size_t gather_enemy_hits(const strike_match_runtime *runtime, mv_vec3 origin,
                                mv_vec3 direction, float max_distance,
                                combat_enemy_hit *hits, size_t capacity)
{
    size_t count = 0, i;
    for (i = 0; i < runtime->enemy_count; ++i) {
        const strike_enemy *enemy = &runtime->enemies[i];
        combat_enemy_hit item;
        size_t at;
        if (enemy->team == (int)runtime->match.player_team || !strike_enemy_alive(enemy)) continue;
        if (!strike_trace_body(enemy->pos,enemy->yaw,enemy->crouching,origin,direction,
                               max_distance,&item.distance,&item.group))continue;
        item.enemy_index = i;
        if (count < capacity) at = count++;
        else {
            if (item.distance >= hits[count - 1u].distance) continue;
            at = count - 1u;
        }
        while (at > 0u && item.distance < hits[at - 1u].distance) {
            if (at < capacity) hits[at] = hits[at - 1u];
            --at;
        }
        hits[at] = item;
    }
    return count;
}

static mv_vec3 direction_with_spread(strike_combat *combat, mv_vec3 direction,
                                     float spread_degrees)
{
    const mv_vec3 world_up = {0.0f, 1.0f, 0.0f};
    mv_vec3 right = mv_vec3_normalize((mv_vec3){
        direction.y * world_up.z - direction.z * world_up.y,
        direction.z * world_up.x - direction.x * world_up.z,
        direction.x * world_up.y - direction.y * world_up.x
    });
    mv_vec3 up;
    float radius, angle;
    if (mv_vec3_length(right) < 1.0e-4f) right = mv_vec3_make(1.0f, 0.0f, 0.0f);
    up = mv_vec3_normalize((mv_vec3){
        right.y * direction.z - right.z * direction.y,
        right.z * direction.x - right.x * direction.z,
        right.x * direction.y - right.y * direction.x
    });
    radius = tanf(spread_degrees * (STRIKE_PI / 180.0f)) *
             sqrtf(strike_rng_range(&combat->rng, 0.0f, 1.0f));
    angle = strike_rng_range(&combat->rng, 0.0f, 2.0f * STRIKE_PI);
    return mv_vec3_normalize(mv_vec3_add(direction,
        mv_vec3_add(mv_vec3_scale(right, radius * cosf(angle)),
                    mv_vec3_scale(up, radius * sinf(angle)))));
}

static bool hit_core_box(const strike_match_runtime *runtime, size_t box_index)
{
    return runtime->level.has_core && box_index == runtime->level.core_index &&
           runtime->match.mode == STRIKE_MODE_DEFENSE &&
           runtime->match.player_team == STRIKE_TEAM_ATTACK;
}

strike_combat_result strike_combat_fire(strike_combat *combat,
                                        strike_match_runtime *runtime,
                                        float spread_degrees)
{
    strike_combat_result result;
    const strike_weapon *weapon;
    strike_weapon_def definition;
    mv_vec3 direction, origin;
    combat_enemy_hit enemy_hits[STRIKE_MATCH_MAX_BOTS];
    size_t enemy_hit_count, box_count = 0, i;
    strike_ray_box_hit *box_hits = NULL;
    float floor_t, end_t, damage_multiplier = 1.0f;
    bool stopped_by_world, wallbang = false;
    strike_material end_material = STRIKE_MAT_FLOOR;
    float final_t;
    int hit_id = -1;

    memset(&result, 0, sizeof(result));
    if (combat == NULL || runtime == NULL || !runtime->started ||
        runtime->match.phase != STRIKE_MATCH_LIVE || !strike_player_alive(&runtime->player)) return result;
    weapon = strike_player_weapon_const(&runtime->player);
    if (weapon == NULL || weapon->def.melee || weapon->def.range <= 0.0f) return result;
    definition = weapon->def;
    result.fired = true;
    ++combat->shots_fired;

    direction = direction_with_spread(combat, strike_player_aim_direction(&runtime->player),
                                      maxf_local(0.0f, spread_degrees));
    origin = strike_player_eye_position(&runtime->player);
    /* Store the actual hitscan ray. The renderer knows the animated muzzle. */
    enemy_hit_count = gather_enemy_hits(runtime, origin, direction, definition.range,
                                        enemy_hits, STRIKE_MATCH_MAX_BOTS);
    floor_t = direction.y < -COMBAT_EPSILON ? -origin.y / direction.y : COMBAT_MAX_FLOOR_T;
    end_t = minf_local(definition.range, floor_t);
    stopped_by_world = floor_t < definition.range;

    if (runtime->level.box_count > 0u) {
        box_hits = runtime->level.shot_hits;
        if (box_hits == NULL) {
            /* Never let an allocation failure turn a shot into a wall-penetrating hit. */
            result.end_position = origin;
            add_tracer(combat, origin, origin, false, false, false, -1);
            return result;
        }
        box_count = strike_level_ray_boxes(&runtime->level, origin, direction, end_t,
                                           box_hits, runtime->level.box_count);
    }

    for (i = 0; i < box_count; ++i) {
        const strike_ray_box_hit *hit = &box_hits[i];
        const strike_level_box *box = &runtime->level.boxes[hit->box_index];
        float retained;
        if (enemy_hit_count > 0u && enemy_hits[0].distance < hit->t_in) break;
        if (hit_core_box(runtime, hit->box_index)) {
            const float core_damage = definition.damage * 0.5f * damage_multiplier;
            const float applied = strike_objectives_damage_core(&runtime->objectives, core_damage, 0);
            if (applied > 0.0f) {
                result.core_hit = true;
                result.damage = applied;
            }
            end_t = hit->t_in;
            end_material = STRIKE_MAT_METAL;
            stopped_by_world = true;
            break;
        }
        retained=strike_wall_retention(box->material,hit->t_out-hit->t_in,definition.pen_power);
        if (retained * damage_multiplier < 0.12f) {
            end_t = hit->t_in;
            end_material = box->material;
            stopped_by_world = true;
            break;
        }
        damage_multiplier *= retained;
        wallbang = true;
        add_impact(combat, mv_vec3_add(origin, mv_vec3_scale(direction, hit->t_in)), box->material);
        add_impact(combat, mv_vec3_add(origin, mv_vec3_scale(direction, hit->t_out)), box->material);
    }


    final_t = end_t;
    if (enemy_hit_count > 0u && enemy_hits[0].distance < end_t) {
        const combat_enemy_hit *hit = &enemy_hits[0];
        const strike_enemy *enemy = &runtime->enemies[hit->enemy_index];
        const float damage=strike_hit_damage(&definition,hit->group,hit->distance)*damage_multiplier;
        result.hit = true;
        result.headshot = hit->group==HIT_HEAD;
        result.wallbang = wallbang;
        result.target_id = enemy->id;
        result.damage = damage;
        result.killed = strike_match_runtime_apply_hit(runtime, enemy->id, damage, 0,
                                                            runtime->player.pos, definition.armor_pen,hit->group);
        hit_id = enemy->id;
        final_t = hit->distance;
        ++combat->hits;
        if (result.headshot) ++combat->headshots;
        if (result.killed) ++combat->kills;
        add_impact(combat, mv_vec3_add(origin, mv_vec3_scale(direction, hit->distance)), STRIKE_MAT_PLASTER);
    } else if (stopped_by_world) {
        add_impact(combat, mv_vec3_add(origin, mv_vec3_scale(direction, end_t)), end_material);
    }

    result.end_position = mv_vec3_add(origin, mv_vec3_scale(direction, final_t));
    add_tracer(combat, origin, result.end_position, result.hit,
               result.headshot, result.wallbang, hit_id);
    runtime->player.recoil_return=weapon->def.return_rate;
    strike_vec2 kick=weapon->last_recoil;
    kick.x*=runtime->player.recoil_scale;
    kick.y*=runtime->player.recoil_scale;
    strike_player_add_punch(&runtime->player,kick);
    return result;
}

strike_combat_result strike_combat_melee(strike_combat *combat,
                                         strike_match_runtime *runtime)
{
    strike_combat_result result;
    const strike_weapon *weapon;
    mv_vec3 origin, direction, flat_direction;
    float wall_distance;
    float best_distance;
    size_t best_index = SIZE_MAX, i;
    strike_hitgroup best_group=HIT_CHEST;
    memset(&result, 0, sizeof(result));
    if (combat == NULL || runtime == NULL || !runtime->started ||
        runtime->match.phase != STRIKE_MATCH_LIVE || !strike_player_alive(&runtime->player)) return result;
    weapon = strike_player_weapon_const(&runtime->player);
    if (weapon == NULL || !weapon->def.melee) return result;
    result.fired = true;
    ++combat->shots_fired;
    origin = strike_player_eye_position(&runtime->player);
    direction = strike_player_aim_direction(&runtime->player);
    best_distance = weapon->def.range;
    if (strike_level_raycast(&runtime->level, origin, direction, weapon->def.range, &wall_distance))
        best_distance = wall_distance;
    for (i = 0; i < runtime->enemy_count; ++i) {
        const strike_enemy *enemy = &runtime->enemies[i];
        float distance;
        strike_hitgroup group;
        if (enemy->team == (int)runtime->match.player_team || !strike_enemy_alive(enemy)) continue;
        if (strike_trace_body(enemy->pos,enemy->yaw,enemy->crouching,origin,direction,
                             best_distance,&distance,&group) &&
            distance < best_distance) {
            best_distance = distance;
            best_index = i;
            best_group=group;
        }
    }
    result.end_position = mv_vec3_add(origin, mv_vec3_scale(direction, best_distance));
    if (best_index != SIZE_MAX) {
        const strike_enemy *enemy = &runtime->enemies[best_index];
        const mv_vec3 forward = strike_enemy_forward(enemy);
        float backstab_dot;
        float damage = strike_hit_damage(&weapon->def,best_group,best_distance);
        flat_direction = mv_vec3_normalize(mv_vec3_make(direction.x, 0.0f, direction.z));
        backstab_dot = forward.x * flat_direction.x + forward.z * flat_direction.z;
        if (backstab_dot > 0.5f) damage *= weapon->def.backstab;
        result.hit = true;
        result.headshot = best_group==HIT_HEAD;
        result.target_id = enemy->id;
        result.damage = damage;
        result.killed = strike_match_runtime_apply_hit(runtime, enemy->id, damage, 0,
                                                            runtime->player.pos, weapon->def.armor_pen,best_group);
        ++combat->hits;
        if (result.headshot) ++combat->headshots;
        if (result.killed) ++combat->kills;
        add_impact(combat, result.end_position, STRIKE_MAT_PLASTER);
    }
    add_tracer(combat, origin, result.end_position, result.hit, result.headshot, false, result.target_id);
    return result;
}
