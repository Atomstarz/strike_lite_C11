#include "Movement/weapon_speeds.h"

#include <string.h>

const mv_weapon_speed_def mv_cs2_weapon_speeds[] = {
    {"knife", "Knife", 250.0f, 0.0f, true},
    {"c4", "C4", 250.0f, 0.0f, false},
    {"healthshot", "Healthshot", 250.0f, 0.0f, false},
    {"hegrenade", "HE Grenade", 245.0f, 0.0f, false},
    {"flashbang", "Flashbang", 245.0f, 0.0f, false},
    {"smokegrenade", "Smoke Grenade", 245.0f, 0.0f, false},
    {"decoy", "Decoy", 245.0f, 0.0f, false},
    {"molotov", "Molotov", 245.0f, 0.0f, false},
    {"incgrenade", "Incendiary", 245.0f, 0.0f, false},
    {"cz75a", "CZ75-Auto", 240.0f, 0.0f, false},
    {"elite", "Dual Berettas", 240.0f, 0.0f, false},
    {"fiveseven", "Five-SeveN", 240.0f, 0.0f, false},
    {"glock", "Glock-18", 240.0f, 0.0f, false},
    {"mac10", "MAC-10", 240.0f, 0.0f, false},
    {"mp9", "MP9", 240.0f, 0.0f, false},
    {"hkp2000", "P2000", 240.0f, 0.0f, false},
    {"p250", "P250", 240.0f, 0.0f, false},
    {"bizon", "PP-Bizon", 240.0f, 0.0f, false},
    {"tec9", "Tec-9", 240.0f, 0.0f, false},
    {"usp_silencer", "USP-S", 240.0f, 0.0f, false},
    {"mp5sd", "MP5-SD", 235.0f, 0.0f, false},
    {"deagle", "Desert Eagle", 230.0f, 0.0f, false},
    {"p90", "P90", 230.0f, 0.0f, false},
    {"ssg08", "SSG 08", 230.0f, 0.0f, false},
    {"ump45", "UMP-45", 230.0f, 0.0f, false},
    {"taser", "Zeus x27", 230.0f, 0.0f, false},
    {"m4a1_silencer", "M4A1-S", 225.0f, 0.0f, false},
    {"m4a1", "M4A4", 225.0f, 0.0f, false},
    {"mag7", "MAG-7", 225.0f, 0.0f, false},
    {"aug", "AUG", 220.0f, 150.0f, false},
    {"famas", "FAMAS", 220.0f, 0.0f, false},
    {"mp7", "MP7", 220.0f, 0.0f, false},
    {"nova", "Nova", 220.0f, 0.0f, false},
    {"ak47", "AK-47", 215.0f, 0.0f, false},
    {"g3sg1", "G3SG1", 215.0f, 0.0f, false},
    {"galilar", "Galil AR", 215.0f, 0.0f, false},
    {"scar20", "SCAR-20", 215.0f, 0.0f, false},
    {"xm1014", "XM1014", 215.0f, 0.0f, false},
    {"sg556", "SG 553", 210.0f, 0.0f, false},
    {"sawedoff", "Sawed-Off", 210.0f, 0.0f, false},
    {"awp", "AWP", 200.0f, 100.0f, false},
    {"m249", "M249", 195.0f, 0.0f, false},
    {"revolver", "R8 Revolver", 180.0f, 0.0f, false},
    {"negev", "Negev", 150.0f, 0.0f, false}
};

const size_t mv_cs2_weapon_speed_count =
    sizeof mv_cs2_weapon_speeds / sizeof mv_cs2_weapon_speeds[0];

const mv_weapon_speed_def *mv_find_weapon_speed(const char *id) {
    size_t i;
    if (!id) return NULL;
    for (i = 0; i < mv_cs2_weapon_speed_count; ++i) {
        if (strcmp(mv_cs2_weapon_speeds[i].id, id) == 0) return &mv_cs2_weapon_speeds[i];
    }
    return NULL;
}

mv_weapon_speed mv_to_weapon_speed(const mv_weapon_speed_def *definition) {
    mv_weapon_speed result = {"", "", 250.0f, 0.0f, false};
    if (definition) {
        result.id = definition->id;
        result.name = definition->name;
        result.max_speed = definition->max_speed;
        result.max_speed_scoped = definition->max_speed_scoped;
        result.is_melee = definition->is_melee;
    }
    return result;
}
