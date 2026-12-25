#include "Game/weapon.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static bool contains_text(const char *path, const char *needle)
{
    char line[512];
    FILE *file = fopen(path, "r");
    bool found = false;
    if (file == NULL) return false;
    while (fgets(line, sizeof(line), file) != NULL) {
        if (strstr(line, needle) != NULL) { found = true; break; }
    }
    (void)fclose(file);
    return found;
}

static void test_default_catalog(void)
{
    strike_weapon_catalog catalog;
    const strike_weapon_def *ak, *mosin, *knife;
    strike_weapon_catalog_default(&catalog);
    assert(catalog.count == 5);
    ak = strike_weapon_find(&catalog, "ak47");
    mosin = strike_weapon_find(&catalog, "mosin");
    knife = strike_weapon_find(&catalog, "knife");
    assert(ak != NULL && mosin != NULL && knife != NULL);
    assert(strcmp(ak->name, "AK-47") == 0);
    assert(ak->mag_size == 30 && ak->reserve == 90);
    assert(fabsf(ak->damage - 36.0f) < 1.0e-5f);
    assert(fabsf(ak->max_speed - 215.0f) < 1.0e-5f);
    const int fps[]={30,60,120,144,240,360};
    for(int id=0;id<2;id++)for(size_t k=0;k<sizeof fps/sizeof *fps;k++){
        strike_weapon w;
        strike_weapon_init(&w,&catalog.items[id],5);
        float dt=1.f/(float)fps[k];
        int last=0;
        for(int frame=0;frame<fps[k]*3 && w.mag>w.def.mag_size-20;frame++){
            strike_weapon_update(&w,dt);
            if(strike_weapon_fire(&w)) last=frame;
        }
        assert(w.mag==w.def.mag_size-20);
        assert(fabsf((float)last*dt-19*w.def.interval)<dt+.00001f);
        printf("%s %d FPS: %.4f s\n",w.def.id,fps[k],(float)last*dt);
    }
    assert(ak->pattern_count == 30);
    assert(fabsf(ak->pattern[0].x - 1.25f) < 1.0e-5f);
    assert(mosin->max_speed == 200.0f && mosin->max_speed_scoped == 100.0f);
    assert(mosin->hip_spread == 3.0f && mosin->sound == 2);
    assert(knife->melee && knife->mag_size == 1 && knife->reserve == 0);
    assert(knife->pattern_count == 1 && !knife->automatic);
    {
        mv_weapon_speed speed = strike_weapon_movement_speed(ak);
        assert(strcmp(speed.id, "ak47") == 0 && speed.max_speed == 215.0f);
    }
    assert(strike_weapon_find(&catalog, "missing") == NULL);
}

static void test_missing_file_creates_defaults(void)
{
    const char *path = "weapon_test_created.cfg";
    strike_weapon_catalog catalog;
    (void)remove(path);
    assert(strike_weapon_catalog_load(&catalog, path));
    assert(catalog.count == 5);
    assert(contains_text(path, "cfg_version=4"));
    (void)remove(path);
}

static void test_custom_file_merges_defaults(void)
{
    const char *path = "weapon_test_custom.cfg";
    FILE *file = fopen(path, "w");
    strike_weapon_catalog catalog;
    const strike_weapon_def *ak, *custom;
    assert(file != NULL);
    fputs("cfg_version=4\n"
          "[ak47]\nname=Test AK\ndamage=41\nmag=10\n\n"
          "[custom]\nname=Custom Tool\ndamage=15\nmag=6\nauto=0\nsound=pistol\nrecoil_pitch=2\n", file);
    assert(fclose(file) == 0);
    assert(strike_weapon_catalog_load(&catalog, path));
    assert(catalog.count == 2);
    ak = strike_weapon_find(&catalog, "ak47");
    custom = strike_weapon_find(&catalog, "custom");
    assert(ak != NULL && custom != NULL);
    assert(strcmp(ak->name, "Test AK") == 0);
    assert(ak->damage == 41.0f && ak->mag_size == 10);
    assert(ak->max_speed == 215.0f); /* omitted keys inherit built-in AK values */
    assert(ak->pattern_count == 10);
    assert(strcmp(custom->name, "Custom Tool") == 0);
    assert(custom->damage == 15.0f && custom->mag_size == 6);
    assert(!custom->automatic && custom->sound == 0);
    assert(custom->pattern_count == 6);
    (void)remove(path);
}

static void test_old_config_backup_and_reset(void)
{
    const char *path = "weapon_test_old.cfg";
    const char *backup = "weapon_test_old.cfg.old";
    FILE *file = fopen(path, "w");
    strike_weapon_catalog catalog;
    assert(file != NULL);
    fputs("cfg_version=3\n[old]\ndamage=99\n", file);
    assert(fclose(file) == 0);
    (void)remove(backup);
    assert(strike_weapon_catalog_load(&catalog, path));
    assert(catalog.count == 5);
    assert(contains_text(backup, "cfg_version=3"));
    assert(contains_text(path, "cfg_version=4"));
    (void)remove(path);
    (void)remove(backup);
}

static void test_fire_cooldown_and_reload(void)
{
    strike_weapon_catalog catalog;
    const strike_weapon_def *ak;
    strike_weapon weapon;
    strike_weapon_catalog_default(&catalog);
    ak = strike_weapon_find(&catalog, "ak47");
    assert(ak != NULL);
    strike_weapon_init(&weapon, ak, 1234);
    assert(weapon.mag == 30 && weapon.reserve == 90);
    assert(strike_weapon_fire(&weapon));
    assert(weapon.mag == 29 && weapon.spray_index == 1);
    assert(weapon.last_recoil.x==ak->pattern[0].x);
    assert(!strike_weapon_fire(&weapon));
    strike_weapon_update(&weapon, 0.1f);
    assert(strike_weapon_fire(&weapon));
    assert(weapon.mag == 28);
    assert(fabsf(weapon.last_recoil.x-1.12f*ak->pattern[1].x)<.00001f);
    assert(strike_weapon_start_reload(&weapon));
    assert(weapon.reloading && !strike_weapon_fire(&weapon));
    strike_weapon_update(&weapon, ak->reload_time * 0.5f);
    assert(strike_weapon_reload_progress(&weapon) > 0.49f && strike_weapon_reload_progress(&weapon) < 0.51f);
    strike_weapon_update(&weapon, ak->reload_time * 0.5f);
    assert(!weapon.reloading && weapon.mag == 30 && weapon.reserve == 88);
    assert(!strike_weapon_start_reload(&weapon));
}

static void test_inspect_equip_and_melee(void)
{
    strike_weapon_catalog catalog;
    const strike_weapon_def *knife, *pistol;
    strike_weapon weapon;
    strike_weapon_catalog_default(&catalog);
    knife = strike_weapon_find(&catalog, "knife");
    pistol = strike_weapon_find(&catalog, "pistol");
    assert(knife != NULL && pistol != NULL);

    strike_weapon_init(&weapon, pistol, 7);
    strike_weapon_equip(&weapon);
    assert(strike_weapon_equip_progress(&weapon) == 0.0f);
    strike_weapon_update(&weapon, 0.23f);
    assert(strike_weapon_equip_progress(&weapon) > 0.49f);
    strike_weapon_start_inspect(&weapon);
    assert(strike_weapon_inspecting(&weapon));
    assert(strike_weapon_inspect_progress(&weapon) == 0.0f);
    strike_weapon_update(&weapon, 0.95f);
    assert(strike_weapon_inspect_progress(&weapon) > 0.49f);
    assert(strike_weapon_fire(&weapon)); /* firing cancels inspect */
    assert(!strike_weapon_inspecting(&weapon));

    strike_weapon_init(&weapon, knife, 7);
    assert(!strike_weapon_start_reload(&weapon));
    assert(strike_weapon_fire(&weapon));
    assert(weapon.mag == 1); /* melee attacks do not consume magazine ammo */
    strike_weapon_start_trick_spin(&weapon);
    assert(strike_weapon_trick_spinning(&weapon));
    strike_weapon_update(&weapon, 0.21f);
    assert(strike_weapon_trick_spin_progress(&weapon) > 0.49f);
    strike_weapon_update(&weapon, 0.22f);
    assert(!strike_weapon_trick_spinning(&weapon));
}

static void test_deterministic_semi_auto_recoil(void)
{
    strike_weapon_catalog catalog;
    const strike_weapon_def *pistol;
    strike_weapon first, second;
    strike_weapon_catalog_default(&catalog);
    pistol = strike_weapon_find(&catalog, "pistol");
    assert(pistol != NULL);
    strike_weapon_init(&first, pistol, 0x12345678u);
    strike_weapon_init(&second, pistol, 99);
    assert(strike_weapon_fire(&first) && strike_weapon_fire(&second));
    assert(first.last_recoil.x == second.last_recoil.x);
    assert(first.last_recoil.y == second.last_recoil.y);
    for(size_t i=0;i<catalog.count;i++){
        const strike_weapon_def *d=&catalog.items[i];
        if(d->melee)continue;
        strike_weapon_init(&first,d,12);
        strike_weapon_init(&second,d,101);
        for(int j=0;j<d->mag_size;j++){
            assert(strike_weapon_fire(&first) && strike_weapon_fire(&second));
            assert(first.last_recoil.x==second.last_recoil.x);
            assert(first.last_recoil.y==second.last_recoil.y);
            strike_weapon_update(&first,d->interval+.001f);
            strike_weapon_update(&second,d->interval+.001f);
        }
    }
}

static void test_progressive_recoil(void)
{
    strike_weapon_catalog list;
    strike_weapon_catalog_default(&list);
    for(size_t i=0;i<list.count;i++){
        const strike_weapon_def *d=&list.items[i];
        if(d->melee)continue;
        strike_weapon w;
        strike_weapon_init(&w,d,42);
        for(int n=0;n<d->mag_size;n++){
            assert(strike_weapon_fire(&w));
            strike_vec2 raw=d->pattern[n];
            float vertical=1,horizontal=1;
            if(d->automatic && d->slot==0 && n>0){
                vertical=1.12f;
                if(n>=3){
                    float t=fminf((float)(n-2)/6,1);
                    vertical*=1+.20f*t;
                    horizontal+=.40f*t;
                }
            }else if(d->slot==1)vertical+=.04f*(float)(n<3?n:3);
            assert(fabsf(w.last_recoil.x-raw.x*vertical)<.00001f);
            assert(fabsf(w.last_recoil.y-raw.y*horizontal)<.00001f);
            strike_weapon_update(&w,d->interval+.0001f);
        }
    }
}
int main(void)
{
    test_default_catalog();
    test_progressive_recoil();
    test_missing_file_creates_defaults();
    test_custom_file_merges_defaults();
    test_old_config_backup_and_reset();
    test_fire_cooldown_and_reload();
    test_inspect_equip_and_melee();
    test_deterministic_semi_auto_recoil();
    puts("All weapon tests passed.");
    return 0;
}
