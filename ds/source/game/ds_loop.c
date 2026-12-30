// Main loop of the DS version, in place of main in game.c, and what the lower screen shows.
// What the report shows: a point and a number
#ifndef TEST_WATCH
#define TEST_WATCH &g_game.player.figure.position.x, g_game.player.action
#endif
#ifdef AUTOTEST
// Scripted input for unattended checks: {frame, keys held from then on}
static const struct { uint16_t frame, keys; } autotest_script[] = {AUTOTEST};
static uint16_t autotest_keys(uint32_t frame){
    uint16_t keys = 0;
    for(unsigned i = 0; i < sizeof autotest_script / sizeof *autotest_script; i++)
        if(frame >= autotest_script[i].frame) keys = autotest_script[i].keys;
    return keys;
}
#endif
#ifndef FIRST_STAGE
#define FIRST_STAGE STAGE_OBSERVATORY
#endif
#ifndef FIRST_MISSION
#define FIRST_MISSION 1
#endif

#ifdef BOSS_BOT
#include "boss_bot.c"
#endif

// The menu's plain blue: its picture also has a black band for the list, which stays in the pause menu
static void panel_background(void){
    for(int y = 0; y < 160; y++) dma3_copy32(g_soft_frame + y * 240, debug_menu_background, 240 / 4);
}

// Several lines of text, each starting at x
static void panel_lines(int x, int y, const char* text, const uint8_t colors[4]){
    char line[64];
    while(*text){
        int n = 0;
        while(*text && *text != '\n' && n < 63) line[n++] = *text++;
        while(*text && *text != '\n') text++;
        if(*text) text++;
        line[n] = 0;
        debug_text((uint16_t*)g_soft_frame, x, y, line, colors, 236);
        y += 12;
    }
}

#include "game/progress.c"
#include "ui/lower_menus.c"
#ifdef TEST_MENU
#include "ui/figure_page.c"
#endif

static const char* panel_controls(void){
    if(g_game.scene == SCENE_MISSION_SELECT) return "D-pad or stylus  Choose a star\nA or second tap  Start mission\nB  Back";
    return "Stylus  Star pointer: collects star bits,\n    hold it on a Pull Star to fly there\nStylus + L  Shoot star bits\n"
           "D-pad  Move      A  Jump, talk      B  Spin\nR  Crouch           L + D-pad  Camera\nSTART  Menu";
}

// Galaxy, mission and controls; redrawn only when one of them changes.
static void panel_update(const char* report){
    static int shown_stage = -2, shown_mission, shown_scene, shown_stars;
    static uint32_t shown_notice;
    static bool other;                  // the lower screen shows something else: draw a menu again from the start
    if(ds_screen_taken()){ shown_stage = -2; g_panel_changed = other = true; }
    if(game_scene(g_game.scene)->full_res){
        shown_stage = -2;
        if(g_panel_changed) screen_panel(g_soft_frame);
        g_panel_changed = false;
        other = true;
        return;
    }
    if(lower_scene_draw(other)){
        other = false;
        shown_stage = -2;
        return;
    }
    other = true;
    uint32_t news = g_game.tick < g_notice_until ? g_notice_serial : 0;
    int mission = game_current_scenario();
#ifdef STATS
#ifdef SOUND_TEST
    const char* heard = snd_test();
#endif
    if(!report) return;
#else
    if(shown_stage == g_game.stage_index && shown_mission == mission && shown_scene == g_game.scene &&
       shown_stars == g_game.stars_total && shown_notice == news) return;
#endif
    shown_stage = g_game.stage_index;
    shown_mission = mission;
    shown_scene = g_game.scene;
    shown_stars = g_game.stars_total;
    shown_notice = news;

    debug_menu_invalidate();      // it shares the picture
    static uint8_t white[4], blue[4];
    if(!white[3])
        for(int i = 1; i < 4; i++){
            white[i] = palette_nearest(i * 31 / 3, i * 31 / 3, i * 31 / 3);
            blue[i] = palette_nearest(i * 6, i * 10, i * 31 / 3);
        }
    panel_background();
    const char* name = debug_stage_names[shown_stage];
    debug_text((uint16_t*)g_soft_frame, 12, 7, name ? name : "", white, 236);
    const char* title = mission > 0 && mission <= 7 ? debug_mission_names[shown_stage][mission - 1] : NULL;
    if(title) debug_text((uint16_t*)g_soft_frame, 12, 21, title, blue, 236);
#ifdef STATS
#ifdef BOSS_BOT
#ifdef PROFILE
#define REPORT_LINES 9
#else
#define REPORT_LINES 4
#endif
    char first[420];                 // the first lines of the report, then what the bot saw
    int n = 0;
    for(int lines = 0; report[n] && n < 419 && (lines += report[n] == '\n') < REPORT_LINES; n++) first[n] = report[n];
    first[n] = 0;
#ifdef SAMPLE
    first[42] = 0;
#endif
    panel_lines(4, 34, first, white);
#ifdef SAMPLE
    static int turn;
    static const char* samples = "";
    const char* ds_sample_report(void);
    if(++turn % 16 == 0) samples = ds_sample_report();      // a new list every 8 seconds
    panel_lines(4, 46, samples, white);
#elif !defined PROFILE
    panel_lines(4, 88, g_bot.log, white);
#endif
#else
    panel_lines(4, 44, report, white);
#endif
#ifdef SOUND_TEST
    panel_lines(4, 100, heard, white);
#endif
#else
    panel_lines(12, 52, panel_controls(), blue);
    menu_colours();
    if(news) panel_lines(12, 128, g_notice, c_gold);
    else if(!save_ready()) panel_lines(12, 142, save_newer() ? "Not saved: the save file is from a later version"
                                                             : "No SD card access: progress is not saved", white);
#endif
    screen_panel(g_soft_frame);
}

#ifdef LOOK_AT
// Test aid: {object type, which one, distance, height, seconds to hold Mario there, how high to look (then he is out of the way)};
// the camera watches it from that far.
static void look_at(void){
    static const int want[] = {LOOK_AT};
    static int found = -2;
    int left = want[1];
    if(found == -2){
        found = -1;
        for(uint32_t i = 0; i < g_game.stage.header->object_count; i++){
            const StageObject* o = &g_game.stage.objects[i];
            if(o->type == want[0] && (!g_game.scenario || o->scenarios >> (g_game.scenario - 1) & 1) && !left--){ found = i; break; }
        }
        if(found < 0){
            int where = 0;
            for(uint32_t i = 0; i < g_game.stage.header->object_count; i++) if(g_game.stage.objects[i].type == want[0]) where |= g_game.stage.objects[i].scenarios;
            ds_die("object %d is only in missions %x", want[0], where);
        }
    }
    const StageObject* o = &g_game.stage.objects[found];
    v3 at = V3(o->position[0], o->position[1], o->position[2]), up = v3_from_i16(o->up), front = v3_from_i16(o->front);
    int lift = sizeof want / sizeof *want > 5 ? want[5] : 0;
    v3 eye = v3_add(at, v3_add(v3_scale14(front, want[2]), v3_scale14(up, want[3] + lift)));
    if(g_game.tick < (uint32_t)want[4] * 60) mario_reset(v3_add(at, v3_scale14(front, lift ? want[2] + 500 : want[2] / 2)), up, front);
    at = v3_add(at, v3_scale14(up, lift));
    Camera* c = &g_game.camera;
    c->position = eye;
    c->target = at;
    c->front = v3_direction14(v3_sub(at, eye), front);
    c->up = v3_tangent14(up, c->front, up);
    camera_update_angles(c);
}
#endif

#ifdef LOOK_MARIO
// Test aid: {distance, height, sideways}: a close look at Mario, from in front of him
static void look_at_mario(void){
    static const int want[] = {LOOK_MARIO};
    const Player* p = &g_game.player;
#ifdef LOOK_FIGURE
    v3 at = v3_add((LOOK_FIGURE).position, v3_scale14(p->up, 75)), side
#else
    v3 at = v3_add(p->figure.position, v3_scale14(p->up, 75)), side
#endif
        = v3_cross14(p->front, p->up);
    v3 eye = v3_add(at, v3_add(v3_scale14(p->front, want[0]), v3_add(v3_scale14(p->up, want[1]), v3_scale14(side, want[2]))));
    Camera* c = &g_game.camera;
    c->position = eye;
    c->target = at;
    c->front = v3_direction14(v3_sub(at, eye), p->front);
    c->up = v3_tangent14(p->up, c->front, p->up);
}
#endif

#ifdef LAP
// Test aid: {first stage, count}: levels in turn, in each of them Mario stands at 10 objects for 40 frames. Per level on the lower screen:
// number, late pictures of 400, average and longest time for one (1/10 ms), most polygons
int siprintf(char* text, const char* format, ...);
static const char* lap(uint32_t frame, uint32_t ticks, bool loaded){
    extern uint32_t g_stat_polys, g_stat_verts;
    static const int range[] = {LAP};
    static char text[600];
    static uint32_t begun, all, longest, late, polys;
    static int n = -1, length, at;
    if(n < 0 || frame - begun >= 420){
        if(n >= 0) length += siprintf(text + length, "%d: %lu %lu %lu %lu%s", range[0] + n, late, all / 400 / 3351, longest / 3351, polys, n & 1 ? "\n" : "   ");
        if(++n > range[1]) n = range[1] + 1;
        begun = frame; all = longest = late = polys = 0;
        if(n < range[1]){
            game_load_stage(range[0] + n, 0, 1);
            scenario_intro_end();
            g_game.scene = SCENE_PLAY;
            at = 0;
        }
        return text;
    }
    if(n >= range[1]) return NULL;
    g_game.player.health = 3;
    if((frame - begun) % 40 == 19){
        const StageObject* o = &g_game.stage.objects[at = (at + 7) % g_game.stage.header->object_count];
        mario_reset(V3(o->position[0], o->position[1], o->position[2]), v3_from_i16(o->up), v3_from_i16(o->front));
        camera_snap_behind(&g_game.camera, &g_game.player);
        camera_galaxy_snap();
    }
    if(!loaded && frame - begun >= 20){
        all += ticks;
        if(ticks > longest) longest = ticks;
        if(ticks > 16400 * 33.514f) late++;
        if(g_stat_polys > polys) polys = g_stat_polys;
    }
    return NULL;
}
#endif

// Tests go right into a level, unless they are about the title
#if (defined AUTOTEST || defined BOSS_BOT || defined TEST_OPEN || defined TEST_TICK || defined LOOK_AT || defined LOOK_MARIO || defined HOP || defined TOUR || defined LAP || \
     defined SWEEP) && !defined FROM_TITLE
#define NO_TITLE
#endif

// The title and the choice of a file have the whole machine to themselves: menu.c. Afterwards everything is as after a start.
static void play_from_title(bool again){
    int file = menu_run();
    screen_back();
    ds_step("3D hardware");
    gx_init();
    ds_step("detailed models");
    gx_models_load();
    ds_step("first level");
    if(again){
        hud_init();
        game_load_stage(STAGE_OBSERVATORY, 0, 0);
    } else game_init();
    g_game.scene = SCENE_PLAY;
    g_game.scene_timer = 0;
    g_game.stage_tick = 0;
    save_play(file);
    progress_open(file);
    progress_store();
}
static void back_to_title(void){
    if(g_save_index >= 0) progress_close();
    audio_stop_music();
    audio_stop_sub_music();
    audio_stop_effects();
    gx_stage_drop();
    gx_meshes_drop();
    level_free_all();          // a large level leaves no room for the title; the Observatory is loaded anew afterwards
    gx_local_model(g_local_figure = NULL);
    while(rom_cache_shrink()) {}
    play_from_title(true);
    g_frame_had_load = true;
}

int main(void){
    ds_init();
    ds_step("opening the game file");
    rom_init();
    ds_step("saved games");
    save_init();
#ifndef NO_TITLE
    play_from_title(false);
#else
    ds_step("3D hardware");
    gx_init();
    ds_step("detailed models");
    gx_models_load();
    ds_step("first level");
    game_init();
    ds_step("progress");
    progress_open(save_last());
    g_save_index = -1;
#ifdef AUTOTEST
    g_save_index = save_last();
#endif
#endif
    if(FIRST_STAGE != STAGE_OBSERVATORY) game_load_stage(FIRST_STAGE, 0, FIRST_MISSION);

#ifdef BOSS_BOT
    boss_bot_open();
#elif defined TEST_OPEN
    TEST_OPEN;
#endif

    fx dt = FXC(1.0f / 60.0f);
    uint32_t remainder = 0, frame = 0, last = ds_ticks();
    const char* report = NULL;
    for(;;){
        rom_frame();
        ds_step("game logic");
        uint32_t t0 = ds_ticks();
        KeyState keys = *(KeyState*)&g_keys;
#ifdef TEST_KEYS
        TEST_KEYS;                        // test aid: changes what the pad says
#endif
#ifdef SAMPLE
        void ds_sample(bool on);
#ifndef SAMPLE_DRAW                       // the profiler looks at the drawing instead of the game logic
        ds_sample(true);
#endif
#endif
        game_update_frame(dt, keys);
        if(g_game.scene == SCENE_TITLE) back_to_title();
        progress_tick();
#if defined SAMPLE && !defined SAMPLE_DRAW
        ds_sample(false);
#endif
#ifdef TEST_TICK
        TEST_TICK;                        // test aid: a statement run every frame
#endif
#ifdef LOOK_AT
        look_at();
#endif
#ifdef LOOK_MARIO
        look_at_mario();
#endif
#ifdef HOP
        if(frame % HOP == HOP - 1){       // test aid: every HOP frames Mario stands at another object of the level
            static uint32_t at;
            const StageObject* o = &g_game.stage.objects[at = (at + 7) % g_game.stage.header->object_count];
            mario_reset(V3(o->position[0], o->position[1], o->position[2]), v3_from_i16(o->up), v3_from_i16(o->front));
            camera_snap_behind(&g_game.camera, &g_game.player);
            camera_galaxy_snap();
        }
#endif
#ifdef TOUR
        {   // test aid: {first stage, count, mission, frames each}: levels in turn, long enough to look at
            static const int tour[] = {TOUR};
            int n = (int)(frame / tour[3]);
            if(frame % tour[3] == 30){
                game_load_stage(tour[0] + n % tour[1], 0, tour[2]);
                scenario_intro_end();
                g_game.scene = SCENE_PLAY;
                g_game.stars_total = tour[0] + n % tour[1];
            }
        }
#endif
#ifdef LAP
        static const char* lapped;
        static uint32_t lap_ticks;
        static bool lap_loaded;
        if(frame >= 120) lapped = lap(frame, lap_ticks, lap_loaded);
#endif
#ifdef SWEEP
        {   // test aid: {first, count}: every mission of every level in turn, a second each
            static const int range[] = {SWEEP};
            int n = (int)(frame / 60), k = range[0] + n % range[1];
            if(frame % 60 == 30){
                game_load_stage(1 + k / 6, 0, 1 + k % 6);
                scenario_intro_end();
                g_game.scene = SCENE_PLAY;
                g_game.stars_total = n;           // shown on screen: how many so far
            }
        }
#endif
        uint32_t t1 = ds_ticks();
        ds_step("drawing");
        g_display_full_res = game_scene(g_game.scene)->full_res;
#ifdef SAMPLE_DRAW
        ds_sample(true);
#endif
        game_draw_frame(g_soft_frame);
#ifdef SAMPLE_DRAW
        ds_sample(false);
#endif
        uint32_t t2 = ds_ticks();
        ds_step("lower screen");
        ds_started();
        panel_update(report);
#ifdef CARD_TEST
        void ds_card_started(void);
        ds_card_started();
#endif
        ds_step("waiting for the screen");
        ds_wait_vblank();
        ds_step("pictures and sound");
        screen_vblank();
        gx_vblank();
        hud_vblank();
        audio_vblank();

        uint16_t now = input_read_keys();
#ifdef AUTOTEST
        now = autotest_keys(frame);
#endif
#ifdef BOSS_BOT
        g_bot_ticks = g_frame_had_load ? 0 : t2 - t0;
        now = boss_bot(0);
#endif
        int touch_x = 0, touch_y = 0;
        bool touched = ds_touch(&touch_x, &touch_y);
#ifdef AUTOTOUCH
        // test aid: {frame, x, y}: the stylus from then on, x < 0 = lifted
        static const struct { uint16_t frame; int16_t x, y; } strokes[] = {AUTOTOUCH};
        for(unsigned i = 0; i < sizeof strokes / sizeof *strokes; i++)
            if(frame >= strokes[i].frame){ touch_x = strokes[i].x; touch_y = strokes[i].y; touched = touch_x >= 0; }
#endif
        now = stylus_update(now, touched, touch_x, touch_y, g_game.scene == SCENE_PLAY);
        input_finish_frame((KeyState*)&g_keys, now, dt);
        uint32_t t3 = ds_ticks(), elapsed = ((t3 - last) >> 11) + remainder;   // 1/16364 s
        last += (t3 - last) & ~2047u;
        remainder = elapsed & 63;
        dt = fx_min(elapsed >> 6, FXC(1.0f / 8.0f));
        ds_step("saving");
        progress_store_when_due();
        if(g_frame_had_load) rom_cache_grow(200 << 10);
        if(g_frame_had_load){
            dt = 5;
            remainder = 0;
        }
        else { gx_near(bowser_out_there()); gx_tune(t2 - t0); }
#ifdef SLOW
        void ds_stats_slow(uint32_t logic, uint32_t draw);
        if(!g_frame_had_load) ds_stats_slow(t1 - t0, t2 - t1);
#endif
        bool had_load = g_frame_had_load;
        (void)had_load;
        g_frame_had_load = false;
        report = ds_stats(t1 - t0, t2 - t1, t3 - t0, TEST_WATCH);
#ifdef LAP
        report = lapped;
        lapped = NULL;
        lap_ticks = t2 - t0;
        lap_loaded = had_load;
#endif
#ifdef SAMPLE
        const char* ds_sample_report(void);
        static const char* samples;
        if(report && frame % (32 * 14) < 32) samples = ds_sample_report();
        if(report && samples) report = samples;
#endif
        frame++;
    }
}
