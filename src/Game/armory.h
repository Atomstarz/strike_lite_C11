#ifndef STRIKE_ARMORY_H
#define STRIKE_ARMORY_H
#include "Game/weapon.h"
typedef struct { int finish, wear, emblem; } sl_style;
typedef struct {
    sl_style item[STRIKE_WEAPON_MAX_DEFS];
    int gloves, knife;
} sl_inventory;
void sl_expand(strike_weapon_catalog *c);
void sl_inventory_load(sl_inventory *bag,const strike_weapon_catalog *c,const char *path);
bool sl_inventory_save(const sl_inventory *bag,const strike_weapon_catalog *c,const char *path);
#endif
