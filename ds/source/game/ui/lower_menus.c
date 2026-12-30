// The menus of the lower screen: the pause menu, the list of stars, the galaxies of a dome.
// All are drawn into the game's 240x160 picture. The stylus works as in the other menus: the first tap points, the second chooses.
typedef struct { int16_t x, y, w, h; } Spot;

static uint8_t c_white[4], c_blue[4], c_gold[4], c_grey[4], c_red[4], c_card, c_card_lit, c_edge, c_edge_lit;
static void menu_colours(void){
    if(c_white[3]) return;
    for(int i = 1; i < 4; i++){                             // the edges of letters blend into the blue behind them
        c_white[i] = palette_nearest(4 + i * 9, 8 + i * 23 / 3, 14 + i * 17 / 3);
        c_blue[i] = palette_nearest(4 + i * 5, 8 + i * 7, 14 + i * 17 / 3);
        c_gold[i] = palette_nearest(4 + i * 9, 8 + i * 6, 14 - i * 3);
        c_grey[i] = palette_nearest(3 + i * 4, 5 + i * 4, 8 + i * 4);
        c_red[i] = palette_nearest(4 + i * 9, 8 + i * 2, 14 - i * 2);
    }
    c_card = palette_nearest(2, 5, 12);
    c_card_lit = palette_nearest(4, 11, 21);
    c_edge = palette_nearest(8, 14, 22);
    c_edge_lit = palette_nearest(31, 27, 8);
}

static void menu_fill(int x, int y, int w, int h, uint8_t colour){
    for(int j = fx_max(y, 0); j < y + h && j < 160; j++)
        for(int i = fx_max(x, 0); i < x + w && i < 240; i++) g_soft_frame[j * 240 + i] = colour;
}
static void menu_card(Spot s, bool lit){
    menu_fill(s.x + 1, s.y, s.w - 2, s.h, lit ? c_edge_lit : c_edge);
    menu_fill(s.x, s.y + 1, s.w, s.h - 2, lit ? c_edge_lit : c_edge);
    menu_fill(s.x + 1, s.y + 1, s.w - 2, s.h - 2, lit ? c_card_lit : c_card);
}
static int menu_text(int x, int y, const char* text, const uint8_t colours[4]){ return debug_text((uint16_t*)g_soft_frame, x, y, text, colours, 236); }
static int menu_number(int x, int y, int value, const uint8_t colours[4]){
    char text[12];
    number_text(text, value);
    return menu_text(x, y, text, colours);
}
static int menu_text_width(const char* text){
    int w = 0;
    for(; *text; text++) w += debug_font_advance[(*text < 32 || *text > 126 ? '?' : *text) - 32];
    return w;
}
static void menu_text_middle(Spot s, const char* text, const uint8_t colours[4]){
    menu_text(s.x + (s.w - menu_text_width(text)) / 2, s.y + (s.h - 11) / 2, text, colours);
}
static void menu_star(int x, int y, bool have){              // 9x9
    static const uint16_t full[9] = {0x010, 0x010, 0x038, 0x1FF, 0x0FE, 0x07C, 0x0FE, 0x0EE, 0x082};
    static const uint16_t rim[9] = {0x010, 0x010, 0x028, 0x1EF, 0x082, 0x044, 0x092, 0x0AA, 0x0C6};
    for(int j = 0; j < 9; j++)
        for(int i = 0; i < 9; i++)
            if((have ? full : rim)[j] >> (8 - i) & 1) menu_fill(x + i, y + j, 1, 1, have ? c_gold[3] : c_grey[2]);
}

static bool g_menu_wait;                                    // a new page came up under the stylus: nothing until it is lifted
// The touched one of these spots, or -1. *tapped: the stylus just came down.
static int menu_touch(const Spot* spots, int n, bool* tapped){
    *tapped = g_stylus.pressed;
    g_stylus.pressed = false;
    if(!g_stylus.down) g_menu_wait = false;
    if(g_menu_wait) *tapped = false;
    if(!g_stylus.down || g_menu_wait) return -1;
    int x = g_stylus.x / 15 - 8, y = g_stylus.y * 3 / 40 - 16;       // the picture stands in the middle of the screen
    for(int i = 0; i < n; i++)
        if(x >= spots[i].x && x < spots[i].x + spots[i].w && y >= spots[i].y && y < spots[i].y + spots[i].h) return i;
    return -1;
}
// Moves *at by the stylus. True: chosen.
static bool menu_pick(const Spot* spots, int n, int* at){
    bool tapped;
    int i = menu_touch(spots, n, &tapped);
    if(i < 0) return false;
    if(i == *at) return tapped;
    *at = i;
    audio_play_effect(SFX_MENU_MOVE, 1);
    return false;
}
static void menu_chosen(void){ audio_play_effect(SFX_MENU_SELECT, 4); }

// --- the galaxies of a dome, with their stars --------------------------------------------------------------------------------
#define DOME_LIST_Y 28
#define DOME_LIST_STEP 16
static int dome_rows(int dome, int rows[8]){
    int n = 0;
    for(int i = 0; i < GALAXY_ROWS && n < 8; i++)
        if(galaxy_table[i].dome == dome) rows[n++] = i;
    return n;
}
static int dome_list_galaxy(int dome, int at, int* count){
    int rows[8];
    *count = dome_rows(dome, rows);
    return galaxy_table[rows[at]].galaxy;
}
static Spot dome_row_spot(int i){ return (Spot){6, (int16_t)(DOME_LIST_Y + i * DOME_LIST_STEP), 228, DOME_LIST_STEP - 1}; }

static int lower_dome_tap(int dome){
    int rows[8], n = dome_rows(dome, rows);
    Spot spots[8];
    for(int i = 0; i < n; i++) spots[i] = dome_row_spot(i);
    bool tapped;
    int i = menu_touch(spots, n, &tapped);
    g_stylus.pressed = tapped;                              // for the caller, who takes it
    return i;
}

static void dome_draw(int dome, int lit){
    int rows[8], n = dome_rows(dome, rows);
    int x = menu_text(12, 9, "The ", c_white);
    menu_text(x, 9, dome_names[dome], c_white);
    menu_star(196, 10, true);
    menu_number(209, 9, g_game.stars_total, c_gold);
    for(int i = 0; i < n; i++){
        const GalaxyRow* r = &galaxy_table[rows[i]];
        Spot s = dome_row_spot(i);
        bool open = row_open(rows[i]);
        if(i == lit) menu_card(s, true);
        menu_text(s.x + 6, s.y + 2, r->name, open ? c_white : c_grey);
        if(open){
            int comet = row_comet(rows[i]);
            if(comet) menu_text(s.x + 104, s.y + 2, "Comet", comet == 5 ? c_red : c_gold);
            for(int k = 1; k <= r->stars; k++) menu_star(s.x + s.w - 2 - (r->stars - k + 1) * 11, s.y + 3, row_has(rows[i], k));
        } else {
            char text[24] = "not here yet";
            if(r->galaxy >= 0){
                int need = need_here(r->need);
                number_text(text, need);
                int k = 0;
                while(text[k]) k++;
                for(const char* p = need == 1 ? " star opens it" : " stars open it"; *p; p++) text[k++] = *p;
                text[k] = 0;
                if(g_game.stars_total >= need) memcpy(text, rows[i] == ROW_BUOYBASE ? "try Beach Bowl" : "dome is closed", 15);
            }
            menu_text(s.x + s.w - 6 - menu_text_width(text), s.y + 2, text, c_grey);
        }
    }
}

// --- pause menu --------------------------------------------------------------------------------------------------------------
enum { PAUSE_CONTINUE, PAUSE_STARS, PAUSE_MUSIC, PAUSE_SOUND, PAUSE_CAMERA, PAUSE_COMETS, PAUSE_PLAYER, PAUSE_LEAVE, PAUSE_QUIT };
static bool every_star(void);
static struct { int at, dome; bool stars, dirty; } g_pause;

static int pause_items(uint8_t items[8]){
    int n = 0;
    bool home = g_game.stage_index == STAGE_OBSERVATORY;
    items[n++] = PAUSE_CONTINUE;
    items[n++] = PAUSE_STARS;
    items[n++] = PAUSE_MUSIC;
    items[n++] = PAUSE_SOUND;
    items[n++] = PAUSE_CAMERA;
    if(home && comets_begun()) items[n++] = PAUSE_COMETS;
    if(home && (g_luigi || every_star())) items[n++] = PAUSE_PLAYER;      // the original gives Luigi a file of his own, after 120 stars
    if(!home) items[n++] = PAUSE_LEAVE;
    items[n++] = PAUSE_QUIT;
    return n;
}
static Spot pause_spot(int i){ return (Spot){10, (int16_t)(26 + i * 16), 220, 15}; }
static const Spot page_spots[2] = {{8, 140, 60, 17}, {172, 140, 60, 17}};

static void lower_pause_open(void){
    g_pause.at = 0;
    g_pause.stars = false;
    g_pause.dirty = g_menu_wait = true;
    g_pause.dome = 1;
}

static void pause_choose(int item){
    switch(item){
    case PAUSE_CONTINUE: g_game.scene = SCENE_PLAY; break;
    case PAUSE_STARS: g_pause.stars = g_menu_wait = true; break;
    case PAUSE_MUSIC:
        g_debug_options ^= DEBUG_MUSIC;
        if(g_debug_options & DEBUG_MUSIC) audio_play_stage_music(game_stage_music());
        else {
            audio_stop_music();
            audio_stop_sub_music();
        }
        break;
    case PAUSE_SOUND:
        g_debug_options ^= DEBUG_SOUND;
        if(!(g_debug_options & DEBUG_SOUND)) audio_stop_effects();
        break;
    case PAUSE_CAMERA: camera_set_zoom(&g_game.camera, (g_game.camera_zoom + 1) % CAMERA_ZOOM_COUNT); break;
    case PAUSE_COMETS:
        if(g_game.star_bits < PROGRESS_COMET_PRICE) break;
        g_game.star_bits -= PROGRESS_COMET_PRICE;
        comets_move();
        break;
    case PAUSE_PLAYER:
        g_luigi = !g_luigi;
        debug_start_level(STAGE_OBSERVATORY, 0);
        break;
    case PAUSE_LEAVE: debug_start_level(STAGE_OBSERVATORY, 0); break;
    case PAUSE_QUIT:
        g_game.scene = SCENE_TITLE;                         // ds_loop.c takes it from there
        break;
    }
}

static void lower_pause_tick(const KeyState* keys){
    bool yes = keys->pressed & KEY_A, back = keys->pressed & KEY_B;
    if(keys->pressed & KEY_START){
        g_game.scene = SCENE_PLAY;
        return;
    }
    if(g_pause.stars){
        int move = keys->pressed & (KEY_LEFT | KEY_UP | KEY_L) ? -1 : keys->pressed & (KEY_RIGHT | KEY_DOWN | KEY_R) ? 1 : 0;
        bool tapped;
        int i = menu_touch(page_spots, 2, &tapped);
        if(tapped && i >= 0) move = i ? 1 : -1;
        if(move){
            g_pause.dome = (g_pause.dome + 5 + move) % 6 + 1;
            g_pause.dirty = true;
            audio_play_effect(SFX_MENU_MOVE, 1);
        }
        if(back || yes){
            g_pause.stars = false;
            g_pause.dirty = true;
            menu_chosen();
        }
        return;
    }
    if(back){
        g_game.scene = SCENE_PLAY;
        return;
    }
    uint8_t items[8];
    int n = pause_items(items), at = g_pause.at;
    if(keys->pressed & (KEY_UP | KEY_DOWN)){
        at = (at + n + (keys->pressed & KEY_UP ? -1 : 1)) % n;
        audio_play_effect(SFX_MENU_MOVE, 1);
    }
    Spot spots[8];
    for(int i = 0; i < n; i++) spots[i] = pause_spot(i);
    if(menu_pick(spots, n, &at)) yes = true;
    if(at != g_pause.at || yes) g_pause.dirty = true;
    g_pause.at = at;
    if(yes){
        menu_chosen();
        pause_choose(items[at]);
    }
}

static void lower_pause_draw(uint8_t* page){
    hud_begin();
    hud_end();
    hud_set_fade(0, false);
    if(!g_pause.dirty || g_game.scene != SCENE_PAUSE) return;
    g_pause.dirty = false;
    g_panel_changed = true;
    menu_colours();
    panel_background();
    if(g_pause.stars){
        dome_draw(g_pause.dome, -1);
        for(int i = 0; i < 2; i++){
            menu_card(page_spots[i], false);
            menu_text_middle(page_spots[i], i ? "Next" : "Previous", c_white);
        }
        menu_text_middle((Spot){70, 140, 100, 17}, "B  Back", c_blue);
        return;
    }
    uint8_t items[8];
    int n = pause_items(items);
    const char* name = debug_stage_names[g_game.stage_index];
    menu_text(12, 9, name ? name : "Pause", c_white);
    menu_star(196, 10, true);
    menu_number(209, 9, g_game.stars_total, c_gold);
    for(int i = 0; i < n; i++){
        static const char* const words[] = {"Continue", "Stars", "Music", "Sound effects", "Camera", "Send the comets on", "Play as", "Leave the galaxy", "Save and quit"};
        Spot s = pause_spot(i);
        const char* value = NULL;
        menu_card(s, i == g_pause.at);
        menu_text(s.x + 8, s.y + 2, items[i] == PAUSE_LEAVE && level_has(LEVEL_HUB_ROOM) ? "Leave the dome" : words[items[i]], c_white);
        if(items[i] == PAUSE_MUSIC) value = g_debug_options & DEBUG_MUSIC ? "On" : "Off";
        if(items[i] == PAUSE_SOUND) value = g_debug_options & DEBUG_SOUND ? "On" : "Off";
        if(items[i] == PAUSE_CAMERA) value = debug_zoom_names[g_game.camera_zoom];
        if(items[i] == PAUSE_COMETS) value = "20 Star Bits";
        if(items[i] == PAUSE_PLAYER) value = g_luigi ? "Luigi" : "Mario";
        if(value) menu_text(s.x + s.w - 8 - menu_text_width(value), s.y + 2, value,
                            items[i] == PAUSE_COMETS && g_game.star_bits < PROGRESS_COMET_PRICE ? c_red : c_gold);
    }
}

#ifdef TEST_MENU
static void compare_panel(void);
static bool compare_changed(void);
#endif
// --- the lower screen while the galaxies of a dome are shown: false if it is something else ---------------------
static bool lower_scene_draw(bool again){
    static int shown = -1;
    int now = -1;
    if(g_game.scene == SCENE_GALAXY_SELECT || g_game.scene == SCENE_GALAXY_MAP){
        bool map = g_game.scene == SCENE_GALAXY_MAP;
        int dome = map ? 1 : g_dome_list.dome, lit = map ? (g_galaxy_map.selected >= 0 ? g_galaxy_map.selected : g_galaxy_map.pointed) : g_dome_list.at;
        now = 0x20000 | map << 12 | dome << 8 | (lit & 255);
        if(now == shown && !again) return true;
        menu_colours();
        panel_background();
        dome_draw(dome, lit);
        menu_text(12, 145, "A or second tap  Go there     B  Back", c_blue);
    }
#ifdef TEST_MENU
    else if(g_game.scene == SCENE_COMPARE){
        now = 0x30000;
        if(now == shown && !again && !compare_changed()) return true;
        compare_panel();
    }
#endif
    shown = now;
    if(now >= 0) screen_panel(g_soft_frame);
    return now >= 0;
}

// --- films -----------------------------------------------------------------------------------------------------------------
// In the original's order (Petari: StorySequenceExecutor). START goes on to the next one.
static void films_before(int stage){
    if(stage != STAGE_GALAXYREACTOR || g_save_index < 0 || bit_of(g_save.events, EVENT_FINAL_FILM)) return;
    bit_set(g_save.events, EVENT_FINAL_FILM);
    audio_stop_music();
    gx_stage_drop();
    film_play("FinalBattle");
}
static bool every_star(void){
    for(int i = 0; i < GALAXY_ROWS; i++)
        if(galaxy_table[i].galaxy >= 0 && __builtin_popcount(row_stars(i)) < galaxy_table[i].stars) return false;
    return true;
}
static bool films_ending(void){
    progress_store();
    audio_stop_music();
    gx_stage_drop();
    bool any = film_play("EpilogueA");
    any |= film_play("EndingA");
    any |= film_play("Credits");
    if(every_star()) any |= film_play("EndingB");
    if(!any) return false;
    g_game.scene = SCENE_TITLE;
    return true;
}
