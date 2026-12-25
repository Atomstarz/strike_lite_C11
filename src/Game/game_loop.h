#ifndef STRIKE_GAME_LOOP_H
#define STRIKE_GAME_LOOP_H

#include <stdbool.h>
#include <stdint.h>

#include "Engine/input.h"
#include "Engine/audio.h"
#include "Game/combat.h"
#include "Game/fall.h"
#include "Game/rating.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*strike_game_audio_callback)(void *context, strike_sound_id sound,
                                           float volume, float pitch, float pan);

typedef enum strike_game_loop_state {
    STRIKE_GAME_LOOP_MENU = 0,
    STRIKE_GAME_LOOP_PLAYING,
    STRIKE_GAME_LOOP_PAUSED,
    STRIKE_GAME_LOOP_MATCH_OVER
} strike_game_loop_state;

typedef struct strike_range_feedback {
    int braking_ticks;
    float last_stop_ms, last_counter_ms, shot_spread;
    bool last_counter, counter, has_shot, moving_shot, wall;
} strike_range_feedback;

typedef struct strike_game_loop {
    strike_rating rating;
    struct {
        bool saved,compact,paid,stats;
        float recoil,spread,move,punch;
    } practice_backup;
    strike_range_feedback practice;
    sl_fall fallen[STRIKE_MATCH_MAX_BOTS];
    strike_settings settings;
    strike_match_runtime runtime;
    strike_input input;
    strike_combat combat;
    strike_input_backend input_backend;
    strike_game_audio_callback audio_callback;
    void *audio_context;
    uint64_t random_seed;

    strike_game_loop_state state;
    bool initialized;
    bool buy_open, wait_release;
    bool quit_requested;
    bool show_ballistics;
    bool shot_noise;
    bool jump_latch, ladder_blocked, climbing;
    double box_time;
    strike_input_frame pending;
    float original_rate;
    double fixed_accumulator; /* секунды, остаток между фиксированными шагами */
    float zoom_t;
    float current_fov;
    float frame_dt;
    unsigned long simulation_ticks;
} strike_game_loop;

bool strike_game_loop_init(strike_game_loop *game,
                           const strike_settings *settings,
                           const strike_weapon_catalog *weapons,
                           const mv_config *movement_config,
                           const strike_input_backend *input_backend,
                           uint64_t random_seed,
                           strike_runtime_event_fn event_callback,
                           void *event_context);
void strike_leave_ranked(strike_game_loop *game);
void strike_game_loop_destroy(strike_game_loop *game);
bool strike_game_loop_start_match(strike_game_loop *game);
void strike_game_loop_update(strike_game_loop *game, float dt);
void strike_game_loop_set_paused(strike_game_loop *game, bool paused);
bool strike_game_loop_try_buy(strike_game_loop *game, int item);
void strike_game_loop_set_buy_open(strike_game_loop *game, bool open);
void strike_game_loop_set_input_backend(strike_game_loop *game,
                                        const strike_input_backend *backend);
void strike_game_loop_set_audio_callback(strike_game_loop *game,
                                         strike_game_audio_callback callback, void *context);
const strike_input_frame *strike_game_loop_input(const strike_game_loop *game);

#ifdef __cplusplus
}
#endif
#endif
