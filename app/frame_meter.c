#include "frame_meter.h"
#include "raylib.h"
#include <string.h>
#ifdef __linux__
#include <sys/resource.h>
#endif

void sl_meter_close(sl_meter *m)
{
    if (m->csv && fclose(m->csv)) perror("Ошибка закрытия CSV");
    m->csv = NULL;
}

void sl_meter_open(sl_meter *m, const char *path)
{
    *m = (sl_meter){0};
    if (!path || !*path) return;
    m->csv = fopen(path, "wx");
    if (!m->csv) {
        perror("Журнал кадров не создан");
        return;
    }
    if (fputs("scene,map,actors,weapon,cap,frame,frame_ms,simulation_ms,render_cpu_ms,end_drawing_ms,other_ms,peak_rss_mib\n", m->csv)<0) {
        perror("Ошибка заголовка CSV");
        sl_meter_close(m);
    }
}

static const char *scene_name(const strike_game_loop *g, int page)
{
    if (g->buy_open) return "buy";
    if (page) return page==2 ? "inventory" : "settings";
    if (g->state==STRIKE_GAME_LOOP_MENU) return "menu";
    if (g->state==STRIKE_GAME_LOOP_PAUSED) return "pause";
    if (g->state==STRIKE_GAME_LOOP_MATCH_OVER) return "result";
    if (g->runtime.duel) return "duel";
    if (g->runtime.level.map_id==STRIKE_MAP_RANGE) return "range";
    if (g->runtime.match.phase==STRIKE_MATCH_ROUND_END) return "round_end";
    return g->runtime.match.phase==STRIKE_MATCH_FREEZE ? "freeze" : "match";
}

void sl_meter_draw(sl_meter *m, const strike_game_loop *g, int page, int width, double now)
{
    const char *scene = scene_name(g,page);
    int map = (int)g->runtime.level.map_id;
    if (!m->scene || strcmp(scene,m->scene) || map!=m->map || m->cap!=g->settings.max_fps) {
        m->window = (sl_frame_window){0};
        m->refresh = 0;
        m->scene = scene;
        m->map = map;
        m->cap = g->settings.max_fps;
    }
    m->actors = g->state==STRIKE_GAME_LOOP_MENU ? 0 : g->runtime.enemy_count;
    m->weapon = g->runtime.player.current;
    if (!g->settings.show_fps || !m->window.count) return;
    if (now>=m->refresh) {
        m->stats = sl_frame_summary(&m->window);
        m->refresh = now + .25;
    }
    const sl_frame_stats *s = &m->stats;
    int x = width-298;
    DrawRectangle(x,2,296,26,(Color){11,22,32,231});
    DrawRectangle(x,2,3,26,s->p99>16.67 ? ORANGE : SKYBLUE);
    DrawText(TextFormat("%.0f FPS   %.1f ms   P95 %.1f   P99 %.1f",
                        s->fps,s->mean_ms,s->p95,s->p99),x+10,9,12,RAYWHITE);
}

/* Интервал между концами соседних кадров учитывает и запись предыдущей строки.
   EndDrawing объединяет сброс очереди, показ, ограничитель и опрос ввода. */
void sl_meter_finish(sl_meter *m, double start, double render, double present, double end)
{
    double previous = m->end ? m->end : start;
    m->end = end;
    double ms = (end-previous)*1000;
    sl_frame_push(&m->window,ms);
    if (!m->csv) return;
    char rss[32] = "";
#ifdef __linux__
    struct rusage usage;
    if (!getrusage(RUSAGE_SELF,&usage))
        snprintf(rss,sizeof rss,"%.2f",(double)usage.ru_maxrss/1024);
#endif
    if (fprintf(m->csv,"%s,%s,%zu,%d,%d,%lu,%.6f,%.6f,%.6f,%.6f,%.6f,%s\n",
            m->scene,strike_level_map_name(m->map),m->actors,m->weapon,m->cap,++m->frame,
            ms,(render-start)*1000,(present-render)*1000,(end-present)*1000,
            (start-previous)*1000,rss)<0 || (m->frame%120==0 && fflush(m->csv))) {
        perror("Запись кадров остановлена");
        sl_meter_close(m);
    }
}
