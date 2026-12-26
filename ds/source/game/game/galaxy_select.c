// The galaxies of the domes that have no room of their own yet: a list on the lower screen, the name of the chosen one above.
static struct { int dome, at; } g_dome_list;
static int dome_list_galaxy(int dome, int at, int* count);  // GALAXY_... of a row or -1

static void galaxy_select_open(int dome){
    Game* game = &g_game;
    game->scene = SCENE_GALAXY_SELECT;
    game->scene_timer = 0;
    g_dome_list.dome = dome ? dome : 1;
    g_dome_list.at = 0;
    int n;
    dome_list_galaxy(g_dome_list.dome, 0, &n);
    for(int i = n - 1; i >= 0; i--)
        if(progress_galaxy_open(dome_list_galaxy(g_dome_list.dome, i, &n))) g_dome_list.at = i;
    audio_play_effect(SFX_MENU_OPEN, 4);
}

static void galaxy_select_tick(const KeyState* keys){
    Game* game = &g_game;
    int n, at = g_dome_list.at;
    bool chosen = keys->pressed & (KEY_A | KEY_START);
    dome_list_galaxy(g_dome_list.dome, 0, &n);
    if(keys->pressed & (KEY_LEFT | KEY_RIGHT | KEY_UP | KEY_DOWN)) at = (at + n + (keys->pressed & (KEY_LEFT | KEY_UP) ? -1 : 1)) % n;
    int touched = lower_dome_tap(g_dome_list.dome);
    if(touched >= 0){
        if(touched == at && g_stylus.pressed) chosen = true;
        at = touched;
    }
    g_stylus.pressed = false;
    if(at != g_dome_list.at) audio_play_effect(SFX_MENU_MOVE, 1);
    g_dome_list.at = at;
    int galaxy = dome_list_galaxy(g_dome_list.dome, at, &n);
    if(keys->pressed & KEY_B){
        game->scene = SCENE_PLAY;
        game_reload_keep_health(STAGE_OBSERVATORY, 1, 0);
    } else if(chosen && progress_galaxy_open(galaxy)){
        audio_play_effect(SFX_MENU_SELECT, 4);
        game_open_missions(galaxy);
    }
}

static void galaxy_select_draw_hud(void){
    int n, galaxy = dome_list_galaxy(g_dome_list.dome, g_dome_list.at, &n);
    if(!progress_galaxy_open(galaxy)) return;
    const HudArt* a = &hud_arts[galaxies[galaxy].plate_art];
    hud_art(galaxies[galaxy].plate_art, 120 - a->w / 2, HUD_PLATE_CY - a->h / 2 - ((g_game.tick >> 3) & 1), SLOT_GALAXY);
}

static const GameScene galaxy_select_scene = {.tick = galaxy_select_tick, .draw_hud = galaxy_select_draw_hud};
