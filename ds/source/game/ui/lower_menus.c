// The menus of the lower screen: save files after the title, the pause menu, the list of stars, the galaxies of a dome.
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

// --- title and save files --------------------------------------------------------------------------------------------------
enum { TITLE_LOGO, TITLE_FILES, TITLE_COPY_FROM, TITLE_COPY_TO, TITLE_DELETE, TITLE_SURE };
static struct {
    uint8_t page, back;                                     // back: the page that TITLE_SURE was asked from
    int at, from, to;                                       // files 0 to 5, then the two buttons
    bool dirty, logo;
    uint8_t leaving;                                        // frames until the game goes on
} g_title = {.dirty = true};
static const Spot file_spots[SAVE_FILES + 2] = {{8, 24, 108, 34}, {124, 24, 108, 34}, {8, 62, 108, 34}, {124, 62, 108, 34},
                                                {8, 100, 108, 34}, {124, 100, 108, 34}, {8, 139, 108, 17}, {124, 139, 108, 17}};

static void title_page(int page, int at){
    if(page != g_title.page) g_menu_wait = true;
    g_title.page = (uint8_t)page;
    g_title.at = at;
    g_title.dirty = true;
}

static void lower_title_tick(const KeyState* keys){
    if(g_title.leaving){                                    // the logo goes before its colours do
        if(--g_title.leaving) return;
        g_title.page = TITLE_LOGO;
        g_title.dirty = true;
        g_game.scene = SCENE_PLAY;
        g_game.stage_tick = 0;
        return;
    }
    if(g_save_index >= 0) progress_close();                 // the game was over
    bool yes = keys->pressed & (KEY_A | KEY_START), back = keys->pressed & KEY_B;
    int at = g_title.at;
    if(g_title.page == TITLE_LOGO){
        bool tapped;
        menu_touch(NULL, 0, &tapped);
        if(!yes && !tapped) return;
        menu_chosen();
        title_page(TITLE_FILES, save_last());
        return;
    }
    if(g_title.page == TITLE_SURE){
        int spot = at - SAVE_FILES;
        if(keys->pressed & (KEY_LEFT | KEY_RIGHT)) spot ^= 1;
        if(menu_pick(file_spots + SAVE_FILES, 2, &spot)) yes = true;
        if(spot + SAVE_FILES != at) title_page(TITLE_SURE, spot + SAVE_FILES);
        if(yes && spot == 0){
            static const DsSave empty;
            DsSave data = g_title.back == TITLE_DELETE ? empty : *save_file(g_title.from);
            save_store(g_title.to, &data);
            menu_chosen();
            title_page(TITLE_FILES, g_title.to);
        } else if(yes || back){
            menu_chosen();
            title_page(TITLE_FILES, g_title.to);
        }
        return;
    }
    int spots = g_title.page == TITLE_FILES ? SAVE_FILES + 2 : SAVE_FILES;
    if(keys->pressed & (KEY_LEFT | KEY_RIGHT)) at ^= 1;
    if(keys->pressed & KEY_UP) at = (at + spots - 2) % spots;
    if(keys->pressed & KEY_DOWN) at = (at + 2) % spots;
    if(at != g_title.at) audio_play_effect(SFX_MENU_MOVE, 1);
    if(menu_pick(file_spots, spots, &at)) yes = true;
    if(at != g_title.at) title_page(g_title.page, at);
    if(back){
        menu_chosen();
        title_page(g_title.page == TITLE_FILES ? TITLE_LOGO : TITLE_FILES, at);
        return;
    }
    if(!yes) return;
    bool used = at < SAVE_FILES && save_file(at)->used;
    switch(g_title.page){
    case TITLE_FILES:
        menu_chosen();
        if(at >= SAVE_FILES){
            title_page(at == SAVE_FILES ? TITLE_COPY_FROM : TITLE_DELETE, save_last());
            return;
        }
        save_play(at);
        progress_open(at);
        progress_store();
        g_title.leaving = 4;
        return;
    case TITLE_COPY_FROM:
        if(!used) return;
        menu_chosen();
        g_title.from = at;
        title_page(TITLE_COPY_TO, at ^ 1);
        return;
    case TITLE_COPY_TO:
        if(at == g_title.from) return;
        menu_chosen();
        g_title.to = at;
        if(used){
            g_title.back = TITLE_COPY_TO;
            title_page(TITLE_SURE, SAVE_FILES + 1);
        } else {
            DsSave data = *save_file(g_title.from);
            save_store(at, &data);
            title_page(TITLE_FILES, at);
        }
        return;
    case TITLE_DELETE:
        if(!used) return;
        menu_chosen();
        g_title.to = at;
        g_title.back = TITLE_DELETE;
        title_page(TITLE_SURE, SAVE_FILES + 1);
        return;
    }
}

static int save_stars(const DsSave* s){
    int n = 0;
    for(unsigned i = 0; i < sizeof s->stars; i++) n += __builtin_popcount(s->stars[i]);
    return n;
}

static void title_draw(void){
    menu_colours();
    panel_background();
    if(g_title.page == TITLE_LOGO){
        menu_text_middle((Spot){0, 60, 240, 12}, "Super Mario Galaxy", c_white);
        menu_text_middle((Spot){0, 84, 240, 12}, "Touch the screen or press A", c_blue);
    } else {
        static const char* const heads[] = {"", "Choose a file", "Copy which file?", "Copy it to which file?", "Delete which file?", ""};
        if(g_title.page == TITLE_SURE){
            char text[48];
            int n = 0;
            for(const char* p = g_title.back == TITLE_DELETE ? "Delete file " : "Write over file "; *p; p++) text[n++] = *p;
            text[n++] = (char)('1' + g_title.to);
            for(const char* p = "? Its stars will be lost."; *p; p++) text[n++] = *p;
            text[n] = 0;
            menu_text(10, 8, text, c_gold);
        } else menu_text(10, 8, heads[g_title.page], c_white);
        for(int i = 0; i < SAVE_FILES; i++){
            Spot s = file_spots[i];
            const DsSave* f = save_file(i);
            bool asked = g_title.page == TITLE_SURE && i == g_title.to;
            menu_card(s, i == g_title.at || asked);
            int x = menu_text(s.x + 7, s.y + 5, "File ", c_white);
            menu_number(x, s.y + 5, i + 1, c_white);
            if(!f->used){
                menu_text(s.x + 7, s.y + 18, "New game", c_blue);
                continue;
            }
            menu_star(s.x + 72, s.y + 6, true);
            menu_number(s.x + 85, s.y + 5, save_stars(f), c_gold);
            x = menu_text(s.x + 7, s.y + 18, "Lives ", c_blue);
            menu_number(x, s.y + 18, f->lives, c_white);
            x = menu_text(s.x + 54, s.y + 18, "Bits ", c_blue);
            menu_number(x, s.y + 18, f->star_bits, c_white);
        }
        if(g_title.page == TITLE_FILES || g_title.page == TITLE_SURE)
            for(int i = SAVE_FILES; i < SAVE_FILES + 2; i++){
                static const char* const words[2][2] = {{"Copy", "Delete"}, {"Yes", "No"}};
                menu_card(file_spots[i], i == g_title.at);
                menu_text_middle(file_spots[i], words[g_title.page == TITLE_SURE][i - SAVE_FILES], c_white);
            }
        else menu_text(10, 143, "B  Back", c_blue);
    }
    if(!save_ready() && g_title.page == TITLE_LOGO)
        panel_lines(10, 130, save_newer() ? "The saved games are from a later version:\nthis one does not change them"
                                          : "No SD card access:\nprogress is lost when the DS is switched off", c_red);
}

// The original's logo on the upper screen: tools/title.py. Its pixels have the sprite memory that the GBA does not have.
extern const uint8_t title_logo[];
static void lower_title_draw_hud(void){
    static int sprites;
    static struct { int16_t x; uint8_t y, palette; } at[32];
    if(g_title.leaving) return;
    if(!g_title.logo){
        static uint8_t block[512] __attribute__((aligned(4)));
        const uint8_t* from = title_logo;
        rom_read(&sprites, from, 4);
        rom_read(at, from + 4, (uint32_t)sprites * 4);
        from += 4 + sprites * 4;
        rom_read(block, from, 512);
        for(int i = 0; i < 256; i++) OBJ_PALETTE[i] = ((uint16_t*)block)[i];
        from += 512;
        for(int s = 0; s < sprites; s++, from += 512){
            rom_read(block, from, 512);
            for(int i = 0; i < 256; i++) ((volatile uint16_t*)0x06400000)[s * 256 + i] = ((uint16_t*)block)[i];
        }
        g_title.logo = true;
    }
    int left = 40 - g_game.scene_timer, drop = left > 0 ? left * left * 130 / 1600 : 0;      // it comes down from above
    for(int i = 0; i < sprites; i++){
        int y = at[i].y - (at[i].y < 150 ? drop : 0);
        if(y <= -32) continue;
        g_oam[g_oam_count++] = (OamEntry){(uint16_t)(y & 255), (uint16_t)((at[i].x & 511) | 2 << 14), (uint16_t)(i * 16 | at[i].palette << 12), 0};
    }
}
static void lower_title_release(void){
    if(!g_title.logo) return;
    g_title.logo = false;
    const uint16_t* colours = (const uint16_t*)hud_palette;
    for(uint32_t i = 0; i < hud_palette_SIZE / 2; i++) OBJ_PALETTE[i] = colours[i];
    for(int i = 0; i < SLOT_COUNT; i++) g_hud.slot_art[i] = -1;
}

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
enum { PAUSE_CONTINUE, PAUSE_STARS, PAUSE_MUSIC, PAUSE_SOUND, PAUSE_CAMERA, PAUSE_COMETS, PAUSE_LEAVE, PAUSE_QUIT };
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
    if(!home) items[n++] = PAUSE_LEAVE;
    items[n++] = PAUSE_QUIT;
    return n;
}
static Spot pause_spot(int i){ return (Spot){10, (int16_t)(27 + i * 18), 220, 17}; }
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
    case PAUSE_LEAVE: debug_start_level(STAGE_OBSERVATORY, 0); break;
    case PAUSE_QUIT:
        progress_close();
        game_load_stage(STAGE_OBSERVATORY, 0, 0);
        title_page(TITLE_LOGO, 0);
        g_game.scene = SCENE_TITLE;
        g_game.scene_timer = 0;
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
        static const char* const words[] = {"Continue", "Stars", "Music", "Sound effects", "Camera", "Send the comets on", "Leave the galaxy", "Save and quit"};
        Spot s = pause_spot(i);
        const char* value = NULL;
        menu_card(s, i == g_pause.at);
        menu_text(s.x + 8, s.y + 3, items[i] == PAUSE_LEAVE && level_has(LEVEL_HUB_ROOM) ? "Leave the dome" : words[items[i]], c_white);
        if(items[i] == PAUSE_MUSIC) value = g_debug_options & DEBUG_MUSIC ? "On" : "Off";
        if(items[i] == PAUSE_SOUND) value = g_debug_options & DEBUG_SOUND ? "On" : "Off";
        if(items[i] == PAUSE_CAMERA) value = debug_zoom_names[g_game.camera_zoom];
        if(items[i] == PAUSE_COMETS) value = "20 Star Bits";
        if(value) menu_text(s.x + s.w - 8 - menu_text_width(value), s.y + 3, value,
                            items[i] == PAUSE_COMETS && g_game.star_bits < PROGRESS_COMET_PRICE ? c_red : c_gold);
    }
}

// --- the lower screen while the title or the galaxies of a dome are shown: false if it is something else ---------------------
static bool lower_scene_draw(bool again){
    static int shown = -1;
    int now = -1;
    if(g_game.scene == SCENE_TITLE){
        now = 0x10000;
        if(now == shown && !again && !g_title.dirty) return true;
        title_draw();
        g_title.dirty = false;
    } else if(g_game.scene == SCENE_GALAXY_SELECT || g_game.scene == SCENE_GALAXY_MAP){
        bool map = g_game.scene == SCENE_GALAXY_MAP;
        int dome = map ? 1 : g_dome_list.dome, lit = map ? (g_galaxy_map.selected >= 0 ? g_galaxy_map.selected : g_galaxy_map.pointed) : g_dome_list.at;
        now = 0x20000 | map << 12 | dome << 8 | (lit & 255);
        if(now == shown && !again) return true;
        menu_colours();
        panel_background();
        dome_draw(dome, lit);
        menu_text(12, 145, "A or second tap  Go there     B  Back", c_blue);
    }
    shown = now;
    if(now >= 0) screen_panel(g_soft_frame);
    return now >= 0;
}
