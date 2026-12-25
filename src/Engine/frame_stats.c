#include "Engine/frame_stats.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

void sl_frame_push(sl_frame_window *w, double ms)
{
    if (!isfinite(ms) || ms <= 0) return;
    w->ms[w->next] = ms;
    w->next = (w->next + 1) % SL_FRAME_WINDOW;
    if (w->count < SL_FRAME_WINDOW) ++w->count;
}

static int compare_ms(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

sl_frame_stats sl_frame_summary(const sl_frame_window *w)
{
    sl_frame_stats s = {0};
    size_t n = w->count;
    if (!n) return s;
    double sorted[SL_FRAME_WINDOW], sum = 0;
    memcpy(sorted, w->ms, n * sizeof(double));
    for (size_t i = 0; i < n; ++i) {
        sum += sorted[i];
        if (sorted[i] > 16.67) ++s.over16;
        if (sorted[i] > 33.33) ++s.over33;
    }
    qsort(sorted, n, sizeof(double), compare_ms);
    s.mean_ms = sum / (double)n;
    s.fps = 1000 / s.mean_ms;
    s.p95 = sorted[(95*n - 1)/100];
    s.p99 = sorted[(99*n - 1)/100];
    s.worst = sorted[n-1];
    return s;
}
