#include "raylib.h"
#include "surfaces.h"

#include "Engine/input.h"
#include "Game/game_loop.h"
#include "audio_raylib.h"
#include "Net/net_udp.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define APP_TITLE "Strike Lite C11"
#define APP_DEFAULT_WIDTH 1280
#define APP_DEFAULT_HEIGHT 720

static bool ray_key_down(void *context, int key)
{
    (void)context;
    return key >= 0 && key <= KEY_KB_MENU && IsKeyDown(key);
}

static bool ray_key_pressed(void *context, int key)
{
    (void)context;
    return key >= 0 && key <= KEY_KB_MENU && IsKeyPressed(key);
}

static bool ray_mouse_down(void *context, int button)
{
    (void)context;
    return button >= 0 && button < 8 && IsMouseButtonDown(button);
}

static bool ray_mouse_pressed(void *context, int button)
{
    (void)context;
    return button >= 0 && button < 8 && IsMouseButtonPressed(button);
}

static void ray_mouse_delta(void *context, float *x, float *y)
{
    Vector2 delta;
    (void)context;
    delta = GetMouseDelta();
    *x = delta.x;
    *y = delta.y;
}

static float ray_mouse_wheel(void *context)
{
    (void)context;
    return GetMouseWheelMove();
}

static void ray_set_cursor_captured(void *context, bool captured)
{
    (void)context;
    if (captured) DisableCursor();
    else EnableCursor();
}

static Vector3 to_vector3(mv_vec3 value)
{
    Vector3 result = {value.x, value.y, value.z};
    return result;
}

static const char *phase_name(strike_match_phase phase)
{
    switch (phase) {
        case STRIKE_MATCH_FREEZE: return "BUY / FREEZE";
        case STRIKE_MATCH_LIVE: return "LIVE";
        case STRIKE_MATCH_ROUND_END: return "ROUND OVER";
        case STRIKE_MATCH_OVER: return "MATCH OVER";
        default: return "UNKNOWN";
    }
}

static void on_runtime_event(void *context, const strike_runtime_event *event)
{
    (void)context;
    if (event == NULL) return;
    if (event->type == STRIKE_RUNTIME_ROUND_STARTED)
        TraceLog(LOG_INFO, "Round %d started", (int)event->value);
    else if (event->type == STRIKE_RUNTIME_ROUND_ENDED)
        TraceLog(LOG_INFO, "Round ended: %s", event->text != NULL ? event->text : "result");
    else if (event->type == STRIKE_RUNTIME_PLAYER_DIED)
        TraceLog(LOG_INFO, "Player died");
    else if (event->type == STRIKE_RUNTIME_BOT_DIED)
        TraceLog(LOG_INFO, "Bot %d died", event->target_id);
}

static Camera3D make_camera(const strike_game_loop *game)
{
    const strike_player *player = &game->runtime.player;
    const mv_vec3 eye = strike_player_eye_position(player);
    const mv_vec3 direction = strike_player_aim_direction(player);
    Camera3D camera;
    memset(&camera, 0, sizeof(camera));
    camera.position = to_vector3(eye);
    camera.target = to_vector3(mv_vec3_add(eye, mv_vec3_scale(direction, 2.0f)));
    camera.up = (Vector3){0.0f, 1.0f, 0.0f};
    camera.fovy = game->current_fov;
    camera.projection = CAMERA_PERSPECTIVE;
    return camera;
}

static void draw_world(Shader surface, const strike_game_loop *game, const strike_net_state *remote,
                       const strike_net_event_list *network_events)
{
    const strike_match_runtime *runtime = &game->runtime;
    const strike_level *level = &runtime->level;
    size_t i;
    strike_draw_level(level,surface);

    if (runtime->match.mode == STRIKE_MODE_DEFUSAL) {
        const strike_zone zones[2] = {level->site_a, level->site_b};
        for (i = 0; i < 2; ++i) {
            DrawCylinder((Vector3){zones[i].pos.x, 0.025f, zones[i].pos.z},
                         zones[i].radius, zones[i].radius, 0.05f, 28,
                         (Color){220, 154, 52, 48});
            DrawCylinderWires((Vector3){zones[i].pos.x, 0.025f, zones[i].pos.z},
                              zones[i].radius, zones[i].radius, 0.05f, 28,
                              (Color){240, 178, 70, 210});
        }
        if (runtime->objectives.bomb_state == STRIKE_BOMB_DROPPED ||
            runtime->objectives.bomb_state == STRIKE_BOMB_PLANTED) {
            const mv_vec3 p = runtime->objectives.bomb_position;
            DrawCube((Vector3){p.x, p.y + 0.12f, p.z}, 0.28f, 0.20f, 0.22f,
                     (Color){220, 48, 42, 255});
            DrawCubeWires((Vector3){p.x, p.y + 0.12f, p.z}, 0.28f, 0.20f, 0.22f,
                          (Color){255, 220, 210, 255});
        }
    } else if (runtime->match.mode == STRIKE_MODE_PUSH) {
        const strike_zone zone = level->push_zone;
        DrawCylinder((Vector3){zone.pos.x, 0.02f, zone.pos.z}, zone.radius,
                     zone.radius, 0.04f, 32, (Color){60, 170, 210, 55});
        DrawCylinderWires((Vector3){zone.pos.x, 0.02f, zone.pos.z}, zone.radius,
                          zone.radius, 0.04f, 32, (Color){90, 210, 245, 220});
    } else if (level->has_core) {
        const strike_level_box *core = &level->boxes[level->core_index];
        const mv_vec3 center = strike_aabb_center(core->box);
        const mv_vec3 size = strike_aabb_size(core->box);
        DrawCube(to_vector3(center), size.x, size.y, size.z, (Color){75, 120, 175, 255});
        DrawCubeWires(to_vector3(center), size.x, size.y, size.z, (Color){145, 210, 255, 255});
    }

    for (i = 0; i < runtime->enemy_count; ++i) {
        const strike_enemy *enemy = &runtime->enemies[i];
        const Color team_color = enemy->team == (int)runtime->match.player_team ?
            (Color){64, 170, 220, 255} : (Color){218, 85, 65, 255};
        if (!strike_enemy_alive(enemy)) continue;
        DrawCube((Vector3){enemy->pos.x, enemy->pos.y + 0.72f, enemy->pos.z},
                 0.58f, 1.44f, 0.52f, team_color);
        DrawSphere((Vector3){enemy->pos.x, enemy->pos.y + 1.62f, enemy->pos.z},
                   0.19f, (Color){194, 154, 126, 255});
        DrawLine3D((Vector3){enemy->pos.x, enemy->pos.y + 1.35f, enemy->pos.z},
                   (Vector3){enemy->pos.x + sinf(enemy->yaw) * 0.75f,
                             enemy->pos.y + 1.35f,
                             enemy->pos.z - cosf(enemy->yaw) * 0.75f},
                   (Color){25, 28, 32, 255});
    }

    if (remote != NULL && (remote->flags & 1u) != 0u) {
        const Vector3 remote_pos = {remote->x, remote->y, remote->z};
        DrawCube((Vector3){remote_pos.x, remote_pos.y + 0.72f, remote_pos.z},
                 0.58f, 1.44f, 0.52f, (Color){185, 90, 210, 255});
        DrawSphere((Vector3){remote_pos.x, remote_pos.y + 1.62f, remote_pos.z},
                   0.19f, (Color){205, 165, 190, 255});
        DrawLine3D((Vector3){remote_pos.x, remote_pos.y + 1.35f, remote_pos.z},
                   (Vector3){remote_pos.x + sinf(remote->yaw) * 0.75f,
                             remote_pos.y + 1.35f,
                             remote_pos.z - cosf(remote->yaw) * 0.75f},
                   (Color){35, 20, 42, 255});
    }
    if (network_events != NULL) {
        for (i = 0; i < network_events->count; ++i) {
            const strike_net_event *event = &network_events->items[i];
            if (event->kind == 1u) {
                DrawLine3D((Vector3){event->from_x, event->from_y, event->from_z},
                           (Vector3){event->to_x, event->to_y, event->to_z},
                           (Color){255, 215, 125, 225});
            }
        }
    }

    for (i = 0; i < game->combat.tracer_count; ++i) {
        const strike_combat_tracer *tracer = &game->combat.tracers[i];
        const Color color = tracer->headshot ? (Color){255, 210, 105, 255} :
                            (tracer->hit ? (Color){255, 120, 84, 220} : (Color){235, 230, 190, 180});
        DrawLine3D(to_vector3(tracer->from), to_vector3(tracer->to), color);
    }
    for (i = 0; i < game->combat.impact_count; ++i) {
        const strike_combat_impact *impact = &game->combat.impacts[i];
        DrawSphere(to_vector3(impact->position), 0.045f, (Color){244, 202, 130, 210});
    }
}

static void draw_hud(const strike_game_loop *game, bool show_fps, const strike_net *network)
{
    const strike_match_runtime *runtime = &game->runtime;
    const strike_player *player = &runtime->player;
    const strike_weapon *weapon = strike_player_weapon_const(player);
    const int width = GetScreenWidth();
    const int height = GetScreenHeight();
    const int money = runtime->player_wallet.money;
    const int attack_score = runtime->match.score_attack;
    const int defend_score = runtime->match.score_defend;
    const int timer = (int)ceilf(runtime->match.phase == STRIKE_MATCH_FREEZE ?
        runtime->match.phase_time : runtime->match.round_time);
    char line[256];

    DrawRectangle(0, 0, width, 54, (Color){7, 10, 15, 190});
    (void)snprintf(line, sizeof(line), "STRIKE LITE   %s   %d : %d   ROUND %d",
        phase_name(runtime->match.phase), attack_score, defend_score, runtime->match.round_no);
    DrawText(line, 22, 16, 20, RAYWHITE);
    (void)snprintf(line, sizeof(line), "%02d:%02d", timer / 60, timer % 60);
    DrawText(line, width / 2 - 32, 68, 24, (Color){245, 220, 165, 255});

    DrawRectangle(18, height - 76, 310, 58, (Color){7, 10, 15, 200});
    (void)snprintf(line, sizeof(line), "HP %3d   ARMOR %3d", (int)fmaxf(player->hp, 0.0f), (int)player->armor);
    DrawText(line, 30, height - 66, 20, (Color){230, 240, 235, 255});
    (void)snprintf(line, sizeof(line), "$%d   KILLS %d", money, runtime->kills);
    DrawText(line, 30, height - 39, 18, (Color){235, 194, 100, 255});

    if (weapon != NULL) {
        (void)snprintf(line, sizeof(line), "%s", weapon->def.name);
        DrawText(line, width - 260, height - 74, 20, RAYWHITE);
        if (weapon->def.melee) (void)snprintf(line, sizeof(line), "MELEE");
        else (void)snprintf(line, sizeof(line), "%d / %d", weapon->mag, weapon->reserve);
        DrawText(line, width - 260, height - 44, 22, (Color){240, 220, 170, 255});
    }

    if (player->scoped) {
        DrawRectangle(width / 2 - 1, 0, 2, height, (Color){10, 10, 10, 220});
        DrawRectangle(0, height / 2 - 1, width, 2, (Color){10, 10, 10, 220});
    } else {
        const int cx = width / 2, cy = height / 2;
        DrawLine(cx - 9, cy, cx - 3, cy, (Color){240, 245, 238, 240});
        DrawLine(cx + 3, cy, cx + 9, cy, (Color){240, 245, 238, 240});
        DrawLine(cx, cy - 9, cx, cy - 3, (Color){240, 245, 238, 240});
        DrawLine(cx, cy + 3, cx, cy + 9, (Color){240, 245, 238, 240});
    }

    if (runtime->match.phase == STRIKE_MATCH_FREEZE && player->hp > 0.0f)
        DrawText("B: BUY   E: USE / PLANT / DEFUSE   SHIFT: WALK   CTRL: CROUCH   ESC: PAUSE",
                 22, 62, 16, (Color){226, 230, 220, 240});
    if (!strike_player_alive(player))
        DrawText("YOU ARE DOWN — WAIT FOR THE ROUND TO END", width / 2 - 220, height / 2 + 45,
                 20, (Color){255, 165, 130, 255});
    if (network != NULL && strike_net_active(network)) {
        if (strike_net_connected(network))
            DrawText(TextFormat("1v1  PING %d ms", strike_net_ping_ms(network)),
                     width - 220, 16, 16, (Color){135, 225, 175, 255});
        else
            DrawText(strike_net_timed_out(network) ? "1v1  DISCONNECTED" : "1v1  CONNECTING...",
                     width - 220, 16, 16, (Color){235, 190, 115, 255});
    }
    if (show_fps) DrawFPS(width - 95, 14);
}

static void draw_overlay(const strike_game_loop *game, int selected_buy_item,
                         const char *buy_message)
{
    const int width = GetScreenWidth();
    const int height = GetScreenHeight();
    if (game->state == STRIKE_GAME_LOOP_PAUSED) {
        DrawRectangle(0, 0, width, height, (Color){4, 7, 12, 180});
        DrawText("PAUSED", width / 2 - 85, height / 2 - 65, 42, RAYWHITE);
        DrawText("Press ESC to resume", width / 2 - 105, height / 2 - 10, 20,
                 (Color){225, 228, 230, 255});
        DrawText("Q  QUIT", width / 2 - 35, height / 2 + 32, 18,
                 (Color){200, 190, 175, 255});
    } else if (game->state == STRIKE_GAME_LOOP_MATCH_OVER) {
        const char *winner = game->runtime.match.match_winner == STRIKE_TEAM_ATTACK ?
                             "ATTACKERS WIN" : "DEFENDERS WIN";
        DrawRectangle(0, 0, width, height, (Color){4, 7, 12, 190});
        DrawText("MATCH OVER", width / 2 - 125, height / 2 - 75, 38, RAYWHITE);
        DrawText(winner, width / 2 - 120, height / 2 - 20, 26,
                 (Color){240, 190, 105, 255});
        DrawText("R  REMATCH       ESC  QUIT", width / 2 - 160, height / 2 + 35, 18,
                 (Color){225, 230, 225, 255});
    } else if (game->buy_open) {
        const strike_weapon_catalog *catalog = &game->runtime.weapons;
        size_t i;
        const int panel_w = 520;
        const int panel_x = width - panel_w - 28;
        const int panel_y = 82;
        DrawRectangle(panel_x, panel_y, panel_w, height - 165, (Color){7, 12, 19, 232});
        DrawRectangleLines(panel_x, panel_y, panel_w, height - 165, (Color){198, 155, 88, 220});
        DrawText("FIELD ARMORY", panel_x + 22, panel_y + 18, 26, (Color){240, 204, 145, 255});
        DrawText("UP/DOWN + ENTER or number keys to buy", panel_x + 22, panel_y + 52,
                 15, (Color){205, 215, 220, 255});
        for (i = 0; i < catalog->count && i < 9u; ++i) {
            char row[160];
            const strike_weapon_def *definition = &catalog->items[i];
            const bool selected = (int)i == selected_buy_item;
            (void)snprintf(row, sizeof(row), "%zu  %-22s  $%d%s", i + 1u,
                           definition->name, definition->price,
                           game->runtime.player.owned[i] ? "  [OWNED]" : "");
            if (selected) DrawRectangle(panel_x + 12, panel_y + 84 + (int)i * 29,
                                        panel_w - 24, 26, (Color){96, 75, 47, 150});
            DrawText(row, panel_x + 24, panel_y + 88 + (int)i * 29, 17,
                     selected ? (Color){255, 223, 170, 255} : RAYWHITE);
        }
        DrawText("H  ARMOR $650     K  DEFUSE KIT $400", panel_x + 22,
                 panel_y + height - 210, 17, (Color){225, 220, 205, 255});
        DrawText("B or ESC: CLOSE", panel_x + 22, height - 54, 17,
                 (Color){195, 205, 210, 255});
        if (buy_message != NULL && buy_message[0] != '\0')
            DrawText(buy_message, panel_x + 22, height - 80, 16, (Color){230, 190, 110, 255});
    }
}

int main(int argc, char **argv)
{
    strike_game_loop game;
    strike_settings settings;
    strike_weapon_catalog weapons;
    strike_input_backend input_backend;
    strike_raylib_audio audio;
    strike_net network = {0};
    strike_net_event_list network_events;
    bool network_enabled = false;
    int selected_buy_item = 0;
    bool show_fps = true;
    bool running = true;
    char buy_message[96] = "";
    float buy_message_time = 0.0f;

    strike_settings_default(&settings);
    (void)strike_settings_load(&settings, "settings.cfg");
    strike_weapon_catalog_default(&weapons);
    memset(&network_events, 0, sizeof(network_events));
    if (argc >= 2 && (strcmp(argv[1], "--host") == 0 || strcmp(argv[1], "--join") == 0)) {
        char net_error[256] = "";
        if (strike_net_init(&network)) {
            if (strcmp(argv[1], "--host") == 0) {
                unsigned long parsed_port = 27015ul;
                if (argc >= 3) {
                    char *end = NULL;
                    parsed_port = strtoul(argv[2], &end, 10);
                    if (end == argv[2] || *end != '\0' || parsed_port > 65535ul)
                        parsed_port = 0ul;
                }
                network_enabled = parsed_port > 0ul &&
                    strike_net_host(&network, (uint16_t)parsed_port, net_error, sizeof(net_error));
            } else if (argc >= 3) {
                network_enabled = strike_net_join(&network, argv[2], net_error, sizeof(net_error));
            } else {
                (void)snprintf(net_error, sizeof(net_error), "Usage: strike_lite --join host:port");
            }
            if (!network_enabled)
                TraceLog(LOG_WARNING, "1v1 networking disabled: %s", net_error[0] != '\0' ? net_error : "invalid arguments");
        }
    }
    (void)strike_weapon_catalog_load(&weapons, "assets/weapons/default_weapons.cfg");
    memset(&input_backend, 0, sizeof(input_backend));
    input_backend.key_down = ray_key_down;
    input_backend.key_pressed = ray_key_pressed;
    input_backend.mouse_down = ray_mouse_down;
    input_backend.mouse_pressed = ray_mouse_pressed;
    input_backend.mouse_delta = ray_mouse_delta;
    input_backend.mouse_wheel = ray_mouse_wheel;
    input_backend.set_cursor_captured = ray_set_cursor_captured;

#if defined(__linux__)
    if (!getenv("DISPLAY") && !getenv("WAYLAND_DISPLAY")) {
        TraceLog(LOG_WARNING,"No desktop display available. Run Strike Lite in a desktop session.");
        return 1;
    }
#endif
    SetConfigFlags(FLAG_MSAA_4X_HINT | (settings.vsync ? FLAG_VSYNC_HINT : 0));
    InitWindow(settings.res_w > 0 ? settings.res_w : APP_DEFAULT_WIDTH,
               settings.res_h > 0 ? settings.res_h : APP_DEFAULT_HEIGHT, APP_TITLE);
    if (!IsWindowReady()) return 1;
    SetTargetFPS(settings.max_fps > 0 ? settings.max_fps : 144);
    SetExitKey(KEY_NULL);
    memset(&audio, 0, sizeof(audio));
    if (!strike_raylib_audio_init(&audio, settings.volume))
        TraceLog(LOG_WARNING, "Audio device unavailable; continuing without sound");

    int saved_map=settings.map, saved_side=settings.side;
    if (argc>1 && strcmp(argv[1],"--foundry")==0) {
        settings.map=STRIKE_MAP_FOUNDRY;
        if (argc>2 && strcmp(argv[2],"ct")==0) settings.side=1;
        if (argc>2 && strcmp(argv[2],"t")==0) settings.side=0;
    }
    if (!strike_game_loop_init(&game, &settings, &weapons, NULL, &input_backend,
                               UINT64_C(0x51A7E11E), on_runtime_event, NULL)) {
        TraceLog(LOG_ERROR, "Could not initialize the C11 game runtime");
        strike_raylib_audio_destroy(&audio);
        CloseWindow();
        return 1;
    }
    strike_game_loop_set_audio_callback(&game, strike_raylib_audio_play, &audio);
    TraceLog(LOG_INFO, "Offline: ./strike_lite | Host: ./strike_lite --host [port] | Join: ./strike_lite --join host:port");
    if (!strike_game_loop_start_match(&game)) {
        TraceLog(LOG_ERROR, "Could not start the match");
        strike_game_loop_destroy(&game);
        strike_raylib_audio_destroy(&audio);
        CloseWindow();
        return 1;
    }

    Shader surface=strike_surface_shader(false), hand=strike_surface_shader(true);
    float clock_time=0, phase=0, stride=0;
    while (running && !WindowShouldClose() && !game.quit_requested) {
        const float dt = GetFrameTime();
        const unsigned long shots_before_update = game.combat.shots_fired;
        strike_net_state local_network_state;
        const strike_net_state *remote_network_state = NULL;
        strike_game_loop_update(&game, dt);
        if (network_enabled) {
            const strike_player *local_player = &game.runtime.player;
            const strike_match_session *match = &game.runtime.match;
            strike_net_state_default(&local_network_state);
            local_network_state.x = local_player->pos.x;
            local_network_state.y = local_player->pos.y;
            local_network_state.z = local_player->pos.z;
            local_network_state.yaw = local_player->yaw;
            local_network_state.pitch = local_player->pitch;
            local_network_state.hp = local_player->hp;
            local_network_state.armor = local_player->armor;
            local_network_state.flags = (uint8_t)((strike_player_alive(local_player) ? 1u : 0u) |
                (local_player->crouching ? 4u : 0u) | (local_player->scoped ? 8u : 0u));
            local_network_state.weapon_idx = (uint8_t)(local_player->current < 0 ? 0 : local_player->current);
            local_network_state.round_no = (uint8_t)(match->round_no < 0 ? 0 : match->round_no);
            local_network_state.phase = (uint8_t)match->phase;
            local_network_state.phase_t = match->phase_time;
            local_network_state.round_time = match->round_time;
            local_network_state.score_attack = (uint8_t)(match->score_attack < 0 ? 0 : match->score_attack);
            local_network_state.score_defend = (uint8_t)(match->score_defend < 0 ? 0 : match->score_defend);
            local_network_state.round_winner = (uint8_t)(match->round_winner < 0 ? 255 : match->round_winner);
            local_network_state.match_winner = (uint8_t)(match->match_winner < 0 ? 255 : match->match_winner);
            local_network_state.rounds_to_win = (uint8_t)(match->rounds_to_win < 1 ? 1 : match->rounds_to_win);
            local_network_state.connected = 1u;
            local_network_state.round_generation = (uint32_t)(match->round_no < 0 ? 0 : match->round_no);
            local_network_state.map_id = (uint8_t)settings.map;
            local_network_state.reward_percent = (uint8_t)(game.runtime.rules.reward_mul * 100.0f);
            local_network_state.start_money_100 = (uint8_t)(game.runtime.rules.start_money / 100);
            strike_net_poll(&network, dt, &local_network_state, &network_events);
            if (game.combat.shots_fired > shots_before_update && game.combat.tracer_count > 0u) {
                const strike_combat_tracer *tracer =
                    &game.combat.tracers[game.combat.tracer_count - 1u];
                strike_net_event event;
                memset(&event, 0, sizeof(event));
                event.kind = 1u;
                event.flags = (uint8_t)((tracer->headshot ? 1u : 0u) |
                                        (tracer->wallbang ? 2u : 0u));
                event.weapon_idx = local_network_state.weapon_idx;
                event.from_x = tracer->from.x; event.from_y = tracer->from.y; event.from_z = tracer->from.z;
                event.to_x = tracer->to.x; event.to_y = tracer->to.y; event.to_z = tracer->to.z;
                strike_net_send_event(&network, &event);
            }
            if (strike_net_connected(&network))
                remote_network_state = strike_net_remote_state(&network);
        }

        if (IsKeyPressed(KEY_F3)) show_fps = !show_fps;
        if (game.state == STRIKE_GAME_LOOP_PAUSED && IsKeyPressed(KEY_Q)) running = false;
        if (game.state == STRIKE_GAME_LOOP_MATCH_OVER) {
            if (IsKeyPressed(KEY_R)) {
                game.state = STRIKE_GAME_LOOP_MENU;
                if (!strike_game_loop_start_match(&game)) running = false;
            }
            if (IsKeyPressed(KEY_ESCAPE)) running = false;
        }
        if (game.buy_open) {
            const int count = (int)game.runtime.weapons.count;
            if (IsKeyPressed(KEY_UP) && count > 0)
                selected_buy_item = (selected_buy_item + count - 1) % count;
            if (IsKeyPressed(KEY_DOWN) && count > 0)
                selected_buy_item = (selected_buy_item + 1) % count;
            if (IsKeyPressed(KEY_ENTER) && count > 0) {
                const bool bought = strike_game_loop_try_buy(&game, selected_buy_item);
                (void)snprintf(buy_message, sizeof(buy_message), "%s",
                               bought ? "Purchase successful" : "Purchase unavailable");
                buy_message_time = 1.5f;
            }
            if (IsKeyPressed(KEY_H)) {
                const bool bought = strike_game_loop_try_buy(&game, STRIKE_BUY_ARMOR);
                (void)snprintf(buy_message, sizeof(buy_message), "%s",
                               bought ? "Armor purchased" : "Armor unavailable");
                buy_message_time = 1.5f;
            }
            if (IsKeyPressed(KEY_K)) {
                const bool bought = strike_game_loop_try_buy(&game, STRIKE_BUY_DEFUSE_KIT);
                (void)snprintf(buy_message, sizeof(buy_message), "%s",
                               bought ? "Defuse kit purchased" : "Kit unavailable");
                buy_message_time = 1.5f;
            }
        }
        if (buy_message_time > 0.0f) buy_message_time -= dt;
        else buy_message[0] = '\0';

        BeginDrawing();
        ClearBackground((Color){139, 186, 215, 255});
        BeginMode3D(make_camera(&game));
        draw_world(surface,&game, remote_network_state,
                   network_enabled ? &network_events : NULL);
        EndMode3D();
        const strike_player *player=&game.runtime.player;
        const strike_weapon *active=strike_player_weapon_const(player);
        if(game.state==STRIKE_GAME_LOOP_PLAYING){
            float speed=hypotf(player->vel.x,player->vel.z);
            float step=fminf(dt,.05f);
            clock_time+=step;
            phase+=speed*step*2.35f;
            stride+=(fminf(speed/5,1)-stride)*step*13;
        }
        if(active && strike_player_alive(player) && !player->scoped && GetScreenHeight()>0){
            bool ct=game.runtime.match.player_team==STRIKE_TEAM_DEFEND;
            strike_pose pose=strike_pose_sample(active,ct,clock_time,phase,stride,
                                                fminf(8,fmaxf(-8,player->vel.y)));
            strike_viewmodel(hand,active,pose,ct,(float)GetScreenWidth()/(float)GetScreenHeight());
        }
        draw_hud(&game, show_fps, network_enabled ? &network : NULL);
        draw_overlay(&game, selected_buy_item, buy_message);
        EndDrawing();
    }

    strike_input_set_captured(&game.input, false);
    UnloadShader(surface);
    UnloadShader(hand);
    game.settings.map=saved_map;
    game.settings.side=saved_side;
    (void)strike_settings_save(&game.settings, "settings.cfg");
    strike_game_loop_destroy(&game);
    strike_raylib_audio_destroy(&audio);
    if (network_enabled) strike_net_close(&network);
    strike_net_destroy(&network);
    CloseWindow();
    return 0;
}
