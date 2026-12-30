#define ROW(name, dome, kind, stars, need, galaxy, ...) {name, dome, ROW_##kind, stars, need, galaxy, __VA_ARGS__}
static const GalaxyRow galaxy_table[GALAXY_ROWS] = {        // the order is that of DsSave.stars: only ever add at the end
    ROW("Gateway", 0, GRAND, 2, 0, GALAXY_GATEWAY, 0, 0),
    ROW("Good Egg", 1, GALAXY, 6, 1, GALAXY_GOODEGG, 1, 1),
    ROW("Honeyhive", 1, GALAXY, 6, 3, GALAXY_HONEYHIVE, 1, 1),
    ROW("Loopdeeloop", 1, GALAXY, 1, 5, GALAXY_LOOPDEELOOP, 0, 0),
    ROW("Flipswitch", 1, GALAXY, 1, 7, GALAXY_FLIPSWITCH, 0, 0),
    ROW("Bowser Jr.'s Robot Reactor", 1, GRAND, 1, 8, GALAXY_ROBOTREACTOR, 0, 0),
    ROW("Sweet Sweet", 1, HUNGRY, 1, 0, GALAXY_SWEETSWEET, 0, 0),
    ROW("Space Junk", 2, GALAXY, 6, 9, GALAXY_SPACEJUNK, 2, 1),
    ROW("Rolling Green", 2, GALAXY, 1, 11, GALAXY_ROLLINGGREEN, 0, 0),
    ROW("Battlerock", 2, GALAXY, 7, 12, GALAXY_BATTLEROCK, 3, 1),
    ROW("Bowser's Star Reactor", 2, GRAND, 1, 15, GALAXY_STARREACTOR, 0, 0),
    ROW("Hurry-Scurry", 2, GALAXY, 1, 18, GALAXY_HURRYSCURRY, 0, 0),
    ROW("Sling Pod", 2, HUNGRY, 1, 0, GALAXY_SLINGPOD, 0, 0),
    ROW("Beach Bowl", 3, GALAXY, 6, 16, GALAXY_BEACHBOWL, 3, 1),
    ROW("Bubble Breeze", 3, GALAXY, 1, 19, GALAXY_BUBBLEBREEZE, 0, 0),
    ROW("Ghostly", 3, GALAXY, 6, 20, GALAXY_GHOSTLY, 3, 2),
    ROW("Bowser Jr.'s Airship Armada", 3, GRAND, 1, 23, GALAXY_AIRSHIPARMADA, 0, 0),
    ROW("Buoy Base", 3, GALAXY, 2, 30, GALAXY_BUOYBASE, 0, 0),
    ROW("Drip Drop", 3, HUNGRY, 1, 0, GALAXY_DRIPDROP, 0, 0),
    ROW("Gusty Garden", 4, GALAXY, 6, 24, GALAXY_GUSTYGARDEN, 3, 1),
    ROW("Freezeflame", 4, GALAXY, 6, 26, GALAXY_FREEZEFLAME, 1, 1),
    ROW("Dusty Dune", 4, GALAXY, 7, 29, GALAXY_DUSTYDUNE, 3, 2),
    ROW("Bowser's Dark Matter Plant", 4, GRAND, 1, 33, GALAXY_DARKMATTER, 0, 0),
    ROW("Honeyclimb", 4, GALAXY, 1, 42, GALAXY_HONEYCLIMB, 0, 0),
    ROW("Bigmouth", 4, HUNGRY, 1, 0, GALAXY_BIGMOUTH, 0, 0),
    ROW("Gold Leaf", 5, GALAXY, 6, 34, GALAXY_GOLDLEAF, 3, 3),
    ROW("Sea Slide", 5, GALAXY, 6, 36, GALAXY_SEASLIDE, 1, 3),
    ROW("Toy Time", 5, GALAXY, 6, 40, GALAXY_TOYTIME, 6, 2),
    ROW("Bowser Jr.'s Lava Reactor", 5, GRAND, 1, 45, GALAXY_LAVAREACTOR, 0, 0),
    ROW("Bonefin", 5, GALAXY, 1, 55, GALAXY_BONEFIN, 0, 0),
    ROW("Sand Spiral", 5, HUNGRY, 1, 0, GALAXY_SANDSPIRAL, 0, 0),
    ROW("Deep Dark", 6, GALAXY, 6, 46, GALAXY_DEEPDARK, 2, 1),
    ROW("Dreadnought", 6, GALAXY, 6, 48, GALAXY_DREADNOUGHT, 3, 2),
    ROW("Matter Splatter", 6, GALAXY, 1, 50, GALAXY_MATTER, 0, 0),
    ROW("Melty Molten", 6, GALAXY, 6, 52, GALAXY_MELTYMOLTEN, 2, 3),
    ROW("Boo's Boneyard", 6, HUNGRY, 1, 0, GALAXY_BONEYARD, 0, 0),
    ROW("Snow Cap", 6, HUNGRY, 1, 0, GALAXY_SNOWCAP, 0, 0),
    ROW("Bowser's Galaxy Reactor", 7, GRAND, 1, 60, GALAXY_GALAXYREACTOR, 0, 0),
    ROW("Rolling Gizmo", 8, LATER, 1, 0, GALAXY_ROLLINGGIZMO, 0, 0),
    ROW("Loopdeeswoop", 8, LATER, 1, 0, GALAXY_LOOPDEESWOOP, 0, 0),
    ROW("Bubble Blast", 8, LATER, 1, 0, GALAXY_BUBBLEBLAST, 0, 0),
    ROW("Grand Finale", 8, LATER, 1, 0, -1, 0, 0),
};
#define ROW_BEACHBOWL 13
#define ROW_BUOYBASE 17
static const char* const dome_names[9] = {"", "Terrace", "Fountain", "Kitchen", "Bedroom", "Engine Room", "Garden", "Centre", "Trials"};
static const uint8_t grand_rows[7] = {0, 5, 10, 16, 22, 28, 37};
#define NEED_COMETS 13                                      // stars that bring the first comet

static DsSave g_save;                                       // the file that is played
static int g_save_index = -1;                               // -1: none chosen yet

static char g_notice[96];                                   // news for the lower screen
static uint32_t g_notice_until, g_notice_serial;
static void notice(const char* a, const char* b, const char* c){
    int n = 0;
    const char* parts[3] = {a, b, c};
    for(int i = 0; i < 3; i++)
        for(const char* p = parts[i]; *p && n < (int)sizeof g_notice - 1; p++) g_notice[n++] = *p;
    g_notice[n] = 0;
    g_notice_until = g_game.tick + 480;
    g_notice_serial++;
}

static bool bit_of(const uint8_t* bits, int i){ return bits[i >> 3] >> (i & 7) & 1; }
static void bit_set(uint8_t* bits, int i){ bits[i >> 3] |= (uint8_t)(1 << (i & 7)); }

static int row_of(int galaxy){
    for(int i = 0; i < GALAXY_ROWS; i++)
        if(galaxy >= 0 && galaxy_table[i].galaxy == galaxy) return i;
    return -1;
}
static unsigned row_stars(int row){                         // bit 0 = star 1
    int g = galaxy_table[row].galaxy;
    return g < 0 ? 0 : g_game.stars_collected[g] >> 1;
}
static bool row_has(int row, int star){ return row_stars(row) >> (star - 1) & 1; }

// The original's number of stars, times the share of the stars before it that the port has
static int need_here(int stars){
    int all = 0, here = 0;
    for(int i = 0; i < GALAXY_ROWS; i++){
        const GalaxyRow* r = &galaxy_table[i];
        if(r->kind > ROW_GRAND || r->need >= stars) continue;
        all += r->stars;
        if(r->galaxy >= 0) here += r->stars;
    }
    return all ? stars * here / all : 0;
}
static int grand_need(int n){                               // for the first n Grand Stars
    int need = 0;
    for(int i = 0; i < n; i++) need = fx_max(need, need_here(galaxy_table[grand_rows[i]].need));
    return need;
}
static bool grand_star(int n){                              // 1 to 7. One that cannot be had counts once its galaxy would be open
    int row = grand_rows[n - 1];
    return galaxy_table[row].galaxy >= 0 ? row_has(row, galaxy_table[row].stars) : g_game.stars_total >= grand_need(n);
}
static int progress_grand_stars(void){
    int n = 0;
    while(n < 7 && grand_star(n + 1)) n++;
    return n;
}
static bool progress_dome_open(int dome){
#ifdef TEST_MENU
    return true;
#endif
    if(progress_grand_stars() >= (dome ? dome : 1)) return true;
    for(int i = 0; i < GALAXY_ROWS; i++)                    // was open before the numbers changed
        if(galaxy_table[i].dome == dome && row_stars(i)) return true;
    return false;
}
static bool row_open(int row){
    const GalaxyRow* r = &galaxy_table[row];
    if(r->galaxy < 0) return false;
#ifdef TEST_MENU
    return true;
#endif
    if(row_stars(row) || bit_of(g_save.told, row)) return true;
    return r->kind <= ROW_GRAND && progress_dome_open(r->dome) && g_game.stars_total >= need_here(r->need) &&
           (row != ROW_BUOYBASE || row_has(ROW_BEACHBOWL, 1));
}
static bool progress_galaxy_open(int galaxy){ return galaxy >= 0 && row_open(row_of(galaxy)); }

static void number_text(char* to, int value){
    char digits[12];
    int n = 0, k = 0;
    do digits[n++] = (char)('0' + value % 10); while((value /= 10) && n < 11);
    while(n) to[k++] = digits[--n];
    to[k] = 0;
}
static void progress_dome_locked(int dome){
    static uint32_t serial;                                 // of this notice: once while Mario stands there
    if(g_game.tick < g_notice_until && g_notice_serial == serial) return;
    char text[24];
    int need = grand_need(dome);
    number_text(text, need);
    notice("The ", dome_names[dome], " is still closed.\nIt opens with ");
    int n = 0, k = 0;
    while(g_notice[n]) n++;
    while(text[k]) g_notice[n++] = text[k++];
    for(const char* p = need == 1 ? " Power Star." : " Power Stars."; *p; p++) g_notice[n++] = *p;
    g_notice[n] = 0;
    serial = g_notice_serial;
}

// --- Prankster Comets ------------------------------------------------------------------------------------------------------
// Each dome has a timetable. A comet stays until the comets move on: whenever Mario brings back a star, or for star bits.
#define N(row) (row)                                        // the comet of the galaxy's fourth mission
#define P(row) ((row) | 64)                                 // the purple one, its fifth
#define END 255
static const uint8_t timetable_1[] = {N(1), N(2), P(2), P(1), N(1), N(2), P(1), P(2), N(1), P(2), P(1), N(2), N(2), N(1), P(2), P(1), END};
static const uint8_t timetable_2[] = {N(7), P(7), N(9), P(9), P(7), N(9), N(7), P(9), N(7), P(7), N(9), P(9), N(7), N(9), P(7), P(9), END};
static const uint8_t timetable_3[] = {N(15), N(13), P(15), P(13), N(13), P(15), P(13), N(15), P(13), N(15), N(13), P(15), N(15), P(13), P(15), N(13), END};
static const uint8_t timetable_4[] = {N(21), N(19), N(20), P(19), N(21), N(19), P(21), P(19), N(21), P(20), P(21), N(19),
                                      N(20), P(19), P(20), N(21), N(20), P(19), P(21), P(20), N(19), N(20), P(21), P(20), END};
static const uint8_t timetable_5[] = {P(26), N(25), N(26), P(25), N(27), P(26), N(27), N(25), P(27), N(26), N(25), P(27),
                                      N(26), P(25), N(27), N(25), P(27), P(26), N(27), P(25), N(26), P(27), P(26), P(25), END};
static const uint8_t timetable_6[] = {P(32), P(31), N(32), N(34), P(32), P(34), N(31), P(32), P(31), P(32), N(34), P(31),
                                      N(32), P(34), N(31), N(34), N(32), N(31), P(34), N(32), N(34), P(31), P(34), N(31), END};
static const uint8_t* const timetables[6] = {timetable_1, timetable_2, timetable_3, timetable_4, timetable_5, timetable_6};
#undef N
#undef P

static bool comet_may_come(int entry){
    int row = entry & 63, purple = entry >> 6;
    const GalaxyRow* r = &galaxy_table[row];
    if(r->galaxy < 0 || row_has(row, purple ? 5 : 4) || !row_has(row, purple ? r->purple : r->comet)) return false;
    if(purple) return grand_star(7) && (row == 1 || row_has(1, 5));      // after the ending, the first one at Good Egg
    return true;
}
static bool comet_find(int dome, int* place){               // the next one from there that may come
    const uint8_t* t = timetables[dome];
    int n = 0;
    while(t[n] != END) n++;
    for(int i = 0; i < n; i++)
        if(comet_may_come(t[(*place + i) % n])){
            *place = (*place + i) % n;
            return true;
        }
    return false;
}
static bool comets_begun(void){ return bit_of(g_save.events, EVENT_COMETS); }

static void comets_move(void){
    bool begin = !comets_begun();
    if(begin && g_game.stars_total < need_here(NEED_COMETS)) return;
    for(int d = 0; d < 6; d++){
        int place = g_save.comets[d] >> 1, there = !begin && (g_save.comets[d] & 1);
        if(there) place++;                                  // off it goes
        there = !there && (!begin || d == 0);
        if(!comet_find(d, &place)) there = place = 0;
        g_save.comets[d] = (uint8_t)(place << 1 | there);
    }
    if(!begin || !(g_save.comets[0] & 1)) return;
    bit_set(g_save.events, EVENT_COMETS);
    notice("A Prankster Comet has come to the\n", galaxy_table[timetables[0][g_save.comets[0] >> 1] & 63].name, " Galaxy!");
}
static int row_comet(int row){
    for(int d = 0; d < 6; d++){
        int entry = timetables[d][g_save.comets[d] >> 1];
        if((g_save.comets[d] & 1) && (entry & 63) == row && comet_may_come(entry)) return entry >> 6 ? 5 : 4;
    }
    return 0;
}
static int progress_comet(int galaxy){
#ifdef TEST_MENU
    return 0;
#endif
    int row = row_of(galaxy);
    return row < 0 ? 0 : row_comet(row);
}
static void progress_star_taken(void){ comets_move(); }

// Back at the Observatory: which galaxies are new, one after the other
static void progress_tick(void){
#ifdef TEST_MENU
    return;
#endif
    if(g_game.tick % 16 || g_save_index < 0 || g_game.stage_index != STAGE_OBSERVATORY || g_game.scene != SCENE_PLAY || g_game.stage_tick < 90 ||
       g_game.tick < g_notice_until) return;
    for(int i = 0; i < GALAXY_ROWS; i++)
        if(row_open(i) && !bit_of(g_save.told, i)){
            bit_set(g_save.told, i);
            if(row_stars(i)) continue;
            notice(galaxy_table[i].name, " Galaxy has opened:\nenter the ", dome_names[galaxy_table[i].dome]);
            audio_play_effect(SFX_MENU_OPEN, 4);
            return;
        }
}

// --- save files ------------------------------------------------------------------------------------------------------------
enum { OPTION_NO_MUSIC = 1, OPTION_NO_SOUND = 2, OPTION_CAMERA = 4, OPTION_LUIGI = 16 };
#define DEFAULT_LIVES 4

static void progress_open(int file){
    g_save = *save_file(file);
    g_save_index = file;
    if(!g_save.used) g_save = (DsSave){.used = 1, .lives = DEFAULT_LIVES};
    g_game.stars_total = 0;
    for(int g = 0; g < GALAXY_COUNT; g++) g_game.stars_collected[g] = 0;
    for(int i = 0; i < GALAXY_ROWS; i++)
        if(galaxy_table[i].galaxy >= 0){
            g_game.stars_collected[galaxy_table[i].galaxy] = (uint32_t)g_save.stars[i] << 1;
            g_game.stars_total += __builtin_popcount(g_save.stars[i]);
        }
    g_game.lives = g_save.lives;
    g_game.star_bits = g_save.star_bits;
    g_game.coins = g_save.coins;
    bool silent = !(g_debug_options & DEBUG_MUSIC);         // as the file played before wanted it
    g_debug_options = (uint16_t)((g_debug_options | DEBUG_MUSIC | DEBUG_SOUND) & ~((g_save.options & OPTION_NO_MUSIC ? DEBUG_MUSIC : 0) |
                                                                                  (g_save.options & OPTION_NO_SOUND ? DEBUG_SOUND : 0)));
    if(!(g_debug_options & DEBUG_MUSIC)) audio_stop_music();
    else if(silent) audio_play_stage_music(game_stage_music());
    camera_set_zoom(&g_game.camera, g_save.options / OPTION_CAMERA % CAMERA_ZOOM_COUNT);
    g_luigi = g_save.options & OPTION_LUIGI;
    gx_player(g_luigi);
    g_notice_until = 0;
    hud_reset_counters(&g_game);
}

static void progress_store(void){
    if(g_save_index < 0) return;
    for(int i = 0; i < GALAXY_ROWS; i++)
        if(galaxy_table[i].galaxy >= 0) g_save.stars[i] = (uint8_t)row_stars(i);
    g_save.lives = g_game.lives;
    g_save.star_bits = g_game.star_bits;
    g_save.coins = g_game.coins;
    g_save.options = (uint8_t)((g_debug_options & DEBUG_MUSIC ? 0 : OPTION_NO_MUSIC) | (g_debug_options & DEBUG_SOUND ? 0 : OPTION_NO_SOUND) |
                               g_game.camera_zoom * OPTION_CAMERA | (g_luigi ? OPTION_LUIGI : 0));
    save_store(g_save_index, &g_save);
}
// Written when a star is new and at every level change
static void progress_store_when_due(void){
    static int stars = -1;
    if(stars == g_game.stars_total && !g_frame_had_load) return;
    stars = g_game.stars_total;
    progress_store();
}
static void progress_missed(void){ if(g_save.misses < 9999) g_save.misses++; }
static void progress_close(void){                           // back to the title
    progress_store();
    g_save_index = -1;
}
