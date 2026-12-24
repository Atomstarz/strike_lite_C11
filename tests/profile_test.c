#define _POSIX_C_SOURCE 200809L
#include "Engine/profile.h"
#include "Engine/settings.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __linux__
#include <sys/stat.h>
#include <unistd.h>
static void put(const char *path,const char *s)
{
    FILE *f=fopen(path,"w");
    assert(f && fputs(s,f)>=0 && !fclose(f));
}
static void check(const char *path,const char *s)
{
    char line[128];
    FILE *f=fopen(path,"r");
    assert(f && fgets(line,sizeof line,f) && !strcmp(line,s));
    fclose(f);
}
#endif
int main(void)
{
#ifdef __linux__
    char tmp[]="test-profile-XXXXXX",root[4096];
    assert(mkdtemp(tmp) && !chdir(tmp) && getcwd(root,sizeof root));
    assert(!unsetenv("STRIKE_IMPORT_DIR"));
    assert(!setenv("HOME",root,1) && !unsetenv("XDG_CONFIG_HOME"));
    assert(!mkdir("Downloads",0700) && !mkdir("Downloads/StrikeLite-Shop",0700));
    assert(!mkdir("Games",0700) && !mkdir("Games/StrikeLite-Balance",0700));
    put("Downloads/StrikeLite-Shop/strike_lite","");
    put("Games/StrikeLite-Balance/strike_lite","");
    put("Games/StrikeLite-Balance/rating.cfg","SL1 2567\n");
    put("Downloads/StrikeLite-Shop/rating.cfg","SL1 5000\n");
    put("Downloads/StrikeLite-Shop/inventory.cfg","gloves 2 0 0\nak47 3 2 1\n");
    strike_settings s;
    strike_settings_default(&s);
    s.sensitivity=3.25f;
    s.keys[STRIKE_ACT_PICKUP]='V';
    assert(strike_settings_save(&s,"Downloads/StrikeLite-Shop/settings.cfg"));
    put("settings.cfg","sensitivity=2\nres_w=1280\n");
    assert(sl_profile_init());
    assert(strike_settings_load(&s,sl_profile_path(SL_SETTINGS)));
    assert(s.sensitivity==3.25f && s.keys[STRIKE_ACT_PICKUP]=='V');
    check(sl_profile_path(SL_RATING),"SL1 2567\n");
    check(sl_profile_path(SL_INVENTORY),"gloves 2 0 0\n");
    put(sl_profile_path(SL_RATING),"SL1 2700\n");
    put("Downloads/StrikeLite-Shop/rating.cfg","SL1 3000\n");
    assert(!chdir("Downloads") && sl_profile_init());
    check(sl_profile_path(SL_RATING),"SL1 2700\n");
    check("../Games/StrikeLite-Balance/rating.cfg","SL1 2567\n");
    assert(!setenv("XDG_CONFIG_HOME",root,1));
    assert(!mkdir("strike-lite-new",0700) && !chdir("strike-lite-new"));
    assert(sl_profile_init());
    check(sl_profile_path(SL_RATING),"SL1 3000\n");
    assert(!strncmp(sl_profile_path(SL_SETTINGS),root,strlen(root)));
    puts("Проверены перенос профиля, повторный запуск и XDG");
#endif
    return 0;
}
