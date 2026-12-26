// Main loop of the DS version, in place of main in game.c, and what the lower screen shows.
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

static const char* panel_controls(void){
    if(g_game.scene == SCENE_MISSION_SELECT) return "D-pad or stylus  Choose a star\nA or second tap  Start mission\nB  Back";
    if(g_game.scene == SCENE_GALAXY_SELECT || g_game.scene == SCENE_GALAXY_MAP)
        return "D-pad or stylus  Choose a galaxy\nA or second tap  Go there\nB  Back";
    if(g_game.scene == SCENE_TITLE) return "A or START  Continue";
    return "Stylus  Star pointer: collects star bits,\n    hold it on a Pull Star to fly there\nStylus + L  Shoot star bits\n"
           "D-pad  Move      A  Jump, talk      B  Spin\nR  Crouch           L + D-pad  Camera\nSTART  Menu";
}

// Galaxy, mission and controls; redrawn only when one of them changes.
static void panel_update(const char* report){
    static int shown_stage = -2, shown_mission, shown_scene, shown_stars;
    if(ds_screen_taken()){ shown_stage = -2; g_panel_changed = true; }
    if(game_scene(g_game.scene)->full_res){
        shown_stage = -2;
        static DebugMenuImageKey key;
        static bool open;
        DebugMenuImageKey now = g_debug_menu_image.key;
        if(g_panel_changed) screen_panel(g_soft_frame);
        g_panel_changed = false;
        return;
    }
    int mission = game_current_scenario();
#ifdef STATS
#ifdef SOUND_TEST
    const char* heard = snd_test();
#endif
    if(!report) return;
#else
    if(shown_stage == g_game.stage_index && shown_mission == mission && shown_scene == g_game.scene &&
       shown_stars == g_game.stars_total) return;
#endif
    shown_stage = g_game.stage_index;
    shown_mission = mission;
    shown_scene = g_game.scene;
    shown_stars = g_game.stars_total;

    debug_menu_invalidate();      // it shares the picture
    static uint8_t white[4], blue[4];
    if(!white[3])
        for(int i = 1; i < 4; i++){
            white[i] = palette_nearest(i * 31 / 3, i * 31 / 3, i * 31 / 3);
            blue[i] = palette_nearest(i * 6, i * 10, i * 31 / 3);
        }
    panel_background();
    const char* name = debug_stage_names[shown_stage];
    if(g_game.scene == SCENE_TITLE) name = "Super Mario Galaxy";
    debug_text((uint16_t*)g_soft_frame, 12, 7, name ? name : "", white, 236);
    const char* title = mission > 0 && mission <= 6 ? debug_mission_names[shown_stage][mission - 1] : NULL;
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
    if(shown_scene == SCENE_TITLE){
        char kept[48];
        const char* parts[2] = {"Stars  ", "     Lives  "};
        int values[2] = {g_game.stars_total, g_game.lives}, n = 0;
        for(int i = 0; i < 2; i++){
            for(const char* c = parts[i]; *c; c++) kept[n++] = *c;
            if(values[i] >= 100) kept[n++] = (char)('0' + values[i] / 100 % 10);
            if(values[i] >= 10) kept[n++] = (char)('0' + values[i] / 10 % 10);
            kept[n++] = (char)('0' + values[i] % 10);
        }
        kept[n] = 0;
        panel_lines(12, 70, kept, white);
    }
    if(!save_ready()) panel_lines(12, 142, "No SD card access: progress is not saved", white);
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
        if(found < 0) ds_die("object %d not found", want[0]);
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

static void progress_load(void){
    DsSave s;
    save_assume(&(DsSave){.lives = g_game.lives});    // nothing to write until something changes
    if(!save_load(&s)) return;
    for(int i = 0; i < 8; i++) g_game.stars_collected[i] = s.stars[i];
    g_game.stars_total = s.stars_total;
    g_game.lives = s.lives;
    g_game.star_bits = s.star_bits;
    g_game.coins = s.coins;
    hud_reset_counters(&g_game);
}

// Written when a star is new and at every level change
static void progress_store(void){
    static int stars = -1;
    if(stars == g_game.stars_total && !g_frame_had_load) return;
    stars = g_game.stars_total;
    DsSave s = {.stars_total = g_game.stars_total, .lives = g_game.lives, .star_bits = g_game.star_bits,
                .coins = g_game.coins};
    for(int i = 0; i < 8; i++) s.stars[i] = g_game.stars_collected[i];
    save_store(&s);
}

int main(void){
    ds_init();
    ds_step("opening the game file");
    rom_init();
    ds_step("3D hardware");
    gx_init();
    ds_step("detailed models");
    gx_models_load();
    ds_step("saved game");
    save_init();
    ds_step("first level");
    game_init();
    ds_step("progress");
    progress_load();
    if(FIRST_STAGE != STAGE_OBSERVATORY) game_load_stage(FIRST_STAGE, 0, FIRST_MISSION);

#ifdef BOSS_BOT
    boss_bot_open();
#elif defined TEST_OPEN
    TEST_OPEN;
#elif !defined AUTOTEST
    g_game.scene = SCENE_TITLE;
#endif

    fx dt = FXC(1.0f / 60.0f);
    uint32_t remainder = 0, frame = 0, last = ds_ticks();
    const char* report = NULL;
    for(;;){
        rom_frame();
        ds_step("game logic");
        uint32_t t0 = ds_ticks();
        KeyState keys = *(KeyState*)&g_keys;
#ifdef SAMPLE
        void ds_sample(bool on);
#ifndef SAMPLE_DRAW                       // the profiler looks at the drawing instead of the game logic
        ds_sample(true);
#endif
#endif
        game_update_frame(dt, keys);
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
        progress_store();
        if(g_frame_had_load) rom_cache_grow(200 << 10);
        if(g_frame_had_load){
            dt = 5;
            remainder = 0;
        }
        else gx_tune(t2 - t0);
#ifdef SLOW
        void ds_stats_slow(uint32_t logic, uint32_t draw);
        if(!g_frame_had_load) ds_stats_slow(t1 - t0, t2 - t1);
#endif
        g_frame_had_load = false;
        report = ds_stats(t1 - t0, t2 - t1, t3 - t0, &g_game.player.figure.position.x, g_game.player.action);
        frame++;
    }
}
