#include "Game/game_loop.h"

#include "Game/armory.h"
#include <math.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct audio_log { unsigned clicks; } audio_log;
static void audio_cb(void *context, strike_sound_id sound, float volume, float pitch, float pan)
{
    audio_log *log = (audio_log *)context;
    assert(volume >= 0.0f && volume <= 1.0f);
    assert(pitch > 0.0f);
    assert(pan >= 0.0f && pan <= 1.0f);
    if (sound == STRIKE_SOUND_CLICK) ++log->clicks;
}

typedef struct fake_input { bool down[512]; bool pressed[512]; bool mouse_down[2]; bool mouse_pressed[2]; float dx, dy; bool captured; } fake_input;
static bool key_down_cb(void *ctx, int key) { fake_input *f = ctx; return key >= 0 && key < 512 && f->down[key]; }
static bool key_pressed_cb(void *ctx, int key) { fake_input *f = ctx; return key >= 0 && key < 512 && f->pressed[key]; }
static bool mouse_down_cb(void *ctx, int button) { fake_input *f = ctx; return button >= 0 && button < 2 && f->mouse_down[button]; }
static bool mouse_pressed_cb(void *ctx, int button) { fake_input *f = ctx; return button >= 0 && button < 2 && f->mouse_pressed[button]; }
static void mouse_delta_cb(void *ctx, float *x, float *y) { fake_input *f = ctx; *x = f->dx; *y = f->dy; }
static void cursor_cb(void *ctx, bool captured) { ((fake_input *)ctx)->captured = captured; }

static void test_box_zoom(strike_input_backend backend)
{
    strike_settings s;
    strike_settings_default(&s);
    s.map=STRIKE_MAP_BOXES;
    fake_input input={0};
    backend.context=&input;
    strike_game_loop g;
    assert(strike_game_loop_init(&g,&s,NULL,NULL,&backend,42,NULL,NULL));
    assert(strike_game_loop_start_match(&g));
    strike_game_loop_set_buy_open(&g,true);
    assert(strike_game_loop_try_buy(&g,2));
    strike_game_loop_set_buy_open(&g,false);
    /* Один кадр на клик при восьми кадрах на тик симуляции. */
    for(int i=0;i<512;i++)strike_game_loop_update(&g,1.f/512);
    for(int step=1;step<=3;step++){
        for(int i=0;i<256;i++){
            input.mouse_pressed[1]=i==0;
            strike_game_loop_update(&g,1.f/512);
        }
        assert(g.runtime.player.scoped==(step!=3));
        if(step==1)assert(fabsf(g.current_fov-22)<.03f);
        if(step==2)assert(fabsf(g.current_fov-11)<.03f);
        if(step==3)assert(g.current_fov==s.fov);
    }
    strike_game_loop_destroy(&g);
}

static void test_scope_cycle(strike_input_backend backend)
{
    strike_weapon_catalog list;
    strike_weapon_catalog_default(&list);
    sl_expand(&list);
    const int fps[]={30,60,64,120,144,240,360,400};
    int cases=0;
    for(size_t id=0;id<list.count;id++){
        const strike_weapon_def *def=&list.items[id];
        if(def->zoom_fov<=0)continue;
        for(int toggle=0;toggle<2;toggle++)for(size_t k=0;k<sizeof fps/sizeof *fps;k++){
            strike_settings s;
            strike_settings_default(&s);
            s.toggle_aim=toggle!=0;
            s.map=STRIKE_MAP_RANGE;
            fake_input input={0};
            backend.context=&input;
            strike_game_loop g;
            assert(strike_game_loop_init(&g,&s,&list,NULL,&backend,42,NULL,NULL));
            assert(strike_game_loop_start_match(&g));
            strike_game_loop_set_buy_open(&g,true);
            assert(strike_game_loop_try_buy(&g,(int)id));
            strike_game_loop_set_buy_open(&g,false);
            strike_player *p=&g.runtime.player;
            strike_weapon *w=strike_player_weapon(p);
            float dt=1.f/(float)fps[k];
            input.mouse_down[1]=input.mouse_pressed[1]=true;
            strike_game_loop_update(&g,dt);
            input.mouse_pressed[1]=false;
            input.mouse_down[1]=!toggle;
            for(int i=0;i<fps[k];i++)strike_game_loop_update(&g,dt);
            assert(p->scoped && fabsf(g.current_fov-def->zoom_fov)<.01f);
            if(toggle){
                /* Отдельные клики без удержания, включая полный выход. */
                for(int level=2;level<=5;level++){
                    input.mouse_pressed[1]=true;
                    strike_game_loop_update(&g,dt);
                    input.mouse_pressed[1]=false;
                    for(int i=0;i<fps[k];i++)strike_game_loop_update(&g,dt);
                    assert(p->scoped==(level%3!=0));
                    if(level%3==2)assert(g.current_fov<def->zoom_fov*.6f);
                    if(level%3==0)assert(g.current_fov==s.fov);
                    if(level%3==1)assert(fabsf(g.current_fov-def->zoom_fov)<.01f);
                }
            }
            float selected=g.current_fov;
            for(int cancel=0;cancel<2;cancel++){
                input.mouse_pressed[0]=input.mouse_down[0]=true;
                strike_game_loop_update(&g,dt);
                input.mouse_pressed[0]=input.mouse_down[0]=false;
                assert(w->mag==def->mag_size-1-cancel);
                assert(!p->scoped && g.current_fov==s.fov && g.zoom_t==0);
                if(!cancel)assert(fabsf(g.practice.shot_spread-def->base_spread)<.0001f);
                if(cancel){
                    input.mouse_down[1]=false;
                    input.mouse_pressed[1]=toggle!=0;
                    strike_weapon_equip(w);
                }
                int ticks=0;
                do {
                    assert(!p->scoped);
                    strike_game_loop_update(&g,dt);
                    input.mouse_pressed[1]=false;
                    assert(++ticks<fps[k]*3);
                } while(w->cooldown>0);
                assert(fabsf((float)ticks*dt-def->interval)<dt+.0001f);
                assert(p->scoped==!cancel);
                if(!cancel){
                    for(int i=0;i<fps[k];i++)strike_game_loop_update(&g,dt);
                    assert(fabsf(g.current_fov-selected)<.01f);
                }
            }
            w->mag=1;
            input.mouse_down[1]=input.mouse_pressed[1]=true;
            strike_game_loop_update(&g,dt);
            assert(p->scoped);
            input.mouse_pressed[1]=false;
            input.mouse_pressed[0]=true;
            strike_game_loop_update(&g,dt);
            input.mouse_pressed[0]=false;
            assert(!p->scoped && w->mag==0);
            for(int i=0;i<2*fps[k];i++)strike_game_loop_update(&g,dt);
            assert(!p->scoped && w->cooldown==0);
            input.pressed[s.keys[STRIKE_ACT_RELOAD]]=true;
            strike_game_loop_update(&g,dt);
            input.pressed[s.keys[STRIKE_ACT_RELOAD]]=false;
            assert(w->reloading);
            for(int i=0;w->reloading;i++){
                assert(!p->scoped && i<6*fps[k]);
                strike_game_loop_update(&g,dt);
            }
            assert(p->scoped && w->mag>0);
            strike_game_loop_destroy(&g);
            cases++;
        }
    }
    assert(cases>=18);
    printf("Оптика — %d проверок цикла затвора\n",cases);
}

static void test_range_cadence(strike_input_backend backend)
{
    strike_weapon_catalog list;
    strike_weapon_catalog_default(&list);
    sl_expand(&list);
    strike_settings s;
    strike_settings_default(&s);
    s.map=STRIKE_MAP_RANGE;
    fake_input input={0};
    backend.context=&input;
    const int fps[]={30,60,120,144,240,360};
    int cases=0;
    for(size_t id=0;id<list.count;id++){
        const strike_weapon_def *def=&list.items[id];
        if(!def->automatic || def->melee)continue;
        for(size_t k=0;k<sizeof fps/sizeof *fps;k++){
            strike_game_loop g;
            assert(strike_game_loop_init(&g,&s,&list,NULL,&backend,42,NULL,NULL));
            assert(strike_game_loop_start_match(&g));
            strike_game_loop_set_buy_open(&g,true);
            assert(strike_game_loop_try_buy(&g,(int)id));
            strike_game_loop_set_buy_open(&g,false);
            float dt=1.f/(float)fps[k];
            input.mouse_down[0]=false;
            for(int i=0;i<fps[k];i++)strike_game_loop_update(&g,dt);
            input.mouse_down[0]=true;
            int first=-1,last=-1;
            for(int i=0;i<fps[k]*4 && g.combat.shots_fired<20;i++){
                unsigned long before=g.combat.shots_fired;
                strike_game_loop_update(&g,dt);
                if(g.combat.shots_fired!=before){
                    if(!before)assert(fabsf(g.practice.shot_spread-def->base_spread)<.0001f);
                    if(first<0)first=i;
                    last=i;
                }
            }
            assert(first==0 && g.combat.shots_fired==20);
            assert(strike_player_weapon(&g.runtime.player)->mag==def->mag_size-20);
            assert(fabsf((float)(last-first)*dt-19*def->interval)<=dt+.00001f);
            ++cases;
            strike_game_loop_destroy(&g);
        }
    }
    assert(cases>=25);
    printf("Тир — %d проверок темпа автоматического огня\n",cases);
}

static void test_rebound_movement(strike_input_backend backend)
{
    const int fps[]={30,60,120,144,240,360};
    float reference=0;
    for(size_t k=0;k<sizeof fps/sizeof *fps;k++){
        strike_game_loop g;
        strike_settings s;
        strike_settings_default(&s);
        s.map=STRIKE_MAP_RANGE;
        s.keys[STRIKE_ACT_FORWARD]='I';
        s.keys[STRIKE_ACT_CROUCH]='C';
        fake_input f={0};
        backend.context=&f;
        assert(strike_game_loop_init(&g,&s,NULL,NULL,&backend,42,NULL,NULL));
        assert(strike_game_loop_start_match(&g));
        float dt=1.f/(float)fps[k];
        strike_player *p=&g.runtime.player;
        f.down['I']=true;
        for(int i=0;i<fps[k];i++)strike_game_loop_update(&g,dt);
        printf("Ввод I, %d FPS, %lu тиков, z=%.5f\n",fps[k],g.simulation_ticks,(double)p->pos.z);
        assert(g.simulation_ticks==64 && p->pos.z<22);
        if(k==0)reference=p->pos.z;
        assert(fabsf(reference-p->pos.z)<.001f);
        f.down['I']=false;
        f.down['C']=true;
        for(int i=0;i<fps[k];i++)strike_game_loop_update(&g,dt);
        assert(p->crouching);
        /* Между высотой корпуса в приседе 1,35 м и стоя 1,8 м. */
        mv_vec3 pos=p->pos;
        assert(strike_level_add_box_y(&g.runtime.level,pos.x-1,1.5f,pos.z-1,
            pos.x+1,2,pos.z+1,STRIKE_MAT_METAL,mv_vec3_make(1,1,1)));
        f.down['C']=false;
        for(int i=0;i<fps[k];i++)strike_game_loop_update(&g,dt);
        assert(p->crouching);
        f.down['I']=true;
        for(int i=0;i<2*fps[k];i++)strike_game_loop_update(&g,dt);
        assert(!p->crouching && p->pos.z<pos.z-1.35f);
        strike_game_loop_destroy(&g);
    }
}

static void test_stops(strike_input_backend b)
{
    const int fps[]={30,60,120,144,240,360};
    float reference[2]={0};
    for(size_t k=0;k<sizeof fps/sizeof *fps;k++){
        for(int counter=0;counter<2;counter++){
            fake_input f={0};
            b.context=&f;
            strike_settings s;
            strike_settings_default(&s);
            s.map=STRIKE_MAP_RANGE;
            strike_game_loop g;
            assert(strike_game_loop_init(&g,&s,NULL,NULL,&b,42,NULL,NULL));
            assert(strike_game_loop_start_match(&g));
            strike_player_give_weapon(&g.runtime.player,0);
            float dt=1.f/(float)fps[k];
            f.down['D']=true;
            for(int i=0;i<fps[k]-1;i++)strike_game_loop_update(&g,dt);
            f.mouse_down[0]=true;
            strike_game_loop_update(&g,dt);
            assert(g.practice.has_shot && g.practice.moving_shot);
            f.mouse_down[0]=false;
            f.down['D']=false;
            f.down['A']=counter!=0;
            for(int i=0;i<fps[k] && !g.practice.last_stop_ms;i++)strike_game_loop_update(&g,dt);
            assert(g.practice.last_stop_ms>0 && g.practice.last_counter==(counter!=0));
            assert(g.practice.last_counter_ms==(counter?g.practice.last_stop_ms:0));
            if(!k)reference[counter]=g.practice.last_stop_ms;
            assert(reference[counter]==g.practice.last_stop_ms);
            f.down['A']=false;
            for(int i=0;i<fps[k];i++)strike_game_loop_update(&g,dt);
            f.mouse_down[0]=true;
            strike_game_loop_update(&g,dt);
            assert(!g.practice.moving_shot && g.combat.shots_fired==2);
            assert(strike_game_loop_start_match(&g));
            assert(!g.practice.has_shot && !g.practice.last_stop_ms);
            strike_game_loop_destroy(&g);
        }
    }
    assert(reference[1]<reference[0]);
    printf("АК, 30–360 FPS, отпускание %.3f мс, контрстрейф %.3f мс\n",
           (double)reference[0],(double)reference[1]);
}

static void test_jump_and_tagging(strike_input_backend b)
{
    const int fps[]={30,60,120,144,240,360};
    float height=0;
    for(size_t i=0;i<sizeof fps/sizeof *fps;i++){
        fake_input f={0};
        b.context=&f;
        strike_settings s;
        strike_settings_default(&s);
        s.map=STRIKE_MAP_RANGE;
        strike_game_loop g;
        assert(strike_game_loop_init(&g,&s,NULL,NULL,&b,42,NULL,NULL));
        assert(strike_game_loop_start_match(&g));
        strike_player *p=&g.runtime.player;
        for(int j=0;j<fps[i];j++)strike_game_loop_update(&g,1.f/(float)fps[i]);
        for(int j=0;j<fps[i];j++){
            f.pressed[s.keys[STRIKE_ACT_JUMP]]=j==0;
            strike_game_loop_update(&g,1.f/(float)fps[i]);
        }
        if(!i)height=p->jump_height;
        assert(p->on_ground && height>1 && p->jump_height==height && !p->tracking_jump);
        f.down['D']=true;
        for(int j=0;j<48;j++)strike_game_loop_update(&g,1.f/64);
        float normal=strike_player_speed2d(p);
        assert(fabsf(normal-6)<.0001f);
        strike_match_runtime_apply_damage(&g.runtime,0,45,1,p->pos,1);
        strike_game_loop_update(&g,1.f/64);
        assert(fabsf(strike_player_speed2d(p)-normal*.6f)<.0001f && p->acceleration>0);
        for(int j=0;j<48;j++)strike_game_loop_update(&g,1.f/64);
        assert(!p->slow && fabsf(strike_player_speed2d(p)-normal)<.001f);
        strike_game_loop_destroy(&g);
    }
    printf("Высота прыжка при 30–360 FPS %.4f м, замедление и восстановление проверены\n",height);
}

int main(void)
{
    strike_game_loop game;
    strike_settings settings;
    strike_input_backend backend;
    fake_input fake;
    audio_log sounds;
    unsigned long before_ticks;
    memset(&backend, 0, sizeof(backend));
    memset(&fake, 0, sizeof(fake));
    memset(&sounds, 0, sizeof(sounds));
    backend.context = &fake;
    backend.key_down = key_down_cb;
    backend.key_pressed = key_pressed_cb;
    backend.mouse_down = mouse_down_cb;
    backend.mouse_pressed = mouse_pressed_cb;
    backend.mouse_delta = mouse_delta_cb;
    backend.set_cursor_captured = cursor_cb;
    strike_settings_default(&settings);
    settings.enemy_bots = 2;
    settings.ally_bots = 1;
    assert(strike_game_loop_init(&game, &settings, NULL, NULL, &backend, 0x9876, NULL, NULL));
    strike_game_loop_set_audio_callback(&game, audio_cb, &sounds);
    assert(strike_game_loop_start_match(&game));
    assert(game.state == STRIKE_GAME_LOOP_PLAYING && fake.captured);
    assert(sounds.clicks == 0u);
    before_ticks = game.simulation_ticks;
    fake.down['W'] = true;
    strike_game_loop_update(&game, 1.0f / 30.0f);
    assert(game.simulation_ticks > before_ticks);
    assert(game.runtime.player.pos.z < 0.0f || game.runtime.player.pos.x != 0.0f);

    fake.pressed[256] = true;
    strike_game_loop_update(&game, 1.0f / 60.0f);
    assert(game.state == STRIKE_GAME_LOOP_PAUSED && !fake.captured);
    assert(sounds.clicks == 1u);
    fake.pressed[256] = false;
    fake.pressed[256] = true;
    strike_game_loop_update(&game, 1.0f / 60.0f);
    assert(game.state == STRIKE_GAME_LOOP_PLAYING && fake.captured);
    assert(sounds.clicks == 2u);

    fake.pressed[256]=false;
    game.runtime.match.phase=STRIKE_MATCH_LIVE;
    game.runtime.match.round_time=100;
    strike_player_reset(&game.runtime.player,mv_vec3_make(0,0,26));
    assert(strike_level_add_box(&game.runtime.level,0,24,5,.1f,3,STRIKE_MAT_METAL,mv_vec3_make(1,1,1)));
    for(int i=0;i<60;i++) strike_game_loop_update(&game,1.f/60);
    assert(game.runtime.player.pos.z>24.4f && game.runtime.player.pos.z<24.6f);
    game.runtime.settings.map=STRIKE_MAP_RANGE;
    fake.down['W']=false;
    assert(strike_game_loop_start_match(&game));
    assert(game.runtime.enemy_count==5 && !game.runtime.player.frozen);
    strike_game_loop_set_buy_open(&game,true);
    assert(game.buy_open && !fake.captured && strike_game_loop_try_buy(&game,0));
    fake.pressed[256]=true;
    strike_game_loop_update(&game,1.f/60);
    assert(!game.buy_open && fake.captured && game.state==STRIKE_GAME_LOOP_PLAYING);
    fake.mouse_down[0]=true;
    fake.pressed[256]=false;
    for(int k=0;k<40;k++)strike_game_loop_update(&game,1.f/60);
    assert(game.combat.shots_fired==0);
    fake.mouse_down[0]=false;
    strike_game_loop_update(&game,1.f/60);
    fake.mouse_down[0]=true;
    strike_game_loop_update(&game,1.f/60);
    assert(game.combat.shots_fired==1);
    /* Закрываем магазин той же клавишей, не отпуская кнопку стрельбы. */
    strike_game_loop_set_buy_open(&game,true);
    assert(game.buy_open && !fake.captured);
    fake.mouse_down[0]=true;
    fake.pressed['B']=true;
    strike_game_loop_update(&game,1.f/120);
    fake.pressed['B']=false;
    assert(!game.buy_open && fake.captured);
    for(int k=0;k<60;k++)strike_game_loop_update(&game,1.f/120);
    assert(game.combat.shots_fired==1);
    fake.mouse_down[0]=false;
    strike_game_loop_update(&game,1.f/120);
    fake.mouse_down[0]=true;
    strike_game_loop_update(&game,1.f/120);
    assert(game.combat.shots_fired==2);
    fake.mouse_down[0]=false;
    fake.mouse_down[0]=false;
    fake.pressed[256]=false;
    assert(strike_enemy_take_damage(&game.runtime.enemies[0],200,game.runtime.player.pos));
    for(int i=0;i<120;i++) strike_game_loop_update(&game,1.f/60);
    assert(game.runtime.enemies[0].hp>0 && game.runtime.player.hp==100);
    strike_game_loop_destroy(&game);
    assert(!fake.captured);
    test_box_zoom(backend);
    test_scope_cycle(backend);
    test_range_cadence(backend);
    test_stops(backend);
    test_jump_and_tagging(backend);
    test_rebound_movement(backend);
    /* Сохранённая раскладка должна работать и при новом запуске. */
    memset(&fake,0,sizeof fake);
    settings.map=STRIKE_MAP_RANGE;
    settings.keys[STRIKE_ACT_BUY]='P';
    settings.keys[STRIKE_ACT_FIRE]='V';
    assert(strike_settings_save(&settings,"bindings.test"));
    assert(strike_settings_load(&settings,"bindings.test"));
    assert(remove("bindings.test")==0);
    assert(strike_game_loop_init(&game,&settings,NULL,NULL,&backend,42,NULL,NULL));
    assert(strike_game_loop_start_match(&game));
    fake.pressed['P']=true;
    strike_game_loop_update(&game,1.f/60);
    assert(game.buy_open && strike_game_loop_try_buy(&game,0));
    fake.down['V']=true;
    strike_game_loop_update(&game,1.f/60);
    fake.pressed['P']=false;
    assert(!game.buy_open && fake.captured);
    for(int k=0;k<60;k++)strike_game_loop_update(&game,1.f/60);
    assert(!game.combat.shots_fired);
    fake.down['V']=false;
    fake.mouse_down[0]=true;
    strike_game_loop_update(&game,1.f/60);
    assert(!game.combat.shots_fired);
    fake.down['V']=true;
    strike_game_loop_update(&game,1.f/60);
    assert(game.combat.shots_fired==1);
    strike_game_loop_destroy(&game);
    puts("game_loop_test: all checks passed");
    return 0;
}
