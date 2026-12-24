#include "Engine/settings.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void test_defaults(void)
{
    strike_settings s;
    strike_settings_default(&s);
    assert(s.sensitivity == 2.0f);
    assert(s.zoom_sens == 1.0f && s.toggle_aim);
    assert(s.res_w == 1280 && s.res_h == 720);
    assert(s.fov == 75.0f && s.max_fps == 144);
    assert(s.volume > 0.59f && s.volume < 0.61f);
    assert(s.keys[STRIKE_ACT_FORWARD] == 87);
    assert(s.keys[STRIKE_ACT_INSPECT] == 70);
    assert(strcmp(s.mp_addr, "127.0.0.1:27015") == 0);
    assert(strcmp(strike_settings_action_name(STRIKE_ACT_USE), "Use / Plant / Defuse") == 0);
    assert(strcmp(strike_settings_action_name(-1), "Unknown") == 0);
}

static void test_round_trip(void)
{
    const char *path = "settings_test_roundtrip.cfg";
    strike_settings saved, loaded;
    strike_settings_default(&saved);
    saved.sensitivity = 4.25f;
    saved.toggle_aim=false;
    saved.zoom_sens = 1.4f;
    saved.invert_y = true;
    saved.res_w = 1920;
    saved.res_h = 1080;
    saved.display_mode = 2;
    saved.vsync = true;
    saved.fov = 103.5f;
    saved.volume = 0.37f;
    saved.cross_gap = -2;
    saved.difficulty = 2;
    saved.enemy_bots = 3;
    saved.rule_core_hp = 1337;
    saved.wheel_cycle=false;
    saved.keys[STRIKE_ACT_FIRE]='X';
    saved.keys[STRIKE_ACT_NEXT]=STRIKE_MOUSE_WHEEL_DOWN;
    saved.keys[STRIKE_ACT_FORWARD] = 265;
    (void)snprintf(saved.mp_addr, sizeof(saved.mp_addr), "%s", "10.20.30.40:27015");
    saved.mp_port = 28015;

    assert(strike_settings_save(&saved, path));
    assert(strike_settings_load(&loaded, path));
    assert(fabsf(loaded.sensitivity - 4.25f) < 1.0e-5f);
    assert(!loaded.toggle_aim);
    assert(fabsf(loaded.zoom_sens - 1.4f) < 1.0e-5f);
    assert(loaded.invert_y);
    assert(loaded.res_w == 1920 && loaded.res_h == 1080);
    assert(loaded.display_mode == 2 && loaded.fullscreen && loaded.vsync);
    assert(fabsf(loaded.fov - 103.5f) < 1.0e-5f);
    assert(fabsf(loaded.volume - 0.37f) < 1.0e-5f);
    assert(loaded.cross_gap == -2 && loaded.difficulty == 2);
    assert(loaded.enemy_bots == 3 && loaded.rule_core_hp == 1337);
    assert(loaded.keys[STRIKE_ACT_FORWARD] == 265);
    assert(!loaded.wheel_cycle && !memcmp(saved.keys,loaded.keys,sizeof saved.keys));
    assert(strcmp(loaded.mp_addr, "10.20.30.40:27015") == 0);
    assert(loaded.mp_port == 28015);
    (void)remove(path);
}

static void test_clamping(void)
{
    const char *path = "settings_test_clamp.cfg";
    strike_settings loaded;
    FILE *file = fopen(path, "w");
    assert(file != NULL);
    fputs("sens_v=2\ndisp_v=2\nkeys_v=3\n"
          "sensitivity=99\nzoom_sens=-4\nres_w=12000\nres_h=10\n"
          "display_mode=9\nfov=999\nvolume=-1\nmax_fps=9999\n"
          "cross_size=999\ncross_thick=-1\ncross_gap=-999\n"
          "enemy_bots=99\nrule_core_hp=1\nmp_port=1\nkey_forward=777\n", file);
    assert(fclose(file) == 0);
    assert(strike_settings_load(&loaded, path));
    assert(loaded.sensitivity == 8.0f);
    assert(loaded.zoom_sens == 0.2f);
    assert(loaded.res_w == 3840 && loaded.res_h == 600);
    assert(loaded.display_mode == 2 && loaded.fullscreen);
    assert(loaded.fov == 110.0f && loaded.volume == 0.0f);
    assert(loaded.max_fps == 1000);
    assert(loaded.cross_size == 20 && loaded.cross_thick == 1 && loaded.cross_gap == -4);
    assert(loaded.enemy_bots == 5 && loaded.rule_core_hp == 100 && loaded.mp_port == 1024);
    assert(loaded.keys[STRIKE_ACT_FORWARD] == 777);
    assert(loaded.wheel_cycle && loaded.keys[STRIKE_ACT_FIRE]==STRIKE_MOUSE_BUTTON_BASE);
    assert(loaded.keys[STRIKE_ACT_PRIMARY]=='1');
    (void)remove(path);
}

static void test_legacy_versions(void)
{
    const char *path = "settings_test_legacy.cfg";
    strike_settings loaded;
    FILE *file = fopen(path, "w");
    assert(file != NULL);
    fputs("sensitivity=7\nzoom_sens=1.8\nfullscreen=1\nvsync=1\n"
          "res_w=1600\nkeys_v=2\nkey_forward=123\nkey_jump=456\n", file);
    assert(fclose(file) == 0);
    assert(strike_settings_load(&loaded, path));
    /* Old sensitivity/display/key formats intentionally migrate to stable defaults. */
    assert(loaded.sensitivity == 2.0f && loaded.zoom_sens == 1.0f);
    assert(loaded.display_mode == 1 && loaded.fullscreen && !loaded.vsync);
    assert(loaded.keys[STRIKE_ACT_FORWARD] == 123);
    assert(loaded.keys[STRIKE_ACT_JUMP] == 456);
    assert(loaded.keys[STRIKE_ACT_INSPECT] == 70);
    assert(loaded.res_w == 1600);
    file=fopen(path,"w");
    assert(file);
    fputs("keys_v=4\nkey_fire=71\nkey_jump=88\n",file);
    assert(!fclose(file));
    assert(strike_settings_load(&loaded,path));
    assert(loaded.keys[STRIKE_ACT_FIRE]=='G' && loaded.keys[STRIKE_ACT_JUMP]=='X');
    for(int a=STRIKE_ACT_DROP;a<=STRIKE_ACT_PICKUP;a++)
        for(int j=0;j<a;j++)assert(loaded.keys[j]!=loaded.keys[a]);
    (void)remove(path);
}

static void test_missing_file(void)
{
    strike_settings s;
    strike_settings_default(&s);
    s.res_w = 111;
    assert(!strike_settings_load(&s, "this-file-should-not-exist-settings.cfg"));
    assert(s.res_w == 1280); /* failed load leaves defaults, not stale caller values */
}

int main(void)
{
    test_defaults();
    test_round_trip();
    test_clamping();
    test_legacy_versions();
    test_missing_file();
    puts("All settings tests passed.");
    return 0;
}
