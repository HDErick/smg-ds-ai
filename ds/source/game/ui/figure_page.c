// Test ROM only: every figure in up to four versions, large on the upper screen, to choose which one the game gets.
// The choices go to the SD card as figures.json, the file that tools/objects.py reads; START lists them, for games without a card.
typedef struct {                                             // as written by compare() in tools/objects.py
    const uint8_t* figure;
    const char* name;
    GxVersion version[3];                                    // rounder, original, detailed: an object of 0 = there is none
    const uint8_t* colours;
    const char* doubt[3];                                    // what speaks against it, or NULL
    const uint8_t* const* more;                              // the rest of a figure that the game has in pieces
    uint16_t triangles[4];
    uint8_t kilobytes[4], built, more_n, pad[2];                     // built: the version this ROM uses
} CompareFigure;
extern const uint32_t compare_figure_n;
extern const CompareFigure compare_figures[];
#define COMPARE_MOST 255
#define COMPARE_FILE "fat:/figures.json"
static const char* const compare_names[4] = {"GBA", "Rounder", "Original", "Detailed"};
static const char* const compare_keys[4] = {"gba", "rounded", "original", "detailed"};
enum { LOOK_ONE, LOOK_ALL, LOOK_FAR, LOOKS };                // one large, all versions, all as small as in play
static struct {
    CompareFigure now;
    int count, at, version, clip, clips, turn, tilt, look, list;      // turn and tilt: 8192 = once around
    fx frame, size, middle;
    uint32_t still, last_x, last_y;
    bool dirty, open, card, listed, dragged;
    uint8_t choice[COMPARE_MOST];                            // 1 + version, 0 = as it is
    uint8_t repeat, fresh;                                   // fresh: frames until its colours are in
} g_compare;

// How large it is in this animation: a few poses of it, or as it stands
static void compare_clip(int clip){
    FigureHeader h;
    static int16_t p[FIGURE_MAX_POINTS][3];
    const FigureHeader* model = (const FigureHeader*)g_compare.now.figure;
    rom_read(&h, model, sizeof h);
    AnimClip c = {.key_count = 1, .ticks_per_key = 1};
    if(h.clip_count) rom_read(&c, &figure_clips(model)[clip], sizeof c);
    int32_t low = 32767, high = -32768, most = 1;
    for(int i = 0; i < 4; i++){
        const void* pose = h.clip_count ? figure_clip_pose(model, clip, c.key_count * c.ticks_per_key * i * FX_ONE / 4) : (const uint8_t*)model + h.points;
        rom_read(p, model_resolve_pose(pose, 4), h.point_count * 6u);
        for(int k = 0; k < h.point_count; k++){
            low = fx_min(low, p[k][2]); high = fx_max(high, p[k][2]);
            for(int a = 0; a < 2; a++) most = fx_max(most, fx_abs(p[k][a]) * 2);
        }
        if(!h.clip_count) break;
    }
    for(int i = 0; i < g_compare.now.more_n; i++){
        const FigureHeader* piece;
        rom_read(&piece, &g_compare.now.more[i], sizeof piece);
        FigureHeader m;
        rom_read(&m, piece, sizeof m);
        rom_read(p, model_resolve_pose((const uint8_t*)piece + m.points, 4), m.point_count * 6u);
        for(int k = 0; k < m.point_count; k++){
            low = fx_min(low, p[k][2]); high = fx_max(high, p[k][2]);
            for(int a = 0; a < 2; a++) most = fx_max(most, fx_abs(p[k][a]) * 2);
        }
    }
    g_compare.size = fx_max(most, high - low);
    g_compare.middle = (high + low) / 2;
    g_compare.clips = h.clip_count;
    g_compare.clip = clip;
    g_compare.frame = 0;
    g_compare.dirty = true;
}
static void compare_show(int at){
    int n = g_compare.count;
    g_compare.at = (at % n + n) % n;
    rom_read(&g_compare.now, &compare_figures[g_compare.at], sizeof g_compare.now);
    compare_clip(0);
    gx_version_colours(g_compare.now.colours);
    int v = g_compare.choice[g_compare.at] ? g_compare.choice[g_compare.at] - 1 : g_compare.now.built;
    g_compare.version = v;
    g_compare.fresh = 3;
    g_compare.dirty = true;
}
static bool compare_there(int version){ return !version || g_compare.now.version[version - 1].object; }

#define COMPARE_TEXT 12288             // only borrowed: held for good, it is missing in the largest levels

static bool compare_read_choices(void){
    char* text = gx_alloc(COMPARE_TEXT);
    if(!text) return false;
    g_compare.card = save_text_read(COMPARE_FILE, text, COMPARE_TEXT);
    for(int i = 0; i < g_compare.count; i++){
        CompareFigure f;
        char name[40] = "\"";
        rom_read(&f, &compare_figures[i], sizeof f);
        rom_read(name + 1, f.name, 32);
        name[33] = 0;
        int n = strlen(name);
        name[n] = '"'; name[n + 1] = 0;
        const char* at = strstr(text, name);
        if(!at) continue;
        at += n + 1;
        while(*at && *at != '"') at++;
        for(int v = 0; v < 4 && *at; v++){
            int k = strlen(compare_keys[v]);
            if(!strncmp(at + 1, compare_keys[v], k) && at[1 + k] == '"') g_compare.choice[i] = v + 1;
        }
    }
    free(text);
    return true;
}
static void compare_write_choices(void){
    g_compare.card = false;
    char* text = g_compare.open ? gx_alloc(COMPARE_TEXT) : NULL;      // never over a file that could not be read
    if(!text) return;
    int n = 0;
    const char* gap = "{\n";
    for(int i = 0; i < g_compare.count && n < COMPARE_TEXT - 80; i++){
        if(!g_compare.choice[i]) continue;
        CompareFigure f;
        char name[33] = "";
        rom_read(&f, &compare_figures[i], sizeof f);
        rom_read(name, f.name, 32);
        const char* parts[] = {gap, "  \"", name, "\": \"", compare_keys[g_compare.choice[i] - 1], "\""};
        for(unsigned k = 0; k < sizeof parts / sizeof *parts; k++)
            for(const char* c = parts[k]; *c; c++) text[n++] = *c;
        gap = ",\n";
    }
    if(!n) text[n++] = '{';
    text[n++] = '\n'; text[n++] = '}'; text[n++] = '\n'; text[n] = 0;
    g_compare.card = save_text_write(COMPARE_FILE, text);
    free(text);
}

static void compare_open(void){
    g_game.scene = SCENE_COMPARE;
    g_menu_wait = true;
    g_compare.list = -1;
    if(!g_compare.open){
        g_compare.count = fx_min(compare_figure_n, COMPARE_MOST);
        g_compare.open = compare_read_choices();
    }
    g_compare.turn = 700;
    g_compare.tilt = 450;
    compare_show(g_compare.at);
}

static const Spot compare_cards[4] = {{4, 22, 56, 47}, {63, 22, 56, 47}, {122, 22, 56, 47}, {181, 22, 55, 47}};
static void compare_tick(const KeyState* keys){
    if(g_compare.list >= 0){
        if(keys->pressed & (KEY_B | KEY_START)) g_compare.list = -1;
        else if(keys->pressed & (KEY_A | KEY_RIGHT | KEY_DOWN)) g_compare.list++;
        else if((keys->pressed & (KEY_LEFT | KEY_UP)) && g_compare.list) g_compare.list--;
        else return;
        g_compare.dirty = true;
        return;
    }
    if(keys->pressed & KEY_B){
        g_game.scene = SCENE_PLAY;
        return;
    }
    if(keys->pressed & KEY_START){ g_compare.list = 0; g_compare.dirty = true; return; }
    uint16_t way = keys->held & (KEY_UP | KEY_DOWN);
    bool move = keys->pressed & way;
    if(!way) g_compare.repeat = 0;
    else if(++g_compare.repeat > 30){ g_compare.repeat = 24; move = true; }
    if(move) compare_show(g_compare.at + (way & KEY_UP ? -1 : 1));
    int v = g_compare.version, step = keys->pressed & KEY_LEFT ? 3 : keys->pressed & KEY_RIGHT ? 1 : 0;
    if(step){
        do v = (v + step) & 3; while(!compare_there(v));
        audio_play_effect(SFX_MENU_MOVE, 1);
    }
    bool tapped, choose = keys->pressed & KEY_A;
    int spot = menu_touch(compare_cards, 4, &tapped);
    if(spot >= 0){
        if(tapped && spot == v) choose = true;
        else if(compare_there(spot)) v = spot;
    } else if(g_stylus.down){                                // turn and tilt it
        if(!tapped && g_compare.dragged){
            g_compare.turn += (g_stylus.x - (int)g_compare.last_x) * 4;
            g_compare.tilt = fx_clamp(g_compare.tilt + (g_stylus.y - (int)g_compare.last_y) * 2, -2048, 2048);
        }
        g_compare.last_x = g_stylus.x; g_compare.last_y = g_stylus.y;
    }
    g_compare.dragged = g_stylus.down && spot < 0;
    if(v != g_compare.version){ g_compare.version = v; g_compare.dirty = true; }
    if(choose){
        uint8_t* c = &g_compare.choice[g_compare.at];
        *c = *c == v + 1 ? 0 : v + 1;                        // once more: back to what the converter thinks best
        compare_write_choices();
        menu_chosen();
        g_compare.dirty = true;
    }
    if(keys->pressed & KEY_SELECT){ g_compare.look = (g_compare.look + 1) % LOOKS; g_compare.dirty = true; }
    if((keys->pressed & (KEY_L | KEY_R)) && g_compare.clips){
        compare_clip((g_compare.clip + (keys->pressed & KEY_L ? g_compare.clips - 1 : 1)) % g_compare.clips);
    }
    if(!g_stylus.down) g_compare.turn += 10;
    g_compare.frame += FX_ONE / 2;                           // two ticks a frame, as the original's 30 or 60
}

static void compare_figure(uint8_t* framebuffer, const CameraView* view, const Camera* c, int version, int x, int width, int away){       // away: 256 = near
    static Figure f;
    figure_init(&f, g_compare.now.figure);
    if(g_compare.clips) f.pose = figure_clip_pose(f.model, g_compare.clip, g_compare.frame);
    int far = 1;                                              // the largest ones further away and larger: their scale would be 0
    while(far < 32 && width * far * FX_ONE / g_compare.size < 6) far *= 2;
    width *= far; away *= far;
    fx scale = width * FX_ONE / g_compare.size;
    v3 right = v3_cross14(c->front, c->up);
    fx angle = (g_compare.turn & 8191) * FX_TAU >> 13, lean = (g_compare.tilt & 8191) * FX_TAU >> 13;
    v3 up = v3_sub(v3_scale(c->up, fx_cos(lean)), v3_scale(c->front, fx_sin(lean))), to = v3_add(v3_scale(c->front, fx_cos(lean)), v3_scale(c->up, fx_sin(lean)));
    f.scale = V3(scale, scale, scale);
    f.use_basis = true;
    f.basis_up = up;
    f.basis_front = v3_sub(v3_scale(right, fx_sin(angle)), v3_scale(to, fx_cos(angle)));
    f.position = v3_add(c->position, v3_add(v3_scale14(c->front, 480 * away >> 8),
                                            v3_add(v3_scale14(right, x * away >> 8), v3_scale14(up, -fx_mul(g_compare.middle, scale)))));
    figure_update_transform(&f);
    static const GxVersion none;
    gx_version(version ? &g_compare.now.version[version - 1] : &none);
    draw_figure(framebuffer, &f, view);
    for(int i = 0; !version && i < g_compare.now.more_n; i++){       // the game's own is in pieces
        rom_read(&f.model, &g_compare.now.more[i], sizeof f.model);
        f.pose = model_rest_pose(f.model);
        draw_figure(framebuffer, &f, view);
    }
    gx_version(NULL);
}
static void compare_draw(uint8_t* framebuffer){
    Camera* c = &g_game.camera;
    CameraView view;
    camera_build_view(c, &view);
    screen_plain(12 << 10 | 9 << 5 | 8, 22 << 10 | 19 << 5 | 17);
    gx_view(&c->position.x, &c->front.x, &c->up.x, g_game.stage.point_shift, GX_LENS);
    gx_water(0);
    if(g_compare.fresh) g_compare.fresh--;
    else if(g_compare.list < 0){
        if(g_compare.look == LOOK_ONE) compare_figure(framebuffer, &view, c, g_compare.version, 0, 290, 256);
        else for(int v = 0; v < 4; v++) if(compare_there(v)) compare_figure(framebuffer, &view, c, v, -216 + v * 144, 130, g_compare.look == LOOK_FAR ? 256 * 5 / 2 : 256);
    }
    gx_frame_end();
    hud_begin();
    hud_end();
    hud_set_fade(0, false);
}
static const GameScene compare_scene = {.tick = compare_tick, .draw = compare_draw};

static void compare_text(const char* from, int x, int y, const uint8_t colours[4]){      // in lines that fit
    char text[160], line[64];
    rom_read(text, from, sizeof text);
    text[sizeof text - 1] = 0;
    const char* at = text;
    while(*at && y < 130){
        int n = 0, cut = 0;
        for(; at[n] && n < 63; n++){
            line[n] = at[n]; line[n + 1] = 0;
            if(x + menu_text_width(line) > 232) break;
            if(at[n] == ' ' || !at[n + 1]) cut = n + 1;
        }
        if(!cut) cut = n ? n : 1;
        line[cut] = 0;
        menu_text(x, y, line, colours);
        at += cut; y += 12;
    }
}
static void compare_name(int i, char name[33]){
    CompareFigure f;
    rom_read(&f, &compare_figures[i], sizeof f);
    rom_read(name, f.name, 32);
    name[32] = 0;
}
static bool compare_changed(void){ bool d = g_compare.dirty; g_compare.dirty = false; return d; }
static void compare_panel(void){
    char name[33];
    menu_colours();
    panel_background();
    if(g_compare.list >= 0){
        int n = 0, skip = g_compare.list * 20;
        for(int i = 0; i < g_compare.count; i++) n += g_compare.choice[i] != 0;
        if(skip >= n && g_compare.list){ g_compare.list = 0; skip = 0; }
        int x = menu_text(8, 5, "Your choices: ", c_white);
        menu_number(x, 5, n, c_gold);
        for(int i = 0, k = 0; i < g_compare.count; i++){
            if(!g_compare.choice[i] || k++ < skip || k > skip + 20) continue;
            int row = (k - 1 - skip) % 10, column = (k - 1 - skip) / 10 * 118;
            compare_name(i, name);
            menu_text(6 + column, 20 + row * 12, name, c_blue);
            menu_fill(88 + column, 20 + row * 12, 34, 12, g_soft_frame[0]);
            menu_text(90 + column, 20 + row * 12, compare_names[g_compare.choice[i] - 1], c_gold);
        }
        menu_text(8, 145, n > skip + 20 ? "A  More     B  Back" : "B  Back", c_blue);
        return;
    }
    const CompareFigure* f = &g_compare.now;
    compare_name(g_compare.at, name);
    menu_text(6, 6, name, c_white);
    char number[24];
    number_text(number, g_compare.at + 1);
    strcat(number, " / ");
    number_text(number + strlen(number), g_compare.count);
    menu_text(234 - menu_text_width(number), 6, number, c_blue);
    int choice = g_compare.choice[g_compare.at];
    for(int v = 0; v < 4; v++){
        Spot s = compare_cards[v];
        bool there = compare_there(v);
        menu_card(s, v == g_compare.version);
        menu_text(s.x + 4, s.y + 3, compare_names[v], there ? c_white : c_grey);
        if(there){
            int x = menu_number(s.x + 4, s.y + 16, f->triangles[v], c_blue);
            menu_text(x + 3, s.y + 16, "tri", c_blue);
            x = menu_number(s.x + 4, s.y + 29, f->kilobytes[v], c_blue);
            menu_text(x + 3, s.y + 29, "KB", c_blue);
        }
        if(choice ? choice == v + 1 : f->built == v) menu_star(s.x + s.w - 13, s.y + s.h - 13, choice != 0);
    }
    int v = g_compare.version;
    if(v && f->doubt[v - 1]) compare_text(f->doubt[v - 1], 8, 74, c_red);
    if(g_compare.clips){
        int x = menu_text(8, 98, "Animation ", c_blue);
        x = menu_number(x, 98, g_compare.clip + 1, c_white);
        x = menu_text(x, 98, " of ", c_blue);
        menu_number(x, 98, g_compare.clips, c_white);
    } else menu_text(8, 98, "It has no animation", c_grey);
    menu_text(8, 111, "Left/Right  Version    Up/Down  Figure", c_blue);
    menu_text(8, 122, "A  Choose    L/R  Animation    B  Back", c_blue);
    menu_text(8, 133, "SELECT  Side by side, small    START  List", c_blue);
    menu_text(8, 144, g_compare.card ? "Kept in figures.json on the card" : "Without a card, START shows what to note", c_grey);
}
