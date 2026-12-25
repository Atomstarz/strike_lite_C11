#ifndef STRIKE_FRAME_STATS_H
#define STRIKE_FRAME_STATS_H
#include <stddef.h>

enum { SL_FRAME_WINDOW = 240 };
/* Время в миллисекундах. Нулевая инициализация начинает новое окно. */
typedef struct {
    double ms[SL_FRAME_WINDOW];
    size_t count, next;
} sl_frame_window;

typedef struct {
    double fps, mean_ms, p95, p99, worst;
    size_t over16, over33;
} sl_frame_stats;

void sl_frame_push(sl_frame_window *window, double ms);
sl_frame_stats sl_frame_summary(const sl_frame_window *window);
#endif
