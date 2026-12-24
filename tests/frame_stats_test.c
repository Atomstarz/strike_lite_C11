#include "Engine/frame_stats.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
int main(void)
{
    sl_frame_window w = {0};
    sl_frame_push(&w, NAN);
    sl_frame_push(&w, INFINITY);
    sl_frame_push(&w, -1);
    sl_frame_push(&w, 0);
    assert(!w.count && !sl_frame_summary(&w).fps);
    for (int i=100; i>0; --i) sl_frame_push(&w,i);
    sl_frame_stats s = sl_frame_summary(&w);
    assert(s.mean_ms==50.5 && fabs(s.fps-100000./5050)<1e-10);
    assert(s.p95==95 && s.p99==99 && s.worst==100);
    assert(s.over16==84 && s.over33==67);
    sl_frame_push(&w, 101);
    s = sl_frame_summary(&w);
    assert(s.p95==96 && s.p99==100);
    for (int i=0; i<SL_FRAME_WINDOW; ++i) sl_frame_push(&w,8);
    s = sl_frame_summary(&w);
    assert(w.count==SL_FRAME_WINDOW && s.worst==8 && s.fps==125 && !s.over16);
    puts("Статистика кадров и замещение старых значений проверены");
}
