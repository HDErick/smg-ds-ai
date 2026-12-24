"""Small DS edits in the copied game sources: usage patch_game.py <copy of smg-gba/src>
Every edit must match exactly once, so a changed upstream file stops the build instead of being patched wrongly."""
import os, sys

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

# --- the title camera circles Mario: the observatory's own camera used to undo each turn -------------------------------
edit("game/game.c",
     ('''    game->camera.heading =
        v3_rotate_axis14(game->camera.heading, game->camera.smooth_up, fx_mul(dt, FXC(0.25f)));
    KeyState none = {0};
    camera_update(dt, &none);
''', '''    KeyState none = {0};
    title_turn_undo(&game->camera);
    camera_update(dt, &none);
    s_title_turn += TITLE_SPEED;
    if(s_title_turn > FX_PI) s_title_turn -= 2 * FX_PI;
    title_turn_apply(&game->camera);
'''),
     ("static void title_camera(fx dt,", '''#ifndef TITLE_SPEED
#define TITLE_SPEED 1                    // 1/256 radian a frame: once around in 27 seconds
#endif
static fx s_title_turn;
static Camera s_title_unturned;          // the follow camera builds on its last position, so it gets that back
static v3 s_title_left_at;

static void title_turn_undo(Camera* c){
    if(!s_title_turn) return;
    if(v3_length_squared64(v3_sub(c->position, s_title_left_at))) s_title_turn = 0;       // moved by a level change
    else *c = s_title_unturned;
}

static void title_turn_apply(Camera* c){
    s_title_unturned = *c;
    v3 up = g_game.player.up, centre = v3_add(g_game.player.figure.position, v3_scale14(up, C_BODY_HEIGHT));
    v3 out = v3_rotate_axis14(v3_sub(c->position, centre), up, s_title_turn);
    RayHit hit;
    if(collision_ray(centre, v3_add(centre, out), &hit, COL_NO_CAMERA)) out = v3_scale14(v3_sub(hit.point, centre), R14(0.9f));
    c->position = s_title_left_at = v3_add(centre, out);
    c->target = v3_add(centre, v3_rotate_axis14(v3_sub(c->target, centre), up, s_title_turn));
    c->front = v3_direction14(v3_rotate_axis14(c->front, up, s_title_turn), c->front);
    c->up = v3_tangent14(up, c->front, c->up);
    camera_update_angles(c);
}

static void title_camera(fx dt,'''),
     ("    camera_manual_prepare(held, pressed, manual_allowed);\n", "    title_turn_undo(&game->camera);\n    camera_manual_prepare(held, pressed, manual_allowed);\n"),
     ("    level_after_camera();\n    scenario_intro_camera();\n", '''    if(s_title_turn){                    // after the title: back behind Mario within a second
        s_title_turn -= s_title_turn / 12 + (s_title_turn > 0 ? 1 : -1);
        if(s_title_turn) title_turn_apply(&game->camera);
    }
    level_after_camera();
    scenario_intro_camera();
'''))

# --- the stylus is the star pointer -----------------------------------------------------------------------------------
edit("ui/pointer.c",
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
     ("bool pull = can && !rail_flight &&", "bool pull = can && !touch && !rail_flight &&"),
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
p = os.path.join(ROOT, "ui/talk.c"); s = open(p, encoding="utf-8").read()     # talking stays possible with the stylus down
if s.count("pointer_active()") != 5: sys.exit("ui/talk.c: pointer_active() used %d times" % s.count("pointer_active()"))
open(p, "w", encoding="utf-8", newline="\n").write(s.replace("pointer_active()", "(pointer_active() && !pointer_by_stylus())"))

# In the menus the first tap points and a tap on what is already pointed at chooses it.
edit("game/galaxy_map.c",
     ("static void galaxy_map_point_move(const KeyState* keys){\n", '''static bool galaxy_map_tap(void){
    if(!g_stylus.down) return false;
    int best = -1, nearest = 40 * 40;
    for(int i = 0; i < AD_MINI_COUNT; i++){
        int x, y;
        int32_t z;
        if(!galaxy_map_project(galaxy_map_galaxy_position(i), &x, &y, &z)) continue;
        int dx = x - (g_stylus.x >> 4), dy = y - (g_stylus.y >> 4), d = dx * dx + dy * dy;
        if(d < nearest){ nearest = d; best = i; }
    }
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

# --- objects are drawn as far as the game loads them -------------------------------------------------------------------
edit("game/state.c",
     ("{FXC(0.75f), true, 28000, 38, true, 16, 5000, FXC(80.0f), 8, 1600}", "{FXC(0.75f), true, 28000, 38, true, 16, 5200, FXC(82.0f), 8, 1600}"),
     ("{FXC(0.5f), true, 14000, 19, true, 10, 3200, FXC(50.0f), 6, 640}", "{FXC(0.5f), true, 14000, 19, true, 16, 5200, FXC(82.0f), 8, 1400}"))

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
