#define _POSIX_C_SOURCE 200809L
#include "Engine/settings.h"
#ifdef __linux__
#include <unistd.h>
#endif

#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const k_key_ids[STRIKE_ACTION_COUNT] = {
    "key_forward", "key_back", "key_left", "key_right", "key_jump", "key_crouch",
    "key_quiet", "key_reload", "key_use", "key_buy", "key_inspect",
    "key_fire", "key_aim", "key_next", "key_primary", "key_secondary", "key_melee", "key_drop", "key_pickup"
};
static const int k_default_keys[STRIKE_ACTION_COUNT] = {
    87, 83, 65, 68, 32, 341, 340, 82, 69, 66, 70,
    STRIKE_MOUSE_BUTTON_BASE, STRIKE_MOUSE_BUTTON_BASE+1, 81, 49, 50, 51, 'G', 'X'
};

static char *trim(char *text)
{
    char *start = text;
    char *end;
    while (*start == ' ' || *start == '\t' || *start == '\r' || *start == '\n') ++start;
    end = start + strlen(start);
    while (end > start && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' || end[-1] == '\n')) --end;
    *end = '\0';
    return start;
}

static bool parse_int(const char *text, int *out)
{
    char *end = NULL;
    long value;
    errno = 0;
    value = strtol(text, &end, 10);
    if (text == end || errno == ERANGE) return false;
    while (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n') ++end;
    if (*end != '\0' || value < INT_MIN || value > INT_MAX) return false;
    *out = (int)value;
    return true;
}

static bool parse_float(const char *text, float *out)
{
    char *end = NULL;
    float value;
    errno = 0;
    value = strtof(text, &end);
    if (text == end || errno == ERANGE || !isfinite(value)) return false;
    while (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n') ++end;
    if (*end != '\0') return false;
    *out = value;
    return true;
}

static int clamp_int(int value, int lo, int hi)
{
    return value < lo ? lo : (value > hi ? hi : value);
}

static float clamp_float(float value, float fallback, float lo, float hi)
{
    if (!isfinite(value)) value = fallback;
    return value < lo ? lo : (value > hi ? hi : value);
}

void strike_settings_default(strike_settings *s)
{
    if (s == NULL) return;
    memset(s, 0, sizeof(*s));
    s->sensitivity = 2.0f; s->zoom_sens = 1.0f;
    s->toggle_aim = true;
    s->wheel_cycle = true;
    memcpy(s->keys, k_default_keys, sizeof(k_default_keys));
    s->res_w = 1280; s->res_h = 720; s->display_mode = 0;
    s->fov = 75.0f; s->max_fps = 144; s->show_fps = true;
    s->quality = 2; s->msaa = true;
    s->volume = 0.6f;
    s->cross_size = 8; s->cross_thick = 2; s->cross_gap = 3;
    s->cross_alpha = 235; s->cross_dynamic = true; s->cross_outline = true;
    s->difficulty = 1; s->show_hints = true;
    s->mode = 0; s->map = 0; s->side = 0;
    s->enemy_bots = 5; s->ally_bots = 4; s->rounds_to_win = 6;
    s->rule_reward_pct = 100; s->rule_bomb_time = 40; s->rule_plant_time = 3;
    s->rule_defuse_time = 5; s->rule_capture_time = 14; s->rule_core_hp = 600;
    (void)snprintf(s->mp_addr, sizeof(s->mp_addr), "%s", "127.0.0.1:27015");
    s->mp_port = 27015;
}

void strike_settings_clamp(strike_settings *s)
{
    if (s == NULL) return;
    s->sensitivity = clamp_float(s->sensitivity, 2.0f, 0.10f, 8.00f);
    s->zoom_sens = clamp_float(s->zoom_sens, 1.0f, 0.20f, 2.00f);
    s->res_w = clamp_int(s->res_w, 800, 3840);
    s->res_h = clamp_int(s->res_h, 600, 2160);
    s->display_mode = clamp_int(s->display_mode, 0, 2);
    s->fullscreen = s->display_mode != 0;
    s->fov = clamp_float(s->fov, 75.0f, 60.0f, 110.0f);
    s->max_fps = clamp_int(s->max_fps, 0, 1000);
    s->quality = clamp_int(s->quality, 0, 2);
    s->enemy_color = clamp_int(s->enemy_color, 0, 3);
    s->volume = clamp_float(s->volume, 0.6f, 0.0f, 1.0f);
    s->cross_size = clamp_int(s->cross_size, 0, 20);
    s->cross_thick = clamp_int(s->cross_thick, 1, 6);
    s->cross_gap = clamp_int(s->cross_gap, -4, 12);
    s->cross_color = clamp_int(s->cross_color, 0, 5);
    s->cross_alpha = clamp_int(s->cross_alpha, 50, 255);
    s->difficulty = clamp_int(s->difficulty, 0, 2);
    s->mode = clamp_int(s->mode, 0, 2);
    s->map = clamp_int(s->map, 0, 15);
    s->side = clamp_int(s->side, 0, 1);
    s->enemy_bots = clamp_int(s->enemy_bots, 2, 5);
    s->ally_bots = clamp_int(s->ally_bots, 0, 4);
    s->rounds_to_win = clamp_int(s->rounds_to_win, 1, 15);
    s->rule_round_time = clamp_int(s->rule_round_time, 0, 600);
    s->rule_freeze = clamp_int(s->rule_freeze, 0, 60);
    s->rule_start_money = clamp_int(s->rule_start_money, 0, 16000);
    s->rule_reward_pct = clamp_int(s->rule_reward_pct, 10, 250);
    s->rule_bomb_time = clamp_int(s->rule_bomb_time, 10, 120);
    s->rule_plant_time = clamp_int(s->rule_plant_time, 1, 20);
    s->rule_defuse_time = clamp_int(s->rule_defuse_time, 1, 30);
    s->rule_capture_time = clamp_int(s->rule_capture_time, 3, 120);
    s->rule_core_hp = clamp_int(s->rule_core_hp, 100, 5000);
    s->mp_port = clamp_int(s->mp_port, 1024, 65535);
    s->mp_addr[sizeof(s->mp_addr) - 1] = '\0';
}

const char *strike_settings_action_name(int action)
{
    static const char *const names[STRIKE_ACTION_COUNT] = {
        "Forward", "Back", "Left", "Right", "Jump", "Crouch", "Walk (quiet)",
        "Reload", "Use / Plant / Defuse", "Buy menu", "Inspect weapon",
        "Fire", "Aim", "Next weapon", "Primary", "Secondary", "Melee", "Drop", "Pick up"
    };
    return action >= 0 && action < STRIKE_ACTION_COUNT ? names[action] : "Unknown";
}

static void apply_setting(strike_settings *s, const char *key, const char *value)
{
    int iv; float fv; size_t i;
#define INT_FIELD(name, field) if (strcmp(key, name) == 0) { if (parse_int(value, &iv)) s->field = iv; return; }
#define BOOL_FIELD(name, field) if (strcmp(key, name) == 0) { if (parse_int(value, &iv)) s->field = iv != 0; return; }
#define FLOAT_FIELD(name, field) if (strcmp(key, name) == 0) { if (parse_float(value, &fv)) s->field = fv; return; }
    FLOAT_FIELD("sensitivity", sensitivity)
    FLOAT_FIELD("zoom_sens", zoom_sens)
    BOOL_FIELD("invert_y", invert_y)
    BOOL_FIELD("wheel_cycle", wheel_cycle)
    BOOL_FIELD("toggle_aim", toggle_aim)
    BOOL_FIELD("toggle_crouch", toggle_crouch)
    INT_FIELD("res_w", res_w)
    INT_FIELD("res_h", res_h)
    INT_FIELD("display_mode", display_mode)
    BOOL_FIELD("fullscreen", fullscreen)
    BOOL_FIELD("vsync", vsync)
    FLOAT_FIELD("fov", fov)
    INT_FIELD("max_fps", max_fps)
    BOOL_FIELD("show_fps", show_fps)
    INT_FIELD("quality", quality)
    BOOL_FIELD("msaa", msaa)
    INT_FIELD("enemy_color", enemy_color)
    FLOAT_FIELD("volume", volume)
    INT_FIELD("cross_size", cross_size)
    INT_FIELD("cross_thick", cross_thick)
    INT_FIELD("cross_gap", cross_gap)
    INT_FIELD("cross_color", cross_color)
    INT_FIELD("cross_alpha", cross_alpha)
    BOOL_FIELD("cross_dynamic", cross_dynamic)
    BOOL_FIELD("cross_dot", cross_dot)
    BOOL_FIELD("cross_outline", cross_outline)
    BOOL_FIELD("cross_t", cross_t)
    INT_FIELD("difficulty", difficulty)
    BOOL_FIELD("show_hints", show_hints)
    INT_FIELD("mode", mode)
    INT_FIELD("map", map)
    INT_FIELD("side", side)
    INT_FIELD("enemy_bots", enemy_bots)
    INT_FIELD("ally_bots", ally_bots)
    INT_FIELD("rounds_to_win", rounds_to_win)
    INT_FIELD("rule_round_time", rule_round_time)
    INT_FIELD("rule_freeze", rule_freeze)
    INT_FIELD("rule_start_money", rule_start_money)
    INT_FIELD("rule_reward_pct", rule_reward_pct)
    INT_FIELD("rule_bomb_time", rule_bomb_time)
    INT_FIELD("rule_plant_time", rule_plant_time)
    INT_FIELD("rule_defuse_time", rule_defuse_time)
    INT_FIELD("rule_capture_time", rule_capture_time)
    INT_FIELD("rule_core_hp", rule_core_hp)
    INT_FIELD("mp_port", mp_port)
    if (strcmp(key, "mp_addr") == 0) {
        if (*value != '\0') (void)snprintf(s->mp_addr, sizeof(s->mp_addr), "%s", value);
        return;
    }
    for (i = 0; i < STRIKE_ACTION_COUNT; ++i) {
        if (strcmp(key, k_key_ids[i]) == 0) {
            if (parse_int(value, &iv)) s->keys[i] = iv;
            return;
        }
    }
#undef INT_FIELD
#undef BOOL_FIELD
#undef FLOAT_FIELD
}

bool strike_settings_load(strike_settings *s, const char *path)
{
    FILE *file;
    char line[1024];
    int sens_v = 0, disp_v = 0, keys_v = 0;
    if (s == NULL) return false;
    strike_settings_default(s);
    if (path == NULL || *path == '\0') return false;
    file = fopen(path, "r");
    if (file == NULL) return false;
    while (fgets(line, sizeof(line), file) != NULL) {
        char *eq = strchr(line, '=');
        char *key, *value;
        int version;
        if (eq == NULL) continue;
        *eq = '\0'; key = trim(line); value = trim(eq + 1);
        if (*key == '\0' || *key == '#') continue;
        if (strcmp(key, "sens_v") == 0 && parse_int(value, &version)) sens_v = version;
        else if (strcmp(key, "disp_v") == 0 && parse_int(value, &version)) disp_v = version;
        else if (strcmp(key, "keys_v") == 0 && parse_int(value, &version)) keys_v = version;
        else apply_setting(s, key, value);
    }
    if (ferror(file)) {
        (void)fclose(file);
        strike_settings_default(s);
        return false;
    }
    (void)fclose(file);

    if (sens_v < 2) { s->sensitivity = 2.0f; s->zoom_sens = 1.0f; }
    if (disp_v < 2) { s->display_mode = s->fullscreen ? 1 : 0; s->vsync = false; }
    if (keys_v < 2) memcpy(s->keys, k_default_keys, sizeof(k_default_keys));
    else if (keys_v < 3) s->keys[STRIKE_ACT_INSPECT] = 70;
    /* Старые пользовательские G и X имеют приоритет. */
    if(keys_v<5){
        for(int a=STRIKE_ACT_DROP;a<=STRIKE_ACT_PICKUP;a++){
            const char *choices=a==STRIKE_ACT_DROP?"GJVZXCLMNOTUYHPK67890":"XJVZGCLMNOTUYHPK67890";
            for(;*choices;choices++){
                int j=0;
                while(j<a && s->keys[j]!=*choices)++j;
                if(j==a){s->keys[a]=*choices;break;}
            }
        }
    }
    strike_settings_clamp(s);
    return true;
}

bool strike_settings_save(const strike_settings *settings, const char *path)
{
    strike_settings s;
    FILE *file;
    size_t i;
    if (settings == NULL || path == NULL || *path == '\0') return false;
    s = *settings;
    strike_settings_clamp(&s);
#ifdef __linux__
    char tmp[4096];
    int length=snprintf(tmp,sizeof tmp,"%s.XXXXXX",path);
    if(length<0 || (size_t)length>=sizeof tmp)return false;
    int fd=mkstemp(tmp);
    if(fd<0)return false;
    file=fdopen(fd,"w");
    if(!file){close(fd);remove(tmp);return false;}
#else
    file = fopen(path, "w");
    if (file == NULL) return false;
#endif

    (void)fprintf(file,
        "sens_v=2\ndisp_v=2\nsensitivity=%.9g\nzoom_sens=%.9g\n"
        "invert_y=%d\ntoggle_aim=%d\ntoggle_crouch=%d\n"
        "res_w=%d\nres_h=%d\ndisplay_mode=%d\nfullscreen=%d\nvsync=%d\n"
        "fov=%.9g\nmax_fps=%d\nshow_fps=%d\nquality=%d\nmsaa=%d\nenemy_color=%d\n"
        "volume=%.9g\ncross_size=%d\ncross_thick=%d\ncross_gap=%d\ncross_color=%d\ncross_alpha=%d\n"
        "cross_dynamic=%d\ncross_dot=%d\ncross_outline=%d\ncross_t=%d\n"
        "difficulty=%d\nshow_hints=%d\nmode=%d\nmap=%d\nside=%d\n"
        "enemy_bots=%d\nally_bots=%d\nrounds_to_win=%d\n"
        "rule_round_time=%d\nrule_freeze=%d\nrule_start_money=%d\nrule_reward_pct=%d\n"
        "rule_bomb_time=%d\nrule_plant_time=%d\nrule_defuse_time=%d\nrule_capture_time=%d\nrule_core_hp=%d\n"
        "mp_addr=%s\nmp_port=%d\n",
        (double)s.sensitivity, (double)s.zoom_sens,
        s.invert_y, s.toggle_aim, s.toggle_crouch,
        s.res_w, s.res_h, s.display_mode, s.display_mode != 0, s.vsync,
        (double)s.fov, s.max_fps, s.show_fps, s.quality, s.msaa, s.enemy_color,
        (double)s.volume, s.cross_size, s.cross_thick, s.cross_gap, s.cross_color, s.cross_alpha,
        s.cross_dynamic, s.cross_dot, s.cross_outline, s.cross_t,
        s.difficulty, s.show_hints, s.mode, s.map, s.side,
        s.enemy_bots, s.ally_bots, s.rounds_to_win,
        s.rule_round_time, s.rule_freeze, s.rule_start_money, s.rule_reward_pct,
        s.rule_bomb_time, s.rule_plant_time, s.rule_defuse_time, s.rule_capture_time, s.rule_core_hp,
        s.mp_addr, s.mp_port);
    (void)fprintf(file, "keys_v=5\nwheel_cycle=%d\n", s.wheel_cycle);
    for (i = 0; i < STRIKE_ACTION_COUNT; ++i)
        (void)fprintf(file, "%s=%d\n", k_key_ids[i], s.keys[i]);
    bool ok=!ferror(file);
    if(fclose(file)!=0)ok=false;
#ifdef __linux__
    if(!ok || rename(tmp,path)){remove(tmp);return false;}
#endif
    return ok;
}
