#include "Game/weapon.h"

#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "default_weapons_cfg.inc"

#define STRIKE_WEAPON_MAX_KEYS 64
#define STRIKE_WEAPON_KEY_CAP 40
#define STRIKE_WEAPON_VALUE_CAP 192
#define STRIKE_WEAPON_LINE_CAP 512
#define STRIKE_DEFAULT_SECTION_CAP 8

typedef struct weapon_pair {
    char key[STRIKE_WEAPON_KEY_CAP];
    char value[STRIKE_WEAPON_VALUE_CAP];
} weapon_pair;

typedef struct weapon_section {
    char id[STRIKE_WEAPON_ID_CAP];
    weapon_pair values[STRIKE_WEAPON_MAX_KEYS];
    size_t count;
} weapon_section;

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

static void copy_text(char *destination, size_t capacity, const char *source)
{
    size_t length;
    if (capacity == 0) return;
    if (source == NULL) source = "";
    length = strlen(source);
    if (length >= capacity) length = capacity - 1u;
    memmove(destination, source, length);
    destination[length] = '\0';
}

static void section_set(weapon_section *section, const char *key, const char *value)
{
    size_t i;
    if (section == NULL || key == NULL || value == NULL || *key == '\0') return;
    for (i = 0; i < section->count; ++i) {
        if (strcmp(section->values[i].key, key) == 0) {
            copy_text(section->values[i].value, sizeof(section->values[i].value), value);
            return;
        }
    }
    if (section->count >= STRIKE_WEAPON_MAX_KEYS) return;
    copy_text(section->values[section->count].key, sizeof(section->values[section->count].key), key);
    copy_text(section->values[section->count].value, sizeof(section->values[section->count].value), value);
    ++section->count;
}

static const char *section_get(const weapon_section *section, const char *key, const char *fallback)
{
    size_t i;
    if (section == NULL || key == NULL) return fallback;
    for (i = 0; i < section->count; ++i)
        if (strcmp(section->values[i].key, key) == 0) return section->values[i].value;
    return fallback;
}

static size_t parse_sections(const char *text, weapon_section *sections, size_t capacity)
{
    const char *cursor = text;
    size_t count = 0;
    weapon_section *current = NULL;
    if (text == NULL || sections == NULL || capacity == 0) return 0;
    while (*cursor != '\0') {
        char line[STRIKE_WEAPON_LINE_CAP];
        size_t length = 0;
        char *clean;
        while (*cursor != '\0' && *cursor != '\n') {
            if (length + 1 < sizeof(line)) line[length++] = *cursor;
            ++cursor;
        }
        if (*cursor == '\n') ++cursor;
        line[length] = '\0';
        clean = trim(line);
        if (*clean == '\0' || *clean == '#' || *clean == ';') continue;
        if (*clean == '[') {
            char *close = strchr(clean + 1, ']');
            if (close == NULL || count >= capacity) {
                current = NULL;
                continue;
            }
            *close = '\0';
            current = &sections[count++];
            memset(current, 0, sizeof(*current));
            copy_text(current->id, sizeof(current->id), trim(clean + 1));
            continue;
        }
        if (current != NULL) {
            char *equals = strchr(clean, '=');
            if (equals != NULL) {
                *equals = '\0';
                section_set(current, trim(clean), trim(equals + 1));
            }
        }
    }
    return count;
}

static bool parse_float_value(const char *text, float *out_value)
{
    char *end = NULL;
    float value;
    if (text == NULL || out_value == NULL) return false;
    errno = 0;
    value = strtof(text, &end);
    if (text == end || errno == ERANGE || !isfinite(value)) return false;
    while (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n') ++end;
    if (*end != '\0') return false;
    *out_value = value;
    return true;
}

static float section_float(const weapon_section *section, const char *key, float fallback)
{
    float value;
    return parse_float_value(section_get(section, key, NULL), &value) ? value : fallback;
}

static int section_int(const weapon_section *section, const char *key, int fallback)
{
    float value;
    if (!parse_float_value(section_get(section, key, NULL), &value)) return fallback;
    if (value >= (float)INT_MAX) return INT_MAX;
    if (value <= (float)INT_MIN) return INT_MIN;
    return (int)lroundf(value);
}

static bool section_bool(const weapon_section *section, const char *key, bool fallback)
{
    return section_int(section, key, fallback ? 1 : 0) != 0;
}

static mv_vec3 section_vec3(const weapon_section *section, const char *key, mv_vec3 fallback)
{
    const char *text = section_get(section, key, NULL);
    float x, y, z;
    char extra;
    if (text == NULL || sscanf(text, "%f %f %f %c", &x, &y, &z, &extra) < 3) return fallback;
    if (!isfinite(x) || !isfinite(y) || !isfinite(z)) return fallback;
    return mv_vec3_make(x, y, z);
}

static float clamp_float(float value, float minimum, float maximum)
{
    if (value < minimum) return minimum;
    if (value > maximum) return maximum;
    return value;
}

void strike_weapon_def_default(strike_weapon_def *d, const char *id)
{
    if (d == NULL) return;
    memset(d, 0, sizeof(*d));
    copy_text(d->id, sizeof(d->id), id != NULL ? id : "weapon");
    copy_text(d->name, sizeof(d->name), id != NULL ? id : "weapon");
    copy_text(d->visual, sizeof(d->visual), id != NULL ? id : "weapon");
    d->chest_mul=d->arm_mul=d->kick_scale=1;
    d->stomach_mul=1.25f; d->leg_mul=.75f;
    d->return_rate=2.5f; d->recovery=.35f;
    d->air_spread=2; d->landing_spread=1;
    d->damage = 20.0f;
    d->head_mul = 2.0f;
    d->interval = 0.1f;
    d->mag_size = 30;
    d->reserve = 90;
    d->reload_time = 2.0f;
    d->automatic = true;
    d->base_spread = 0.3f;
    d->move_spread = 4.0f;
    d->spray_inc = 0.1f;
    d->max_spray = 2.0f;
    d->range = 200.0f;
    d->backstab = 1.0f;
    d->sound = 1;
    d->kill_reward = 300;
    d->max_speed = 250.0f;
    d->pen_power = 1.0f;
    d->range_mod = 0.97f;
    d->armor_pen = 0.5f;
    d->offset = mv_vec3_make(0.22f, -0.22f, -0.45f);
    d->rotation = mv_vec3_make(0.0f, 0.0f, 0.0f);
    d->scale = 1.0f;
}

static void build_definition(strike_weapon_def *d, const weapon_section *section)
{
    float recoil_pitch, recoil_ramp;
    const char *sound;
    const char *slot;
    const char *team;
    int pattern_length;
    int i;
    strike_weapon_def_default(d, section->id);

    copy_text(d->name, sizeof(d->name), section_get(section, "name", d->name));
    copy_text(d->visual, sizeof(d->visual), section_get(section, "visual", d->visual));
    copy_text(d->model, sizeof(d->model), section_get(section, "model", ""));
    copy_text(d->texture, sizeof(d->texture), section_get(section, "texture", ""));
    d->damage = section_float(section, "damage", d->damage);
    d->head_mul = section_float(section, "head_mul", d->head_mul);
    d->interval = fmaxf(0.02f, section_float(section, "interval", d->interval));
    d->mag_size = section_int(section, "mag", d->mag_size);
    if (d->mag_size < 1) d->mag_size = 1;
    d->reserve = section_int(section, "reserve", d->reserve);
    if (d->reserve < 0) d->reserve = 0;
    d->reload_time = fmaxf(0.1f, section_float(section, "reload", d->reload_time));
    d->automatic = section_bool(section, "auto", d->automatic);
    d->base_spread = section_float(section, "spread", d->base_spread);
    d->move_spread = section_float(section, "move_spread", d->move_spread);
    d->spray_inc = section_float(section, "spray_inc", d->spray_inc);
    d->max_spray = section_float(section, "max_spray", d->max_spray);
    d->range = section_float(section, "range", d->range);
    d->melee = section_bool(section, "melee", d->melee);
    d->backstab = section_float(section, "backstab", d->backstab);
    d->zoom_fov = section_float(section, "zoom_fov", d->zoom_fov);
    d->hip_spread = section_float(section, "hip_spread", d->hip_spread);
    sound = section_get(section, "sound", "rifle");
    d->sound = strcmp(sound, "pistol") == 0 ? 0 : strcmp(sound, "sniper") == 0 ? 2 : strcmp(sound, "knife") == 0 ? 3 : 1;
    d->pen_power = section_float(section, "penetration", d->pen_power);
    d->range_mod = clamp_float(section_float(section, "range_mod", d->range_mod), 0.5f, 1.0f);
    d->max_speed = section_float(section, "max_speed", d->max_speed);
    d->max_speed_scoped = section_float(section, "max_speed_scoped", d->max_speed_scoped);
    d->armor_pen = clamp_float(section_float(section, "armor_pen", d->armor_pen), 0.0f, 1.0f);
    d->price = section_int(section, "price", d->price);
    d->kill_reward = section_int(section, "kill_reward", d->kill_reward);
    slot = section_get(section, "slot", "primary");
    d->slot = strcmp(slot, "secondary") == 0 ? 1 : strcmp(slot, "melee") == 0 ? 2 : 0;
    team = section_get(section, "team", "both");
    d->team = strcmp(team, "attack") == 0 ? 1 : strcmp(team, "defend") == 0 ? 2 : 0;
    d->offset = section_vec3(section, "offset", d->offset);
    d->rotation = section_vec3(section, "rotation", d->rotation);
    d->scale = section_float(section, "scale", d->scale);

    if (d->melee) {
        d->mag_size = 1;
        d->reserve = 0;
        d->automatic = false;
        d->pattern[0] = (strike_vec2){0.0f, 0.0f};
        d->pattern_count = 1;
        return;
    }

    recoil_pitch = section_float(section, "recoil_pitch", 1.0f);
    recoil_ramp = section_float(section, "recoil_ramp", 10.0f);
    pattern_length = d->mag_size < 3 ? 3 : (d->mag_size > STRIKE_WEAPON_PATTERN_MAX ? STRIKE_WEAPON_PATTERN_MAX : d->mag_size);
    for (i = 0; i < pattern_length; ++i) {
        float pitch = (float)i < recoil_ramp ? recoil_pitch : recoil_pitch * 0.45f;
        d->pattern[i] = (strike_vec2){pitch,0};
    }
    d->pattern_count = (size_t)pattern_length;
}

static const weapon_section *find_section(const weapon_section *sections, size_t count, const char *id)
{
    size_t i;
    for (i = 0; i < count; ++i) if (strcmp(sections[i].id, id) == 0) return &sections[i];
    return NULL;
}

static bool read_file(const char *path, char **out_text)
{
    FILE *file;
    long size;
    char *text;
    size_t read_count;
    if (path == NULL || out_text == NULL) return false;
    *out_text = NULL;
    file = fopen(path, "rb");
    if (file == NULL) return false;
    if (fseek(file, 0, SEEK_END) != 0 || (size = ftell(file)) < 0 || fseek(file, 0, SEEK_SET) != 0) {
        (void)fclose(file);
        return false;
    }
    text = (char *)malloc((size_t)size + 1u);
    if (text == NULL) { (void)fclose(file); return false; }
    read_count = fread(text, 1, (size_t)size, file);
    if (ferror(file)) { free(text); (void)fclose(file); return false; }
    text[read_count] = '\0';
    (void)fclose(file);
    *out_text = text;
    return true;
}

static void write_default_file(const char *path)
{
    FILE *file;
    if (path == NULL) return;
    file = fopen(path, "wb");
    if (file == NULL) return;
    (void)fwrite(k_default_weapons_cfg, 1, sizeof(k_default_weapons_cfg) - 1u, file);
    (void)fclose(file);
}

static void catalog_from_text(strike_weapon_catalog *catalog, const char *text)
{
    weapon_section defaults[STRIKE_DEFAULT_SECTION_CAP];
    weapon_section sections[STRIKE_WEAPON_MAX_DEFS];
    size_t default_count, count, i;
    memset(catalog, 0, sizeof(*catalog));
    memset(defaults, 0, sizeof(defaults));
    memset(sections, 0, sizeof(sections));
    default_count = parse_sections(k_default_weapons_cfg, defaults, STRIKE_DEFAULT_SECTION_CAP);
    count = parse_sections(text, sections, STRIKE_WEAPON_MAX_DEFS);
    for (i = 0; i < count && catalog->count < STRIKE_WEAPON_MAX_DEFS; ++i) {
        weapon_section merged;
        const weapon_section *base = find_section(defaults, default_count, sections[i].id);
        size_t key_index;
        if (base != NULL) merged = *base;
        else {
            memset(&merged, 0, sizeof(merged));
            copy_text(merged.id, sizeof(merged.id), sections[i].id);
        }
        for (key_index = 0; key_index < sections[i].count; ++key_index)
            section_set(&merged, sections[i].values[key_index].key, sections[i].values[key_index].value);
        build_definition(&catalog->items[catalog->count], &merged);
        ++catalog->count;
    }
    if (catalog->count == 0) {
        for (i = 0; i < default_count && catalog->count < STRIKE_WEAPON_MAX_DEFS; ++i) {
            build_definition(&catalog->items[catalog->count], &defaults[i]);
            ++catalog->count;
        }
    }
}

void strike_weapon_catalog_default(strike_weapon_catalog *catalog)
{
    if (catalog == NULL) return;
    catalog_from_text(catalog, k_default_weapons_cfg);
    strike_weapon_profiles(catalog,NULL);
}

bool strike_weapon_catalog_load(strike_weapon_catalog *catalog, const char *path)
{
    char *text = NULL;
    bool loaded;
    if (catalog == NULL) return false;
    if (path == NULL || *path == '\0') {
        strike_weapon_catalog_default(catalog);
        return catalog->count > 0;
    }
    loaded = read_file(path, &text);
    if (!loaded || strstr(text, "cfg_version=4") == NULL) {
        if (loaded && text[0] != '\0') {
            char backup[STRIKE_WEAPON_PATH_CAP * 2];
            int written = snprintf(backup, sizeof(backup), "%s.old", path);
            if (written >= 0 && (size_t)written < sizeof(backup)) (void)rename(path, backup);
        }
        write_default_file(path);
        free(text);
        text = NULL;
        if (!read_file(path, &text)) text = NULL;
    }
    catalog_from_text(catalog, text != NULL ? text : k_default_weapons_cfg);
    free(text);
    strike_weapon_profiles(catalog,NULL);
    return catalog->count > 0;
}

const strike_weapon_def *strike_weapon_find(const strike_weapon_catalog *catalog, const char *id)
{
    size_t i;
    if (catalog == NULL || id == NULL) return NULL;
    for (i = 0; i < catalog->count; ++i)
        if (strcmp(catalog->items[i].id, id) == 0) return &catalog->items[i];
    return NULL;
}

mv_weapon_speed strike_weapon_movement_speed(const strike_weapon_def *definition)
{
    mv_weapon_speed result = {"", "", 250.0f, 0.0f, false};
    if (definition != NULL) {
        result.id = definition->id;
        result.name = definition->name;
        result.max_speed = definition->max_speed;
        result.max_speed_scoped = definition->max_speed_scoped;
        result.is_melee = definition->melee;
    }
    return result;
}

void strike_weapon_seed(strike_weapon *weapon, uint64_t rng_seed)
{
    if (weapon != NULL) strike_rng_seed(&weapon->rng, rng_seed);
}

void strike_weapon_init(strike_weapon *weapon, const strike_weapon_def *definition, uint64_t rng_seed)
{
    if (weapon == NULL) return;
    memset(weapon, 0, sizeof(*weapon));
    if (definition != NULL) weapon->def = *definition;
    else strike_weapon_def_default(&weapon->def, "weapon");
    weapon->mag = weapon->def.mag_size;
    weapon->reserve = weapon->def.reserve;
    weapon->since_shot = 10.0f;
    weapon->since_equip = 10.0f;
    weapon->inspect_timer = -1.0f;
    weapon->trick_spin_timer = -1.0f;
    if (strcmp(weapon->def.visual, "karambit") == 0) {
        weapon->equip_duration = 0.72f;
        weapon->inspect_duration = 2.80f;
    } else if (strcmp(weapon->def.visual, "mosin") == 0) {
        weapon->equip_duration = 0.80f;
        weapon->inspect_duration = 2.30f;
    } else if (strcmp(weapon->def.visual, "pistol") == 0) {
        weapon->equip_duration = 0.46f;
        weapon->inspect_duration = 1.90f;
    } else {
        weapon->equip_duration = 0.62f;
        weapon->inspect_duration = 2.20f;
    }
    strike_weapon_seed(weapon, rng_seed);
}


void strike_weapon_update(strike_weapon *weapon, float dt)
{
    if (weapon == NULL) return;
    /* Retain only the fractional frame at an automatic shot deadline.
       Idle time, reloads and equip transitions never accumulate credit. */
    float remaining = weapon->cooldown - dt;
    weapon->cadence_credit = weapon->def.automatic && weapon->cooldown>0 &&
        !weapon->reloading && weapon->spray_index>0 && remaining<=0.000001f ?
        fminf(weapon->def.interval*.9f, -remaining) : 0;
    weapon->cooldown = remaining>0.000001f ? remaining : 0;
    weapon->since_shot += dt;
    weapon->since_equip += dt;
    if (weapon->since_shot >= weapon->def.recovery + weapon->def.interval){
        weapon->spray_index=0;
        weapon->bloom=0;
    }
    if (weapon->reloading) {
        weapon->reload_timer -= dt;
        if (weapon->reload_timer <= 0.0f) {
            int needed = weapon->def.mag_size - weapon->mag;
            int take = needed < weapon->reserve ? needed : weapon->reserve;
            if (take < 0) take = 0;
            weapon->mag += take;
            weapon->reserve -= take;
            weapon->reloading = false;
        }
    }
    if (weapon->inspect_timer >= 0.0f) {
        weapon->inspect_timer += dt;
        if (weapon->inspect_timer >= weapon->inspect_duration) weapon->inspect_timer = -1.0f;
    }
    if (weapon->trick_spin_timer >= 0.0f) {
        weapon->trick_spin_timer += dt;
        if (weapon->trick_spin_timer >= 0.42f) weapon->trick_spin_timer = -1.0f;
    }
}

float strike_weapon_bloom(const strike_weapon *w)
{
    /* Запас в 40 мс покрывает дискретность кадров непрерывного огня. */
    float u=clamp_float((w->since_shot-w->def.interval-.04f)/fmaxf(.01f,w->def.recovery-.04f),0,1);
    return w->bloom*(1-u*u*(3-2*u));
}

bool strike_weapon_prepare(strike_weapon *weapon)
{
    size_t index;
    if (weapon == NULL || weapon->cooldown > 0.0f || weapon->reloading || weapon->mag <= 0) return false;
    weapon->bloom=strike_weapon_bloom(weapon);
    if (!weapon->def.melee) --weapon->mag;
    else ++weapon->swings;
    weapon->cooldown = weapon->def.interval - weapon->cadence_credit;
    weapon->cadence_credit = 0;
    weapon->since_shot = 0.0f;
    weapon->inspect_timer = -1.0f;
    weapon->trick_spin_timer = -1.0f;
    if (weapon->def.pattern_count > 0) {
        index = (size_t)weapon->spray_index;
        if (index >= weapon->def.pattern_count) index = weapon->def.pattern_count - 1u;
        weapon->last_recoil = weapon->def.pattern[index];
        /* Номер импульса отсчитываем с нуля. Первые три импульса
           автомата прежние, с четвёртого по девятый растёт амплитуда.
           Направления и порядок разворотов заданы исходным рисунком. */
        const int n=weapon->spray_index;
        if(weapon->def.slot==0 && weapon->def.automatic && n>0){
            float load=n<=2 ? 0 : fminf(1.f,(float)(n-2)/6.f);
            weapon->last_recoil.x*=1.12f*(1.f+.20f*load);
            weapon->last_recoil.y*=1.f+.40f*load;
        }else if(weapon->def.slot==1 && !weapon->def.melee){
            weapon->last_recoil.x*=1.f+.04f*(float)(n<3?n:3);
        }
    } else {
        weapon->last_recoil = (strike_vec2){0.0f, 0.0f};
    }
    return true;
}

void strike_weapon_commit(strike_weapon *weapon)
{
    ++weapon->spray_index;
    weapon->bloom=fminf(weapon->def.max_spray,weapon->bloom+weapon->def.spray_inc);
}

bool strike_weapon_fire(strike_weapon *weapon)
{
    if(!strike_weapon_prepare(weapon))return false;
    strike_weapon_commit(weapon);
    return true;
}

bool strike_weapon_start_reload(strike_weapon *weapon)
{
    if (weapon == NULL || weapon->def.melee || weapon->reloading ||
        weapon->mag == weapon->def.mag_size || weapon->reserve <= 0) return false;
    weapon->cadence_credit=0;
    weapon->empty_reload=weapon->mag==0;
    weapon->reloading = true;
    weapon->reload_timer = weapon->def.reload_time;
    weapon->inspect_timer = -1.0f;
    weapon->trick_spin_timer = -1.0f;
    return true;
}

void strike_weapon_cancel_reload(strike_weapon *weapon)
{
    if (weapon != NULL) weapon->reloading = false;
}

void strike_weapon_start_inspect(strike_weapon *weapon)
{
    if (weapon == NULL || weapon->reloading) return;
    weapon->trick_spin_timer = -1.0f;
    ++weapon->inspections;
    weapon->inspect_timer = 0.0f;
}

void strike_weapon_start_trick_spin(strike_weapon *weapon)
{
    if (weapon == NULL || !weapon->def.melee) return;
    weapon->inspect_timer = -1.0f;
    weapon->trick_spin_timer = 0.0f;
}

void strike_weapon_cancel_inspect(strike_weapon *weapon)
{
    if (weapon == NULL) return;
    weapon->inspect_timer = -1.0f;
    weapon->trick_spin_timer = -1.0f;
}

void strike_weapon_equip(strike_weapon *weapon)
{
    if (weapon == NULL) return;
    weapon->cadence_credit=0;
    /* Смена оружия не сокращает цикл затвора. */
    if (weapon->def.zoom_fov<=0 || weapon->cooldown<0.35f)
        weapon->cooldown = weapon->def.melee ? 0.25f : 0.35f;
    weapon->since_equip = 0.0f;
    weapon->inspect_timer = -1.0f;
    weapon->trick_spin_timer = -1.0f;
}

void strike_weapon_refill(strike_weapon *weapon)
{
    if (weapon == NULL) return;
    weapon->mag = weapon->def.mag_size;
    weapon->reserve = weapon->def.reserve;
    weapon->reloading = false;
    weapon->cadence_credit=0;
    weapon->cooldown = 0.0f;
    weapon->spray_index = 0;
    weapon->bloom=0;
    weapon->since_shot = 10.0f;
    weapon->since_equip = 10.0f;
    weapon->inspect_timer = -1.0f;
    weapon->trick_spin_timer = -1.0f;
}

static float clamp_unit(float value)
{
    if (value < 0.0f) return 0.0f;
    if (value > 1.0f) return 1.0f;
    return value;
}

float strike_weapon_reload_progress(const strike_weapon *weapon)
{
    if (weapon == NULL || !weapon->reloading || weapon->def.reload_time <= 0.0f) return 0.0f;
    return clamp_unit(1.0f - weapon->reload_timer / weapon->def.reload_time);
}

float strike_weapon_equip_progress(const strike_weapon *weapon)
{
    if (weapon == NULL || weapon->equip_duration <= 0.0f) return 1.0f;
    return clamp_unit(weapon->since_equip / weapon->equip_duration);
}

float strike_weapon_inspect_progress(const strike_weapon *weapon)
{
    if (weapon == NULL || weapon->inspect_timer < 0.0f || weapon->inspect_duration <= 0.0f) return 0.0f;
    return clamp_unit(weapon->inspect_timer / weapon->inspect_duration);
}

float strike_weapon_trick_spin_progress(const strike_weapon *weapon)
{
    if (weapon == NULL || weapon->trick_spin_timer < 0.0f) return 0.0f;
    return clamp_unit(weapon->trick_spin_timer / 0.42f);
}

bool strike_weapon_inspecting(const strike_weapon *weapon)
{
    return weapon != NULL && weapon->inspect_timer >= 0.0f;
}

bool strike_weapon_trick_spinning(const strike_weapon *weapon)
{
    return weapon != NULL && weapon->trick_spin_timer >= 0.0f;
}

/* Равномерная интерполяция опорных точек по длине магазина. */
static bool axis(const char *s,float values[],size_t count)
{
    float knots[STRIKE_WEAPON_PATTERN_MAX];
    size_t n=0;
    while(s && *s && n<STRIKE_WEAPON_PATTERN_MAX){
        char *end;
        float v=strtof(s,&end);
        if(s==end || !isfinite(v) || fabsf(v)>30)return false;
        knots[n++]=v;
        s=end;
    }
    if(!n || *s)return false;
    for(size_t i=0;i<count;i++){
        float f=count>1?(float)i*(float)(n-1)/(float)(count-1):0;
        size_t j=(size_t)f;
        values[i]=j+1<n?knots[j]+(knots[j+1]-knots[j])*(f-(float)j):knots[n-1];
    }
    return true;
}

void strike_weapon_profiles(strike_weapon_catalog *catalog,const char *path)
{
    static const char defaults[]=
#include "gunplay.inc"
    ;
    char *text=NULL;
    if(path && !read_file(path,&text))return;
    weapon_section *profiles=calloc(STRIKE_WEAPON_MAX_DEFS,sizeof *profiles);
    if(!profiles){free(text);return;}
    size_t count=parse_sections(text?text:defaults,profiles,STRIKE_WEAPON_MAX_DEFS);
    for(size_t i=0;i<catalog->count;i++){
        strike_weapon_def *d=&catalog->items[i];
        const weapon_section *s=find_section(profiles,count,d->id);
        if(!s || d->melee)continue;
#define TUNE(field,key,lo,hi) d->field=clamp_float(section_float(s,key,d->field),lo,hi)
        TUNE(recovery,"recovery",.06f,3);
        TUNE(return_rate,"return_rate",.5f,15);
        TUNE(kick_scale,"visual",0,2);
        TUNE(air_spread,"air",0,20);
        TUNE(landing_spread,"landing",0,10);
        TUNE(armor_pen,"armor_pen",0,1);
        TUNE(pen_power,"pen_power",0,10);
        TUNE(range_mod,"range_mod",.01f,1);
        TUNE(damage,"damage",1,500);
        TUNE(hip_spread,"hip_spread",0,20);
        TUNE(interval,"interval",.02f,5);
        TUNE(max_speed,"max_speed",1,500);
        TUNE(max_speed_scoped,"max_speed_scoped",0,500);
        TUNE(head_mul,"head",0,10);
        TUNE(chest_mul,"chest",0,5);
        TUNE(stomach_mul,"stomach",0,5);
        TUNE(arm_mul,"arms",0,5);
        TUNE(leg_mul,"legs",0,5);
        TUNE(base_spread,"spread",0,20);
        TUNE(move_spread,"move_spread",0,20);
        TUNE(spray_inc,"spray_inc",0,5);
        TUNE(max_spray,"max_spray",0,20);
#undef TUNE
        float x[STRIKE_WEAPON_PATTERN_MAX],y[STRIKE_WEAPON_PATTERN_MAX];
        size_t len=(size_t)d->mag_size;
        if(len>STRIKE_WEAPON_PATTERN_MAX)len=STRIKE_WEAPON_PATTERN_MAX;
        if(axis(section_get(s,"pitch",NULL),x,len) && axis(section_get(s,"yaw",NULL),y,len)){
            d->pattern_count=len;
            for(size_t j=0;j<len;j++)d->pattern[j]=(strike_vec2){x[j],y[j]};
        }
    }
    free(profiles);
    free(text);
}
