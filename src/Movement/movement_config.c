#include "Movement/movement_config.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MV_FLOAT_FIELDS(X) \
    X("tick_rate", tick_rate) \
    X("sv_accelerate", accelerate) \
    X("accel_wishspeed_floor", accel_wishspeed_floor) \
    X("sv_friction", friction) \
    X("sv_stopspeed", stop_speed) \
    X("sv_maxspeed", sv_max_speed) \
    X("walk_modifier", walk_modifier) \
    X("duck_modifier", duck_modifier) \
    X("ground_stick_speed", ground_stick_speed) \
    X("sv_airaccelerate", air_accelerate) \
    X("air_wishspeed_cap", air_wishspeed_cap) \
    X("sv_gravity", gravity) \
    X("jump_impulse", jump_impulse) \
    X("crouch_jump_lift", crouch_jump_lift) \
    X("jump_spam_penalty", jump_spam_penalty) \
    X("jump_buffer", jump_buffer) \
    X("jump_throw_delay", jump_throw_delay) \
    X("bhop_speed_cap", bhop_speed_cap) \
    X("prevent_bhop_factor", prevent_bhop_factor) \
    X("bhop_window", bhop_window) \
    X("land_penalty_fraction", land_penalty_fraction) \
    X("accuracy_threshold", accuracy_threshold) \
    X("footstep_speed", footstep_speed) \
    X("hull_half_width", hull_half_width) \
    X("stand_height", stand_height) \
    X("duck_height", duck_height) \
    X("eye_stand", eye_stand) \
    X("eye_duck", eye_duck)

#define MV_BOOL_FIELDS(X) \
    X("sv_enablebunnyhopping", enable_bunnyhopping) \
    X("sv_autobunnyhopping", auto_bunnyhopping)

mv_config mv_config_default(void) {
    mv_config c;
    c.tick_rate = 64.0f;
    c.accelerate = 5.5f;
    c.accel_wishspeed_floor = 250.0f;
    c.friction = 5.2f;
    c.stop_speed = 80.0f;
    c.sv_max_speed = 320.0f;
    c.walk_modifier = 0.52f;
    c.duck_modifier = 0.34f;
    c.ground_stick_speed = 50.0f;
    c.air_accelerate = 12.0f;
    c.air_wishspeed_cap = 30.0f;
    c.gravity = 800.0f;
    c.jump_impulse = 301.99f;
    c.crouch_jump_lift = 12.0f;
    c.jump_spam_penalty = 0.2f;
    c.jump_buffer = 0.03125f;
    c.jump_throw_delay = 0.1f;
    c.enable_bunnyhopping = true;
    c.auto_bunnyhopping = false;
    c.bhop_speed_cap = 300.0f;
    c.prevent_bhop_factor = 1.1f;
    c.bhop_window = 0.03125f;
    c.land_penalty_fraction = 0.75f;
    c.accuracy_threshold = 0.34f;
    c.footstep_speed = 135.0f;
    c.hull_half_width = 14.0f;
    c.stand_height = 72.0f;
    c.duck_height = 54.0f;
    c.eye_stand = 66.0f;
    c.eye_duck = 46.0f;
    return c;
}

static char *trim(char *s) {
    char *end;
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') ++s;
    end = s + strlen(s);
    while (end > s && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' || end[-1] == '\n')) --end;
    *end = '\0';
    return s;
}

bool mv_config_load(mv_config *config, const char *path) {
    FILE *file;
    char line[512];
    if (!config || !path) return false;
    file = fopen(path, "r");
    if (!file) return false;

    while (fgets(line, sizeof line, file)) {
        char *key, *value, *equals = strchr(line, '=');
        char *endptr;
        if (!equals) continue;
        *equals = '\0';
        key = trim(line);
        value = trim(equals + 1);
        if (*key == '\0' || *key == '#') continue;

        errno = 0;
        {
            float parsed = strtof(value, &endptr);
            if (endptr != value && *trim(endptr) == '\0' && errno != ERANGE) {
                bool matched = false;
#define APPLY_FLOAT(name, field) \
                if (strcmp(key, name) == 0) { config->field = parsed; matched = true; }
                MV_FLOAT_FIELDS(APPLY_FLOAT)
#undef APPLY_FLOAT
                if (matched) continue;
            }
        }
        {
            char *bool_end;
            long parsed = strtol(value, &bool_end, 10);
            if (bool_end != value && *trim(bool_end) == '\0' && errno != ERANGE) {
#define APPLY_BOOL(name, field) \
                if (strcmp(key, name) == 0) config->field = (parsed != 0);
                MV_BOOL_FIELDS(APPLY_BOOL)
#undef APPLY_BOOL
            }
        }
    }
    fclose(file);
    if (config->tick_rate < 1.0f) config->tick_rate = 64.0f;
    return true;
}

bool mv_config_save(const mv_config *config, const char *path) {
    FILE *file;
    if (!config || !path) return false;
    file = fopen(path, "w");
    if (!file) return false;
    fputs("# movement.cfg - Source-style movement constants (u, u/s). Defaults are CS2-like.\n"
          "# 40 u is approximately 1 metre. Restart the game after editing.\n", file);
#define WRITE_FLOAT(name, field) fprintf(file, name "=%.9g\n", (double)config->field);
    MV_FLOAT_FIELDS(WRITE_FLOAT)
#undef WRITE_FLOAT
#define WRITE_BOOL(name, field) fprintf(file, name "=%d\n", config->field ? 1 : 0);
    MV_BOOL_FIELDS(WRITE_BOOL)
#undef WRITE_BOOL
    if (ferror(file)) { fclose(file); return false; }
    return fclose(file) == 0;
}

mv_config mv_config_load_or_create(const char *path) {
    mv_config config = mv_config_default();
    if (!mv_config_load(&config, path)) (void)mv_config_save(&config, path);
    return config;
}
