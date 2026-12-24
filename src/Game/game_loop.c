#include "Game/game_loop.h"

#include <math.h>
#include <string.h>

#include "Math/geometry.h"

#define GAME_LOOP_MAX_FRAME_DT 0.05f
#define GAME_LOOP_MAX_FIXED_STEPS 8

static float min_float(float a, float b) { return a < b ? a : b; }
static float max_float(float a, float b) { return a > b ? a : b; }

static void emit_audio(strike_game_loop *game, strike_sound_id sound,
                       float volume, float pitch, float pan)
{
    if (game != NULL && game->audio_callback != NULL)
        game->audio_callback(game->audio_context, sound, volume, pitch, pan);
}

static mv_move_result loop_move_character(void *context, mv_vec3 position, mv_vec3 velocity,
                                          float dt, mv_hull hull, uint32_t flags)
{
    strike_game_loop *game = (strike_game_loop *)context;
    mv_move_result result;
    mv_vec3 old_position = position;
    (void)flags;
    memset(&result, 0, sizeof(result));
    result.pos = position;
    result.vel = velocity;
    if (game == NULL || !game->runtime.initialized) return result;
    /* Movement uses 40 units per metre. Level, bot and ray geometry use metres. */
    const float scale = 1.0f / STRIKE_PLAYER_UNITS_PER_METER;
    result.pos = mv_vec3_scale(position, scale);
    result.vel = mv_vec3_scale(velocity, scale);
    result.on_ground = strike_level_move(&game->runtime.level, &result.pos, &result.vel,
                                         hull.half_width*scale, hull.height*scale, dt);
    /* Сохраняем контакт только при спуске с опоры. Прыжок не притягиваем. */
    if(!result.on_ground && game->runtime.player.movement_state.on_ground && velocity.y<0 &&
       strike_level_snap_down(&game->runtime.level,&result.pos,hull.half_width*scale)){
        result.vel.y=0;
        result.on_ground=true;
    }
    result.pos = mv_vec3_scale(result.pos, STRIKE_PLAYER_UNITS_PER_METER);
    result.vel = mv_vec3_scale(result.vel, STRIKE_PLAYER_UNITS_PER_METER);
    result.ground_normal = result.on_ground ? mv_vec3_make(0.0f, 1.0f, 0.0f) :
                                               mv_vec3_make(0.0f, 0.0f, 0.0f);
    result.hit_wall = fabsf(result.pos.x - (old_position.x + velocity.x * dt)) > 1.0e-3f ||
                      fabsf(result.pos.z - (old_position.z + velocity.z * dt)) > 1.0e-3f;
    game->practice.wall=result.hit_wall;
    result.hit_ceiling = velocity.y > 0.0f && result.vel.y == 0.0f;
    return result;
}

static bool loop_is_free(void *context, mv_vec3 position, mv_hull hull)
{
    strike_game_loop *game = (strike_game_loop *)context;
    strike_aabb body;
    if (game == NULL || !game->runtime.initialized) return false;
    const float scale = 1.0f / STRIKE_PLAYER_UNITS_PER_METER;
    body = strike_make_body(mv_vec3_scale(position,scale), hull.half_width*scale, hull.height*scale);
    return !strike_level_overlaps_any(&game->runtime.level, body);
}

static mv_input_state make_movement_input(const strike_input_frame *frame, bool jump_pressed)
{
    mv_input_state input;
    memset(&input, 0, sizeof(input));
    if (frame == NULL) return input;
    input.forward = frame->move_y > 0.5f;
    input.back = frame->move_y < -0.5f;
    input.right = frame->move_x > 0.5f;
    input.left = frame->move_x < -0.5f;
    input.jump_held = frame->jump;
    input.jump_pressed = jump_pressed;
    input.crouch_held = frame->crouch;
    input.walk_held = frame->quiet;
    input.attack1_held = frame->fire_held;
    input.attack2_held = frame->aim_held;
    return input;
}

static void toggle_buy(strike_game_loop *game, bool open)
{
    if (game == NULL || game->buy_open == open) return;
    game->pending=(strike_input_frame){0};
    game->buy_open = open;
    game->wait_release=true;
    strike_input_set_captured(&game->input, !open && game->state == STRIKE_GAME_LOOP_PLAYING);
    strike_input_reset_latches(&game->input);
    emit_audio(game, STRIKE_SOUND_CLICK, 0.45f, 1.0f, 0.5f);
}

bool strike_game_loop_init(strike_game_loop *game,
                           const strike_settings *settings,
                           const strike_weapon_catalog *weapons,
                           const mv_config *movement_config,
                           const strike_input_backend *input_backend,
                           uint64_t random_seed,
                           strike_runtime_event_fn event_callback,
                           void *event_context)
{
    strike_settings defaults;
    if (game == NULL) return false;
    memset(game, 0, sizeof(*game));
    if (settings != NULL) game->settings = *settings;
    else {
        strike_settings_default(&defaults);
        game->settings = defaults;
    }
    strike_settings_clamp(&game->settings);
    if (input_backend != NULL) game->input_backend = *input_backend;
    strike_input_init(&game->input, &game->input_backend, &game->settings);
    if (!strike_match_runtime_init(&game->runtime, &game->settings, weapons,
                                   movement_config, random_seed,
                                   event_callback, event_context)) {
        memset(game, 0, sizeof(*game));
        return false;
    }
    game->random_seed = random_seed;
    strike_combat_init(&game->combat, random_seed ^ UINT64_C(0xA0761D6478BD642F));
    game->state = STRIKE_GAME_LOOP_MENU;
    game->current_fov = game->settings.fov;
    game->initialized = true;
    return true;
}

void strike_game_loop_destroy(strike_game_loop *game)
{
    if (game == NULL) return;
    if (game->initialized) strike_match_runtime_destroy(&game->runtime);
    strike_input_set_captured(&game->input, false);
    memset(game, 0, sizeof(*game));
}

void strike_leave_ranked(strike_game_loop *g)
{
    if(!g || !g->rating.active)return;
    g->rating.active=false;
    if(!g->practice_backup.saved)return;
    strike_player *p=&g->runtime.player;
    p->recoil_scale=g->practice_backup.recoil;
    p->base_scale=g->practice_backup.spread;
    p->move_scale=g->practice_backup.move;
    p->hurt_scale=g->practice_backup.punch;
    g->runtime.compact=g->practice_backup.compact;
    g->runtime.box_economy=g->practice_backup.paid;
    g->show_ballistics=g->practice_backup.stats;
    g->practice_backup.saved=false;
}

bool strike_game_loop_start_match(strike_game_loop *game)
{
    if (!game || !game->initialized)return false;
    strike_rating *rating=&game->rating;
    if(rating->active){
        if(rating->invalid || game->runtime.settings.map!=STRIKE_MAP_BOXES || game->runtime.duel)
            return false;
        rating->settled=rating->save_error=false;
        rating->delta=0;
        rating->opponent=((rating->points+125)/250)*250;
        if(!game->practice_backup.saved){
            const strike_player *before=&game->runtime.player;
            game->practice_backup.saved=true;
            game->practice_backup.recoil=before->recoil_scale;
            game->practice_backup.spread=before->base_scale;
            game->practice_backup.move=before->move_scale;
            game->practice_backup.punch=before->hurt_scale;
            game->practice_backup.compact=game->runtime.compact;
            game->practice_backup.paid=game->runtime.box_economy;
            game->practice_backup.stats=game->show_ballistics;
        }
        game->runtime.box_economy=true;
        game->runtime.compact=true;
        game->show_ballistics=false;
        strike_player *p=&game->runtime.player;
        p->base_scale=p->move_scale=p->recoil_scale=1;
        p->hurt_scale=.15f;
    }
    if(!strike_match_runtime_start(&game->runtime))return false;
    if(rating->active){
        for(size_t i=0;i<game->runtime.enemy_count;i++){
            strike_enemy *bot=&game->runtime.enemies[i];
            float skill=bot->team==(int)game->runtime.match.player_team ?
                1.0f : .65f+.00035f*(float)rating->opponent;
            strike_enemy_set_skill(bot,skill);
        }
    }
    if(!game->original_rate)game->original_rate=game->runtime.player.movement.config.tick_rate;
    game->runtime.player.movement.config.tick_rate=game->runtime.level.map_id==STRIKE_MAP_BOXES ? 64 : game->original_rate;
    game->box_time=0;
    game->pending=(strike_input_frame){0};
    game->state = STRIKE_GAME_LOOP_PLAYING;
    game->buy_open = false;
    game->practice=(strike_range_feedback){0};
    memset(game->fallen,0,sizeof game->fallen);
    game->fixed_accumulator = 0.0f;
    game->ladder_blocked = game->climbing = false;
    game->jump_latch = false;
    strike_combat_init(&game->combat, game->random_seed ^ UINT64_C(0xA0761D6478BD642F));
    strike_input_reset_latches(&game->input);
    game->zoom_t = 0.0f;
    game->current_fov = game->settings.fov;
    strike_input_set_captured(&game->input, true);
    return true;
}

void strike_game_loop_set_paused(strike_game_loop *game, bool paused)
{
    if (game == NULL || !game->initialized) return;
    if (paused) {
        if (game->state == STRIKE_GAME_LOOP_PLAYING) {
            game->state = STRIKE_GAME_LOOP_PAUSED;
            game->buy_open = false;
            strike_input_set_captured(&game->input, false);
            emit_audio(game, STRIKE_SOUND_CLICK, 0.45f, 1.0f, 0.5f);
        }
    } else if (game->state == STRIKE_GAME_LOOP_PAUSED) {
        game->state = STRIKE_GAME_LOOP_PLAYING;
        game->wait_release=true;
        strike_input_set_captured(&game->input, !game->buy_open);
        emit_audio(game, STRIKE_SOUND_CLICK, 0.45f, 1.0f, 0.5f);
    }
}

bool strike_game_loop_try_buy(strike_game_loop *game, int item)
{
    if (game == NULL || !game->initialized || !game->buy_open) return false;
    if((game->runtime.duel || game->runtime.level.map_id==STRIKE_MAP_RANGE || (game->runtime.level.map_id==STRIKE_MAP_BOXES && !game->runtime.box_economy)) && item>=0 && (size_t)item<game->runtime.weapons.count){
        if(game->runtime.level.map_id==STRIKE_MAP_BOXES){
            int slot=game->runtime.weapons.items[item].slot;
            if(slot<0 || slot>2)return false;
            game->runtime.box_loadout[slot]=item+1;
        }
        strike_player_give_weapon(&game->runtime.player,item);
        return true;
    }
    {
        const bool purchased = strike_match_runtime_try_buy(&game->runtime, item) == STRIKE_BUY_OK;
        if (purchased) emit_audio(game, STRIKE_SOUND_CLICK, 0.55f, 1.0f, 0.5f);
        else emit_audio(game, STRIKE_SOUND_BEEP, 0.35f, 0.85f, 0.5f);
        return purchased;
    }
}

void strike_game_loop_set_buy_open(strike_game_loop *game, bool open)
{
    if (game == NULL || game->state != STRIKE_GAME_LOOP_PLAYING ||
        (game->runtime.match.phase != STRIKE_MATCH_FREEZE && game->runtime.level.map_id!=STRIKE_MAP_RANGE) ||
        !strike_player_alive(&game->runtime.player)) open = false;
    toggle_buy(game, open);
}

void strike_game_loop_set_audio_callback(strike_game_loop *game,
                                         strike_game_audio_callback callback, void *context)
{
    if (game == NULL) return;
    game->audio_callback = callback;
    game->audio_context = context;
}

void strike_game_loop_set_input_backend(strike_game_loop *game,
                                        const strike_input_backend *backend)
{
    if (game == NULL) return;
    if (backend != NULL) game->input_backend = *backend;
    else memset(&game->input_backend, 0, sizeof(game->input_backend));
    strike_input_set_backend(&game->input, &game->input_backend);
}

const strike_input_frame *strike_game_loop_input(const strike_game_loop *game)
{
    return game != NULL ? strike_input_get_frame(&game->input) : NULL;
}

/* Измеряем от первого тика торможения до исчезновения штрафа движения.
   Остановка у стены и приземление не считаются результатом упражнения. */
static void measure_stop(strike_game_loop *game,const mv_input_state *in,
                         mv_vec3 before,bool grounded)
{
    strike_player *p=&game->runtime.player;
    strike_range_feedback *f=&game->practice;
    const strike_weapon *w=strike_player_weapon_const(p);
    if(f->wall || !grounded || !p->on_ground || !w || w->def.melee){
        f->braking_ticks=0;
        return;
    }
    mv_weapon_speed spec=strike_weapon_movement_speed(&w->def);
    float max=p->scoped && spec.max_speed_scoped>0 ? spec.max_speed_scoped : spec.max_speed;
    float speed=mv_speed2d(before);
    float x=(float)in->right-(float)in->left,z=(float)in->forward-(float)in->back;
    float c=cosf(p->yaw),s=sinf(p->yaw);
    float along=(x*c+z*s)*before.x+(x*s-z*c)*before.z;
    bool counter=along < -.5f*speed;
    if(speed<=p->movement.config.accuracy_threshold*max ||
       (!counter && (x!=0 || z!=0)) || mv_speed2d(p->movement_state.vel)>=speed){
        f->braking_ticks=0;
        return;
    }
    if(!f->braking_ticks)f->counter=false;
    f->counter|=counter;
    ++f->braking_ticks;
    if(mv_system_is_accurate(&p->movement,&p->movement_state,&spec,p->scoped)){
        f->last_stop_ms=1000.f*(float)f->braking_ticks*strike_player_tick_dt(p);
        f->last_counter=f->counter;
        f->braking_ticks=0;
    }
}

static bool near_ladder(const strike_game_loop *game)
{
    if(!game || game->runtime.duel)return false;
    const strike_player *p=&game->runtime.player;
    const strike_ladder l=game->runtime.level.ladder;
    if(l.top<=0 || p->frozen || !strike_player_alive(p))return false;
    float dz=p->pos.z-l.z;
    return fabsf(p->pos.x-l.x)<.61f && p->pos.y<=l.top+.05f &&
           dz>=(p->pos.y>=l.top-.001f ? -.6f : .30f) && dz<=.54f;
}

static void ladder_input(strike_game_loop *game,mv_input_state *in)
{
    const strike_player *p=&game->runtime.player;
    const strike_ladder l=game->runtime.level.ladder;
    bool attached=game->climbing;
    game->climbing=false;
    if(!near_ladder(game)){
        game->ladder_blocked=false;
        return;
    }
    if(in->left || in->right){
        game->ladder_blocked=attached;
        return;
    }
    if(game->ladder_blocked && !p->on_ground)return;
    game->ladder_blocked=false;
    bool top=p->pos.y>=l.top-.001f;
    if(!attached){
        /* Вход только при движении лицом к лестнице. Поперечный проход свободен. */
        if(cosf(p->yaw)<.65f || in->jump_pressed || in->forward==in->back)return;
        if(top ? !in->back : !in->forward)return;
    }
    if((p->pos.y<=.001f && !in->forward) ||
       (top && p->pos.z<l.z+.25f && !in->back))return;
    game->climbing=!in->jump_pressed;
    const float dt=strike_player_tick_dt(p),speed=2.4f;
    const float gap=l.z+.47f-p->pos.z;
    mv_vec3 v={0};
    in->climbing=true;
    if(in->jump_pressed){
        v.z=3;
        game->ladder_blocked=true;
    }else if(in->forward && p->pos.y>=l.top-.001f){
        v.z=-speed;
    }else if(in->back && gap>.001f){
        /* Перед спуском выносим корпус за край площадки. */
        v.z=fminf(speed,gap/dt);
    }else if(in->forward || in->back){
        v.z=fmaxf(-speed,fminf(speed,gap/dt));
        v.y=in->forward ? fminf(speed,(l.top-p->pos.y)/dt) : -speed;
    }
    /* На выходе сохраняем опору, если под ногами уже есть настил. */
    if(v.y==0 && p->pos.y>=l.top-.001f && p->pos.z+v.z*dt-l.z<p->movement.config.hull_half_width/STRIKE_PLAYER_UNITS_PER_METER-.001f)
        v.y=-.1f;
    in->climb_velocity=mv_vec3_scale(v,STRIKE_PLAYER_UNITS_PER_METER);
}

static void update_falls(strike_game_loop *game,float dt)
{
    if(game->runtime.duel || game->runtime.level.map_id==STRIKE_MAP_BOXES)return;
    for(size_t i=0;i<game->runtime.enemy_count;i++)
        sl_fall_update(&game->fallen[i],&game->runtime.enemies[i],&game->runtime.level,dt);
}

static float look_sensitivity(const strike_game_loop *game)
{
    return game->settings.sensitivity * 0.022f *
        ((1.0f - game->zoom_t) + game->zoom_t *
         (game->current_fov / max_float(game->settings.fov, 1.0f)) * game->settings.zoom_sens);
}

static void exit_scope(strike_game_loop *game)
{
    game->runtime.player.scoped=false;
    game->zoom_t=0;
    game->current_fov=game->settings.fov;
}

static void simulate(strike_game_loop *game,float dt,strike_input_frame input_copy,bool captured_at_poll)
{
    strike_player *player;
    strike_weapon *weapon;
    mv_world world;
    bool want_fire;
    float hp_before_runtime;
    int fixed_steps = 0;
    float sensitivity;

    player = &game->runtime.player;
    game->shot_noise = false;
    if (input_copy.buy_pressed && (game->runtime.match.phase == STRIKE_MATCH_FREEZE || game->runtime.level.map_id==STRIKE_MAP_RANGE) &&
        strike_player_alive(player)) toggle_buy(game, !game->buy_open);

    if (game->buy_open) {
        exit_scope(game);
        strike_match_runtime_update(&game->runtime, dt, input_copy.use_held, true, false);
        strike_combat_update(&game->combat, dt);
        update_falls(game,dt);
        if ((game->runtime.match.phase != STRIKE_MATCH_FREEZE && game->runtime.level.map_id!=STRIKE_MAP_RANGE)) toggle_buy(game, false);
        if (game->runtime.match.phase == STRIKE_MATCH_OVER) game->state = STRIKE_GAME_LOOP_MATCH_OVER;
        return;
    }

    if (!game->runtime.duel && strike_player_alive(player) &&
        (game->runtime.match.phase==STRIKE_MATCH_FREEZE || game->runtime.match.phase==STRIKE_MATCH_LIVE) &&
        (input_copy.drop_pressed || input_copy.pickup_pressed)) {
        bool changed=input_copy.drop_pressed ? strike_drop_weapon(&game->runtime,false)
                                            : strike_pickup_weapon(&game->runtime);
        if(changed){
            strike_input_reset_latches(&game->input);
            game->wait_release=true;
            input_copy.aim_held=false;
            input_copy.weapon_slot=0;
            input_copy.next_weapon=false;
        }
    }
    if (input_copy.weapon_slot >= 1 && input_copy.weapon_slot <= 3) {
        strike_player_select_slot(player, input_copy.weapon_slot - 1);
        strike_input_reset_latches(&game->input);
    }
    if (input_copy.next_weapon) {
        strike_player_next_owned(player);
        strike_input_reset_latches(&game->input);
    }

    sensitivity = look_sensitivity(game);
    {
        strike_player_view_input view_input;
        view_input.look_x = input_copy.look_x;
        view_input.look_y = input_copy.look_y;
        view_input.quiet = input_copy.quiet;
        strike_player_update_view(player, view_input, dt, sensitivity, game->settings.invert_y);
    }

    /* Таймер оружия уже обновлён. В первый доступный тик точность и
       скорость движения должны учитывать вернувшуюся оптику. */
    weapon = strike_player_weapon(player);
    player->scoped = weapon && weapon->def.zoom_fov>0 && input_copy.aim_held &&
        weapon->cooldown<=0 && weapon->mag>0 && !weapon->reloading && strike_player_alive(player);
    if (player->scoped) {
        const float target=weapon->def.zoom_fov*(game->input.aim_latch==2 ? .5f : 1.0f);
        const float blend=min_float(1.0f,14.0f*dt);
        game->zoom_t += (1.0f-game->zoom_t)*blend;
        game->current_fov += (target-game->current_fov)*blend;
    } else {
        exit_scope(game);
    }

    game->jump_latch = game->jump_latch || input_copy.jump_pressed;
    game->fixed_accumulator += dt;
    world.context = game;
    world.move_character = loop_move_character;
    world.is_free = loop_is_free;
    while (game->fixed_accumulator >= strike_player_tick_dt(player) &&
           fixed_steps < GAME_LOOP_MAX_FIXED_STEPS) {
        mv_input_state move_input = make_movement_input(&input_copy, game->jump_latch);
        ladder_input(game,&move_input);
        mv_vec3 before=player->movement_state.vel;
        bool grounded=player->on_ground;
        (void)strike_player_tick(player, &move_input, &world, -1.0f);
        if(game->runtime.level.map_id==STRIKE_MAP_RANGE || game->runtime.level.map_id==STRIKE_MAP_BOXES)
            measure_stop(game,&move_input,before,grounded);
        game->jump_latch = false;
        game->fixed_accumulator -= strike_player_tick_dt(player);
        ++fixed_steps;
        ++game->simulation_ticks;
    }

    if (strike_player_alive(player)) {
        weapon = strike_player_weapon(player);
        if (weapon != NULL) {
            if (input_copy.reload_pressed) {
                if (weapon->def.melee) strike_weapon_start_trick_spin(weapon);
                else if (strike_weapon_start_reload(weapon))
                    emit_audio(game, STRIKE_SOUND_RELOAD, 0.65f, 1.0f, 0.5f);
            }
            if (input_copy.inspect_pressed) strike_weapon_start_inspect(weapon);
            want_fire = input_copy.fire_pressed || (weapon->def.automatic && input_copy.fire_held);
            if (game->wait_release && captured_at_poll && !input_copy.fire_held)game->wait_release=false;
            if (want_fire && !game->wait_release && game->runtime.match.phase == STRIKE_MATCH_LIVE) {
                /* До инкремента spray_index, чтобы прицел показывал разброс этого выстрела. */
                const float shot_spread=strike_player_spread_degrees(player);
                if (strike_weapon_fire(weapon)) {
                    strike_combat_result combat_result;
                    strike_sound_id shot_sound = STRIKE_SOUND_PISTOL_SHOT;
                    memset(&combat_result, 0, sizeof(combat_result));
                    if (weapon->def.melee) {
                        shot_sound = STRIKE_SOUND_KNIFE;
                        combat_result = strike_combat_melee(&game->combat, &game->runtime);
                    } else {
                        if (weapon->def.sound == 1) shot_sound = STRIKE_SOUND_RIFLE_SHOT;
                        else if (weapon->def.sound == 2) shot_sound = STRIKE_SOUND_SNIPER_SHOT;
                        if(game->runtime.level.map_id==STRIKE_MAP_RANGE || game->runtime.level.map_id==STRIKE_MAP_BOXES){
                            mv_weapon_speed spec=strike_weapon_movement_speed(&weapon->def);
                            game->practice.has_shot=true;
                            game->practice.shot_spread=shot_spread;
                            game->practice.moving_shot=!mv_system_is_accurate(&player->movement,
                                &player->movement_state,&spec,player->scoped);
                        }
                        combat_result = strike_combat_fire(&game->combat, &game->runtime,
                                                           shot_spread);
                    }
                    emit_audio(game, shot_sound, 0.8f, 1.0f, 0.5f);
                    if (combat_result.hit)
                        emit_audio(game, combat_result.headshot ? STRIKE_SOUND_HEADSHOT : STRIKE_SOUND_HIT,
                                   0.55f, combat_result.headshot ? 1.05f : 1.0f, 0.5f);
                    game->shot_noise = true;
                } else if (weapon->mag == 0 && !weapon->reloading) {
                    emit_audio(game, STRIKE_SOUND_BEEP, 0.35f, 0.85f, 0.5f);
                    if (strike_weapon_start_reload(weapon))
                        emit_audio(game, STRIKE_SOUND_RELOAD, 0.65f, 1.0f, 0.5f);
                }
            }
        }
    }

    hp_before_runtime = player->hp;
    strike_match_runtime_update(&game->runtime, dt, input_copy.use_held,
                                game->buy_open, game->shot_noise);
    /* Сбрасываем оптику только после расчёта выстрела. Состояние ПКМ
       остаётся у подсистемы ввода, в том числе при переключении по клику. */
    weapon = strike_player_weapon(player);
    if (!strike_player_alive(player)) game->input.aim_latch=0;
    if (!weapon || weapon->cooldown>0 || weapon->reloading || !strike_player_alive(player)) {
        exit_scope(game);
    }
    if (game->runtime.player.hp + 0.01f < hp_before_runtime)
        emit_audio(game, STRIKE_SOUND_HURT, 0.75f, 1.0f, 0.5f);
    strike_combat_update(&game->combat, dt);
    update_falls(game,dt);
    if (game->runtime.match.phase == STRIKE_MATCH_OVER)
        game->state = STRIKE_GAME_LOOP_MATCH_OVER;
}

void strike_game_loop_update(strike_game_loop *game, float dt)
{
    const strike_input_frame *frame;
    strike_input_frame input_copy;
    if (game == NULL || !game->initialized || !isfinite(dt) || dt <= 0.0f) return;
    dt = min_float(dt, GAME_LOOP_MAX_FRAME_DT);
    game->frame_dt = dt;
    strike_input_set_toggles(&game->input, game->settings.toggle_aim, game->settings.toggle_crouch);
    /* Пока курсор свободен, fire_held принудительно ложен. Такой кадр
       не подтверждает отпускание ЛКМ при закрытии магазина через B. */
    const bool captured_at_poll = strike_input_is_captured(&game->input);
    /* Обрабатываем клики каждый кадр, включая промежутки между тиками.
       Во время работы затвора повторный клик отменяет возврат оптики. */
    const strike_weapon *active=strike_player_weapon_const(&game->runtime.player);
    game->input.allow_second_zoom=active && active->def.zoom_fov>0 &&
        active->cooldown<=0 && !active->reloading && active->mag>0;
    strike_input_update(&game->input);
    frame = strike_input_get_frame(&game->input);
    if (frame == NULL) return;
    input_copy = *frame;

    if (input_copy.escape_pressed) {
        game->pending=(strike_input_frame){0};
        if (game->buy_open) { toggle_buy(game,false); return; }
        if (game->state == STRIKE_GAME_LOOP_PLAYING) strike_game_loop_set_paused(game, true);
        else if (game->state == STRIKE_GAME_LOOP_PAUSED) strike_game_loop_set_paused(game, false);
        return;
    }
    if(game->state==STRIKE_GAME_LOOP_MATCH_OVER)update_falls(game,dt);
    if (game->state == STRIKE_GAME_LOOP_PAUSED || game->state == STRIKE_GAME_LOOP_MENU ||
        game->state == STRIKE_GAME_LOOP_MATCH_OVER) return;

    if(game->runtime.level.map_id!=STRIKE_MAP_BOXES){
        simulate(game,dt,input_copy,captured_at_poll);
        return;
    }
    /* В полигоне часы оружия, игрока, ИИ и раунда идут вместе.
       Ввод мыши виден каждый кадр. Нажатия сохраняем до следующего тика. */
    strike_input_frame *p=&game->pending;
    if(!game->buy_open && captured_at_poll){
        strike_player_view_input look={input_copy.look_x,input_copy.look_y,input_copy.quiet};
        strike_player_look(&game->runtime.player,look,look_sensitivity(game),game->settings.invert_y);
    }
    p->jump_pressed|=input_copy.jump_pressed;
    p->fire_pressed|=input_copy.fire_pressed;
    p->inspect_pressed|=input_copy.inspect_pressed;
    p->reload_pressed|=input_copy.reload_pressed;
    p->drop_pressed|=input_copy.drop_pressed;
    p->pickup_pressed|=input_copy.pickup_pressed;
    p->buy_pressed|=input_copy.buy_pressed;
    p->next_weapon|=input_copy.next_weapon;
    if(input_copy.weapon_slot)p->weapon_slot=input_copy.weapon_slot;
    const float tick=1.f/64;
    game->box_time+=dt;
    while(game->box_time>=tick && game->state==STRIKE_GAME_LOOP_PLAYING){
        p->move_x=input_copy.move_x;
        p->move_y=input_copy.move_y;
        p->quiet=input_copy.quiet;
        p->crouch=input_copy.crouch;
        p->aim_held=input_copy.aim_held;
        p->jump=input_copy.jump;
        p->fire_held=input_copy.fire_held;
        simulate(game,tick,*p,captured_at_poll);
        *p=(strike_input_frame){0};
        game->box_time-=tick;
    }
}
