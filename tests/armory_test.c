#include "Game/armory.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    strike_weapon_catalog c;
    strike_weapon_catalog_default(&c);
    sl_expand(&c); sl_expand(&c);
    assert(c.count==17);
    sl_inventory bag={.knife=15,.gloves=3},copy;
    bag.item[6]=(sl_style){5,3,2};
    assert(sl_inventory_save(&bag,&c,"styles.test"));
    sl_inventory_load(&copy,&c,"styles.test");
    assert(copy.knife==15 && copy.gloves==3 && copy.item[6].emblem==2 &&
           copy.item[6].wear==3 && copy.item[6].finish==5);
    remove("styles.test");
    for(size_t i=0;i<c.count;i++){
        strike_weapon w;
        strike_weapon_init(&w,&c.items[i],67);
        assert(strike_weapon_fire(&w));
        if(!w.def.melee){
            assert(strike_weapon_start_reload(&w));
            strike_weapon_update(&w,5);
            assert(w.mag==w.def.mag_size);
        }
    }
    puts("armory: 17 weapons and saved cosmetics passed");
}
