#include "Game/enemy.h"

#include <math.h>
#include <string.h>

#include "Math/geometry.h"

#define ENEMY_RADIUS 0.35f
#define ENEMY_HEIGHT 1.8f
#define ENEMY_PI STRIKE_PI

static float min_float(float a, float b) { return a < b ? a : b; }
static float max_float(float a, float b) { return a > b ? a : b; }
static float clamp_float(float v, float lo, float hi) { return min_float(max_float(v, lo), hi); }

static float vec3_distance(mv_vec3 a, mv_vec3 b)
{
    return mv_vec3_length(mv_vec3_sub(a, b));
}

static float vec2_length(float x, float z)
{
    return sqrtf(x * x + z * z);
}

static float yaw_to(mv_vec3 direction)
{
    return atan2f(direction.x, -direction.z);
}

static float random_range(strike_enemy *enemy, float low, float high)
{
    return strike_rng_range(&enemy->rng, low, high);
}

static int random_range_int(strike_enemy *enemy, int low, int high)
{
    return strike_rng_range_int(&enemy->rng, low, high);
}

static void turn_toward(strike_enemy *enemy, float target_yaw, float rate, float dt)
{
    const float difference = strike_wrap_angle(target_yaw - enemy->yaw);
    enemy->yaw += clamp_float(difference, -rate * dt, rate * dt);
}

bool strike_enemy_alive(const strike_enemy *enemy)
{
    return enemy != NULL && enemy->state != STRIKE_ENEMY_DEAD;
}

mv_vec3 strike_enemy_eye_position(const strike_enemy *enemy)
{
    if (enemy == NULL) return mv_vec3_make(0.0f, 0.0f, 0.0f);
    return mv_vec3_add(enemy->pos, mv_vec3_make(0.0f, enemy->crouching?1.17f:1.6f, 0.0f));
}

mv_vec3 strike_enemy_forward(const strike_enemy *enemy)
{
    if (enemy == NULL) return mv_vec3_make(0.0f, 0.0f, -1.0f);
    return mv_vec3_make(sinf(enemy->yaw), 0.0f, -cosf(enemy->yaw));
}

mv_vec3 strike_enemy_gun_position(const strike_enemy *enemy)
{
    mv_vec3 forward;
    mv_vec3 right;
    if (enemy == NULL) return mv_vec3_make(0.0f, 0.0f, 0.0f);
    forward = strike_enemy_forward(enemy);
    right = mv_vec3_make(cosf(enemy->yaw), 0.0f, sinf(enemy->yaw));
    return mv_vec3_add(enemy->pos,
        mv_vec3_add(mv_vec3_make(0.0f, 1.2f, 0.0f),
            mv_vec3_add(mv_vec3_scale(forward, 0.6f), mv_vec3_scale(right, 0.2f))));
}

float strike_enemy_noise(const strike_enemy *enemy)
{
    if (enemy == NULL) return 0.0f;
    return enemy->noise_timer > 0.0f ? 30.0f : (enemy->speed_now > 3.0f ? 8.0f : 0.0f);
}

void strike_enemy_init(strike_enemy *enemy, mv_vec3 spawn, float skill,
                       int team, int id, uint64_t rng_seed)
{
    if (enemy == NULL) return;
    memset(enemy, 0, sizeof(*enemy));
    enemy->team = team;
    enemy->id = id;
    enemy->money = 800;
    enemy->side_sign = 1.0f;
    strike_rng_seed(&enemy->rng, rng_seed != 0 ? rng_seed :
                    (UINT64_C(0x9E3779B97F4A7C15) ^ (uint64_t)(unsigned int)id));
    strike_enemy_set_skill(enemy, skill);
    strike_enemy_respawn(enemy, spawn, 0.0f);
}

void strike_enemy_set_skill(strike_enemy *enemy, float skill)
{
    if (enemy == NULL) return;
    /* GameMatch.cpp passes 0.7 / 1.0 / 1.35 directly to Enemy's constructor. */
    enemy->skill = isfinite(skill) ? fmaxf(skill, 0.1f) : 1.0f;
}

void strike_enemy_respawn(strike_enemy *enemy, mv_vec3 position, float yaw)
{
    int id;
    if (enemy == NULL) return;
    id = enemy->id;
    enemy->pos = position;
    enemy->vel = mv_vec3_make(0.0f, 0.0f, 0.0f);
    enemy->crouching = false;
    enemy->yaw = yaw;
    enemy->look_yaw = yaw;
    enemy->hp = 100.0f;
    enemy->state = STRIKE_ENEMY_IDLE;
    enemy->slow = 0;
    enemy->hit_flash = 0.0f;
    enemy->dead_time = 0.0f;
    enemy->flash = 0.0f;
    enemy->have_last = false;
    enemy->lose_timer = 0.0f;
    enemy->path_count = 0;
    enemy->path_index = 0;
    enemy->stuck = 0.0f;
    enemy->hold = false;
    enemy->has_goal = false;
    enemy->act_t = 0.0f;
    enemy->burst_left = 0;
    enemy->fire_timer = 0.0f;
    enemy->strafe_timer = 0.0f;
    enemy->noise_timer = 0.0f;
    enemy->speed_now = 0.0f;
    enemy->idle_timer = 0.0f;
    enemy->strafe_dir = 0;
    enemy->side_sign = 1.0f;
    enemy->path_goal = mv_vec3_make(0.0f, 0.0f, 0.0f);
    enemy->last_known = mv_vec3_make(0.0f, 0.0f, 0.0f);
    enemy->repath_timer = 0.15f + 1.05f * (float)((id * 37) % 11) / 10.0f;
}

static bool can_see(const strike_enemy *enemy, const strike_enemy_world *world,
                    const strike_target_info *target)
{
    mv_vec3 origin;
    mv_vec3 direction;
    float distance;
    float flat_length;
    float hit_distance = 0.0f;
    if (enemy == NULL || target == NULL) return false;
    origin = strike_enemy_eye_position(enemy);
    direction = mv_vec3_sub(target->eye, origin);
    distance = mv_vec3_length(direction);
    if (distance < 0.01f) return true;
    if (distance > 35.0f) return false;
    direction = mv_vec3_scale(direction, 1.0f / distance);
    flat_length = vec2_length(direction.x, direction.z);
    if (distance > 5.0f && flat_length > 0.001f) {
        const mv_vec3 forward = strike_enemy_forward(enemy);
        const float dot = forward.x * (direction.x / flat_length) +
                          forward.z * (direction.z / flat_length);
        if (dot < 0.5f) return false;
    }
    if (world == NULL || world->raycast == NULL) return true;
    return !world->raycast(world->context, origin, direction, distance - 0.2f, &hit_distance);
}

static void move_toward(strike_enemy *enemy, mv_vec3 target, float speed, float dt,
                        const strike_enemy_world *world, float *want_x, float *want_z)
{
    mv_vec3 waypoint = target;
    mv_vec3 delta;
    float distance;
    mv_vec3 direction;
    enemy->repath_timer -= dt;
    if (enemy->repath_timer <= 0.0f || vec3_distance(enemy->path_goal, target) > 2.0f) {
        enemy->path_count = 0;
        if (world != NULL && world->find_path != NULL) {
            enemy->path_count = world->find_path(world->context, enemy->pos, target,
                                                 enemy->path, STRIKE_ENEMY_PATH_MAX);
            if (enemy->path_count > STRIKE_ENEMY_PATH_MAX)
                enemy->path_count = STRIKE_ENEMY_PATH_MAX;
        }
        enemy->path_index = 0;
        enemy->path_goal = target;
        enemy->repath_timer = 1.2f;
    }
    if (enemy->path_index < (int)enemy->path_count) {
        delta = mv_vec3_sub(enemy->path[enemy->path_index], enemy->pos);
        delta.y = 0.0f;
        if (mv_vec3_length(delta) < 0.8f) ++enemy->path_index;
        if (enemy->path_index < (int)enemy->path_count)
            waypoint = enemy->path[enemy->path_index];
    }
    delta = mv_vec3_sub(waypoint, enemy->pos);
    delta.y = 0.0f;
    distance = mv_vec3_length(delta);
    direction = distance > 0.001f ? mv_vec3_scale(delta, 1.0f / distance) : strike_enemy_forward(enemy);
    *want_x = direction.x * speed;
    *want_z = direction.z * speed;
    if (enemy->stuck > 0.25f) {
        *want_x = -direction.z * enemy->side_sign * speed;
        *want_z = direction.x * enemy->side_sign * speed;
        if (enemy->stuck > 1.2f) {
            enemy->side_sign = -enemy->side_sign;
            enemy->stuck = 0.3f;
            enemy->repath_timer = 0.0f;
        }
    }
    turn_toward(enemy, yaw_to(direction), 6.0f, dt);
}

strike_enemy_event strike_enemy_update(strike_enemy *enemy, float dt,
                                       const strike_enemy_world *world,
                                       const strike_target_info *targets,
                                       size_t target_count)
{
    strike_enemy_event event;
    const strike_target_info *seen = NULL;
    const strike_target_info *heard = NULL;
    float seen_distance = 1.0e9f;
    float heard_distance = 1.0e9f;
    float want_x = 0.0f;
    float want_z = 0.0f;
    strike_enemy_state previous;
    size_t i;
    mv_vec3 before;
    float wanted_length;

    memset(&event, 0, sizeof(event));
    event.target_id = -1;
    if (enemy == NULL) return event;
    if (enemy->state == STRIKE_ENEMY_DEAD) {
        enemy->dead_time += dt;
        return event;
    }
    if (dt < 0.0f) dt = 0.0f;
    enemy->hit_flash = max_float(0.0f, enemy->hit_flash - dt);
    enemy->flash = max_float(0.0f, enemy->flash - dt);
    enemy->noise_timer = max_float(0.0f, enemy->noise_timer - dt);

    if (targets != NULL) {
        for (i = 0; i < target_count; ++i) {
            const float distance = vec3_distance(targets[i].pos, enemy->pos);
            if (can_see(enemy, world, &targets[i])) {
                if (distance < seen_distance) {
                    seen_distance = distance;
                    seen = &targets[i];
                }
            } else if (distance < targets[i].noise && distance < heard_distance) {
                heard_distance = distance;
                heard = &targets[i];
            }
        }
    }
    if (seen != NULL) {
        enemy->last_known = seen->pos;
        enemy->have_last = true;
        enemy->lose_timer = 0.0f;
    } else if (heard != NULL) {
        enemy->last_known = heard->pos;
        enemy->have_last = true;
        enemy->lose_timer = 0.0f;
    } else {
        enemy->lose_timer += dt;
        if (enemy->lose_timer > 6.0f) enemy->have_last = false;
    }

    previous = enemy->state;
    if (seen != NULL && seen_distance <= 17.0f) enemy->state = STRIKE_ENEMY_ATTACK;
    else if (seen != NULL || enemy->have_last) enemy->state = STRIKE_ENEMY_CHASE;
    else if (enemy->has_goal && !enemy->hold &&
             vec2_length(enemy->goal.x - enemy->pos.x, enemy->goal.z - enemy->pos.z) > 1.5f)
        enemy->state = STRIKE_ENEMY_PATROL;
    else enemy->state = STRIKE_ENEMY_IDLE;

    switch (enemy->state) {
    case STRIKE_ENEMY_ATTACK: {
        mv_vec3 to_target;
        mv_vec3 target_direction;
        float distance;
        bool aimed;

        if (previous != STRIKE_ENEMY_ATTACK) {
            enemy->fire_timer = random_range(enemy, 0.3f, 0.6f) / enemy->skill;
            enemy->burst_left = 0;
        }
        to_target = mv_vec3_sub(seen->pos, enemy->pos);
        to_target.y = 0.0f;
        distance = mv_vec3_length(to_target);
        target_direction = distance > 0.001f ? mv_vec3_scale(to_target, 1.0f / distance) :
                           strike_enemy_forward(enemy);
        turn_toward(enemy, yaw_to(target_direction), 7.0f, dt);
        enemy->strafe_timer -= dt;
        if (enemy->strafe_timer <= 0.0f) {
            enemy->strafe_dir = random_range_int(enemy, -1, 1);
            enemy->strafe_timer = random_range(enemy, 0.6f, 1.5f);
        }
        if (!enemy->hold) {
            want_x = -target_direction.z * (float)enemy->strafe_dir * 1.8f;
            want_z = target_direction.x * (float)enemy->strafe_dir * 1.8f;
        }
        enemy->fire_timer -= dt;
        aimed = fabsf(strike_wrap_angle(yaw_to(target_direction) - enemy->yaw)) < 0.15f;
        if (aimed && enemy->fire_timer <= 0.0f) {
            if (enemy->burst_left <= 0) enemy->burst_left = random_range_int(enemy, 2, 4);
            --enemy->burst_left;
            enemy->fire_timer = enemy->burst_left > 0 ?
                (enemy->rifle ? 0.11f : 0.2f) : random_range(enemy, 0.7f, 1.3f) / enemy->skill;
            event.fired = true;
            event.target_id = seen->id;
            event.from = strike_enemy_gun_position(enemy);
            enemy->flash = 0.06f;
            enemy->noise_timer = 0.4f;
            /* Accuracy changes angular error, not whether an already
               traced bullet is allowed to hit. Sight and gun origins differ. */
            float error=(.14f+distance*(enemy->rifle?.032f:.046f))/enemy->skill;
            float dx=random_range(enemy,-error,error);
            float dy=random_range(enemy,-error,error);
            mv_vec3 aim=mv_vec3_add(seen->pos,mv_vec3_make(-target_direction.z*dx,
                    (seen->crouching?.84f:1.13f)+dy,target_direction.x*dx));
            mv_vec3 dir=mv_vec3_normalize(mv_vec3_sub(aim,event.from));
            float depth=distance+3,wall=depth;
            event.hit=strike_trace_body(seen->pos,seen->yaw,seen->crouching,
                                         event.from,dir,depth,&depth,&event.group);
            if(event.hit)event.target_distance=depth;
            if(world && world->raycast && world->raycast(world->context,event.from,dir,depth,&wall)){
                depth=wall;
                event.hit=false;
            }
            event.to=mv_vec3_add(event.from,mv_vec3_scale(dir,depth));
            event.damage = enemy->rifle ?
                9.0f + random_range(enemy, 0.0f, 3.0f) :
                5.0f + random_range(enemy, 0.0f, 2.0f);
        }
        break;
    }
    case STRIKE_ENEMY_CHASE: {
        const mv_vec3 target = enemy->last_known;
        if (vec2_length(target.x - enemy->pos.x, target.z - enemy->pos.z) < 1.5f && seen == NULL) {
            enemy->have_last = false;
            break;
        }
        if (!enemy->hold) move_toward(enemy, target, 4.2f, dt, world, &want_x, &want_z);
        break;
    }
    case STRIKE_ENEMY_PATROL:
        move_toward(enemy, enemy->goal, 3.8f, dt, world, &want_x, &want_z);
        break;
    case STRIKE_ENEMY_IDLE:
        enemy->idle_timer += dt;
        turn_toward(enemy, enemy->look_yaw + 0.5f * sinf(enemy->idle_timer * 0.7f + (float)enemy->id),
                    2.0f, dt);
        break;
    case STRIKE_ENEMY_DEAD:
        break;
    }

    before = enemy->pos;
    want_x*=1-enemy->slow;
    want_z*=1-enemy->slow;
    enemy->slow=max_float(0,enemy->slow-2*dt);
    enemy->vel.x = want_x;
    enemy->vel.z = want_z;
    enemy->vel.y -= 20.0f * dt;
    if (world != NULL && world->move_character != NULL) {
        world->move_character(world->context, &enemy->pos, &enemy->vel,
                              ENEMY_RADIUS, ENEMY_HEIGHT, dt);
    } else {
        enemy->pos = mv_vec3_add(enemy->pos, mv_vec3_scale(enemy->vel, dt));
    }
    wanted_length = vec2_length(want_x, want_z);
    enemy->speed_now = wanted_length;
    if (wanted_length > 0.1f) {
        const float moved = vec2_length(enemy->pos.x - before.x, enemy->pos.z - before.z);
        if (moved < wanted_length * dt * 0.3f) enemy->stuck += dt;
        else enemy->stuck = max_float(0.0f, enemy->stuck - dt);
    } else {
        enemy->stuck = 0.0f;
    }
    return event;
}

bool strike_enemy_take_damage(strike_enemy *enemy, float damage, mv_vec3 from)
{
    if (enemy == NULL || enemy->state == STRIKE_ENEMY_DEAD) return false;
    enemy->hp -= damage;
    enemy->hit_flash = 0.12f;
    if (enemy->hp <= 0.0f) {
        enemy->state = STRIKE_ENEMY_DEAD;
        enemy->last_known = from;
        enemy->dead_time = 0.0f;
        return true;
    }
    enemy->last_known = from;
    enemy->have_last = true;
    enemy->lose_timer = 0.0f;
    return false;
}

/* Локальные координаты от ступней. Те же объёмы рисует режим Boxes. */
strike_aabb strike_zone_box(strike_hitgroup group, bool duck)
{
    static const strike_aabb zones[HIT_ZONE_COUNT]={
        [HIT_CHEST]   ={{-.23f,.96f,-.18f},{.23f,1.45f,.18f}},
        [HIT_HEAD]    ={{-.20f,1.45f,-.20f},{.20f,1.85f,.20f}},
        [HIT_STOMACH] ={{-.23f,.72f,-.18f},{.23f,.96f,.18f}},
        [HIT_ARM_L]   ={{-.36f,.79f,-.15f},{-.23f,1.44f,.15f}},
        [HIT_ARM_R]   ={{.23f,.79f,-.15f},{.36f,1.44f,.15f}},
        [HIT_LEG_L]   ={{-.22f,0,-.14f},{0,.72f,.14f}},
        [HIT_LEG_R]   ={{0,0,-.14f},{.22f,.72f,.14f}}
    };
    strike_aabb b=zones[group];
    if(duck){ b.min.y*=1.35f/1.85f; b.max.y*=1.35f/1.85f; }
    return b;
}

static mv_vec3 local_direction(mv_vec3 v,float c,float s)
{
    return mv_vec3_make(c*v.x+s*v.z,v.y,c*v.z-s*v.x);
}

bool strike_trace_body(mv_vec3 feet,float yaw,bool duck,mv_vec3 origin,
                       mv_vec3 dir,float limit,float *distance,strike_hitgroup *zone)
{
    const float c=cosf(yaw),s=sinf(yaw);
    origin=local_direction(mv_vec3_sub(origin,feet),c,s);
    dir=local_direction(dir,c,s);
    strike_hitgroup best=HIT_ZONE_COUNT;
    for(int i=0;i<HIT_ZONE_COUNT;i++){
        float t;
        if(strike_ray_aabb(origin,dir,strike_zone_box((strike_hitgroup)i,duck),&t) && t<limit){
            best=(strike_hitgroup)i;
            limit=t;
        }
    }
    if(best==HIT_ZONE_COUNT)return false;
    if(distance)*distance=limit;
    if(zone)*zone=best;
    return true;
}

bool strike_enemy_ray_hit(const strike_enemy *enemy,mv_vec3 origin,mv_vec3 direction,
                          float max_distance,float *distance_out,bool *head_out)
{
    strike_hitgroup group;
    if(!strike_enemy_alive(enemy) || !strike_trace_body(enemy->pos,enemy->yaw,enemy->crouching,
        origin,direction,max_distance,distance_out,&group))return false;
    if(head_out)*head_out=group==HIT_HEAD;
    return true;
}
