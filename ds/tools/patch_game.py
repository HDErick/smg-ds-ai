"""Small DS edits in the copied game sources: usage patch_game.py <copy of smg-gba/src>
Every edit must match exactly once, so a changed upstream file stops the build instead of being patched wrongly."""
import os, re, sys

ROOT = sys.argv[1]


def edit(path, *subs):
    p = os.path.join(ROOT, path); s = open(p, encoding="utf-8").read()
    for old, new in subs:
        if s.count(old) != 1: sys.exit("%s: found %d times: %r" % (path, s.count(old), old[:90]))
        s = s.replace(old, new)
    open(p, "w", encoding="utf-8", newline="\n").write(s)


# --- 240x160 layouts on a 256x192 screen ------------------------------------------------------------------------------
# Every sprite is moved by g_hud_dx/dy, chosen per picture: counters keep to their corner, the rest scales with its position.
CLIP = "if(g_oam_count >= 128 || x <= -64 || x >= 240 || y <= -64 || y >= 160) return;"
MOVED = "x += g_hud_dx;\n    y += g_hud_dy;\n    if(g_oam_count >= 128 || x <= -64 || x >= 256 || y <= -64 || y >= 192) return;"
edit("ui/hud.h",
     ("((volatile uint16_t*)0x06014000)", "((volatile uint16_t*)0x06404000)"),
     ("static HudState g_hud EWRAM_BSS;", """static HudState g_hud EWRAM_BSS;
static int g_hud_dx = 8, g_hud_dy = 16;
static void hud_place(int cx, int cy){
    g_hud_dx = cx / 15;
    g_hud_dy = cy / 5;
}
static void hud_place_corner(int cx, int cy){
    g_hud_dx = cx < 80 ? 0 : cx > 160 ? 16 : 8;
    g_hud_dy = cy < 53 ? 0 : cy > 100 ? 32 : 16;
}
static void hud_place_middle(void){
    g_hud_dx = 8;
    g_hud_dy = 16;
}"""))
edit("ui/hud.c",
     (CLIP, MOVED),
     ("    for(int i = 0; i < a->count; i++){\n        const HudPiece* p", """    if(a->dynamic || slot == SLOT_BANNER) hud_place(x + a->w / 2, y + a->h / 2);
    else hud_place_corner(x + a->w / 2, y + a->h / 2);
    for(int i = 0; i < a->count; i++){
        const HudPiece* p"""),
     ("base + p->tile, a->bank, p->obj);\n    }\n}", "base + p->tile, a->bank, p->obj);\n    }\n    hud_place_middle();\n}"))
edit("ui/hud_lifeup.c",
     ("    hud_piece(HUD_METER_X - 16 + dx,", "    g_hud_dx = 16;\n    g_hud_dy = 0;\n    hud_piece(HUD_METER_X - 16 + dx,"),
     ("HUD_LIFEUP_TILE, 8, 3);", "HUD_LIFEUP_TILE, 8, 3);\n    hud_place_middle();"))
edit("ui/hud_comet.c",
     ("if(g_oam_count >= 128 || x <= -2 * w || x >= 240 || y <= -2 * h || y >= 160) return;",
      "x += g_hud_dx;\n    y += g_hud_dy;\n    if(g_oam_count >= 128 || x <= -2 * w || x >= 256 || y <= -2 * h || y >= 192) return;"),
     ("    int cx = HUD_TIME_CX, cy = HUD_TIME_CY + dy;", "    int cx = HUD_TIME_CX, cy = HUD_TIME_CY + dy;\n    g_hud_dy = 32;"),
     ("place_x[i], HUD_TIME_GLYPH_DY, scale, COMET_MTX_TIME);", "place_x[i], HUD_TIME_GLYPH_DY, scale, COMET_MTX_TIME);\n    hud_place_middle();"))
edit("ui/talk.c",
     ("    for(int j = 0; j < by; j++)\n        for(int i = 0; i < bx; i++)\n            hud_piece(", """    // a balloon and its parts move as one, placed by the caller
    if(region == OVL_REGION_PROMPT || region >= OVL_REGION_POINTER) hud_place(x + im->w / 2, y + im->h / 2);
    for(int j = 0; j < by; j++)
        for(int i = 0; i < bx; i++)
            hud_piece("""),
     ("    int x = TALK_EVENT_X, y = TALK_EVENT_Y - dy;", "    int x = TALK_EVENT_X, y = TALK_EVENT_Y - dy;\n    hud_place_middle();"),
     ("    if(y < 0) y = 0;\n    ovl_upload(OVL_REGION_SHORT_BEAK", "    if(y < 0) y = 0;\n    hud_place(sx, sy);\n    ovl_upload(OVL_REGION_SHORT_BEAK"),
     ("    ovl_check_hud();\n    if(g_talk.state != TALK_NONE){", "    ovl_check_hud();\n    hud_place_middle();\n    if(g_talk.state != TALK_NONE){"))
edit("game/scenario_select.c",
     (CLIP, MOVED),
     ("    for(int i = 0; i < a->count; i++){\n        const SsPiece* p", "    hud_place(x + a->w / 2, y + a->h / 2);\n    for(int i = 0; i < a->count; i++){\n        const SsPiece* p"),
     ("base + p->tile, a->bank, p->obj, semi);\n    }\n}", "base + p->tile, a->bank, p->obj, semi);\n    }\n    hud_place_middle();\n}"),
     ("        for(int x = 0; x < 240; x += 32){", "        g_hud_dx = 0;\n        for(int x = 0; x < 256; x += 32){"),
     ("            for(int i = 0; i < u->count; i++){", "            g_hud_dy = 0;\n            for(int i = 0; i < u->count; i++){"),
     ("            for(int i = 0; i < d->count; i++){", "            g_hud_dy = 32;\n            for(int i = 0; i < d->count; i++){"),
     ("p->tile, d->bank, p->obj, true);\n            }\n        }\n", "p->tile, d->bank, p->obj, true);\n            }\n        }\n        hud_place_middle();\n"),
     # the background is a picture layer, scrolled by the hardware
     ("    int x = (SS_SKY_X0_16 - SS_SKY_DX_16 * t / 4000) >> 4, y = (SS_SKY_Y0_16 - SS_SKY_DY_16 * t / 4000) >> 4;\n    x &= ~1;",
      "    int x = SS_SKY_X0_16 - SS_SKY_DX_16 * t / 4000, y = SS_SKY_Y0_16 - SS_SKY_DY_16 * t / 4000;"),
     ("if(x > SS_SKY_W - 240) x = SS_SKY_W - 240;", "if(x > (SS_SKY_W - 240) * 16) x = (SS_SKY_W - 240) * 16;"),
     ("if(y > SS_SKY_H - FRAME_HEIGHT) y = SS_SKY_H - FRAME_HEIGHT;", "if(y > (SS_SKY_H - FRAME_HEIGHT) * 16) y = (SS_SKY_H - FRAME_HEIGHT) * 16;"),
     ("""    for(int row = 0; row < FRAME_HEIGHT; row++){
        const uint8_t* src = ss_sky + (y + row) * SS_SKY_W + x;
        uint16_t* dst = (uint16_t*)(framebuffer + row * FRAME_STRIDE);
        for(int i = 0; i < FRAME_WIDTH / 2; i++) dst[i] = (uint16_t)(src[4 * i] | src[4 * i + 2] << 8);
    }
""", "    screen_picture(ss_sky, SS_SKY_W, SS_SKY_H, x, y);\n"),
     ("    int saved = g_game.view_distance;", "    gx_view(&cam.position.x, &cam.front.x, &cam.up.x, 0, GX_LENS);\n    gx_water(0);\n    int saved = g_game.view_distance;"),
     ("        draw_figure(framebuffer, f, &view);\n    }\n", "        draw_figure(framebuffer, f, &view);\n    }\n    gx_frame_end();\n"))
edit("game/galaxy_map.c",
     (CLIP, MOVED),
     ("    for(int i = 0; i < a->count; i++){\n        const AdPiece* p", "    hud_place(x + a->w / 2, y + a->h / 2);\n    for(int i = 0; i < a->count; i++){\n        const AdPiece* p"),
     ("base + p->tile, a->bank, p->obj);\n    }\n}", "base + p->tile, a->bank, p->obj);\n    }\n    hud_place_middle();\n}"),
     ("""        int px = 0, py = 0;
        bool have = false;
        for(int k = 0; k <= 64; k++){
            int x, y;
            int32_t z;
            bool on = galaxy_map_project(galaxy_map_orbit_point(i, k * 1024, u, v), &x, &y, &z);
            x >>= 1;
            y >>= 1;
            if(on && have) galaxy_map_line(fb, px, py, x, y, g_galaxy_map.ring_colour);
            px = x;
            py = y;
            have = on;
        }
""", """        v3 last = galaxy_map_orbit_point(i, 0, u, v);
        for(int k = 1; k <= 64; k++){
            v3 next = galaxy_map_orbit_point(i, k * 1024, u, v);
            gx_line(&last.x, &next.x, game_palette[g_galaxy_map.ring_colour]);
            last = next;
        }
"""),
     ("    int saved_view = game->view_distance;", """    gx_view(&g_galaxy_map.eye.x, &front.x, &up.x, game->stage.point_shift,
            g_galaxy_map.fovy_x10 == 600 ? 1774 * 2 / 3 : g_galaxy_map.fovy_x10 == 450 ? GX_LENS : 3835 * 2 / 3);
    gx_water(0);
    int saved_view = game->view_distance;"""),
     ("    game->view_distance = saved_view;\n}", "    gx_frame_end();\n    game->view_distance = saved_view;\n}"))

# --- the DS picture is taller: 1.0 of height at distance 1.0 is 172 lines of the 160, not 193 -------------------------
edit("ui/hud.c",
     ("80 - v3_dot14(d, c->up) * 193 / z + HUD_FLY_DY", "80 - v3_dot14(d, c->up) * 172 / z + HUD_FLY_DY"),
     ("80 - v3_dot14(d, c->up) * 193 / z + HUD_AIR_DY", "80 - v3_dot14(d, c->up) * 172 / z + HUD_AIR_DY"))
edit("ui/hud_lifeup.c", ("80 - v3_dot14(d, c->up) * 193 / z", "80 - v3_dot14(d, c->up) * 172 / z"))
edit("ui/talk.c", ("80 - (int)(((int64_t)y * 193) / z)", "80 - (int)(((int64_t)y * 172) / z)"))
edit("game/galaxy_map.c", ("*sy = 80 - ((v3_dot14(d, u) * inv) >> 14);", "*sy = 80 - ((v3_dot14(d, u) * inv) >> 14) * 8 / 9;"))
edit("game/scenario_select.c", ("ty = 80 * 16 - s->trans.y * 16000 / 5178;", "ty = 80 * 16 - s->trans.y * 16000 / 5178 * 8 / 9;"))

# --- the stylus is the star pointer -----------------------------------------------------------------------------------
edit("ui/pointer.c",
     ("(p->action != MA_TALK || (g_gcapture_held >= 0 && g_mario_held));", "(p->action != MA_TALK || (g_gcapture_held >= 0 && g_mario_held) || pod_held());"),
     ("(sy * 16384 / 193)", "(sy * 16384 / 172)"),
     ("(80 << 4) - y * (193 << 4) / z", "(80 << 4) - y * (172 << 4) / z"),
     ("80 - v3_dot14(delta, c->up) * 193 / depth", "80 - v3_dot14(delta, c->up) * 172 / depth"),
     ("    uint16_t pull_pause;\n", "    uint16_t pull_pause;\n    bool touch, touch_spent;\n"),
     ("static bool pointer_held(void)", '''// With the stylus, sliding onto something grabs it too: nobody looks where it comes down
// (until it lets go of Mario; then it takes a new tap).
static bool pointer_grabs(void){ return g_ptr.active && (g_ptr.a_pressed || (g_ptr.touch && g_ptr.a_held && !g_ptr.touch_spent)); }
static bool pointer_by_stylus(void){ return g_ptr.touch; }
static void pointer_let_go(void){ g_ptr.touch_spent = true; }
static bool pointer_held(void)'''),
     ("    if(g_ptr.pull_pause) g_ptr.pull_pause--;", "    bool touch = can && g_stylus.down;\n    if(g_ptr.pull_pause) g_ptr.pull_pause--;"),
     # nothing is picked without the stylus: a Pull Star takes hold when it is touched (the test options can bring the old aids back)
     ("bool pull = can && !rail_flight &&", "bool pull = can && !touch && !rail_flight &&"),
     ("(capture || ((g_debug_options & DEBUG_PULL_ASSIST) &&\n                             (camera_pull_preview_allowed() || level_pull_preview())));",
      "(g_debug_options & DEBUG_PULL_ASSIST) && (capture || camera_pull_preview_allowed() || level_pull_preview());"),
     ("|| manual || pull);", "|| manual || pull || touch);"),
     ("    g_ptr.raw_held = keys->held;\n    g_ptr.raw_pressed |= keys->pressed;\n", '''    g_ptr.touch = touch;
    if(touch){
        // cannons: the stylus only aims, the buttons shoot
        bool aim = mario_launcher_aiming();
        g_ptr.x = fx_min(g_stylus.x, 239 << 4);
        g_ptr.y = fx_min(g_stylus.y, 159 << 4);
        g_ptr.raw_held = aim ? keys->held & (KEY_A | KEY_B) : KEY_A | (g_stylus.shoot ? KEY_B : 0);
        g_ptr.raw_pressed |= aim ? keys->pressed & (KEY_A | KEY_B)
                                 : (g_stylus.pressed ? KEY_A : 0) | (g_stylus.shoot_pressed ? KEY_B : 0);
        if(g_stylus.pressed) g_ptr.touch_spent = false;
        g_stylus.pressed = g_stylus.shoot_pressed = false;
        if(!aim) return;
    } else {
        g_ptr.raw_held = keys->held;
        g_ptr.raw_pressed |= keys->pressed;
    }
'''))
edit("ui/pointer.h", ("static bool pointer_held(void);", "static bool pointer_held(void);\nstatic bool pointer_grabs(void);\nstatic bool pointer_by_stylus(void);\nstatic void pointer_let_go(void);"))
edit("actors/objects/gcapture_target.c",
     ("static void gcapture_let_go(Actor* t, v3 velocity){\n", "static void gcapture_let_go(Actor* t, v3 velocity){\n    pointer_let_go();\n"),
     ("if(pointer_pressed() && p->action != MA_DEATH && pointed == a)", "if(pointer_grabs() && p->action != MA_DEATH && pointed == a)"),
     ("if(pointer_pressed() && a->value >= 2){", "if(pointer_grabs() && a->value >= 2){"))
edit("levels/astrodome/astrodome.c", ("if(pointed && pointer_pressed() &&", "if(pointed && pointer_grabs() &&"))
edit("game/game.c", ("DEBUG_MAGNET | DEBUG_PULL_ASSIST | DEBUG_FLIGHT_POINTER | DEBUG_MUSIC", "DEBUG_MUSIC"))
edit("actors/npcs/tico_fat.c", ("if(!pointer_active() || talk_active()) return;", "if(!pointer_active() || pointer_by_stylus() || talk_active()) return;"))   # what is touched stays where it is
# as in the original, the cameras made for Pull Stars count while one holds Mario
edit("world/camera_galaxy.c", ("if(p->action == MA_TALK && pointer_pull_camera_targets(&selected, &held)) return 3;",
                               "if(p->action == MA_TALK && ((g_mario_held && gcapture_held_actor()) || pointer_pull_camera_targets(&selected, &held))) return 3;"))
p = os.path.join(ROOT, "ui/talk.c"); s = open(p, encoding="utf-8").read()     # talking stays possible with the stylus down
if s.count("pointer_active()") != 5: sys.exit("ui/talk.c: pointer_active() used %d times" % s.count("pointer_active()"))
open(p, "w", encoding="utf-8", newline="\n").write(s.replace("pointer_active()", "(pointer_active() && !pointer_by_stylus())"))

# In the menus the first tap points and a tap on what is already pointed at chooses it.
edit("game/galaxy_map.c",
     ("static void galaxy_map_point_move(const KeyState* keys){\n", '''static bool galaxy_map_tap(void){
    if(!g_stylus.down) return false;
    int best = lower_dome_tap(1);         // the lower screen lists the same galaxies in the same order
    if(best >= AD_MINI_COUNT) best = -1;
    bool tap = g_stylus.pressed;
    g_stylus.pressed = false;
    if(best < 0) return false;
    if(best == g_galaxy_map.pointed) return tap;
    g_galaxy_map.pointed = (int8_t)best;
    audio_play_effect(SFX_MENU_MOVE, 1);
    return false;
}

static void galaxy_map_point_move(const KeyState* keys){
'''),
     ("        galaxy_map_point_move(keys);\n", "        galaxy_map_point_move(keys);\n        bool tapped = galaxy_map_tap();\n"),
     ("} else if((keys->pressed & (KEY_A | KEY_START)) && g_galaxy_map.pointed >= 0 &&", "} else if((tapped || (keys->pressed & (KEY_A | KEY_START))) && g_galaxy_map.pointed >= 0 &&"),
     ("static void galaxy_map_handle_axes(", "static bool galaxy_map_project(v3 p, int* sx, int* sy, int32_t* depth);\nstatic bool galaxy_map_tap(void);\nstatic void galaxy_map_handle_axes("))
edit("game/scenario_select.c",
     ("static void scenario_select_tick(const KeyState* keys){\n", '''static bool scenario_select_tap(void){
    ScenarioSelect* ss = &g_ss;
    if(!g_stylus.down) return false;
    int best = -1, nearest = 40 * 40;
    for(int i = 0; i < ss->count; i++){
        const ScenarioSelectStar* s = &ss->stars[i];
        int dx = 120 + s->trans.x * 1000 / 5178 - (g_stylus.x >> 4), dy = 80 - s->trans.y * 889 / 5178 - (g_stylus.y >> 4);
        int d = dx * dx + dy * dy;
        if(d < nearest){ nearest = d; best = i; }
    }
    bool tap = g_stylus.pressed;
    g_stylus.pressed = false;
    if(best < 0) return false;
    if(best == ss->pointed) return tap;
    ss->pointed = best;
    audio_play_effect(SFX_MENU_MOVE, 1);
    return false;
}

static void scenario_select_tick(const KeyState* keys){
'''),
     ("        if(ss_point_moves(keys)) audio_play_effect(SFX_MENU_MOVE, 1);\n", "        if(ss_point_moves(keys)) audio_play_effect(SFX_MENU_MOVE, 1);\n        bool tapped = scenario_select_tap();\n"),
     ("} else if(keys->pressed & (KEY_A | KEY_START) && ss->pointed >= 0){", "} else if((tapped || (keys->pressed & (KEY_A | KEY_START))) && ss->pointed >= 0){"))

# --- progress, save files and the menus of the lower screen: game/progress.c, ui/lower_menus.c, game/galaxy_select.c -----
# -DTEST_MENU keeps everything open, with the GBA version's test menu and its SELECT key.
p = os.path.join(ROOT, "game/game.h"); s = open(p, encoding="utf-8").read()
open(p, "w", encoding="utf-8", newline="\n").write(s + '\n#include "game/progress.h"\n')
edit("game/game.c",
     ("""    game->scene_timer++;
    if(keys->pressed & (KEY_START | KEY_A)){
        game->scene = SCENE_PLAY;
        audio_play_effect(SFX_MENU_SELECT, 4);
    }
""", "    game->scene_timer++;\n"),
     ("        if(!game_over) game->lives--;\n", "        progress_missed();\n        if(!game_over) game->lives--;\n"),
     ("            game->scene = SCENE_TITLE;\n            game_load_stage(STAGE_OBSERVATORY, 0, 0);\n", "            game->scene = SCENE_TITLE;                      // ds_loop.c takes it from there\n"),
     ("static const GameScene pause_scene = {\n    .tick = debug_menu_tick,\n    .draw = debug_menu_draw,\n    .release = debug_menu_invalidate,\n", """static const GameScene pause_scene = {
#ifdef TEST_MENU
    .tick = debug_menu_tick,
    .draw = debug_menu_draw,
#else
    .tick = lower_pause_tick,
    .draw = lower_pause_draw,
#endif
    .release = debug_menu_invalidate,
"""),
     ("        debug_menu_open();\n", "        debug_menu_open();\n        lower_pause_open();\n"),
     ("        if(keys.held & KEY_L){\n            game->view_distance", "#ifndef TEST_MENU\n        if(keys.held & KEY_R)\n#endif\n        if(keys.held & KEY_L){\n            game->view_distance"),
     ("        game->stars_total++;\n    }\n", "        game->stars_total++;\n    }\n    progress_star_taken();\n"))
edit("actors/objects/dome.c",
     ("    if(a->state == 0 && p->action", """    if(a->state == 0 && !progress_dome_open(a->args[1]) && actor_touches_mario(a, 0)){
        progress_dome_locked(a->args[1]);
        return;
    }
    if(a->state == 0 && p->action"""),
     ("galaxy_select_open();", "galaxy_select_open(a->args[1]);"))
edit("game/scenario_select.c",
     ("    dev = true;\n", "#ifdef TEST_MENU\n    dev = true;\n#endif\n"),
     ("if(!fresh && !dev){", "if(!dev){"),
     ("(!ss_mission_collected(galaxy, m) || dev_mode == 2)){", "m == progress_comet(galaxy)){"),
     ("        if((keys->held & (KEY_L | KEY_R)) == (KEY_L | KEY_R) && (keys->pressed & (KEY_L | KEY_R))){", """#ifdef TEST_MENU
        if((keys->held & (KEY_L | KEY_R)) == (KEY_L | KEY_R) && (keys->pressed & (KEY_L | KEY_R)))
#else
        if(false)
#endif
        {"""))
edit("game/galaxy_map.c",                # closed galaxies look unknown
     ("static bool galaxy_map_selectable(int i){ return ad_minis[i].galaxy >= 0; }", "static bool galaxy_map_selectable(int i){ return progress_galaxy_open(ad_minis[i].galaxy); }"),
     ("    const AdMini* mg = &ad_minis[g];\n", "    AdMini shown = ad_minis[g];\n    if(!galaxy_map_selectable(g)) shown.galaxy = -1;\n    const AdMini* mg = &shown;\n"),
     ("galaxy_map_draw_figure(fb, ad_minis[i].figure, pos[i]", "galaxy_map_draw_figure(fb, ad_minis[i].galaxy >= 0 && !galaxy_map_selectable(i) ? figure_minihatenagalaxy : ad_minis[i].figure, pos[i]"))

# --- objects are drawn as far as the game loads them -------------------------------------------------------------------
edit("game/state.c",
     ("{FXC(0.75f), true, 28000, 38, true, 16, 5000, FXC(80.0f), 8, 1600}", "{FXC(0.75f), true, 28000, 38, true, 16, 5200, FXC(82.0f), 8, 1600}"),
     ("{FXC(0.5f), true, 14000, 19, true, 10, 3200, FXC(50.0f), 6, 640}", "{FXC(0.5f), true, 14000, 19, true, 16, 5200, FXC(82.0f), 8, 1400}"))

# Star bits fly out in a wide ring and fall, as in the original, however many there are; the GBA version pins more than four in the air.
edit("game/game.c", ("                      DEBUG_FALLING_DROPS;", "                      DEBUG_FALLING_DROPS | DEBUG_LARGE_FALLING_DROPS;"))
edit("actors/actor_common.c",
     ("up, FXC(1.2566f) * k);\n        Actor* it", "up, type == OBJ_STARBIT ? FX_TAU * k / count + (fx)((uint32_t)(g_game.tick * 37 + at.x * 7 + at.y * 13 + at.z * 29) % (uint32_t)FX_TAU) : FXC(1.2566f) * k);\n        Actor* it"),
     ("it->health = (int16_t)V16(spread);", "it->health = (int16_t)V16(type == OBJ_STARBIT && count > 4 ? fx_max(spread, 16) : spread);"))
edit("actors/objects/hipdrop_rock.c", ("static void collectibles_pop_column(Actor* a, int kind, int count){\n", """static void collectibles_pop_column(Actor* a, int kind, int count){
    if(kind == OBJ_STARBIT){ collectibles_pop(kind, v3_add(a->position, v3_scale14(a->up, FX(80))), a->up, count); return; }
"""))
edit("actors/enemies/packun_petit.c", ("""        for(int k = 0; k < 3; k++){
            Actor* bit = actor_spawn(OBJ_STARBIT, v3_add(actor_centre(a), v3_scale14(a->up, FX(40 * k))),
                                     a->up, a->front);
            if(bit){
                bit->flags |= 2;
                bit->figure.model = (const FigureHeader*)starbit_figures[(actor_index(a) + k) % 6];
            }
        }
""", "        collectibles_pop(OBJ_STARBIT, actor_centre(a), a->up, 3);\n"))
edit("actors/enemies/stinkbug_small.c", ("""            for(int k = 0; k < 3; k++){
                Actor* bit = actor_spawn(OBJ_STARBIT, v3_add(actor_centre(a), v3_scale14(a->up, FX(40 * k))),
                                         a->up, a->front);
                if(bit){
                    bit->flags |= 2;
                    bit->figure.model = (const FigureHeader*)starbit_figures[(actor_index(a) + k) % 6];
                }
            }
""", "            collectibles_pop(OBJ_STARBIT, actor_centre(a), a->up, 3);\n"))
edit("actors/collectibles/drop.c", ("        if(range)\n            a->velocity", """        if(bit && range){                       // even angles, 0.6 to 1.4 times as fast outwards, 0.85 to 1.15 upwards
            int32_t out = range + collectible_random_velocity(&seed, range * 2 / 5);
            if(range > V16(30)) out = out * 2 / 3;      // the bosses', or they fly right around a small planet
            a->velocity = v3_add(v3_scale14(a->up, speed + collectible_random_velocity(&seed, speed * 3 / 20)), v3_scale14(a->front, out));
        } else if(range)
            a->velocity"""),
     ("        a->state = DROP_MOVE;\n", "        a->state = DROP_MOVE;\n        if(bit) a->health = 0;                  // from here on: whether it has landed\n"),
     ("    collectible_collide(a, motion, bit ? 40 : 55, bit ? 0 : 70);\n}", """    if(bit){                                    // one that bounces on the spot meets the ground only towards the end of each fall
        if(a->value == DROP_GROUND) a->health = 1;
        if(a->health && v3_dot14(v, a->up) > (water ? -V16(6) : -V16(12))){
            a->position = v3_add(a->position, motion); a->value = 0; a->target = V3(0, 0, 0);
            return;
        }
    }
    collectible_collide(a, motion, bit ? 40 : 55, bit ? 0 : 70);
}"""))

# Luigi hides in the sixth mission of the galaxies of the GBA version, but in the seventh of Battlerock
edit("actors/npcs/luigi.c", ("    int s = g_game.stage_index;\n    return (g_game.scenario == 6 ||", "    int s = g_game.stage_index, own = s == STAGE_BATTLEROCK ? 7 : s == STAGE_GHOSTLY ? 1 : 6;\n    return (g_game.scenario == own ||"),
     ("!game_star_collected(s, 6);", "!game_star_collected(s, own);"))
edit("ui/hud.c", ("        hud_art(HUD_ART_MARIO, x,", "        hud_head();\n        hud_art(HUD_ART_MARIO, x,"), ("static void hud_init(void){", """#include "luigi_head_gen.h"
static void hud_head(void){                                  // who is next to the lives
    const HudArt* a = &hud_arts[HUD_ART_MARIO];
    int first = a->bank * 16;
    if((OBJ_PALETTE[first] == luigi_head_colours[0]) == g_luigi) return;
    hud_copy_tiles((int)(a->data / 32), g_luigi ? (const uint8_t*)luigi_head_tiles : hud_tiles + a->data, a->tiles);
    for(int i = 0; i < 16; i++) OBJ_PALETTE[first + i] = g_luigi ? luigi_head_colours[i] : ((const uint16_t*)hud_palette)[first + i];
}

static void hud_init(void){"""))

edit("game/state.h", ("    SCENE_GALAXY_MAP,\n", "    SCENE_GALAXY_MAP,\n#ifdef TEST_MENU\n    SCENE_COMPARE,\n#endif\n"))
edit("game/game_scene.c", ("static const GameScene* const game_scene_table[] = {\n", """#ifdef TEST_MENU
static const GameScene compare_scene;                         // ui/figure_page.c
#endif
static const GameScene* const game_scene_table[] = {
#ifdef TEST_MENU
    [SCENE_COMPARE] = &compare_scene,
#endif
"""))
edit("ui/debug_menu.c",
     ('"Return to Observatory"};', '"Return to Observatory",\n#ifdef TEST_MENU\n                                         "Play as Mario or Luigi",\n                                         "Compare models",\n#endif\n};'),
     ("    case 8: debug_start_level(STAGE_OBSERVATORY, 0); break;\n", """    case 8: debug_start_level(STAGE_OBSERVATORY, 0); break;
#ifdef TEST_MENU
    case 9:
        g_luigi = !g_luigi;
        debug_reload_level(g_game.stage_index, game_current_scenario());
        break;
    case 10: compare_open(); break;
#endif
"""),
     ("static void debug_menu_choose(int direction){", "#ifdef TEST_MENU\nstatic void compare_open(void);\n#endif\nstatic void debug_menu_choose(int direction){"))

# --- films: before the last galaxy, and after its star -----------------------------------------------------------------
edit("game/game.c", ("    g_frame_had_load = true;\n    audio_clear_effect_queue();", "    films_before(index);\n    gx_player(g_luigi);\n    g_frame_had_load = true;\n    audio_clear_effect_queue();"))
edit("game/star_get.c",
     ("        game_load_stage(STAGE_OBSERVATORY, 1, 0);", "        if(game->stage_index != STAGE_GALAXYREACTOR || !films_ending()) game_load_stage(STAGE_OBSERVATORY, 1, 0);"))

# --- black bars and the round wipe are hardware windows ---------------------------------------------------------------
edit("game/star_get.c",
     ("    if(g_wipe.mode == WIPE_OFF) return;\n    int cx, cy;", "    if(g_wipe.mode == WIPE_OFF){\n        if(!scenario_intro_active()) screen_window(NULL, false);\n        return;\n    }\n    int cx, cy;"),
     ("    g_wipe.front ^= 1;", "    screen_window(lines, false);\n    g_wipe.front ^= 1;"))
edit("cutscenes/scenario_intro.c",
     ("""    for(int y = 0; y < rows; y++){
        uint32_t* top = (uint32_t*)(framebuffer + y * FRAME_STRIDE);
        uint32_t* bot = (uint32_t*)(framebuffer + (FRAME_HEIGHT - 1 - y) * FRAME_STRIDE);
        for(int x = 0; x < FRAME_WIDTH / 4; x++) top[x] = bot[x] = 0;
    }
""", """    static uint16_t lines[160];
    for(int y = 0; y < 160; y++) lines[y] = y < rows * 2 || y >= 160 - rows * 2 ? 0 : 240;
    screen_window(rows ? lines : NULL, true);
"""))

# --- the pause menu goes to the lower screen, redrawn when something in it changes -----------------------------------
edit("ui/debug_menu.c",
     ("static void debug_menu_invalidate(void){", "static bool g_panel_changed;\nstatic void debug_menu_invalidate(void){"),
     ("    uint8_t page = framebuffer == (uint16_t*)0x06000000u ? 1 : framebuffer == (uint16_t*)0x0600a000u ? 2 : 0;", "    uint8_t page = 1;"),
     ("    if(move){\n        m->selected", """    if((keys->pressed & (KEY_LEFT | KEY_RIGHT)) && m->page != DEBUG_PAGE_OPTIONS){         // the list of levels is long
        m->selected = fx_clamp(m->selected + (keys->pressed & KEY_LEFT ? -8 : 8), 0, count - 1);
        audio_play_effect(SFX_MENU_MOVE, 1);
    }
    if(move){
        m->selected"""),
     ("debug_menu_background + y * 240, 240 / 4", "debug_menu_background, 240 / 4"),               # plain, like the other panels
     ("    g_debug_menu_image.pages |= page;", "    g_debug_menu_image.pages |= page;\n    g_panel_changed = true;"))

# --- special effects ----------------------------------------------------------------------------------------------------
edit("actors/objects/candlestand.c",
     ("""    int dx = half_x * VIEW_CLIP_X / 256, dy = half_y * VIEW_CLIP_Y / 256;
    v2 lo = project_to_screen(V3(point.x - dx, point.y - dy, point.z));
    v2 hi = project_to_screen(V3(point.x + dx, point.y + dy, point.z));
    int x0 = lo.x >> 8, y0 = lo.y >> 8, x1 = (hi.x + 255) >> 8, y1 = (hi.y + 255) >> 8;
    candle_effect_blit(fb, &ffcx_textures[frame->texture], frame, x0, y0, x1, y1, layer->additive,
                       ffcx_rgb5_index, ffcx_palette);
""", """    const FFCXTexture* tex = &ffcx_textures[frame->texture];
    DsFlame flame = {tex->rgba, tex->width, tex->height,
                     {frame->prm[0], frame->prm[1], frame->prm[2]},
                     {frame->env[0], frame->env[1], frame->env[2]}, frame->alpha, layer->additive};
    gx_flame(&flame, &world.x, half_x, half_y);
"""))
edit("actors/objects/marble_planet.c",
     ("    const Stage* st = &g_game.stage;\n    unsigned slot = TEXCACHE_SLOTS - 1;", "    gx_stage_hide_glass(&centre.x, 1700);\n    return;\n    const Stage* st = &g_game.stage;\n    unsigned slot = TEXCACHE_SLOTS - 1;"))
edit("levels/buoybase/buoybase.c",      # the depth buffer cuts the floater at the water line
     ("if(!g_oceanbowl_split || !buoy_figure_both_sides(figure)) return false;", "return false;"))

# --- time: objects are read from the card window, so nothing may walk over all of them in every frame ---------------------
edit("actors/objects/switch_objects.c",
     ("""static void group_switch_objects_tick(void){
    const Stage* stage = &g_game.stage;
    for(uint32_t i = 0; i < stage->header->object_count; i++){
        const StageObject* o = &stage->objects[i];
""", """static struct {
    const StageObject* objects;
    int count;
    uint16_t index[64];
} g_group_switches;
static void group_switch_objects_tick(void){
    const Stage* stage = &g_game.stage;
    if(g_group_switches.objects != stage->objects){
        g_group_switches.objects = stage->objects;
        g_group_switches.count = 0;
        for(uint32_t i = 0; i < stage->header->object_count; i++){
            if(stage->objects[i].type != OBJ_GROUPSWITCHWATCHER) continue;
            if(g_group_switches.count == 64) ds_die("Too many switch groups in this stage");
            g_group_switches.index[g_group_switches.count++] = (uint16_t)i;
        }
    }
    for(int k = 0; k < g_group_switches.count; k++){
        uint32_t i = g_group_switches.index[k];
        const StageObject* o = &stage->objects[i];
"""))
edit("actors/platforms/volcano_parts.c",
     ("""    for(unsigned i = 0; i < FFM2_DEMO_COUNT; i++)
        if(switch_on(ffm2_demos[i].trigger))
            for(unsigned j""", """    static uint32_t generation, running;
    _Static_assert(FFM2_DEMO_COUNT <= 32, "one bit per demo");
    if(generation != switch_generation()){
        generation = switch_generation();
        running = 0;
        for(unsigned i = 0; i < FFM2_DEMO_COUNT; i++)
            if(switch_on(ffm2_demos[i].trigger)) running |= 1u << i;
    }
    if(!running) return false;
    for(unsigned i = 0; i < FFM2_DEMO_COUNT; i++)
        if(running >> i & 1)
            for(unsigned j"""))
edit("actors/bosses/iceking.c",         # the floor is near: a short ray first, the long one only when that finds nothing
     ("static void iceking_gravity(Actor* a){", """static bool iceking_floor_ray(v3 from, v3 up, RayHit* h){
    return collision_ray(from, v3_sub(from, v3_scale14(up, 350)), h, 0) ||
           collision_ray(from, v3_sub(from, v3_scale14(up, 1500)), h, 0);
}
static void iceking_gravity(Actor* a){"""),
     ("if(collision_ray(a->position, v3_sub(a->position, v3_scale14(g_iceking.gravity_up, 1500)), &h, 0))",
      "if(iceking_floor_ray(a->position, g_iceking.gravity_up, &h))"))
edit("actors/bosses/icechild.c",
     ("""    RayHit h;
    if(!collision_ray(a->position, v3_sub(a->position, v3_scale14(a->up, 1500)), &h, 0)) return -1;
    return v3_dot14(v3_sub(a->position, h.point), a->up);
""", """    static struct { const Actor* a; uint32_t tick; v3 at; int height; } last;     // asked twice at the same place while it dashes
    if(last.a == a && last.tick == g_game.tick && last.at.x == a->position.x && last.at.y == a->position.y &&
       last.at.z == a->position.z)
        return last.height;
    RayHit h;
    last.a = a;
    last.tick = g_game.tick;
    last.at = a->position;
    last.height = iceking_floor_ray(a->position, a->up, &h) ? v3_dot14(v3_sub(a->position, h.point), a->up) : -1;
    return last.height;
"""))
edit("world/camera_galaxy.c",       # the camera of Bowser's planet looks at him, too
     ("    case CAM_WONDER_PLANET:\n    case CAM_MEDIAN_PLANET: {", "    case CAM_MEDIAN_PLANET:\n        if(bowser_camera(cp, t)) break;\n        // fall through\n    case CAM_WONDER_PLANET: {"),
     ("    switch(cp->type){\n    case CAM_SPIRAL:", "    if(bowserjr_camera() || megaleg_camera() || tomb_camera()) return;\n    switch(cp->type){\n    case CAM_SPIRAL:"),
     # no area of the level reaches Tarantox's planet: any of its cameras will do, tomb_camera() says where it is
     ("    int old_chunk = c->chunk;\n", "    if(tomb_camera_on()){ chunk = 0; source = CAMSRC_AREA; }\n    int old_chunk = c->chunk;\n"),
     ("    bool framed = cutscene_blocks(BLOCK_CAMERA_FRAMING);", "    bool framed = cutscene_blocks(BLOCK_CAMERA_FRAMING) || bowserjr_camera_on() || megaleg_camera_on() || tomb_camera_on();"))
edit("world/camera_galaxy.c",       # up to 40 long rays in one frame whenever Mario was hidden: now three a frame
     ("""    v3 eye = cam->position, up = cam->up;
    int best = 100;
    bool search =
""", """    static struct { uint32_t tick; int probe, point; uint8_t hidden[5]; } look;
    bool all = g_arena_cam_dir < 0 || g_game.tick - look.tick > 30;       // at the start
    if(all) look.probe = look.point = 0;
    int rays = all ? 5 * count : 3;
    look.tick = g_game.tick;
    while(rays > 0){
        int k = look.probe;
        if(!look.point) look.hidden[k] = 0;
        v3 candidate_up = v3_tangent14(k ? gravity_up : cam->up, dirs[k], cam->up);
        v3 candidate = v3_add(watch, v3_scale14(dirs[k], gcam_pull_fit(dirs[k], candidate_up, watch, points, count)));
        for(; look.point < count && rays; look.point++, rays--)
            if(gcam_arena_occluded(points[look.point], candidate)) look.hidden[k] += look.point < 2 ? 4 : look.point < 4 ? 2 : 1;
        if(look.point < count) break;
        look.point = 0;
        look.probe = (k + 1) % 5;
        if(look.probe) continue;
        int first = 0;
        for(int i = 1; i < 5; i++) if(look.hidden[i] < look.hidden[first]) first = i;
        g_arena_cam_dir = (int8_t)first;
    }
    if(g_arena_cam_dir < 0) g_arena_cam_dir = 0;
    v3 up = v3_tangent14(g_arena_cam_dir ? gravity_up : cam->up, dirs[g_arena_cam_dir], cam->up);
    v3 eye = v3_add(watch, v3_scale14(dirs[g_arena_cam_dir],
                                      gcam_pull_fit(dirs[g_arena_cam_dir], up, watch, points, count)));
#if 0
    int best = 100;
    bool search =
"""),
     ("    if(search) g_arena_cam_tick = g_game.tick;\n", "#endif\n"),
     ("static EWRAM_BSS uint32_t g_arena_cam_tick;\n", ""))
edit("levels/buoybase/buoybase.c",      # every torpedo searched all actors twice a tick: one list a tick for all of them
     ("static bool chasing_killer_hit_target(Actor* p){\n    if(!buoy_stage()) return false;\n", """static int buoy_targets(const uint8_t** list){
    static uint8_t found[MAX_ACTORS];
    static uint32_t tick;
    static int count = -1;
    if(count < 0 || tick != g_game.tick){
        tick = g_game.tick;
        count = 0;
        for(int i = 0; i < g_game.actor_count; i++){
            int type = g_game.actors[i].type;
            if(type == OBJ_BUOYMETBO || type == OBJ_BUOYFIXATION || type == OBJ_BUOYCAGE) found[count++] = (uint8_t)i;
        }
    }
    *list = found;
    return count;
}
static bool chasing_killer_hit_target(Actor* p){
    if(!buoy_stage()) return false;
    const uint8_t* near_list;
    int near_count = buoy_targets(&near_list);
"""),
     ("""    for(int i = 0; i < g_game.actor_count; i++){
        Actor* target = &g_game.actors[i];
        if(!target->active || target->type != OBJ_BUOYMETBO) continue;
        fx r = 100 + 70;""", """    for(int i = 0; i < near_count; i++){
        Actor* target = &g_game.actors[near_list[i]];
        if(!target->active || target->type != OBJ_BUOYMETBO) continue;
        fx r = 100 + 70;"""),
     ("""    for(int i = 0; i < g_game.actor_count; i++){
        Actor* a = &g_game.actors[i];
        if(!a->active || a->state != BUOY_WAIT || (a->type != OBJ_BUOYFIXATION && a->type != OBJ_BUOYCAGE))
            continue;
        fx r = a->radius + FX(70);""", """    for(int i = 0; i < near_count; i++){
        Actor* a = &g_game.actors[near_list[i]];
        if(!a->active || a->state != BUOY_WAIT || (a->type != OBJ_BUOYFIXATION && a->type != OBJ_BUOYCAGE))
            continue;
        fx r = a->radius + FX(70);"""))
edit("actors/enemies/metbo.c",          # one that stands still looks for the ground every fourth tick
     ("static void metbo_move(Actor* a, int accel, int gravity, int damp, int turn, v3 target){\n", """static void metbo_move(Actor* a, int accel, int gravity, int damp, int turn, v3 target){
    if(a->state == METBO_WAIT && stands_still(a)) return;
    v3 before = a->position;
"""),
     ("""    a->velocity = v3_sub(a->velocity, v3_scale14(normal, gravity));
    metbo_bind(a);
""", """    a->velocity = v3_sub(a->velocity, v3_scale14(normal, gravity));
    metbo_bind(a);
    stands_still_note(a, before);
"""))
edit("actors/enemies/jumpguarder.c",
     ("static void begoman_baby_move(Actor* b, int accel, int gravity, int damp, int turn, bool rebound){\n    if(turn > 0){\n", """static uint8_t g_stands_still[MAX_ACTORS];
static bool stands_still(const Actor* a){
    int i = actor_index(a);
    return (a->flags & ACTOR_ON_GROUND) && g_stands_still[i] && ((g_game.tick + i) & 3);
}
static void stands_still_note(const Actor* a, v3 before){
    v3 d = v3_sub(a->position, before);
    g_stands_still[actor_index(a)] = fx_abs(d.x) < 2 && fx_abs(d.y) < 2 && fx_abs(d.z) < 2;
}
static void begoman_baby_move(Actor* b, int accel, int gravity, int damp, int turn, bool rebound){
    if(turn > 0){
"""),
     ("        actor_turn_toward(b, aim, DEG(turn));\n    }\n    b->velocity = v3_scale14(\n", """        actor_turn_toward(b, aim, DEG(turn));
    }
    if(b->state == BEGOMAN_BABY_WAIT && stands_still(b)) return;
    v3 before = b->position;
    b->velocity = v3_scale14(
"""),
     ("    begoman_baby_bind(b, rebound);\n}\n", "    begoman_baby_bind(b, rebound);\n    stands_still_note(b, before);\n}\n"))
edit("world/parts.c",                   # every visible piece of ground searched the list of hidden ranges: now one bit each
     ("static int parts_filter_leaves(const StageHeader* h, uint16_t* leaves, int n){\n", """typedef struct { const void* of; uint32_t what, bits[8192 / 32]; } LeafMask;
static LeafMask g_leaf_masks[3];          // hidden parts of the near and the far ground, and the occluder
static bool leaf_mask_old(LeafMask* m, const void* of, uint32_t what){
    if(m->of == of && m->what == what) return false;
    m->of = of;
    m->what = what;
    memset(m->bits, 0, sizeof m->bits);
    return true;
}
static void leaf_mask_hide(LeafMask* m, uint32_t first, uint32_t count){
    for(uint32_t l = first; l < first + count && l < 8192; l++) m->bits[l >> 5] |= 1u << (l & 31);
}
static int leaf_mask_filter(const LeafMask* m, uint16_t* leaves, int n){
    int out = 0;
    for(int k = 0; k < n; k++){
        uint32_t leaf = leaves[k];
        if(!(m->bits[leaf >> 5] >> (leaf & 31) & 1)) leaves[out++] = (uint16_t)leaf;
    }
    return out;
}
static int parts_filter_leaves(const StageHeader* h, uint16_t* leaves, int n){
"""),
     ("""    int out = 0;
    for(int k = 0; k < n; k++){
        uint32_t leaf = leaves[k];
        bool keep = true;
        for(uint32_t i = 0; i < h->part_count && i < 32; i++){
            if(!(g_parts_hidden >> i & 1)) continue;
            if(leaf - parts[i].leaf_first < parts[i].leaf_count){
                keep = false;
                break;
            }
        }
        if(keep) leaves[out++] = (uint16_t)leaf;
    }
    return out;
""", """    LeafMask* m = &g_leaf_masks[h != g_game.stage.header];
    if(leaf_mask_old(m, h, g_parts_hidden))
        for(uint32_t i = 0; i < h->part_count && i < 32; i++)
            if(g_parts_hidden >> i & 1) leaf_mask_hide(m, parts[i].leaf_first, parts[i].leaf_count);
    return leaf_mask_filter(m, leaves, n);
"""),
     ("""    int out = 0;
    for(int q = 0; q < n; q++){
        uint32_t leaf = leaves[q];
        bool keep = true;
        for(int r = 0; r < o->range_count; r++)
            if((ranges[r].cls & hide) && leaf - ranges[r].first < ranges[r].count){
                keep = false;
                break;
            }
        if(keep) leaves[out++] = (uint16_t)leaf;
    }
    return out;
""", """    LeafMask* m = &g_leaf_masks[2];
    if(leaf_mask_old(m, o, hide))
        for(int r = 0; r < o->range_count; r++)
            if(ranges[r].cls & hide) leaf_mask_hide(m, ranges[r].first, ranges[r].count);
    return leaf_mask_filter(m, leaves, n);
"""))
# Freezeflame: these looked up the level data of every actor several times a frame, for the few that are of one type
edit("cutscenes/valve_doors.c",
     ("        if(a->active && valve_demo_object(", "        if(a->type == OBJ_DEMOGROUP && a->active && valve_demo_object("),
     ("            const StageObject* o = actor_stage_object(a);\n            if(!a->active || !valve_demo_object(o)",
      "            if(a->type != OBJ_DEMOGROUP) continue;\n            const StageObject* o = actor_stage_object(a);\n            if(!a->active || !valve_demo_object(o)"))
edit("cutscenes/volcano_switch.c",
     ("        if(a->active && volcano_demo_object(", "        if(a->type == OBJ_DEMOGROUP && a->active && volcano_demo_object("),
     ("            const FFM2DemoSpec* d = volcano_demo_spec(a);\n            if(a->active", "            if(a->type != OBJ_DEMOGROUP) continue;\n            const FFM2DemoSpec* d = volcano_demo_spec(a);\n            if(a->active"))
edit("actors/objects/valves.c", ("    return level_has(LEVEL_VALVE_DEMOS) && o && o->type == OBJ_DEMOGROUP &&", "    return o && o->type == OBJ_DEMOGROUP && level_has(LEVEL_VALVE_DEMOS) &&"))
edit("actors/platforms/volcano_parts.c", ("    if(!level_has(LEVEL_VOLCANO_DEMOS) || !o || o->type != OBJ_DEMOGROUP) return false;", "    if(!o || o->type != OBJ_DEMOGROUP || !level_has(LEVEL_VOLCANO_DEMOS)) return false;"),
     ("    if(!level_has(LEVEL_VOLCANO_DEMOS) || o->type != OBJ_LAUNCHSTAR || o->id != 34) return true;", "    if(o->type != OBJ_LAUNCHSTAR || o->id != 34 || !level_has(LEVEL_VOLCANO_DEMOS)) return true;"))
# A joint's matrix is looked up a dozen times: read it from the cartridge once
edit("actors/objects/valves.c", ("    return &ffv_pose_dictionary[id];\n", """    static FFValveJointPose near[4];
    static uint8_t turn;
    FFValveJointPose* pose = &near[turn++ & 3];
    rom_read(pose, &ffv_pose_dictionary[id], sizeof *pose);
    return pose;
"""))

# --- the levels made by galaxy.py: tables.py wrote galaxies_gen.h ----------------------------------------------------------
edit("main.c",
     ('#include "assets_gen.h"\n', '#include "assets_gen.h"\n#include "galaxies_gen.h"\n'),
     ('#include "actors/objects/coin_block.h"\n', '#include "actors/objects/coin_block.h"\n#include "actors/objects/new_objects.h"\n'),
     ('#include "actors/objects/coin_block.c"\n', '#include "actors/objects/coin_block.c"\n#include "comets_gen.h"\n#include "movers_gen.h"\n#include "actors/objects/fires.c"\n#include "actors/objects/new_objects.c"\n#include "actors/objects/moving_parts.c"\n#include "actors/objects/hazards.c"\n#include "actors/objects/sling_pod.c"\n#include "actors/objects/gate_objects.c"\n#include "actors/objects/scenes.c"\n#include "actors/bosses/kamella_first.c"\n#include "actors/bosses/tarantox.c"\n#include "actors/objects/bowser.c"\n#include "actors/objects/bowserjr.c"\n#include "actors/objects/lava_reactor.c"\n#include "actors/objects/koopa.c"\n#include "actors/objects/critters.c"\n#include "actors/objects/topmaniac.c"\n#include "actors/objects/finds.c"\n#include "actors/objects/megaleg.c"\n#include "rides_gen.h"\n#include "actors/objects/ocean_ring.c"\n#include "actors/objects/rides.c"\n#include "actors/objects/surf.c"\n#include "actors/objects/cleanup.c"\n#include "actors/bosses/kingfin.c"\n#include "actors/bosses/gunner.c"\n'))
edit("game/game.h",
     ("    uint8_t name_art;", "    uint16_t name_art;"), ("    uint8_t mission_arts[6];", "    uint16_t mission_arts[7];"), ("    uint8_t star_ids[6];", "    uint8_t star_ids[7];"), ("    uint8_t starts[6];", "    uint8_t starts[7];"), ("    uint8_t plate_art;", "    uint16_t plate_art;"),
     ("    GALAXY_COUNT\n", "    GALAXY_OF_GBA,\n    GALAXY_COUNT = GALAXY_OF_GBA + NEW_GALAXY_COUNT\n"))
edit("game/state.h", ("stars_collected[8]", "stars_collected[48]"))
edit("game/game.c", ("};\n_Static_assert(sizeof(g_game.stars_collected)", "    NEW_GALAXIES\n};\n_Static_assert(sizeof(g_game.stars_collected)"))
edit("game/scenario_select.h", ("mission_kinds[GALAXY_COUNT][6]", "mission_kinds[GALAXY_COUNT][7]"))
edit("world/camera.c", ("static void camera_update(fx dt, const KeyState* keys){\n    if(mario_launcher_camera(dt, keys)){",
     "static bool surf_camera(void);\nstatic void camera_update(fx dt, const KeyState* keys){\n    if(mario_launcher_camera(dt, keys) || surf_camera()){"))
edit("world/movers.h", ("    bool placed;\n", "    bool placed;\n    uint16_t attribute;           // COL_ values of all its triangles\n    const int16_t (*facing)[4];   // where they face, if that is known, and what COL_ values each has beside those of all\n"))
edit("world/movers.c", ("        c->attr = 0;\n", "        c->attr = m->attribute | (m->facing ? m->facing[t][3] : 0);\n"),
     ("        } else {\n            v3 e1 = v3_sub(w[1], w[0])", """        } else if(m->facing){
            const int16_t* l = m->facing[t];
            n = v3_add(v3_add(v3_scale14(f->x, l[0]), v3_scale14(f->y, l[1])), v3_scale14(f->z, l[2]));
        } else {
            v3 e1 = v3_sub(w[1], w[0])"""))
edit("actors/actors.c", ("    a->flags = o->flags;\n    if(!level_actor_init", "    a->flags = o->flags;\n    if((o->type == OBJ_COIN || o->type == OBJ_PURPLECOIN || o->type == OBJ_STARBIT) && o->args[2] == 77) a->up = gravity_up_at(a->position, a->up);      // tools/galaxy.py: one of a line of coins\n    if(!level_actor_init"))
edit("world/collision.h", ("    uint16_t scenario;", "    uint32_t scenario;"))      # bit 16: a mission without triangles of its own
edit("world/collision.c",
     ("(uint16_t)(1u << (g_game.scenario + 9)) : 0;", "1u << (MISSION_BIT(g_game.stage_index, g_game.scenario) + 9) : 0;"),
     ("    uint16_t scenario = g_collision.scenario;", "    uint32_t scenario = g_collision.scenario;"))
edit("graphics/scene.c", ("gx_stage_queue(far, g_visible_leaves, n, g_game.scenario, g_game.time);", "gx_stage_queue(far, g_visible_leaves, n, MISSION_BIT(g_game.stage_index, g_game.scenario), g_game.time);"))
edit("game/scenario_select.c",
     ("mission_kinds[GALAXY_COUNT][6] = {", "mission_kinds[GALAXY_COUNT][7] = {"), ("return mission <= 6 ?", "return mission <= 7 ?"), ("    int normal[6],", "    int normal[7],"),
     ("};\nstatic const uint8_t ss_galaxy_art[GALAXY_COUNT] = {", "    NEW_MISSIONS\n};\nstatic const uint16_t ss_galaxy_art[GALAXY_COUNT] = {"),
     ("};\nstatic const uint8_t ss_scenario_art[GALAXY_COUNT] = {", "    NEW_NAMES\n};\nstatic const uint16_t ss_scenario_art[GALAXY_COUNT] = {"),
     ("[GALAXY_BUOYBASE] = SS_ART_S_BUOYBASE_1,\n", "[GALAXY_BUOYBASE] = SS_ART_S_BUOYBASE_1,\n    NEW_SCENARIOS\n"),
     ("    int8_t slot_art[SS_SLOT_COUNT];", "    int16_t slot_art[SS_SLOT_COUNT];"), ("g_ss.slot_art[a->slot] = (int8_t)art;", "g_ss.slot_art[a->slot] = (int16_t)art;"))
edit("game/level.c",
     ("static const LevelHooks* const level_table[STAGE_COUNT] = {", "NEW_HOOKS\nstatic const LevelHooks* const level_table[STAGE_COUNT] = {"),
     ("[STAGE_ASTRODOME] = &astro_dome_level,\n", "[STAGE_ASTRODOME] = &astro_dome_level,\n    NEW_LEVELS\n"))
edit("cutscenes/scenario_intro.c", ("    int8_t camera;", "    int16_t camera;"), ("g_intro.camera = (int8_t)i;", "g_intro.camera = (int16_t)i;"))
edit("actors/actor_kinds.c", ("[OBJ_BOSSKAMECK2] = {figure_bosskameck, 64, 300, 0, 0,", "[OBJ_BOSSKAMECK2] = {figure_kamella, 64, 300, 0, 0, .draw_extent = kamella_draw_extent,"), ("static const ActorKind actor_kinds[OBJ_TYPE_COUNT] = {\n", """static const ActorKind actor_kinds[OBJ_TYPE_COUNT] = {
    [OBJ_RUNAWAYRABBIT] = {figure_runaway, 64, 0, FX(60), 0, .init = runaway_init, .think = runaway_think, .hidden = runaway_hidden},
    [OBJ_RUNAWAYCOUNTER] = {figure_runaway, 64, 0, 0, 0, .init = runaway_counter_init, .think = runaway_counter_think, .hidden = never_shown},
    [OBJ_MEETINGPLACE] = {figure_runaway, 64, 0, 0, 0, .init = meeting_init, .think = meeting_think, .hidden = never_shown},
    [OBJ_CAPSULECAGE] = {figure_crystalcagel, 64, 0, 0, 0, .flags = KIND_OWN_SCALE, .init = cage_init, .think = cage_think},
    [OBJ_HEAVENSDOORINSIDECAGE] = {figure_crystalcagel, 64, 0, 0, 0, .flags = KIND_OWN_SCALE, .init = cage_init, .think = cage_think},
    [OBJ_KURIBOGROUP] = {figure_runaway, 64, 0, 0, 0, .init = enemy_group_init, .think = enemy_group_think, .hidden = never_shown},
    [OBJ_POLEFLAG] = {figure_pole_knob, 64, 0, 0, 0, .hidden = never_shown},
    [OBJ_BALLWAY] = {figure_starball, 64, 0, 0, 0, .hidden = globe_hidden},
    [OBJ_BOOMUSHROOM] = {figure_powerup_boo, 64, FX(80), FX(60), 0, .init = powerflower_init, .think = powerflower_think},
    [OBJ_SPRINGMUSHROOM] = {figure_powerup_spring, 64, FX(80), FX(60), 0, .init = powerflower_init, .think = powerflower_think},
    [OBJ_GLARINGLIGHT] = {figure_powerup_boo, 64, 0, 0, 0, .hidden = never_shown},
    [OBJ_SURFRAY] = {figure_surfray, 64, 0, 0, 0, .init = ride_init, .think = surfray_think},
    [OBJ_PENGUINCOACH] = {figure_penguincoach, 64, 0, 0, 0, .init = coach_init, .think = coach_think},
    [OBJ_ROLLGLOBE] = {figure_starball, 64, 0, 0, 0, .init = ride_init, .think = globe_think, .hidden = globe_hidden},
    [OBJ_DRIFTPEARL] = {figure_starball, 64, 0, 0, 0, .flags = KIND_OWN_SCALE, .init = pearl_init, .think = pearl_think, .hidden = globe_hidden},
    [OBJ_BOWSER] = {figure_bowser, 64, 0, 0, 0, .init = bowser_init, .think = bowser_think, .hidden = bowser_hidden},
    [OBJ_BOWSERJR] = {figure_bowserjr, 64, 0, 0, 0, .init = bowserjr_init, .think = bowserjr_think, .hidden = bowserjr_hidden},
    [OBJ_TARANTOX] = {figure_tarantox, 64, 0, 0, 0, .init = tarantox_init, .think = tarantox_think, .hidden = tarantox_hidden, .draw_extent = tarantox_extent},
    [OBJ_KINGFIN] = {figure_kingfin, 64, 0, 0, 0, .flags = KIND_EXTENT_IN_RANGE, .init = kingfin_init, .think = kingfin_think, .hidden = kingfin_hidden, .draw_extent = kingfin_extent},
    [OBJ_BAZOOKA] = {figure_bazooka, 64, 0, 0, 0, .init = gunner_init, .think = gunner_think, .hidden = gunner_hidden, .draw_extent = gunner_extent},
    [OBJ_ELBAZOOKA] = {figure_elbazooka, 64, 0, 0, 0, .init = gunner_init, .think = gunner_think, .hidden = gunner_hidden, .draw_extent = gunner_extent},
    [OBJ_SPIDERBALL] = {figure_spiderball, 64, 0, 0, 0, .init = spider_ball_init, .think = spider_ball_think, .hidden = spider_ball_hidden},
    [OBJ_SPIDERCOINBALL] = {figure_spidercoinball, 19, 0, 0, 0, .init = spider_coin_init, .think = spider_coin_think, .hidden = spider_ball_hidden},
    [OBJ_SPIDERBLOCK] = {figure_spiderblock, 64, 0, 0, 0, .init = spider_block_init, .think = spider_block_think, .hidden = spider_ball_hidden},
    [OBJ_MEGALEG] = {figure_cannon_shell, 64, 0, 0, 0, .init = megaleg_init, .think = megaleg_think, .hidden = never_shown},
    [OBJ_LAVABUBBLE] = {figure_lavabubble, 64, FX(50), FX(50), 0, .init = lavabubble_init, .think = lavabubble_think, .star_piece = lavabubble_star_hit,
                        .pointer_radius = lavabubble_pointer_radius, .pointer_target = lavabubble_pointer_target},
    [OBJ_LAVAARCH] = {figure_lavaarch, 64, 0, 0, 0, .flags = KIND_NO_POINTER, .init = lavaarch_init, .think = lavaarch_think, .hidden = never_shown},
    [OBJ_KOOPA] = {figure_koopa, 64, FX(65), FX(65), 0, .init = koopa_init, .think = koopa_think, .hidden = koopa_hidden, .flags = KIND_ENEMY},
    [OBJ_KARON] = {figure_karon, 64, FX(90), FX(90), 0, .init = critter_init, .think = critter_think, .star_piece = critter_star_hit, .hidden = critter_hidden, .flags = KIND_ENEMY},
    [OBJ_KANINA] = {figure_kanina, 64, FX(90), FX(60), 0, .init = critter_init, .think = critter_think, .star_piece = critter_star_hit, .hidden = critter_hidden, .flags = KIND_ENEMY},
    [OBJ_KANINARED] = {figure_kaninared, 64, FX(90), FX(60), 0, .init = critter_init, .think = critter_think, .star_piece = critter_star_hit, .hidden = critter_hidden, .flags = KIND_ENEMY},
    [OBJ_JUMPSPIDER] = {figure_jumpspider, 64, FX(80), FX(60), 0, .init = critter_init, .think = critter_think, .star_piece = critter_star_hit, .hidden = critter_hidden, .flags = KIND_ENEMY},
    [OBJ_MECHAKOOPA] = {figure_mechakoopa, 64, FX(85), FX(80), 0, .init = critter_init, .think = critter_think, .star_piece = critter_star_hit, .hidden = critter_hidden, .flags = KIND_ENEMY},
    [OBJ_TOPSPIKE] = {figure_topspike, 64, FX(90), FX(70), 0, .init = critter_init, .think = critter_think, .star_piece = critter_star_hit, .hidden = critter_hidden, .flags = KIND_ENEMY},
    [OBJ_TOPSPRING] = {figure_topspring, 64, FX(90), FX(70), 0, .init = critter_init, .think = critter_think, .star_piece = critter_star_hit, .hidden = critter_hidden, .flags = KIND_ENEMY},
    [OBJ_FLAMEKIN] = {figure_flamekin, 64, FX(70), FX(60), 0, .init = critter_init, .think = critter_think, .star_piece = critter_star_hit, .hidden = critter_hidden, .flags = KIND_ENEMY},
    [OBJ_FROSTKIN] = {figure_frostkin, 64, FX(70), FX(60), 0, .init = critter_init, .think = critter_think, .star_piece = critter_star_hit, .hidden = critter_hidden, .flags = KIND_ENEMY},
    [OBJ_SAMBOHEAD] = {figure_sambohead, 64, FX(65), FX(60), 0, .init = critter_init, .think = critter_think, .star_piece = critter_star_hit, .hidden = critter_hidden, .flags = KIND_ENEMY},
    [OBJ_SLEEPCAT] = {figure_sleepcat, 64, FX(125), FX(110), 0, .init = critter_init, .think = critter_think, .star_piece = critter_star_hit, .hidden = critter_hidden, .flags = KIND_ENEMY},
    [OBJ_URCHIN] = {figure_urchin, 64, FX(110), FX(100), 0, .init = critter_init, .think = critter_think, .star_piece = critter_star_hit, .hidden = critter_hidden, .flags = KIND_ENEMY},
    [OBJ_WRENCHMOLE] = {figure_wrenchmole, 64, FX(90), FX(70), 0, .init = critter_init, .think = critter_think, .star_piece = critter_star_hit, .hidden = critter_hidden, .flags = KIND_ENEMY},
    [OBJ_JELLYFISH] = {figure_jellyfish, 64, FX(90), FX(0), 0, .init = critter_init, .think = critter_think, .star_piece = critter_star_hit, .hidden = critter_hidden, .flags = KIND_ENEMY},
    [OBJ_JELLYSPARK] = {figure_jellyspark, 64, FX(110), FX(0), 0, .init = critter_init, .think = critter_think, .star_piece = critter_star_hit, .hidden = critter_hidden, .flags = KIND_ENEMY},
    [OBJ_WATERBOO] = {figure_waterboo, 64, FX(80), FX(0), 0, .init = critter_init, .think = critter_think, .star_piece = critter_star_hit, .hidden = critter_hidden, .flags = KIND_ENEMY},
    [OBJ_PUFFER] = {figure_puffer, 64, FX(90), FX(0), 0, .init = critter_init, .think = critter_think, .star_piece = critter_star_hit, .hidden = critter_hidden, .flags = KIND_ENEMY},
    [OBJ_BOO] = {figure_boo, 64, FX(80), FX(40), 0, .init = critter_init, .think = critter_think, .star_piece = critter_star_hit, .hidden = critter_hidden, .flags = KIND_ENEMY},
    [OBJ_TOPMANIAC] = {figure_topmaniac, 64, FX(170), FX(110), 0, .init = topmaniac_init, .think = topmaniac_think, .hidden = topmaniac_hidden, .flags = KIND_ALWAYS_NEAR | KIND_ENEMY},
    [OBJ_BOMBHEI] = {figure_bombhei, 64, FX(55), FX(50), 0, .init = bomb_init, .think = bomb_think, .flags = KIND_ENEMY},
    [OBJ_BOMBLAUNCHER] = {figure_bomblauncher, 64, FX(100), FX(0), 0, .init = meeting_init, .think = bomb_launcher_think},
    [OBJ_BOMBSPOT] = {figure_bomblauncher, 64, FX(100), FX(0), 0, .init = meeting_init, .think = bomb_launcher_think, .hidden = never_shown},
    [OBJ_TRASH] = {figure_trash, 64, FX(150), FX(80), 0, .init = meeting_init, .think = trash_think},
    [OBJ_SWIMSHELL] = {figure_swimshell, 64, FX(60), FX(0), 0, .init = swim_shell_init, .think = swim_shell_think, .hidden = swim_shell_hidden},
    [OBJ_GOLDSHELL] = {figure_goldshell, 64, FX(60), FX(0), 0, .init = swim_shell_init, .think = swim_shell_think, .hidden = swim_shell_hidden},
    [OBJ_CHEST] = {figure_chest, 64, FX(130), FX(60), 0, .init = chest_init, .think = chest_think},
    [OBJ_CRACKEDCHEST] = {figure_crackedchest, 64, FX(130), FX(60), 0, .init = chest_init, .think = chest_think},
    [OBJ_GOLDCHEST] = {figure_goldchest, 64, FX(130), FX(60), 0, .init = chest_init, .think = chest_think},
    [OBJ_BREAKCAGE] = {figure_breakcage, 64, FX(300), FX(0), 0, .init = breakcage_init, .think = breakcage_think},
    [OBJ_TURNCAGE] = {figure_breakcage, 64, FX(300), FX(0), 0, .init = breakcage_init, .think = breakcage_think, .hidden = breakcage_hidden},
    [OBJ_STRAYTICO] = {figure_lostluma, 64, FX(80), FX(0), 0, .init = straytico_init, .think = straytico_think},
    [OBJ_COLLECTTICO] = {figure_lostluma, 64, FX(0), FX(0), 0, .init = meeting_init, .think = collecttico_think, .hidden = never_shown},
    [OBJ_BITMOTHER] = {figure_bitmother, 64, FX(80), FX(0), 0, .init = bitmother_init, .think = bitmother_think, .hidden = bitmother_hidden},
    [OBJ_BITRING] = {figure_bitmother, 64, FX(0), FX(0), 0, .init = meeting_init, .think = bitring_think, .hidden = never_shown},
    [OBJ_LANDSWITCHUP] = {figure_landswitchup, 64, FX(150), FX(60), 0, .init = landswitch_init, .think = landswitch_think, .flags = KIND_ALWAYS_NEAR},
    [OBJ_LANDSWITCHDOWN] = {figure_landswitchdown, 64, FX(150), FX(60), 0, .init = landswitch_init, .think = landswitch_think, .flags = KIND_ALWAYS_NEAR},
    [OBJ_TIMEDSWITCH] = {figure_timedswitch, 64, FX(150), FX(60), 0, .init = landswitch_init, .think = landswitch_think, .flags = KIND_ALWAYS_NEAR},
    [OBJ_BIGFAN] = {figure_bigfan, 64, 0, 0, 0, .init = bigfan_init, .think = bigfan_think, .flags = KIND_ALWAYS_NEAR | KIND_OWN_SCALE},
    [OBJ_BIGFANNOLEG] = {figure_bigfannoleg, 64, 0, 0, 0, .init = bigfan_init, .think = bigfan_think, .flags = KIND_ALWAYS_NEAR | KIND_OWN_SCALE},
    [OBJ_RAINCLOUD] = {figure_raincloud, 64, FX(240), FX(40), 0, .init = raincloud_init, .think = raincloud_think, .flags = KIND_ALWAYS_NEAR},
    [OBJ_SPINLEVER] = {figure_spinlever, 64, FX(60), FX(60), 0, .init = lever_init, .think = lever_think},
    [OBJ_GOOMBAHUNT] = {figure_runaway, 64, FX(0), FX(0), 0, .init = meeting_init, .think = goombahunt_think, .hidden = never_shown},
    [OBJ_KURIBOCHIEF] = {figure_runaway, 64, 0, 0, 0, .init = enemy_group_init, .think = enemy_group_think, .hidden = never_shown},
    [OBJ_SPACECOCOON] = {figure_sling_pod, 64, 0, 0, 0, .init = sling_pod_init, .think = sling_pod_think},
    [OBJ_SPACEMINE] = {figure_space_mine, 64, 0, 0, 0, .init = space_mine_init, .think = space_mine_think},
    [OBJ_FIREBAR] = {figure_fire_bar_core, 64, 0, 0, 0, .init = fire_bar_init, .think = fire_bar_think},
    [OBJ_METEORSTRIKE] = {figure_meteor, 64, 0, 0, 0, .init = meteor_init, .think = meteor_think},
    [OBJ_LAVAGEYSER] = {figure_lava_geyser, 64, 0, 0, 0, .flags = KIND_OWN_SCALE, .init = geyser_init, .think = geyser_think, .hidden = geyser_hidden},
    [OBJ_FIREPRESSURERADIATE] = {figure_fire_nozzle, 64, 0, 0, 0, .init = nozzle_init, .think = nozzle_think},
    [OBJ_NOTEFAIRY] = {figure_note_red, 64, 0, 0, 0, .init = note_fairy_init, .think = note_fairy_think, .hidden = note_fairy_hidden},
    [OBJ_BLACKHOLE] = {figure_blackhole, 64, 0, 0, 1, .hidden = never_shown, .flags = KIND_OWN_SCALE | KIND_NO_POINTER | KIND_EXTENT_IN_RANGE,
                       .init = black_hole_init, .think = black_hole_think, .draw_extent = black_hole_extent},
    [OBJ_JUMPBEAMER] = {figure_beam_robot, 64, 0, 0, 0, .flags = KIND_ENEMY, .init = beam_robot_init, .think = beam_robot_think, .hidden = beam_robot_hidden},
    [OBJ_ELECTRICRAILMOVING] = {figure_sparks, 64, 0, 0, 0, .init = sparks_init, .think = sparks_think, .hidden = sparks_hidden},
    [OBJ_TIMERCOINBLOCK] = {figure_coinblock, 64, FX(0), FX(0), 0, .init = timer_coin_block_init, .think = timer_coin_block_think},
"""))
edit("actors/actors.c",
     ("    [OBJ_HOMINGKILLER] = UNCLIPPED_ALWAYS,", "    [OBJ_TOPMANIAC] = UNCLIPPED_ALWAYS,\n    [OBJ_KINGFIN] = UNCLIPPED_ALWAYS,\n    [OBJ_BAZOOKA] = UNCLIPPED_ALWAYS,\n    [OBJ_ELBAZOOKA] = UNCLIPPED_ALWAYS,\n    [OBJ_TARANTOX] = UNCLIPPED_ALWAYS,\n    [OBJ_SPIDERBALL] = UNCLIPPED_ALWAYS,\n    [OBJ_COLLECTTICO] = UNCLIPPED_ALWAYS,\n    [OBJ_BITRING] = UNCLIPPED_ALWAYS,\n    [OBJ_GOOMBAHUNT] = UNCLIPPED_ALWAYS,\n    [OBJ_BITMOTHER] = UNCLIPPED_ALWAYS,\n    [OBJ_SWIMSHELL] = UNCLIPPED_ALWAYS,\n    [OBJ_GOLDSHELL] = UNCLIPPED_ALWAYS,\n    [OBJ_RUNAWAYRABBIT] = UNCLIPPED_ALWAYS,\n    [OBJ_RUNAWAYCOUNTER] = UNCLIPPED_ALWAYS,\n    [OBJ_KURIBOGROUP] = UNCLIPPED_ALWAYS,\n    [OBJ_KURIBOCHIEF] = UNCLIPPED_ALWAYS,\n    [OBJ_BOWSER] = UNCLIPPED_ALWAYS,\n    [OBJ_BOWSERJR] = UNCLIPPED_ALWAYS,\n    [OBJ_LAVAARCH] = UNCLIPPED_ALWAYS,\n    [OBJ_MEGALEG] = UNCLIPPED_ALWAYS,\n    [OBJ_SURFRAY] = UNCLIPPED_ALWAYS,\n    [OBJ_ROLLGLOBE] = UNCLIPPED_ALWAYS,\n    [OBJ_DRIFTPEARL] = UNCLIPPED_ALWAYS,\n    [OBJ_SPACECOCOON] = UNCLIPPED_ALWAYS,\n    [OBJ_METEORSTRIKE] = UNCLIPPED_ALWAYS,\n    [OBJ_NOTEFAIRY] = UNCLIPPED_ALWAYS,\n    [OBJ_JUMPBEAMER] = UNCLIPPED_ALWAYS,\n    [OBJ_ELECTRICRAILMOVING] = UNCLIPPED_ALWAYS,\n    [OBJ_BLACKHOLE] = UNCLIPPED_ALWAYS,\n    [OBJ_HOMINGKILLER] = UNCLIPPED_ALWAYS,"),
     ("mario_link_reset, fluff_reset,\n", "mario_link_reset, fluff_reset, new_objects_reset,\n"),
     ("    plant_extra_figures();\n}", "    plant_extra_figures();\n    new_objects_figures(view);\n}"))
# the scenes with a camera, animations and texts of their own (scenes.c)
edit("game/cutscene.c", ("      BLOCK_GROUND_ANIM | BLOCK_GALAXY_CAMERA)                                                               \\\n",
     "      BLOCK_GROUND_ANIM | BLOCK_GALAXY_CAMERA | BLOCK_CAMERA_INPUT | BLOCK_POINTER_INPUT | BLOCK_HUD | BLOCK_COLLECTIBLES | BLOCK_PAUSE) \\\n"), ("    X(false, boss_demo_active(), boss_demo_actor(),", """    X(false, scene_on(), scene_actor(), false, scene_camera(cam), false, NULL,                               \\
      BLOCK_CAMERA_INPUT | BLOCK_POINTER_INPUT | BLOCK_HUD | BLOCK_COLLECTIBLES | BLOCK_DEMO_START |         \\
          BLOCK_SCENE_START | BLOCK_PAUSE)                                                                   \\
    X(false, tomb_scene_on(), tomb_scene_actor(), false, tomb_scene_camera(cam), false, NULL,                \\
      BLOCK_CAMERA_INPUT | BLOCK_POINTER_INPUT | BLOCK_HUD | BLOCK_COLLECTIBLES | BLOCK_DEMO_START |         \\
          BLOCK_SCENE_START | BLOCK_PAUSE)                                                                   \\
    X(false, boss_demo_active(), boss_demo_actor(),"""))
edit("game/star_get.c", ("if(!scenario_intro_active()) screen_window(NULL, false);", "if(!scenario_intro_active() && !scene_bars()) screen_window(NULL, false);"))
edit("ui/talk.c",      # there nobody is talked to: the text comes by itself, and Mario and the camera are not touched
     ("static void talk_end(void){\n", """static void talk_scene_start(int message, int actor){
    g_talk.npc = g_talk.short_npc = -1;
    g_talk.actor = (int16_t)actor;
    g_talk.msg = (int16_t)message;
    g_talk.page = g_talk.timer = 0;
    g_talk.state = TALK_OPEN;
    g_talk.a_released = false;
    audio_play_effect(SFX_MENU_OPEN, 4);
}
static void talk_scene_stop(void){ if(g_talk.npc < 0) g_talk.state = TALK_NONE; }
static bool talk_last_page(void){ return g_talk.npc < 0 && g_talk.state == TALK_PAGE_END && g_talk.page + 1 >= talk_messages[g_talk.msg].pages; }
static bool talk_a_ready(void){ return g_talk.a_released; }

static void talk_end(void){
    if(g_talk.npc < 0){ g_talk.state = TALK_NONE; return; }
"""),
     ("    if(g_talk.state != TALK_NONE){\n        Player* p = &game->player;", "    if(g_talk.state != TALK_NONE && g_talk.npc >= 0){\n        Player* p = &game->player;"),
     ("    if(g_talk.state == TALK_NONE ||\n       (g_talk.actor", "    if(g_talk.state == TALK_NONE || (g_talk.npc < 0 && !g_talk_beside) ||\n       (g_talk.actor"),
     ("            } else {\n                g_talk.state = TALK_CLOSE;", "            } else if(!clean_asks()){                 // a yes or no closes it\n                g_talk.state = TALK_CLOSE;"),
     ("    const TalkNpc* n = &talk_npcs[g_talk.npc];\n    v3 up = p->up;", "    TalkNpc n[1] = {{.height = (uint8_t)g_talk_beside}};\n    if(g_talk.npc >= 0) n[0] = talk_npcs[g_talk.npc];\n    v3 up = p->up;"),
     ("(int)(((int64_t)x * 193) / z)", "(int)(((int64_t)x * 193 * scene_lens() / GX_LENS) / z)"), ("(int)(((int64_t)y * 172) / z)", "(int)(((int64_t)y * 172 * scene_lens() / GX_LENS) / z)"))
# surfing (surf.c, ocean_ring.c): Mario's figure in poses of another one, water that is not in the game's list, the closing circle
edit("player/mario.c", ("static bool g_mario_held;\n", "static bool g_mario_held;\nstatic const FigureHeader* g_mario_clips;                    // animations that his own figure does not have\n"),
     ("    g_mario_held = false;\n    mario_take_off(", "    g_mario_held = false;\n    g_mario_clips = NULL;\n    mario_take_off("), ("    g_mario_held = false;\n    g_mario_star_power = 0;", "    g_mario_held = false;\n    g_mario_clips = NULL;\n    g_mario_star_power = 0;"))
edit("player/animation.c", ("    const FigureHeader* f = g_game.player.figure.model;\n    const AnimClip* c = &figure_clips(f)[clip];", "    const FigureHeader* f = g_mario_clips && g_game.player.action == MA_TALK ? g_mario_clips : g_game.player.figure.model;\n    const AnimClip* c = &figure_clips(f)[clip];"),
     ("                            int* t){\n", "                            int* t){\n    if(g_mario_clips && g_game.player.action == MA_TALK) f = g_mario_clips;\n    else if(g_luigi) luigi_clip(&f, &clip);\n"),
     ("static void mario_clip_keys(", """// Luigi's own animations, with as many poses as those of Mario that they stand for (Petari: luigiAnimeSwapTable)
static void luigi_clip(const FigureHeader** f, int* clip){
    static const uint8_t own[][2] = {{ANIM_MARIO_RUN, ANIM_LUIGIMOVES_RUN}, {ANIM_MARIO_JUMP, ANIM_LUIGIMOVES_JUMP}, {ANIM_MARIO_JUMPROLL, ANIM_LUIGIMOVES_JUMPROLL},
        {ANIM_MARIO_JUMPBACK, ANIM_LUIGIMOVES_JUMPBACK}, {ANIM_MARIO_RUNEND, ANIM_LUIGIMOVES_RUNEND}, {ANIM_MARIO_SPIN, ANIM_LUIGIMOVES_SPIN},
        {ANIM_MARIO_SPINGROUND, ANIM_LUIGIMOVES_SPINGROUND}, {ANIM_MARIO_SPACEFLYSHORT, ANIM_LUIGIMOVES_SPACEFLYSHORT}, {ANIM_MARIO_WAIT, ANIM_LUIGIMOVES_WAIT}};
    if(*f != (const FigureHeader*)figure_mario) return;
    for(unsigned i = 0; i < sizeof own / sizeof *own; i++)
        if(own[i][0] == *clip){ *f = (const FigureHeader*)figure_luigimoves; *clip = own[i][1]; return; }
}

static void mario_clip_keys("""))
edit("world/water.c", ("static bool water_query_raw(v3 position, v3 gravity_up, WaterSample* sample, const WaterVolume** volume){\n", "static bool ocean_ring_water(v3 p, WaterSample* sample);\nstatic bool water_query_raw(v3 position, v3 gravity_up, WaterSample* sample, const WaterVolume** volume){\n    if(ocean_ring_water(position, sample)) return true;\n"))
edit("game/star_get.c", ("static void star_get_wipe_tick(void){", "static void surf_wipe(bool closing, int ticks){ wipe_start(closing ? WIPE_CLOSING : WIPE_OPENING, ticks); }\nstatic bool surf_wipe_shut(void){ return g_wipe.mode == WIPE_CLOSED; }\nstatic void star_get_wipe_tick(void){"))

# more objects at once, and more of them drawn where galaxies.json asks for it ("figures")
edit("actors/actors.h", ("#define MAX_ACTORS 96", "#define MAX_ACTORS 128"))
# a star that waits in another mission's version of the level (the robot's in Battlerock)
edit("game/game.c", ("    return selected;\n}", "    return HIDDEN_IN(stage, selected);\n}"))
edit("game/state.h", ("#define MAX_FIGURES 40", "#define MAX_FIGURES 72"), ("#define VIEW_MAX_ACTORS   24", "#define VIEW_MAX_ACTORS   48"))
edit("game/state.c", ("false, VIEW_MAX_ACTORS, 12000", "false, 24, 12000"))
edit("actors/actors.c",
     ("    const int base_drawn = mode->actors;\n    const int max_drawn = fx_min(base_drawn + mode->actors_extra, VIEW_MAX_ACTORS);\n",
      "    const int base_drawn = NEW_FIGURES(game->stage_index), max_drawn = base_drawn;\n    _Static_assert(NEW_FIGURES_MOST <= VIEW_MAX_ACTORS, \"figures in galaxies.json\");\n"),
     ("        if(n_near < VIEW_MAX_ACTORS){\n", "        if(n_near < max_drawn){\n"),
     ("            if(near_d[VIEW_MAX_ACTORS - 1] <= dist) continue;\n            k = VIEW_MAX_ACTORS - 1;\n",
      "            if(near_d[max_drawn - 1] <= dist) continue;\n            k = max_drawn - 1;\n"))
# room for as many solid tiles as Hurry-Scurry's planet has; tiles that stand still cost next to nothing
edit("world/collision.h", ("#define COL_DYN_MAX  192", "#define COL_DYN_MAX  1024"), ("#define COL_DYN_SETS 24", "#define COL_DYN_SETS 128"))
edit("actors/platforms/collapse_plane.c",
     ("static void collapse_think(Actor* a){\n", """static bool collapse_placed(const Actor* a){
    int s = a->value;
    if(s < 0 || s >= g_col_dyn_sets_used || g_movers[s].key != a->stage_index || g_movers[s].tris != kcl_collapseplane || !g_movers[s].placed) return false;
    g_movers[s].used_tick = g_game.tick;
    return true;
}
static bool collapse_under_mario(const Actor* a){
    v3 d = v3_sub(a->position, g_game.player.figure.position);
    return fx_abs(d.x) < FX(600) && fx_abs(d.y) < FX(600) && fx_abs(d.z) < FX(600) && mover_carries_mario(a->value);
}

static void collapse_think(Actor* a){
"""),
     ("    case CP_WAIT:\n        mappart_place_kcl(", "    case CP_WAIT:\n        if(!collapse_placed(a)) mappart_place_kcl("),
     ("        if(a->value >= 0 && mover_carries_mario(a->value)) actor", "        if(a->value >= 0 && collapse_under_mario(a)) actor"),
     ("        int time = actor_arg_or(a, 0, 140);\n        mappart_place_kcl(", "        int time = actor_arg_or(a, 0, 140);\n        if(!collapse_placed(a)) mappart_place_kcl("))
# the spiked platform has a figure, but the table of the kinds does not name it: solid, never drawn
edit("actors/actor_kinds.c", ("[OBJ_CARETAKER] = {figure_caretaker, 64, FX(100), FX(50), 0,", "[OBJ_CARETAKER] = {figure_caretaker, 64, FX(100), FX(50), 0, .init = robot_init, .think = robot_think,"))
edit("actors/actor_kinds.c", ("[OBJ_SIDESPIKEMOVESTEP] = {.flags", "[OBJ_SIDESPIKEMOVESTEP] = {figure_sidespikemovestepa, 64, 0, 0, 0, .flags"))
# a spiked platform has 76 solid triangles: far from Mario they follow it every fourth tick only
edit("actors/platforms/mapparts.c",
     ("static void railmove_think(Actor* a){\n", """static bool railmove_solid_waits(const Actor* a){
    int s = a->value;
    if(a->type != OBJ_SIDESPIKEMOVESTEP || ((g_game.tick + a->stage_index) & 3) == 0) return false;
    if(s < 0 || s >= g_col_dyn_sets_used || g_movers[s].key != a->stage_index || !g_movers[s].placed) return false;
    v3 d = v3_sub(a->position, g_game.player.figure.position);
    if(fx_abs(d.x) < FX(1200) && fx_abs(d.y) < FX(1200) && fx_abs(d.z) < FX(1200)) return false;
    g_movers[s].used_tick = g_game.tick;
    return true;
}

static void railmove_think(Actor* a){
"""),
     ("    a->position = v3_add(rail_position_at(rail, coord), a->velocity);\n    mappart_place(a);", "    a->position = v3_add(rail_position_at(rail, coord), a->velocity);\n    if(!railmove_solid_waits(a)) mappart_place(a);"))
edit("actors/actor_kinds.c", (".spawned = tico_spawned, .think = talk_actor_think,", ".spawned = tico_spawned, .think = helper_think,"))
edit("actors/actor_kinds.c", ("[OBJ_POLE] = {figure_pole, 64, FX(0), FX(0), 0}", "[OBJ_POLE] = {figure_pole_foot, 64, FX(0), FX(0), 0, .flags = KIND_OWN_SCALE | KIND_EXTENT_IN_RANGE, .init = pole_init, .think = pole_think, .draw_extent = pole_extent}"))
edit("actors/objects/flip_panel.c", ("a->zone == b->zone && a->args[6] >= 0 &&", "a->zone == b->zone && (a->args[6] >= 0 || g_game.stage_index >= STAGE_GATEWAY) &&"), ("            switch_set(actor_switch_key(a, SWITCH_A), true);\n            a->active = 0;", "            switch_set(actor_switch_key(a, SWITCH_A), true);\n            if(g_game.stage_index >= STAGE_HURRYSCURRY) puzzle_star_come(a);\n            a->active = 0;"))
# fans that a switch starts stand there before, and stand still
edit("actors/stream.c", ("if(appear >= 0 && !switch_on(appear) && !valve_demo_object(o)) continue;", "if(appear >= 0 && !switch_on(appear) && !valve_demo_object(o) && o->type != OBJ_BIGFAN && o->type != OBJ_BIGFANNOLEG) continue;"))
edit("actors/stream.c", ("    case OBJ_LAUNCHSTAR:\n    case OBJ_SLINGSTAR:\n    case OBJ_POWERSTAR:\n", "    case OBJ_RUNAWAYRABBIT:\n    case OBJ_RUNAWAYCOUNTER:\n    case OBJ_KURIBOGROUP:\n    case OBJ_KURIBOCHIEF:\n    case OBJ_BOWSER:\n    case OBJ_BOWSERJR:\n    case OBJ_LAVAARCH:\n    case OBJ_TARANTOX:\n    case OBJ_KINGFIN:\n    case OBJ_BAZOOKA:\n    case OBJ_ELBAZOOKA:\n    case OBJ_SPIDERBALL:\n    case OBJ_MEGALEG:\n    case OBJ_SURFRAY:\n    case OBJ_ROLLGLOBE:\n    case OBJ_DRIFTPEARL:\n    case OBJ_SPACECOCOON:\n    case OBJ_METEORSTRIKE:\n    case OBJ_NOTEFAIRY:\n    case OBJ_JUMPBEAMER:\n    case OBJ_ELECTRICRAILMOVING:\n    case OBJ_BLACKHOLE:\n    case OBJ_TIMERCOINBLOCK:\n    case OBJ_LAUNCHSTAR:\n    case OBJ_SLINGSTAR:\n    case OBJ_POWERSTAR:\n"))

# --- platforms with many triangles: only those near the place in question go into the list, which holds 128 -------------------
edit("world/collision.c", ("        for(int t = 0; t < d->count && count < COL_MAX_CANDIDATES; t++)\n            out->index[count++] = (uint16_t)(COL_DYN_BASE + d->first + t);",
"""        for(int t = 0; t < d->count && count < COL_MAX_CANDIDATES; t++){
            if(d->count > 12){
                const CollisionTriangle* c = &g_col_dyn[d->first + t];
                if((c->v[0][0] < l0 && c->v[1][0] < l0 && c->v[2][0] < l0) || (c->v[0][0] > h0 && c->v[1][0] > h0 && c->v[2][0] > h0) ||
                   (c->v[0][1] < l1 && c->v[1][1] < l1 && c->v[2][1] < l1) || (c->v[0][1] > h1 && c->v[1][1] > h1 && c->v[2][1] > h1) ||
                   (c->v[0][2] < l2 && c->v[1][2] < l2 && c->v[2][2] < l2) || (c->v[0][2] > h2 && c->v[1][2] > h2 && c->v[2][2] > h2)) continue;
            }
            out->index[count++] = (uint16_t)(COL_DYN_BASE + d->first + t);
        }"""))
edit("world/movers.c", ("    for(int t = 0; t < d->count; t++) cand.index[cand.count++] = (uint16_t)(COL_DYN_BASE + d->first + t);\n    RayHit hit;\n    v3 feet = p->figure.position;\n",
"""    RayHit hit;
    v3 feet = p->figure.position;
    int s_ = g_collision.shift, f0 = feet.x >> s_, f1 = feet.y >> s_, f2 = feet.z >> s_, r = (FX(50) >> s_) + 1;
    for(int t = 0; t < d->count && cand.count < COL_MAX_CANDIDATES; t++){
        const CollisionTriangle* c = &g_col_dyn[d->first + t];
        if((c->v[0][0] < f0 - r && c->v[1][0] < f0 - r && c->v[2][0] < f0 - r) || (c->v[0][0] > f0 + r && c->v[1][0] > f0 + r && c->v[2][0] > f0 + r) ||
           (c->v[0][1] < f1 - r && c->v[1][1] < f1 - r && c->v[2][1] < f1 - r) || (c->v[0][1] > f1 + r && c->v[1][1] > f1 + r && c->v[2][1] > f1 + r) ||
           (c->v[0][2] < f2 - r && c->v[1][2] < f2 - r && c->v[2][2] < f2 - r) || (c->v[0][2] > f2 + r && c->v[1][2] > f2 + r && c->v[2][2] > f2 + r)) continue;
        cand.index[cand.count++] = (uint16_t)(COL_DYN_BASE + d->first + t);
    }
"""))

# --- the race against Cosmic Mario, in Freezeflame too: levels/races.h has the numbers of both --------------------------------
def edit_all(path, *subs):
    """Like edit, for a pattern that comes several times"""
    p = os.path.join(ROOT, path); s = open(p, encoding="utf-8").read()
    for old, new in subs:
        s, n = re.subn(old, new, s)
        if not n: sys.exit("%s: not found: %r" % (path, old))
    open(p, "w", encoding="utf-8", newline="\n").write(s)


edit("levels/honeyhive/cosmic_race.c",
     ("    g_cosmic.phase =\n        level_current()->galaxy_stage == STAGE_HONEYHIVE && g_game.scenario == 4 ? RACE_ARMED : RACE_OFF;\n",
      "    int stage = level_current()->galaxy_stage;\n    g_race = stage == ice_race.stage ? &ice_race : &honey_race;\n"
      "    g_cosmic.phase = stage == g_race->stage && g_game.scenario == 4 ? RACE_ARMED : RACE_OFF;\n"),
     ("switch_on(2012)", "switch_on(g_race->trigger)"), ("cosmic_camera_samples[", "g_race->cameras["), ("&cosmic_replay[", "&g_race->replay["),
     ("figure_clip_pose(g_cosmic.figure.model, r->clip, r->frame * 32)",
      "figure_clip_pose(r->pad ? (const FigureHeader*)figure_mario : g_cosmic.figure.model, r->clip, r->frame * 32)"))
edit_all("levels/honeyhive/cosmic_race.c", (r"\bCOSMIC_REPLAY_FRAMES\b", "g_race->frames"),
         (r"\bcosmic_((?:ghost|mario)_(?:start|demo|lose)_(?:pos|up|front))\b", r"g_race->\1"))
edit("levels/freezeflame/level.c",
     ("    timer_switches_tick();\n}", "    timer_switches_tick();\n    ice_blocks_solid();\n}"),
     ("    .player_request = valve_player_request,\n", """    .player_request = valve_player_request,
    .reset = cosmic_reset,
    .before_player = cosmic_tick,
    .after_actor_cameras = cosmic_camera,
    .after_player_pose = cosmic_apply_pose,
    .miss = cosmic_miss,
    .star_get = cosmic_win,
    .add_figures = cosmic_add_figure,
    .draw_hud = cosmic_draw_hud,
"""))
edit("levels/beachbowl/level.c",
     ("static const LevelHooks beachbowl_level = {", "static void beachbowl_before_actors(void){\n    switch_objects_tick();\n    rolling_blocks_tick();\n    thwomps_tick();\n    stones_tick();\n}\n\nstatic const LevelHooks beachbowl_level = {"),
     (".before_actors = switch_objects_tick", ".before_actors = beachbowl_before_actors"))
edit("main.c", ('#include "levels/honeyhive/cosmic_race.c"\n', '#include "levels/races.h"\n#include "levels/honeyhive/cosmic_race.c"\n'))

# Gravity that goes along with a platform (moving_parts.c)
edit("world/gravity.c", ("static GravitySample gravity_sample(const StageHeader* header, v3 p){\n", "static GravitySample gravity_sample_still(const StageHeader* header, v3 p){\n"),
     ("_Static_assert(GRAVITY_CACHE_SIZE == 8", "static GravitySample gravity_sample(const StageHeader* header, v3 p){\n    GravitySample s = gravity_sample_still(header, p);\n    if(g_rider_count && header == g_game.stage.header) riders_gravity(p, &s);\n    return s;\n}\n_Static_assert(GRAVITY_CACHE_SIZE == 8"))

# On Megaleg Mario is drawn towards the machine
edit("player/mario.c", ("    GravitySample g = gravity_sample(g_game.stage.header, probe);\n    if(g.index < 0 && g_game.stage.header->gravity_count){\n        m->void_ticks++;",
                        "    GravitySample g = gravity_sample(g_game.stage.header, probe);\n    megaleg_gravity(probe, &g);\n    if(g.index < 0 && g_game.stage.header->gravity_count){\n        m->void_ticks++;"))

# Turning a place into a platform's own directions and back always rounds the same way: Mario slid off large ones
edit("world/movers.c", ("v3 moved = v3_sub(mover_offset_world(f, local), p->figure.position);", "v3 moved = v3_sub(mover_offset_world(f, local), mover_offset_world(&m->frame, local));"))

# Where gravity is slanted, being set back onto a moving platform in whole units pushed Mario sideways: standing still he keeps the fractions
edit("player/mario.c",
     ("    bool landed = false;\n    if(!rising &&\n", "    bool landed = false, keeps = false;\n    if(!rising &&\n"),
     ("        landed = true;\n        feet = hit.point;\n        p->ground_normal = hit.normal;\n",
      "        landed = true;\n"
      "        if(hit.tri >= COL_DYN_BASE && p->on_ground && !m->jumping && !m->stick && !push_total.x && !push_total.y && !push_total.z){\n"
      "            v3 d = v3_sub(hit.point, feet);\n"
      "            m->position16 = v3_add(m->position16, v3_scale14(up, v3_dot14(V3(d.x << 8, d.y << 8, d.z << 8), up)));\n"
      "            feet = V3(m->position16.x >> 8, m->position16.y >> 8, m->position16.z >> 8);\n"
      "            keeps = true;\n"
      "        } else feet = hit.point;\n"
      "        p->ground_normal = hit.normal;\n"),
     ("    m->position16 = V3(feet.x << 8, feet.y << 8, feet.z << 8);\n    p->figure.position = feet;\n    p->was_on_ground = p->on_ground;\n",
      "    if(!keeps) m->position16 = V3(feet.x << 8, feet.y << 8, feet.z << 8);\n    p->figure.position = feet;\n    p->was_on_ground = p->on_ground;\n"))

# --- the king of the lava, second time (actors/objects/lava_reactor.c) ------------------------------------------------------
edit("actors/bosses/otaking.c",
     ("    if(ball->health <= a->health){", "    if(ball->health <= otaking2_returned(a)){"),
     ("static void otaking_think(Actor* a){\n", "static void otaking_think(Actor* a){\n    otaking2_tick(a);\n"),
     ("        if(actor_has_switch(a, SWITCH_A) ? actor_switch_on", "        if(otaking2() ? otaking2_wakes(a) : actor_has_switch(a, SWITCH_A) ? actor_switch_on"),
     ("        int t1 = a->state == OTAKING_WAIT ? 75 : 45;", "        int t1 = (a->state == OTAKING_WAIT ? 75 : 45) / (otaking2() ? 2 : 1);"))
# the king's star lies on the far side of his ring: it has to be there when he goes down
edit("actors/stream.c", ("stream_decor(o->type) ? STREAM_SPAWN_ITEMS : STREAM_SPAWN)))", "stream_decor(o->type) ? STREAM_SPAWN_ITEMS : o->type == OBJ_POWERSTAR ? STREAM_KEEP - FX(100) : o->type == OBJ_BOWSER && bowser_last() ? BOWSER_SEES : o->type == OBJ_TARANTOX || o->type == OBJ_KINGFIN ? FX(20000) : o->type == OBJ_BAZOOKA || o->type == OBJ_ELBAZOOKA ? FX(9000) : STREAM_SPAWN)))"))
# and it has to fly in however far Mario stands from it: he is held until it has arrived
edit("actors/actors.c",
     ("            if(fx_abs(d0.x) > range || fx_abs(d0.y) > range || fx_abs(d0.z) > range) continue;", "            if((fx_abs(d0.x) > range || fx_abs(d0.y) > range || fx_abs(d0.z) > range) && !scene_acts(a)) continue;"),
     ("        if(fx_abs(d.x) > draw_range || fx_abs(d.y) > draw_range || fx_abs(d.z) > draw_range) continue;", "        if((fx_abs(d.x) > draw_range || fx_abs(d.y) > draw_range || fx_abs(d.z) > draw_range) && !scene_acts(a)) continue;"),
     ("               vp.z - r * 4 > mode->figure_depth)", "               (vp.z - r * 4 > mode->figure_depth && !scene_acts(a)))"))
edit("actors/actors.c", ("    return penguin_unclipped(a) || a->type == OBJ_ICESTEP ||", "    return penguin_unclipped(a) || star_appear_busy(a) || bowser_stays(a) || a->type == OBJ_ICESTEP ||"))
edit("actors/actor_kinds.c", ("[OBJ_WARPPOD] = {figure_warppod, 64,", "[OBJ_WARPPOD] = {figure_launch_pad, 64,"))      # the GBA's has its pictures mixed up
edit_all("actors/objects/warppod.c", ("ANIM_WARPPOD_(ACTIVE|WAIT)", r"ANIM_LAUNCH_PAD_\1"))
edit("actors/actor_kinds.c", ("    [OBJ_FIREBALL] = {figure_fireball, 64,", "    [OBJ_FIREBALL] = {figure_fireball_hot, 64,"))      # the GBA's picture of it is a black stone: only one layer of its material

# --- the music of every level, its areas (audio/level_music.c) ----------------------------------------------------------
edit("game/game.c",
     ("static int game_stage_music(void){\n", '#include "music_areas_gen.h"\n#include "../audio/level_music.c"\nstatic int game_stage_music(void){\n    int track = level_music(g_game.stage_index, g_game.scenario_loaded);\n    if(track >= 0) return track;\n'),
     ("    g_frame_had_load = true;\n    audio_clear_effect_queue();", "    g_frame_had_load = true;\n    audio_level_begins();"),
     ("    game_scene(game->scene)->tick(keys);", "    game_scene(game->scene)->tick(keys);\n    level_music_areas();"))

# --- smooth animation for everybody: the poses of a clip lie several ticks apart, and only Mario's were blended -------------------
# figure_play (world/model.c) notes the pose that comes next and how far it is; draw_figure mixes them. A new clip fades in.
edit("world/model.h", ("    struct Figure* next;\n} Figure;", "    struct Figure* next;\n    const void *clip_pose, *clip_to, *fade_from;      // valid while pose == clip_pose\n    const FigureHeader* clip_model;\n    uint32_t clip_tick;\n    int16_t clip, clip_part; uint8_t fade;\n} Figure;"))
import re as _re
for name in ("actors/actors.c", "actors/enemies/fireball.c", "actors/objects/surf.c", "actors/platforms/plant.c", "actors/objects/crystal_cage_small.c", "levels/honeyhive/cosmic_race.c"):
    path = os.path.join(ROOT, name); text = open(path, encoding="utf-8").read()
    text, count = _re.subn(r"(\b[\w.>\[\]-]+?)(->|\.)pose = figure_clip_pose\((.*)\);", lambda m: "figure_play(%s%s, %s);" % ("" if m[2] == "->" else "&", m[1], m[3]), text)
    if not count: sys.exit("no clip poses in " + name)
    open(path, "w", encoding="utf-8", newline="\n").write(text)
edit("player/animation.c", ("static const void* figure_clip_pose(const FigureHeader* f, int clip, fx frame){", """static void figure_play(Figure* figure, const FigureHeader* f, int clip, fx frame){
    const AnimClip* c = &figure_clips(f)[clip];
    int each = c->ticks_per_key, at = frame >> 8, key = at / each, next;
    int part = ((frame - ((key * each) << 8)) / each);
    if(c->loop){ key %= c->key_count; next = (key + 1) % c->key_count; }
    else { if(key >= c->key_count){ key = c->key_count - 1; part = 0; } next = key + 1 < c->key_count ? key + 1 : key; }
    if(figure->clip_model != f){ figure->fade = 0; }
    else if(figure->clip != clip){ figure->fade_from = figure->clip_part > 128 ? figure->clip_to : figure->clip_pose; figure->fade = 7; }
    else if(figure->fade && figure->clip_tick != g_game.tick){ uint32_t passed = g_game.tick - figure->clip_tick; figure->fade = (uint8_t)(passed < figure->fade ? figure->fade - passed : 0); }
    figure->clip_model = f; figure->clip = (int16_t)clip; figure->clip_part = (int16_t)part; figure->clip_tick = g_game.tick;
    figure->pose = figure->clip_pose = model_keyframe(f, c->first_key + key);
    figure->clip_to = next == key ? figure->pose : model_keyframe(f, c->first_key + next);
}

static const void* figure_clip_pose(const FigureHeader* f, int clip, fx frame){"""))
edit("player/animation.h", ("static const void* figure_clip_pose(", "static void figure_play(Figure* figure, const FigureHeader* f, int clip, fx frame);\nstatic const void* figure_clip_pose("))
# the star at the end of a ball ride is hidden until the ball bursts
edit("actors/collectibles/power_star.c", ("    if(o->flags & 1 && !power_star_revealed(a->stage_index)) a->active = 0;", "    if((o->flags & 1 || ball_star() == a->stage_index) && !power_star_revealed(a->stage_index)) a->active = 0;"))

# --- Boo Mario and Spring Mario (player/powers/morph.c): powers 4 and 5, out of the same items as the flowers ---------------------
edit("main.c", ('#include "player/powers/power.c"\n', '#include "player/powers/power.c"\n#include "player/powers/morph.c"\n'))
edit("player/powers/power.h", ("static int mario_power_mode(void);", """static int mario_power_mode(void);
static bool morphed(void);
static void morph_begin(int mode);
static void morph_over(void);
static void morph_tick(void);
static bool morph_move(const KeyState* keys, v3* displacement);
static bool morph_landing(void);
static bool boo_passes(const CollisionTriangle* t);
static Figure* morph_figure(void);"""))
edit("player/powers/power.c",
     ("    if(mode == 3 && g_game.player.action == MA_SKATE){", "    if(mode >= 4) morph_over();\n    if(mode == 3 && g_game.player.action == MA_SKATE){"),
     ("    audio_play_sub_music(mario_power_music(mode), BGM_LEAD_IN_REFRESHES);\n", "    audio_play_sub_music(mario_power_music(mode), BGM_LEAD_IN_REFRESHES);\n    if(mode >= 4){ g_power.ticks = 0; morph_begin(mode); }\n"),
     ("static void mario_power_tick(void){\n", "static void mario_power_tick(void){\n    morph_tick();\n"))
edit("player/powers/bee.c", ("    g_bee = (BeeState){0};\n    g_bee.on = true;", "    if(morphed()) mario_power_end();\n    g_bee = (BeeState){0};\n    g_bee.on = true;"))
edit("actors/collectibles/power_flower.c", ("mario_power_start(a->type == OBJ_FIREFLOWER ? 2 : 3, a->stage_index);", "mario_power_start(a->type == OBJ_FIREFLOWER ? 2 : a->type == OBJ_BOOMUSHROOM ? 4 : a->type == OBJ_SPRINGMUSHROOM ? 5 : 3, a->stage_index);"))
edit("player/hang.c", ("!p->on_wall || bee_active() ||", "!p->on_wall || bee_active() || morphed() ||"))
edit_all("player/skate.c", ("!mario_ice_floor\\(\\) \\|\\| bee_active\\(\\)", "!mario_ice_floor() || bee_active() || morphed()"))
edit("player/mario.c",
     ("    if(mario_freeze_blocks_damage()) return;\n", "    if(mario_freeze_blocks_damage() || mario_power_mode() == 4) return;      // nothing gets hold of a ghost\n"),
     ("    if(flight_land()) return;\n", "    if(flight_land()) return;\n    if(morph_landing()) return;\n"),
     ("            const CollisionTriangle* tri = col_tri(sc.tri);\n", "            const CollisionTriangle* tri = col_tri(sc.tri);\n            if(boo_passes(tri)) continue;\n"),
     ("    if(!m->jumping){\n        switch(p->action){", "    if(morph_move(keys, &displacement)){\n    } else if(!m->jumping){\n        switch(p->action){"))
edit("game/game.c", ("    if(!game->player.figure.hidden) game->figures[game->figure_count++] = &game->player.figure;", "    Figure* other = morph_figure();\n    if(!game->player.figure.hidden) game->figures[game->figure_count++] = other ? other : &game->player.figure;"))

# a fall through space where no gravity takes hold ends in every galaxy, not only where a fatal area lies below
edit("player/mario.c", ("    if((m->void_ticks > 150 && !g_game.stage.header->galaxy) ||",
     "    if((m->void_ticks > (g_game.stage.header->galaxy ? 300 : 150) && (!g_game.stage.header->galaxy || (m->jumping && p->action != MA_STAR_LAUNCH && !g_mario_held))) ||"))

# quicksand (sink.h)
edit("player/mario.c",
     ("        p->ground_code = col_tri(hit.tri)->floor_code;\n        if(hit.attr & COL_DEATH){", "        p->ground_code = col_tri(hit.tri)->floor_code;\n        if(hit.attr & COL_DEATH && !sink_in(&hit)){"),
     ("    bool a_pressed = keys->pressed & KEY_A, b_pressed", "    bool a_pressed = (keys->pressed & KEY_A) && !sink_holds(keys->pressed & KEY_A), b_pressed"),
     ("static bool g_mario_held;\n", "static bool g_mario_held;\n#include \"player/sink.h\"\n"))
edit("game/game.c", ("    figure_update_transform(&game->player.figure);",
     "    v3 above = game->player.figure.position;                 // as deep in the sand as he is\n    if(sink_depth()) game->player.figure.position = v3_sub(above, v3_scale14(game->player.up, SINK_DEEP * sink_depth() / SINK_GONE));\n"
     "    figure_update_transform(&game->player.figure);\n    game->player.figure.position = above;"))

# a shell in Mario's hands pulls him through the water (finds.c)
edit("player/swim.c", ("    s->speed = fx_max(0, fx_min(s->spin > 0 ? G(70) : G(11.5), s->speed));", "    if(shell_swims()) s->speed = fx_min(fx_max(s->speed, G(12)) + G(0.3), G(20));\n    s->speed = fx_max(0, fx_min(s->spin > 0 ? G(70) : shell_swims() ? G(20) : G(11.5), s->speed));"))

# What only Honeyhive and Gusty Garden let work, in the new levels too (garden.c)
edit("levels/honeyhive/honeyhive.c",
     ("    if(a->type == OBJ_ROCKCREATOR || a->type == OBJ_ROCK) return false;\n", "    if(garden_kind(a->type)) return true;\n    if(a->type == OBJ_ROCKCREATOR || a->type == OBJ_ROCK) return false;\n"),
     ("    if(!honey_stage() && g_game.stage_index != STAGE_BUOYBASE) return;\n", "    if(!honey_stage() && g_game.stage_index != STAGE_BUOYBASE && !garden_kind(a->type)) return;\n"))
edit("main.c", ('#include "levels/gustygarden/dig_planets.c"\n', '#include "levels/gustygarden/dig_planets.c"\n#include "actors/objects/garden.c"\n'))

# what is fire in the original sets Mario alight like lava, and does not only push him back. A ghost cannot burn
edit("player/powers/enemy_fire.c", ("       p->action == MA_DEATH)\n        return false;", "       p->action == MA_DEATH || mario_power_mode() == 4)\n        return false;"))
edit("actors/enemies/fireball.c", ("        actor_hurt_mario(a, 1);", "        mario_receive_enemy_attack_fire(a->position);"))
edit("actors/bosses/kamella.c",
     ("            actor_hurt_mario(b, 1);\n", "            if(b->args[0] == 1) actor_hurt_mario(b, 1); else mario_receive_enemy_attack_fire(b->position);      // 1 turns into a shell\n"),
     # Her first version, too (kamella_first.c), and a figure of her made from the original (bosses.py)
     ("static const KamellaOwner* kamella_owner(const Actor* a){\n", """static bool kamella_is_first(void);
static bool kamella_last_round(void);
static int kamella_rail(const Actor* a);
static void kamella_move_begin(Actor* a);
static void kamella_scene_begin(Actor* a, int state);
static void kamella_move_think(Actor* a, int step);
static bool kamella_scene_tick(Actor* a, int step);
static void kamella_first_appears(Actor* a, int step);
static void kamella_last_scene(Actor* a, int step);
static const KamellaOwner* kamella_first_owner(const Actor* a);
static const KamellaOwner* kamella_owner(const Actor* a){
    if(kamella_is_first()) return kamella_first_owner(a);
"""),
     ("static void kameck_turtle_think(Actor* a){\n", "static v3 shell_aim(v3 from);\nstatic void kameck_turtle_think(Actor* a){\n"),
     ("            a->target = g_game.player.front;\n", "            a->target = shell_aim(a->position);\n"),
     ("    return a->state == KAMELLA_WAIT ||", "    return a->state == KAMELLA_MOVE || a->state == KAMELLA_WAIT ||"),
     ("KAMELLA_DAMAGE, g_kamella.round == 3 ?", "KAMELLA_DAMAGE, kamella_last_round() ?"), ("kamella_sound(g_kamella.round == 3 ? SFX_KAMELLA_LAST", "kamella_sound(kamella_last_round() ? SFX_KAMELLA_LAST"),
     ("    if(g_kamella.round == 3) audio_stop_music();", "    if(kamella_last_round()) audio_stop_music();"),
     ("    int rail = kamella_move_rails[g_kamella.round];", "    int rail = kamella_rail(a);"),
     ("    g_kamella.hops = 0;\n", "    if(kamella_is_first()){ kamella_move_begin(a); return; }\n    g_kamella.hops = 0;\n"),
     ("    g_game.camera.up = v3_direction14(v3_reject14(base.up, g_game.camera.front), base.up);\n", """    g_game.camera.up = v3_rotate_axis14(v3_direction14(v3_reject14(base.up, g_game.camera.front), base.up), g_game.camera.front, q.twist * FX_TAU / (360 * 256));
    int half = q.fovy * FX_TAU / (720 * 256);                     // as scenes.py does it
    g_kamella.lens = (int16_t)(1024 * 3 * fx_cos(half) / (4 * fx_max(fx_sin(half), 1)));
"""),
     ("static void kamella_children_set(Actor* a, int action){\n    if(g_game.scenario != 1) return;\n", "static void kamella_children_set(Actor* a, int action){\n    if(!kamella_is_first() && g_game.scenario != 1) return;\n"),
     ("            const KamellaChild* c = &kamella_children[i];\n", """            KamellaChild own = kamella_children[i];
            const KamellaChild* c = &own;
            if(kamella_is_first()){
                int rail = actor_stage_arg(a, 4 + i);
                if(rail < 0) continue;
                v3 at = rail_point(rail, 0);
                const StageObject* o = actor_stage_object(a);
                own.pos[0] = at.x; own.pos[1] = at.y; own.pos[2] = at.z; own.rail = (uint8_t)rail;
                memcpy(own.up, o->up, sizeof own.up); memcpy(own.front, o->front, sizeof own.front);
            }
"""),
     ("            kamella_demo_begin(a, KAMELLA_START, ANIM_BOSSKAMECK_START2);\n", "            kamella_scene_begin(a, KAMELLA_START);\n"),
     ("""        kamella_demo_pose(a, kamella_demo_start2, KAMELLA_DEMOBOSSKAMECKSTART2_DURATION);
        if(step == 60) kamella_sound(SFX_KAMELLA_APPEAR_VOICE);
        if(step == 155) kamella_sound(SFX_KAMELLA_APPEAR_END);
        if(step >= KAMELLA_DEMOBOSSKAMECKSTART2_DURATION){
            kamella_demo_end();
            kamella_barrier(a, true);
""", """        if(kamella_is_first()) kamella_first_appears(a, step);
        else if(step == 60) kamella_sound(SFX_KAMELLA_APPEAR_VOICE);
        else if(step == 155) kamella_sound(SFX_KAMELLA_APPEAR_END);
        if(kamella_scene_tick(a, step)){
            a->flags &= ~ACTOR_HIDDEN;
            kamella_demo_end();
            if(!kamella_is_first()) kamella_barrier(a, true);
"""),
     ("    case KAMELLA_HIDESTART:\n", "    case KAMELLA_MOVE:\n        kamella_move_think(a, step);\n        break;\n    case KAMELLA_HIDESTART:\n"),
     ("        if(step >= (g_kamella.round == 3 ? KAMELLA_DOWN_DURATION : KAMELLA_DAMAGE_DURATION)){\n            if(g_kamella.round == 3){\n", "        if(step >= (kamella_last_round() ? KAMELLA_DOWN_DURATION : KAMELLA_DAMAGE_DURATION)){\n            if(kamella_last_round()){\n"),
     ("                kamella_demo_begin(a, KAMELLA_DOWN, ANIM_BOSSKAMECK_DOWN2);\n", "                kamella_scene_begin(a, KAMELLA_DOWN);\n"),
     ("                    kamella_demo_begin(a, KAMELLA_POWERUP, ANIM_BOSSKAMECK_POWERUP2);\n", "                    kamella_scene_begin(a, KAMELLA_POWERUP);\n"),
     ("        kamella_demo_pose(a, kamella_demo_powerup2, KAMELLA_DEMOBOSSKAMECKPOWERUP2_DURATION);\n", "        bool over = kamella_scene_tick(a, step);\n"),
     ("        if(step >= KAMELLA_DEMOBOSSKAMECKPOWERUP2_DURATION){\n            kamella_children_set(a, 1);\n            kamella_demo_end();\n", """        if(over){
            kamella_children_set(a, 1);
            kamella_demo_end();
            if(kamella_is_first()){
                collectibles_pop(OBJ_STARBIT, a->position, a->up, 16);
                kamella_sound(SFX_KAMELLA_STAR_PIECE_BURST);
            }
"""),
     ("        kamella_demo_pose(a, kamella_demo_down2, KAMELLA_DEMOBOSSKAMECKDOWN2_DURATION);\n", "        over = kamella_scene_tick(a, step);\n        kamella_last_scene(a, step);\n"),
     ("        if(step >= KAMELLA_DEMOBOSSKAMECKDOWN2_DURATION){\n", "        if(over){\n"))
edit("actors/bosses/kamella.h", ("    KAMELLA_SUMMON\n", "    KAMELLA_SUMMON,\n    KAMELLA_MOVE\n"), ("    bool demo;\n", "    bool demo;\n    int16_t lens;             // how wide the scene's camera looks\n"),
     ("static void kamella_reset(void);\n", "static void kamella_reset(void);\nstatic int kamella_unclipped(const Actor* a);\nstatic int kamella_look(const Figure* f);\nstatic fx kamella_draw_extent(const Actor* a);\n"))
edit("cutscenes/kamella_demo.c", ("    g_kamella.demo = false;\n", "    g_kamella.demo = false;\n    scene_bars_away();\n"))
