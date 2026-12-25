#ifndef SL_FRAME_METER_H
#define SL_FRAME_METER_H
#include "Engine/frame_stats.h"
#include "Game/game_loop.h"
#include <stdio.h>

typedef struct {
    sl_frame_window window;
    sl_frame_stats stats;
    FILE *csv;
    unsigned long frame;
    double end, refresh;
    int cap, map, weapon;
    const char *scene;
    size_t actors;
} sl_meter;

void sl_meter_open(sl_meter *m, const char *path);
void sl_meter_draw(sl_meter *m, const strike_game_loop *game, int page, int width, double now);
void sl_meter_finish(sl_meter *m, double start, double render, double present, double end);
void sl_meter_close(sl_meter *m);
#endif
