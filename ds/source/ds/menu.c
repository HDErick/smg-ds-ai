// The title and the choice of a file: both screens show the 3D scene, each a new picture every second frame. The 3D hardware draws
// one picture a frame: it goes to one screen and, at the same time, into memory, from where the other engine shows it in the next
// frame while the 3D hardware draws the picture of the other screen. Everything here is made by tools/menu.py.
// Textures: banks A and B. Pictures kept: C (a background of the lower engine) and D (its sprites). Layers over the lower screen: E.
#include <nds.h>
#include <malloc.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "ds.h"
#include "menu_parts.h"
#include "menu_sounds.h"

typedef struct { u32 at, size; } Part;
typedef struct { s32 way[3], wide; } Group;                 // of the sky: direction of its middle, sine of its radius
static struct { u8 *data, *room; Part part[PARTS]; } g_menu;
static const void* part(int n) { return g_menu.data + g_menu.part[n].at; }

static void menu_load(void) {
    FILE* f = fopen("nitro:/models/menu.bin", "rb");
    u32 head = (sizeof g_menu.part + 31) & ~31u;
    static u8 pass[4096] ALIGN(32);
    if (!f || fread(pass, 1, head, f) != head) ds_die("cannot read the title");
    memcpy(g_menu.part, pass, sizeof g_menu.part);
    // what goes to the 3D hardware's memory passes through; the rest stays
    vramSetBankA(VRAM_A_LCD); vramSetBankB(VRAM_B_LCD); vramSetBankF(VRAM_F_LCD);
    static const u32 to[] = {[PART_TEXELS] = 0x06800000, [PART_BLOCKS] = 0x06820000, [PART_PICTURES] = 0, [PART_LOW] = 0x0681E000, [PART_COLOURS] = 0x06890000};
    u32 size = 0;
    for (int i = 0; i < PARTS; i++) {
        if (i > PART_COLOURS) { if (!size) size = g_menu.part[i].at; continue; }
        u32 at = to[i] ? to[i] : to[PART_BLOCKS] + g_menu.part[PART_BLOCKS].size;
        for (u32 left = g_menu.part[i].size; left;) {
            u32 n = left < sizeof pass ? left : sizeof pass;
            if (fread(pass, 1, n, f) != n) ds_die("the title is cut off");
            DC_FlushRange(pass, sizeof pass); dmaCopyWords(3, pass, (void*)at, n); at += n; left -= n;
        }
    }
    u32 end = g_menu.part[PARTS - 1].at + g_menu.part[PARTS - 1].size;
    g_menu.room = gx_alloc(end - size + 32); g_menu.data = (u8*)(((u32)g_menu.room + 31) & ~31u);
    if (!g_menu.room || fread(g_menu.data, 1, end - size, f) != end - size) ds_die("no memory for the title");
    DC_FlushRange(g_menu.data, end - size); fclose(f);
    for (int i = PART_COLOURS + 1; i < PARTS; i++) g_menu.part[i].at -= size;
    vramSetBankA(VRAM_A_TEXTURE_SLOT0); vramSetBankB(VRAM_B_TEXTURE_SLOT1); vramSetBankF(VRAM_F_TEX_PALETTE_SLOT0);
}

static void draw(int list) {
    const Part* l = (const Part*)part(PART_LISTS) + list;    // its place and length, in words
    if (!l->size) return;
    while (DMA_CR(0) & DMA_BUSY) {}
    DMA_SRC(0) = (u32)((const u32*)part(PART_COMMANDS) + l->at); DMA_DEST(0) = 0x04000400; DMA_CR(0) = DMA_FIFO | l->size;
    while (DMA_CR(0) & DMA_BUSY) {}
}

#define F(v) ((s32)((v) * 4096))
static float g_time;                                       // frames of the original, 60 a second
static float g_focal;                                      // of the view at the sky, in pixels
static float g_look[3][3];                                 // right, up, back of that view

static void sky_turn(float step) {
    float x = 0.5f * (1 - cosf(step * (M_PI / 3000))) * M_PI * 0.75f, y = 0.001f * step, cx = cosf(x), sx = sinf(x), cy = cosf(y), sy = sinf(y);
    const float m[3][3] = {{cy, 0, -sy}, {sy * sx, cx, cy * sx}, {sy * cx, -sx, cy * cx}};
    memcpy(g_look, m, sizeof m);
}

static void projection(float focal, float middle, float back) {        // middle: how far the horizon is above that of this screen, in half screens; back: depth
    m4x4 p = {{0}}; p.m[0] = F(focal / 128); p.m[5] = F(focal / 96); p.m[9] = F(-middle); p.m[10] = F(-back); p.m[11] = F(-1);
    MATRIX_CONTROL = GL_PROJECTION; glLoadMatrix4x4(&p); MATRIX_CONTROL = GL_MODELVIEW;
}

static void sky_draw(int screen) {                          // 0 = the upper one
    float middle = screen ? 1 : -1; m4x3 look;
    for (int i = 0; i < 3; i++) for (int k = 0; k < 3; k++) look.m[i * 3 + k] = F(g_look[k][i]);
    look.m[9] = look.m[10] = look.m[11] = 0;
    projection(g_focal, middle, 0.9995f); glLoadMatrix4x3(&look);
    float wide = 1 / sqrtf(1 + (g_focal / 128) * (g_focal / 128)), up = (1 - middle) * 96 / g_focal, down = (-1 - middle) * 96 / g_focal;       // of the screen's edges, as slopes
    float ul = 1 / sqrtf(1 + up * up), dl = 1 / sqrtf(1 + down * down);
    const Group* g = part(PART_GROUPS);
    for (int i = LIST_SKY; i < LIST_SKY_END; i++, g++) {
        float v[3], r = g->wide * (1 / 4096.0f);
        for (int k = 0; k < 3; k++) v[k] = (g_look[k][0] * g->way[0] + g_look[k][1] * g->way[1] + g_look[k][2] * g->way[2]) * (1 / 4096.0f);
        if ((fabsf(v[0]) * (g_focal / 128) + v[2]) * wide > r || (v[1] + up * v[2]) * ul > r || (-v[1] - down * v[2]) * dl > r) continue;
        draw(i);
    }
    projection(g_focal, middle, 0.998f);
    static const struct { s8 list; float s, t; } skin[3] = {{0, 0, 0.0007f}, {1, 0, 0.001f}, {2, 0, -0.01f}};       // how the pictures move in a frame, in their widths
    for (int i = 0; i < 3; i++) {
        float t = g_time * skin[i].t; t -= floorf(t);
        MATRIX_CONTROL = GL_TEXTURE; MATRIX_IDENTITY = 0;
        m4x4 m = {{4096, 0, 0, 0, 0, 4096, 0, 0, 0, 0, 4096, 0, 0, F(t * 64 * 16), 0, 4096}}; glLoadMatrix4x4(&m);
        MATRIX_CONTROL = GL_MODELVIEW; draw(LIST_COMET + skin[i].list);
    }
}

// Flat pictures before the scene, in pixels
static void flat_begin(void) {
    m4x4 p = {{0}}; p.m[0] = F(64 / 128.0f); p.m[5] = F(64 / 96.0f); p.m[10] = 0; p.m[14] = F(-0.95f); p.m[15] = 4096;
    MATRIX_CONTROL = GL_PROJECTION; glLoadMatrix4x4(&p); MATRIX_CONTROL = GL_MODELVIEW;
}
static void flat_at(float x, float y, float sx, float sy) {
    m4x3 m = {{F(sx), 0, 0, 0, F(sy), 0, 0, 0, 4096, F((x - 128) / 64), F((96 - y) / 64), 0}}; glLoadMatrix4x3(&m);
}
static void look(int alpha, int id) { GFX_POLY_FORMAT = POLY_ALPHA(alpha) | POLY_CULL_BACK | POLY_ID(id); }
static void cover(u16 colour, int alpha, int id) {          // the whole screen
    if (alpha <= 0) return;
    flat_at(128, 96, 1, 1); look(alpha, id); GFX_TEX_FORMAT = 0; GFX_COLOR = colour; GFX_BEGIN = GL_QUADS;
    glVertex3v16(F(-2.1f), F(1.6f), 0); glVertex3v16(F(-2.1f), F(-1.6f), 0); glVertex3v16(F(2.1f), F(-1.6f), 0); glVertex3v16(F(2.1f), F(1.6f), 0); GFX_END = 0;
}

static u32 g_dice = 12345;
static int dice(int least, int most) { g_dice = g_dice * 1664525 + 1013904223; return least + (int)((g_dice >> 16) * (u32)(most - least) >> 16); }
static float limit(float v, float least, float most) { return v < least ? least : v > most ? most : v; }
static float come(float t) { t = limit(t, 0, 1); return 1 - (1 - t) * (1 - t); }     // fast, then slower, as the original's layouts do

// --- sounds ----------------------------------------------------------------------------------------------------------------
#define TUNE_PERIOD 524                                    // 32000 samples a second
#define TUNE_EFFECT_PERIOD 760                             // 22050
enum { TUNE_NONE, TUNE_TITLE, TUNE_FILES };
#define FIRST_EFFECT (SND_MUSIC + 3)                       // left side, right side, and the drums that are heard near a file
static struct { int playing, ends, ended, waiting; float near; bool want_near; u8 age[SND_VOICES]; } g_tune;

static void start_sound(int which) {                        // on the voice that is free or has played the longest
    int best = FIRST_EFFECT;
    for (int i = FIRST_EFFECT; i < SND_VOICES; i++) {
        if (!snd_playing(i)) { best = i; break; }
        if (g_tune.age[i] > g_tune.age[best]) best = i;
    }
    snd_play(best, menu_sounds[which].blob, TUNE_EFFECT_PERIOD, menu_sounds[which].loud); g_tune.age[best] = 0;
}
static void sound(int which) { start_sound(SOUND_EFFECTS + which); }
static void tune(int which) {
    bool title = which == TUNE_TITLE; int from = title ? SOUND_TITLE : SOUND_FILES, n = title ? 2 : 3;
    const void* blobs[3]; int loud[3]; static const u8 pans[3] = {0, 127, 64};
    for (int i = 0; i < 3; i++) { blobs[i] = menu_sounds[from + i].blob; loud[i] = i < 2 ? menu_sounds[from + i].loud : 0; }
    snd_stop(SND_MUSIC + 2); snd_play_all(SND_MUSIC, n, blobs, pans, TUNE_PERIOD, loud);
    g_tune.playing = which; g_tune.ends = 0; g_tune.near = 0; g_tune.want_near = false; g_tune.waiting = -1;
}
static void tune_near(bool near) { g_tune.want_near = near; }
static void tune_end(int frames) { g_tune.ends = frames; g_tune.ended = 0; g_tune.waiting = -1; }
// The original picks notes of the chord that the music has reached
static void melody(int which) {
    if (g_tune.playing != TUNE_FILES || g_tune.ends) return;
    u32 at = snd_place(SND_MUSIC); int chord = 0; for (unsigned i = 0; i < sizeof menu_chords / sizeof *menu_chords; i++) if (at >= menu_chords[i]) chord = i;
    start_sound(menu_melodies[which][chord]);
}
static void melody_on_time(int which) { g_tune.waiting = which; }
static void sounds_frame(void) {
    static u32 before; u32 at = snd_place(SND_MUSIC);
    for (int i = 0; i < SND_VOICES; i++) if (g_tune.age[i] < 255) g_tune.age[i]++;
    if (g_tune.waiting >= 0 && at / menu_ticks[g_tune.waiting] != before / menu_ticks[g_tune.waiting]) { melody(g_tune.waiting); g_tune.waiting = -1; }
    before = at; if (!g_tune.playing) return;
    int from = g_tune.playing == TUNE_TITLE ? SOUND_TITLE : SOUND_FILES; float part = 1;
    if (g_tune.ends) {
        part = 1 - (float)++g_tune.ended / g_tune.ends;
        if (part <= 0) { for (int i = 0; i < 3; i++) snd_stop(SND_MUSIC + i); g_tune.playing = TUNE_NONE; g_tune.ends = 0; return; }
        for (int i = 0; i < 2; i++) snd_volume(SND_MUSIC + i, (int)(menu_sounds[from + i].loud * part));
    }
    if (g_tune.playing != TUNE_FILES) return;
    g_tune.near = limit(g_tune.near + (g_tune.want_near ? 1 : -1) / 60.0f, 0, 1);
    snd_volume(SND_MUSIC + 2, (int)(menu_sounds[SOUND_NEAR].loud * g_tune.near * part));
}

// --- the layer over the lower screen ----------------------------------------------------------------------------------------
typedef struct { s16 x, y, w, h; u32 at; } Piece;
typedef struct { s16 piece, x, y; } Shown;
static struct { Shown now[48], before[48]; int count, last; int alpha; bool dirty; u8* picture; } g_ui;

static void ui_put(int piece, int x, int y) { if (g_ui.count < 48) g_ui.now[g_ui.count++] = (Shown){(s16)piece, (s16)x, (s16)y}; }
static void ui_draw(void) {                                // when something changed: puts the picture together
    if (g_ui.count == g_ui.last && !memcmp(g_ui.now, g_ui.before, g_ui.count * sizeof *g_ui.now)) return;
    memcpy(g_ui.before, g_ui.now, sizeof g_ui.now); g_ui.last = g_ui.count; g_ui.dirty = true;
    memset(g_ui.picture, 0, 256 * 192);
    for (int i = 0; i < g_ui.count; i++) {
        const Piece* p = (const Piece*)part(PART_PIECES) + g_ui.now[i].piece;
        const u8* from = (const u8*)part(PART_PIXELS) + p->at; int x = p->x + g_ui.now[i].x, y = p->y + g_ui.now[i].y, x0 = x < 0 ? -x : 0, x1 = x + p->w > 256 ? 256 - x : p->w;
        for (int v = y < 0 ? -y : 0; v < p->h && y + v < 192; v++) {
            const u8* f = from + v * p->w; u8* to = g_ui.picture + (y + v) * 256 + x;
            for (int u = x0; u < x1; u++) if (f[u]) to[u] = f[u];
        }
    }
    DC_FlushRange(g_ui.picture, 256 * 192);
}
#ifdef MENU_LIST
static void ui_tell(void) { char t[600]; int n = 0; for (int i = 0; i < g_ui.count && n < 500; i++) { const Piece* p = (const Piece*)part(PART_PIECES) + g_ui.now[i].piece; n += siprintf(t + n, "%d:%d,%d %d,%d %d,%d %lu\n", g_ui.now[i].piece, g_ui.now[i].x, g_ui.now[i].y, p->x, p->y, p->w, p->h, p->at); } ds_die("%s", t); }
#endif
static void ui_send(void) {                                 // while the main engine shows the upper screen
    if (g_ui.dirty) dmaCopyWords(3, g_ui.picture, (void*)0x06000000, 256 * 192);
    g_ui.dirty = false;
}

// --- the planets --------------------------------------------------------------------------------------------------------------
enum { PLANET, MARIO, LUIGI, YOSHI, TOAD, PEACH };          // as HEADS in tools/menu.py; a file keeps 0 for Mario
enum { HEAD_FAR, EYES_FAR, HEAD_NEAR, EYES_NEAR, EYE_LOOKS, HEAD_LISTS = 7 };
typedef struct {
    float x, y, z, turn, base;                              // place; base: where its height is on its way to
    float angle, speed, scale;
    int scale_step; bool big;
    int kind, to, change, copied;                           // change: frames of the change into `to` that are over, -1: none
    int blink, wait, tired; bool asleep;
    int front;                                              // frames for which it has been turning to the front
} Item;
static Item g_item[SAVE_FILES];
static struct { float x, y, z, tx, ty, tz, fov; } g_cam, g_goal;
static int g_cam_step;                                      // of 60
static float g_shake;

#define RADIUS 5000.0f
static void item_place(int i) {
    static const s8 order[SAVE_FILES] = {1, 2, 4, 6, 5, 3}, more[SAVE_FILES] = {10, -10, 0, 0, 0, 0};       // places around the ring
    for (int k = 0; k < SAVE_FILES; k++) if (order[k] == i + 1) {
        float t = (-(k + 4) * 60 - more[k]) * (float)(M_PI / 180), slope = 20 * (float)(M_PI / 180), z = sinf(t) * RADIUS;
        g_item[i].x = cosf(t) * RADIUS; g_item[i].y = -z * sinf(slope); g_item[i].z = z * cosf(slope);
    }
}
static int kind_of(int file) { const DsSave* s = save_file(file); return s->used ? s->icon % 5 + 1 : PLANET; }

static void camera_to(int item) {                           // -1: all of them, -2: the title
    if (item >= 0) { Item* i = &g_item[item]; g_goal.x = g_goal.tx = i->x; g_goal.y = g_goal.ty = i->y + 1100; g_goal.tz = i->z; g_goal.z = i->z + 4800; g_goal.fov = 50; }
    else if (item == -1) g_goal.x = g_goal.y = g_goal.tx = g_goal.tz = 0, g_goal.ty = 800, g_goal.z = 15000, g_goal.fov = 40;
    else g_goal.x = g_goal.tx = g_goal.tz = 0, g_goal.y = g_goal.ty = 15800, g_goal.z = 15000, g_goal.fov = 60;
    g_cam_step = 0;
}
static void camera_frame(void) {
    if (g_cam_step >= 60) return;
    float s = ++g_cam_step / 60.0f; s *= s;
    float *a = &g_cam.x, *b = &g_goal.x; for (int i = 0; i < 7; i++) a[i] += (b[i] - a[i]) * s;
}
static bool camera_there(void) { return g_cam_step >= 60; }

static void item_change(int i, int kind, bool copied) { g_item[i].to = kind; g_item[i].change = 0; g_item[i].copied = copied; }
static bool items_changing(void) { for (int i = 0; i < SAVE_FILES; i++) if (g_item[i].change >= 0) return true; return false; }

static void item_frame(int n) {
    Item* i = &g_item[n];
    i->base += ((i->scale_step & 0x100 ? -16000 : 0) - i->base) * 0.05f;         // 0x100: out of the way, see items_away
    int step = i->scale_step & 0xFF;
    if (step < 30) { step++; i->scale += step / 30.0f * ((i->big ? 1.2f : 1) - i->scale); i->scale_step = (i->scale_step & 0x100) | step; }
    if (i->change >= 0) {
        int t = i->change++; bool gone = i->to == PLANET;
        if (t < 40) { i->speed = 25 * limit(t / 12.0f, 0, 1); if (t == 0) sound(SE_BLUR); }
        if (t == 40) { sound(gone ? SE_MORPH_DUMMY : SE_MORPH); i->kind = i->to; g_shake = 1; }
        if (t >= 40) i->angle = i->speed = 0;
        if (t == (gone ? 60 : 150)) i->change = -1;
    } else if (i->front) {                                  // the chosen one turns to the player
        while (i->angle > 180) i->angle -= 360;
        while (i->angle < -180) i->angle += 360;
        if (i->front <= 40) { i->angle *= 1 - i->front / 40.0f; i->front++; } else i->angle = 0;
        i->speed = 0;
    } else {
        i->speed = limit(i->speed * 0.98f, -25, 25);
        if (fabsf(i->speed) < 0.5f) i->speed = i->speed < 0 ? -0.5f : 0.5f;
    }
    i->angle += i->speed; if (i->angle > 360) i->angle -= 360; else if (i->angle < -360) i->angle += 360;
    // eyes: a blink now and then; who is spun fast for long falls asleep
    float fast = fabsf(i->speed);
    if (i->asleep) { i->tired = fast > 2 ? 0 : i->tired + 1; if (i->tired > 60) i->asleep = false, i->tired = 0, i->blink = 18; }
    else {
        i->tired = i->change >= 0 ? 0 : fast > 10 ? i->tired + 2 : fast > 6 ? i->tired + 1 : 0;
        if (i->tired > 180) i->asleep = true, i->tired = 0;
        else if (i->blink) i->blink--;
        else if (--i->wait <= 0) i->blink = 10, i->wait = dice(180, 300);
    }
}
static void items_away(int but) { for (int i = 0; i < SAVE_FILES; i++) g_item[i].scale_step = (g_item[i].scale_step & 0xFF) | (but >= 0 && i != but ? 0x100 : 0); }
static void item_big(int n) {                               // the one that is pointed at
    for (int i = 0; i < SAVE_FILES; i++) if (g_item[i].big != (i == n)) { g_item[i].big = i == n; g_item[i].scale_step &= 0x100; }
}

// Where something is on the lower screen, in pixels; .d: its distance
typedef struct { float x, y, d; } Seen;
static float g_view_c, g_view_s, g_view_f;
static void view_set(void) {
    float dy = g_cam.ty - g_cam.y, dz = g_cam.z - g_cam.tz, l = sqrtf(dy * dy + dz * dz); g_view_c = dz / l; g_view_s = dy / l;
    g_view_f = 96 / tanf(g_cam.fov * (float)(M_PI / 360));
}
static Seen seen(float x, float y, float z) {
    x -= g_cam.x; y -= g_cam.y; z -= g_cam.z;
    float v = y * g_view_c + z * g_view_s, d = y * g_view_s - z * g_view_c;
    if (d < 100) return (Seen){-999, -999, 1};
    return (Seen){128 + g_view_f * x / d, 96 - g_view_f * v / d, d};
}

static void items_draw(void) {
    enum { NEAREST = 1, FARTHEST = 40 };
    if (g_cam.y > 15000) return;
    float jolt = g_shake > 0.02f ? sinf(g_time * 1.9f) * g_shake * 0.03f : 0;
    m4x4 p = {{0}}; p.m[0] = F(g_view_f / 128); p.m[5] = F(g_view_f / 96); p.m[9] = F(jolt); p.m[10] = F(-(float)(FARTHEST + NEAREST) / (FARTHEST - NEAREST)); p.m[14] = F(-2.0f * FARTHEST * NEAREST / (FARTHEST - NEAREST)); p.m[11] = F(-1);
    MATRIX_CONTROL = GL_PROJECTION; glLoadMatrix4x4(&p); MATRIX_CONTROL = GL_MODELVIEW; MATRIX_IDENTITY = 0;
    glLight(0, RGB15(29, 29, 28), floattov10(-0.35f), floattov10(-0.62f), floattov10(-0.7f)); glLight(1, RGB15(4, 10, 18), floattov10(0.75f), floattov10(-0.1f), floattov10(0.62f)); glLight(2, RGB15(3, 8, 14), floattov10(-0.8f), floattov10(0.3f), floattov10(0.5f));
    glMaterialf(GL_SPECULAR, 0); glMaterialf(GL_EMISSION, 0);
    for (int n = 0; n < SAVE_FILES; n++) {
        const Item* i = &g_item[n]; float y = i->y + i->base + (i->kind == PLANET ? 900 : 0); Seen at = seen(i->x, y, i->z);      // the heads stand on their necks
        if (at.d < 100 || at.y > 192 + 90 || at.y < -90) continue;
        float a = i->angle * (float)(M_PI / 180), c = cosf(a), s = sinf(a), k = i->scale * 0.48f, tall = 1;
        if (i->change >= 0 && i->change < 40) tall = 1 + 0.15f * sinf(i->change * 0.9f) * i->change / 40;
        if (i->change >= 40) { float t = i->change - 40; tall = 1 + 0.35f * expf(-t / 9) * cosf(t * 0.45f); }
        float x = (i->x - g_cam.x) / 1000, yy = (y - g_cam.y) / 1000, z = (i->z - g_cam.z) / 1000;
        m4x3 m = {{F(c), F(s * -g_view_s), F(-s * g_view_c), 0, F(g_view_c), F(-g_view_s), F(s), F(c * g_view_s), F(c * g_view_c), F(x), F(yy * g_view_c + z * g_view_s), F(z * g_view_c - yy * g_view_s)}};
        glLoadMatrix4x3(&m); MATRIX_SCALE = F(k / sqrtf(tall)); MATRIX_SCALE = F(k * tall); MATRIX_SCALE = F(k / sqrtf(tall));
        bool near = at.d < 9000; int list = LIST_HEAD + i->kind * HEAD_LISTS;
        GFX_POLY_FORMAT = POLY_ALPHA(31) | POLY_CULL_BACK | POLY_FORMAT_LIGHT0 | POLY_FORMAT_LIGHT1 | POLY_FORMAT_LIGHT2 | POLY_ID(4 + n);
        draw(list + (near ? HEAD_NEAR : HEAD_FAR));
        if (i->kind != PLANET) {
            int eyes = i->asleep || (i->change >= 0 && i->change < 40) ? 2 : i->blink > 7 || (i->blink && i->blink < 3) ? 1 : i->blink ? 2 : 0;
            draw(list + EYE_LOOKS + eyes); draw(list + (near ? EYES_NEAR : EYES_FAR));
        }
    }
}

// --- the pages ----------------------------------------------------------------------------------------------------------------
enum { TITLE_COMES, TITLE_WAITS, TITLE_LEAVES, FILES_COME, FILES, CHOSEN, ASK_CREATE, PAGE_COMES, PAGE, PAGE_GOES, COPY_TO, ASK_COPY, PICK_COMES, PICK, PICK_GOES, ASK_PICK, ASK_DELETE, CHANGES, STARTS };
static struct {
    int page, step;                                         // frames on this page
    int item, target, last;                                 // the chosen file; where it is copied to
    int at, pressed;                                        // what is pointed at, and what the stylus went down on
    int next, head; bool first;                             // where the choice leads; the head picked; for a new file
    float bar, tray, back, window, press, guide;            // 0..1: how far these have come in
    int bar_file, ask; bool low, slid;
    float slide;
    bool chosen, quit;
} g_m;
static struct { int x, y, x0, y0, moved; bool down, was, tap; u16 keys, held; } g_pen;

static void go(int page) { g_m.page = page; g_m.step = 0; g_m.at = g_m.pressed = -1; }
static bool in_piece(int piece, int dx, int dy) {
    const Piece* p = (const Piece*)part(PART_PIECES) + piece; int x = g_pen.x - p->x - dx, y = g_pen.y - p->y - dy; return x >= 0 && y >= 0 && x < p->w && y < p->h;
}

typedef struct { s16 piece, x, y; s8 to[4]; } Button;       // to: left, right, up, down
// Buttons, by stylus and pad. Returns the one that was chosen, or -1
static int buttons(const Button* b, int n, int start) {
    int before = g_m.at;
    if (g_pen.down) {
        g_m.at = -1; for (int i = 0; i < n; i++) if (b[i].piece >= 0 && in_piece(b[i].piece, b[i].x, b[i].y)) g_m.at = i;
        if (!g_pen.was) g_m.pressed = g_m.at;
    }
    if (g_pen.was && !g_pen.down) { int hit = g_m.at; g_m.at = -1; if (hit >= 0 && hit == g_m.pressed) return hit; }
    static const u16 way[4] = {KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN};
    for (int k = 0; k < 4; k++) if (g_pen.keys & way[k]) {
        if (g_m.at < 0) g_m.at = start;
        else { int t = b[g_m.at].to[k]; if (t >= 0 && b[t].piece < 0) t = b[t].to[k]; if (t >= 0 && b[t].piece >= 0) g_m.at = t; }
    }
    if (g_m.at != before && g_m.at >= 0) sound(SE_POINT);
    if (g_pen.keys & (KEY_A | KEY_START)) { if (g_m.at >= 0) return g_m.at; g_m.at = start; sound(SE_POINT); }
    return -1;
}
static void put_buttons(const Button* b, int n) { for (int i = 0; i < n; i++) if (b[i].piece >= 0) ui_put(b[i].piece + (g_m.at == i), b[i].x, b[i].y); }

static void number(int piece, const short* wide, bool left, int x, int y, int value, int least) {        // piece: that of 0
    int digit[8], n = 0; do digit[n++] = value % 10; while ((value /= 10) && n < 8);
    while (n < least) digit[n++] = 0;
    for (int i = 0; i < n; i++) ui_put(piece + digit[left ? n - 1 - i : i], x + (left ? i : -i) * wide[0] / 16, y);
}
static void small(int* x, int y, int what) { *x -= WIDE_SMALL[what] - 8; ui_put(UI_SMALL_0 + what, *x / 16, y); }        // from the right
static void bar_draw(int file, int y) {
    const DsSave* s = save_file(file);
    int luigi = s->options & 16 ? 1 : 0, crowns = save_crowns(s);
    ui_put(UI_BAR, 0, y); ui_put(UI_BAR_FILE1 + file, 0, y); ui_put(UI_NAME_MARIO + 2 * luigi, 0, y);
    if (luigi || crowns == 2) ui_put(UI_FACE_MARIO + 2 * luigi, 0, y);
    if (crowns) ui_put(UI_CROWN1, 0, y);
    if (crowns == 2) ui_put(UI_CROWN2, 0, y);
    number(UI_STARS_0, WIDE_STARS, true, 0, y, save_stars(s), 1);
    int bits = s->star_bits, x = 0, digit[6], n = 0; do digit[n++] = bits % 10; while ((bits /= 10) && n < 5);
    const Piece *a = (const Piece*)part(PART_PIECES) + UI_STARS_0, *b = (const Piece*)part(PART_PIECES) + UI_BITS_0; (void)x;
    for (int i = 0; i < n; i++) ui_put(UI_STARS_0 + digit[n - 1 - i], b->x - a->x + i * WIDE_STARS[0] / 16, y);
    if (s->month) {
        const Piece* one = (const Piece*)part(PART_PIECES) + UI_SMALL_0; const Piece* day = (const Piece*)part(PART_PIECES) + UI_DAY_PLACE; int at = 0;
        small(&at, y, s->minute % 10); small(&at, y, s->minute / 10); small(&at, y, 11); small(&at, y, s->hour % 10); small(&at, y, s->hour / 10);
        at = (day->x + day->w - one->x - one->w) * 16; int year = 2000 + s->year;
        small(&at, y, year % 10); small(&at, y, year / 10 % 10); small(&at, y, year / 100 % 10); small(&at, y, year / 1000); small(&at, y, 10);
        small(&at, y, s->day % 10); small(&at, y, s->day / 10); small(&at, y, 10); small(&at, y, s->month % 10); small(&at, y, s->month / 10);
    }
    if (crowns == 2) { const Piece *one = (const Piece*)part(PART_PIECES) + UI_SMALL_0, *q = (const Piece*)part(PART_PIECES) + UI_MISS_PLACE; number(UI_SMALL_0, WIDE_SMALL, false, 0, y + q->y - one->y, s->misses, 1); }
}

// The planet that the stylus or the pad points at; sets .chosen when it was chosen. but: this one cannot be
static void point_items(int but) {
    int before = g_m.at; bool tapped = false;
    if (g_pen.down) {
        int best = -1; float close = 1e9f;
        for (int i = 0; i < SAVE_FILES; i++) {
            if (i == but) continue;
            Seen s = seen(g_item[i].x, g_item[i].y + 900, g_item[i].z); float r = g_view_f * 1000 / s.d + 3, dx = g_pen.x - s.x, dy = g_pen.y - s.y;
            if (dx * dx + dy * dy < r * r && s.d < close) best = i, close = s.d;
        }
        if (!g_pen.was) { g_m.at = g_m.pressed = best; g_pen.moved = 0; }
        else if (best >= 0) g_m.at = best;
        if (best >= 0 && g_pen.was) { g_item[best].speed = limit(g_item[best].speed + 0.03f * 2.4f * (g_pen.x - g_pen.x0), -25, 25); }
        g_pen.moved += abs(g_pen.x - g_pen.x0) + abs(g_pen.y - g_pen.y0);
        if (best < 0 && !g_pen.was) g_m.at = -1;
    } else if (g_pen.was) tapped = g_m.at >= 0 && g_m.at == g_m.pressed && g_pen.moved < 14;        // drawn across it, it only turns
    static const u16 way[4] = {KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN};
    for (int k = 0; k < 4; k++) if (g_pen.keys & way[k]) {
        if (g_m.at < 0) { g_m.at = g_m.last != but ? g_m.last : (but + 1) % SAVE_FILES; break; }
        Seen from = seen(g_item[g_m.at].x, g_item[g_m.at].y, g_item[g_m.at].z); int best = -1; float cost = 1e9f;
        for (int i = 0; i < SAVE_FILES; i++) {
            if (i == g_m.at || i == but) continue;
            Seen s = seen(g_item[i].x, g_item[i].y, g_item[i].z); float dx = s.x - from.x, dy = s.y - from.y, along = k == 0 ? -dx : k == 1 ? dx : k == 2 ? -dy : dy, across = fabsf(k < 2 ? dy : dx);
            if (along > 4 && along + 2 * across < cost) cost = along + 2 * across, best = i;
        }
        if (best >= 0) g_m.at = best;
    }
    if (g_m.at != before && g_m.at >= 0) melody((save_file(g_m.at)->used ? MELODY_HIT : MELODY_HIT_EMPTY) + dice(0, 5));
    g_m.chosen = tapped || (g_pen.keys & (KEY_A | KEY_START) && g_m.at >= 0);
    if (g_pen.keys & (KEY_A | KEY_START) && g_m.at < 0) { g_m.at = g_m.last != but ? g_m.last : (but + 1) % SAVE_FILES; melody((save_file(g_m.at)->used ? MELODY_HIT : MELODY_HIT_EMPTY) + dice(0, 5)); }
    item_big(g_m.at);
}

static void slide(float* v, bool in, float frames) { *v = limit(*v + (in ? 1 : -1) / frames, 0, 1); }
static bool luigi_open(int file) { const DsSave* s = save_file(file); return s->options & 16 || save_crowns(s) == 2; }

static void store(int file, DsSave data) {                  // dated, as every save
    save_store(file, &data);
}

static const Button c_page[5] = {{UI_COPY, 0, 0, {-1, 1, -1, 3}}, {UI_ICON, 0, 0, {0, 2, -1, 3}}, {UI_ERASE, 0, 0, {1, -1, -1, 3}}, {UI_START, 0, 0, {4, 2, 1, -1}}, {UI_BACK, 0, 0, {-1, 3, 0, -1}}};
static const Button c_ask[2] = {{UI_NO, 0, 0, {-1, 1, -1, -1}}, {UI_YES, 0, 0, {0, -1, -1, -1}}};
static const Button c_back[1] = {{UI_BACK, 0, 0, {-1, -1, -1, -1}}};
static int page_buttons(Button b[6]) {
    memcpy(b, c_page, sizeof c_page); int up = (int)(-28 * (1 - come(g_m.tray))), low = (int)(40 * (1 - come(g_m.back)));
    for (int i = 0; i < 3; i++) b[i].y = (s16)up;
    b[3].y = b[4].y = (s16)low; b[5] = (Button){luigi_open(g_m.item) ? UI_BROS : -1, (s16)(80 * (1 - come(g_m.back))), 0, {-1, -1, 2, 3}};
    if (b[5].piece >= 0) b[3].to[2] = b[2].to[3] = 5;
    return 6;
}
static int ask_buttons(Button b[2]) {
    memcpy(b, c_ask, sizeof c_ask); int x = (int)(42 * (1 - come(g_m.window))); b[0].x = b[1].x = (s16)x;
    if (g_m.page == ASK_PICK) b[0].piece = g_m.first ? UI_NO_BACK : UI_NO_QUIT;
    else if (g_m.page == ASK_COPY && !save_file(g_m.target)->used) b[0].piece = UI_NO_BACK;
    return 2;
}
static int pick_buttons(Button b[6]) {                      // the heads: Mario, Luigi, Yoshi, Toad, Peach
    int x = (int)(278 * (1 - come(g_m.window))), used = save_file(g_m.item)->icon % 5;
    for (int i = 0; i < 5; i++) {
        static const s8 to[5][4] = {{-1, 1, -1, 4}, {0, 2, -1, 4}, {1, 3, -1, 4}, {2, -1, -1, 4}, {-1, -1, 0, 5}};
        b[i] = (Button){(s16)(UI_HEAD_MARIO + 4 * i), (s16)(-70 + 47 * (i & 3) + x), (s16)(i < 4 ? -37 : 11), {to[i][0], to[i][1], to[i][2], to[i][3]}};
        if ((!g_m.first && i == used) || (i == 1 && !luigi_open(g_m.item))) b[i].piece = -1;
    }
    b[5] = c_back[0]; b[5].y = (s16)(40 * (1 - come(g_m.back))); b[5].to[2] = 4; if (g_m.first) b[5].piece = -1;
    return 6;
}
_Static_assert(UI_HEAD_LUIGI == UI_HEAD_MARIO + 4 && UI_HEAD_PEACH == UI_HEAD_MARIO + 16 && UI_CALLED_PEACH == UI_HEAD_PEACH + 3, "order of the heads");

static void to_files(void) { g_m.bar_file = -1; items_away(-1); item_big(-1); for (int i = 0; i < SAVE_FILES; i++) g_item[i].front = 0; camera_to(-1); go(FILES_COME); }
static void to_page(void) { g_m.bar_file = g_m.item; go(PAGE_COMES); }

static void page_frame(void) {                              // a frame of the original's, 60 a second
    int step = g_m.step++; Button b[6]; int hit = -1;
    bool ask = false, tray = false, back = false, bar = false, window = false; g_m.guide += 1;
    switch (g_m.page) {
    case TITLE_COMES: if (step == 0) tune(TUNE_TITLE); if (step >= 30) go(TITLE_WAITS); break;
    case TITLE_WAITS:
        if (step > 25 && (g_pen.keys & (KEY_A | KEY_START) || g_pen.tap)) { sound(SE_GAME_START); tune_end(75); go(TITLE_LEAVES); }
        break;
    case TITLE_LEAVES:
        if (step == 80) { tune(TUNE_FILES); to_files(); }
        break;
    case FILES_COME: g_m.guide = 0; if (camera_there()) go(FILES); break;
    case FILES:
        point_items(-1);
        if (g_m.at >= 0 && save_file(g_m.at)->used) g_m.bar_file = g_m.at, bar = true;
        if (g_m.at >= 0) g_m.guide = 0;
        if (g_m.chosen) {
            g_m.item = g_m.last = g_m.at; sound(SE_SELECT); melody_on_time(MELODY_CHOSEN + dice(0, 4)); tune_near(true); item_big(-1); items_away(g_m.item); camera_to(g_m.item); g_item[g_m.item].front = 1; go(CHOSEN);
        } else if (g_pen.keys & KEY_B) g_m.at = -1;
        break;
    case CHOSEN: if (camera_there() && step > 60) { if (save_file(g_m.item)->used) to_page(); else { g_m.ask = UI_ASK_CREATE; go(ASK_CREATE); } } break;
    case ASK_CREATE: ask = true; if (hit = ask_buttons(b), hit = buttons(b, 2, 1), g_pen.keys & KEY_B) hit = 0;
        if (step < 20) hit = -1;
        if (hit == 1) { sound(SE_NEW); g_m.first = true; g_m.head = 0; go(PICK_COMES); }
        else if (hit == 0) { sound(SE_NO); tune_near(false); to_files(); }
        break;
    case PAGE_COMES: bar = tray = back = true; g_m.slid = true; if (step >= 20) go(PAGE); break;
    case PAGE: {
        bar = tray = back = true; int n = page_buttons(b); hit = buttons(b, n, 3); if (g_pen.keys & KEY_B) hit = 4;
        if (hit < 0) break;
        DsSave data = *save_file(g_m.item);
        if (hit == 5) { data.options ^= 16; sound(data.options & 16 ? SE_TO_LUIGI : SE_TO_MARIO); store(g_m.item, data); break; }
        if (hit == 3) { sound(SE_START); tune_end(90); go(STARTS); break; }
        if (hit == 4) sound(SE_CANCEL); else sound(SE_UPPER);
        g_m.next = hit; go(PAGE_GOES);
        break;
    }
    case PAGE_GOES:
        g_m.slid = false;
        if (step < 20) break;
        if (g_m.next == 0) { tune_near(false); g_m.bar_file = -1; items_away(-1); g_item[g_m.item].front = 0; camera_to(-1); g_m.guide = 0; go(COPY_TO); }
        else if (g_m.next == 1) { g_m.first = false; go(PICK_COMES); }
        else if (g_m.next == 2) { g_m.ask = UI_ASK_DELETE; go(ASK_DELETE); }
        else { tune_near(false); to_files(); }
        break;
    case COPY_TO: {
        back = true; g_m.guide = g_m.guide < 100 ? 100 : g_m.guide; if (!camera_there()) break;
        b[0] = c_back[0]; bool leave = g_pen.keys & KEY_B || (g_pen.was && !g_pen.down && g_m.pressed < 0 && in_piece(UI_BACK, 0, 0));
        point_items(g_m.item); if (g_m.at >= 0 && save_file(g_m.at)->used) g_m.bar_file = g_m.at, bar = true;
        if (leave) { sound(SE_CANCEL); item_big(-1); tune_near(true); items_away(g_m.item); camera_to(g_m.item); g_item[g_m.item].front = 1; go(CHOSEN); }
        else if (g_m.chosen) { g_m.target = g_m.at; sound(SE_SELECT); melody_on_time(MELODY_CHOSEN + dice(0, 4)); g_m.ask = save_file(g_m.target)->used ? UI_ASK_OVERWRITE : UI_ASK_COPY; go(ASK_COPY); }
        break;
    }
    case ASK_COPY: ask = true; ask_buttons(b); hit = buttons(b, 2, 1); if (g_pen.keys & KEY_B) hit = 0;
        if (step < 20) hit = -1;
        if (hit == 1) { sound(SE_COPY); store(g_m.target, *save_file(g_m.item)); item_big(-1); item_change(g_m.target, kind_of(g_m.target), true); g_m.next = FILES_COME; go(CHANGES); }
        else if (hit == 0) { sound(SE_NO); g_m.guide = 0; go(COPY_TO); }
        break;
    case ASK_DELETE: ask = true; ask_buttons(b); hit = buttons(b, 2, 0); if (g_pen.keys & KEY_B) hit = 0;
        if (step < 20) hit = -1;
        if (hit == 1) { sound(SE_DELETE); store(g_m.item, (DsSave){0}); item_change(g_m.item, PLANET, false); g_m.next = FILES_COME; go(CHANGES); }
        else if (hit == 0) { sound(SE_NO); to_page(); }
        break;
    case PICK_COMES: window = true; if (step == 0) sound(SE_OPEN); back = !g_m.first; if (step >= 40) go(PICK); break;
    case PICK: window = true; back = !g_m.first; pick_buttons(b); hit = buttons(b, 6, !g_m.first && save_file(g_m.item)->icon % 5 == 0 ? 2 : 0); if (g_pen.keys & KEY_B && !g_m.first) hit = 5;
        if (hit >= 0 && hit < 5) { g_m.head = hit; sound(SE_HEAD); g_m.next = ASK_PICK; go(PICK_GOES); }
        else if (hit == 5) { sound(SE_CANCEL); g_m.next = PAGE; go(PICK_GOES); }
        break;
    case PICK_GOES: if (step == 0) sound(SE_CLOSE); if (step >= 40) { if (g_m.next == PAGE) to_page(); else { g_m.ask = g_m.first ? UI_ASK_USE : UI_ASK_CHANGE; go(ASK_PICK); } } break;
    case ASK_PICK: ask = true; ask_buttons(b); hit = buttons(b, 2, 1); if (g_pen.keys & KEY_B) hit = 0;
        if (step < 20) hit = -1;
        if (hit == 1) {
            DsSave data = *save_file(g_m.item); if (!data.used) data = (DsSave){.used = 1, .lives = 4};
            sound(SE_CHANGE); data.icon = (u8)g_m.head; store(g_m.item, data); item_change(g_m.item, g_m.head + 1, false); g_m.next = PAGE; go(CHANGES);
        } else if (hit == 0) { sound(SE_NO); go(PICK_COMES); }
        break;
    case CHANGES:
        if (items_changing()) break;
        if (g_m.next == PAGE) to_page(); else { tune_near(false); to_files(); }
        break;
    case STARTS: bar = tray = back = true; if (step >= 60) g_m.quit = true; break;
    }
    bool asks = ask && g_m.page >= ASK_CREATE;
    if (asks || g_m.page == ASK_COPY || g_m.page == ASK_PICK || g_m.page == ASK_DELETE || g_m.page == ASK_CREATE) slide(&g_m.window, true, 20);
    else slide(&g_m.window, window, g_m.page == PICK_COMES || g_m.page == PICK_GOES || g_m.page == PICK ? 40 : 10);
    slide(&g_m.bar, bar, bar ? 10 : 40); slide(&g_m.tray, tray, 20); slide(&g_m.back, back, 20); slide(&g_m.slide, g_m.slid, 20); slide(&g_m.press, g_m.page == TITLE_WAITS && g_m.step > 25, g_m.page == TITLE_WAITS ? 30 : 35);
    for (int i = 0; i < SAVE_FILES; i++) item_frame(i);
    camera_frame(); g_shake *= 0.9f;
}

static void page_show(void) {                               // puts the layer over the lower screen together
    g_ui.count = 0; g_ui.alpha = 16; Button b[6];
    int page = g_m.page;
    if (page <= TITLE_LEAVES) {
        if (g_m.press > 0) { ui_put(UI_PRESS, 0, 0); if (!save_ready()) ui_put(save_newer() ? UI_NEWER : UI_NO_CARD, 0, 28); }
        float t = g_m.press; g_ui.alpha = (int)(16 * t);
        return;
    }
    if (page == ASK_CREATE || page == ASK_COPY || page == ASK_DELETE || page == ASK_PICK) {
        int x = (int)(42 * (1 - come(g_m.window))); g_ui.alpha = (int)(16 * come(g_m.window)); ui_put(g_m.ask, x, 0);
        if (page == ASK_COPY) { bool over = g_m.ask == UI_ASK_OVERWRITE; ui_put((over ? UI_ASK_OVERWRITE_FROM1 : UI_ASK_COPY_FROM1) + g_m.item, x, 0); ui_put((over ? UI_ASK_OVERWRITE_TO1 : UI_ASK_COPY_TO1) + g_m.target, x, 0); }
        if (page == ASK_PICK) { ui_put(UI_HEAD_MARIO + 4 * g_m.head, x, -40); ui_put(UI_CALLED_MARIO + 4 * g_m.head, x, 0); }
        put_buttons(b, ask_buttons(b)); return;
    }
    if (page == PICK_COMES || page == PICK || page == PICK_GOES) {
        int x = (int)(278 * (1 - come(g_m.window))); ui_put(UI_PICK, x, 0); pick_buttons(b);
        for (int i = 0; i < 5; i++) if (b[i].piece < 0) ui_put(UI_HEAD_MARIO + 4 * i + 2, b[i].x, b[i].y);
        put_buttons(b, 6); if (g_m.at >= 0 && g_m.at < 5) ui_put(UI_CALLED_MARIO + 4 * g_m.at, x, 56);
        return;
    }
    if (g_m.bar > 0 && g_m.bar_file >= 0) bar_draw(g_m.bar_file, (int)(18 * come(g_m.slide)) - (int)(50 * (1 - come(g_m.bar))));
    if (g_m.tray > 0) put_buttons(b, page_buttons(b));
    else if (g_m.back > 0 && page == COPY_TO) { b[0] = c_back[0]; b[0].y = (s16)(40 * (1 - come(g_m.back))); put_buttons(b, 1); }
    if (page == COPY_TO && g_m.guide > 40) ui_put(UI_COPY_GUIDE, 0, -10);
    if (page == FILES && g_m.guide > 180) ui_put(UI_GUIDE, 0, 24);
}

static void logo_draw(void) {
    int t = g_m.page == TITLE_COMES ? g_m.step : 1000; static int since; if (g_m.page == TITLE_COMES && !t) since = 0;
    float grow = limit((g_m.page == TITLE_COMES ? t : 30) / 4.0f, 0, 1); static float shown; shown = g_m.page == TITLE_COMES ? t : shown + 2; since = (int)shown;
    int there = g_m.page > TITLE_LEAVES ? 0 : g_m.page == TITLE_LEAVES ? (int)(31 * limit(1 - (g_m.step - 10) / 60.0f, 0, 1)) : 31;
    if (grow <= 0 || !there) return;                        // the choice of a file has only the sky up here, as in the original
    float x = 128, y = 100 - 12.6f * (1 - grow), white = limit(1 - since / 60.0f, 0, 1), react = g_m.page == TITLE_LEAVES ? limit(1 - g_m.step / 80.0f, 0, 1) : 0;
    if ((int)(white * 24 + react * 28) * there / 31) { flat_at(x, y, grow, grow); look((int)(white * 24 + react * 28) * there / 31, 40); GFX_COLOR = react > 0 ? RGB15(8, 18, 31) : 0x7FFF; draw(LIST_LOGO + 2); }
    flat_at(x, y, grow, grow); look(there, 41); draw(LIST_LOGO);
    float line = g_m.page == TITLE_LEAVES ? 1 - g_m.step / 40.0f : (since - 130) / 40.0f; int a = (int)(31 * limit(line, 0, 1));
    if (a) { flat_at(128, 182, 1, 1); look(a, 42); draw(LIST_LOGO + 1); }
    static struct { int at, wait; } gleam[7];
    if (since > 60) for (int i = 0; i < 7; i++) {
        if (--gleam[i].wait < 0) gleam[i].wait = dice(30, 110);
        float w = gleam[i].wait / 12.0f; if (w >= 1) continue;
        float s = sinf(w * (float)M_PI); flat_at(x + GLEAMS[i][0], y + GLEAMS[i][1], s * 1.6f, s * 1.6f); look(1 + (int)(30 * s) * there / 31, 43 + i); GFX_COLOR = 0x7FFF; draw(LIST_LOGO + 3);
    }
    if (g_m.page <= TITLE_WAITS) cover(0x7FFF, (int)(22 * limit(1 - (since - 5) / 155.0f, 0, 1)), 52);
}

static void files_draw(void) {
    items_draw(); flat_begin();
    if (g_cam.y > 15000) return;
    for (int n = 0; n < SAVE_FILES; n++) {
        const Item* i = &g_item[n]; Seen at = seen(i->x, i->y + i->base + 2150, i->z);
        bool all = g_m.page >= FILES_COME && (g_m.page <= FILES || g_m.page == COPY_TO || g_m.page == ASK_COPY || (g_m.page == CHANGES && g_m.next == FILES_COME));
        if (all && at.y < 210) { flat_at(at.x, at.y, 1, 1); look(31, 44 + n); draw(LIST_NUMBER + n); }
        if (i->change >= 40 && i->change < 110) for (int k = 0; k < 10; k++) {       // stars fly off when a head appears
            float t = (i->change - 40) / 70.0f, a = k * 0.628f + n, r = 14 + 50 * come(t) * (at.d < 9000 ? 1 : 0.5f); Seen m = seen(i->x, i->y + i->base + 900, i->z); int light = (int)(31 * (1 - t));
            if (light > 0) { flat_at(m.x + cosf(a) * r, m.y + sinf(a) * r + 20 * t * t, 1.5f - t, 1.5f - t); look(light, 50 + k); GFX_COLOR = k & 1 ? RGB15(31, 30, 12) : 0x7FFF; draw(LIST_LOGO + 3); }
        }
    }
    if (g_m.window > 0 && g_m.page != PICK && g_m.page != PICK_COMES && g_m.page != PICK_GOES) cover(RGB15(1, 3, 6), (int)(14 * g_m.window), 62);
}

static void screen_draw(int screen) {
    glClearColor(0, 7, 12, 31); glClearPolyID(63); glClearDepth(0x7FFF); glViewport(0, 0, 255, 191);
    sky_draw(screen);
    if (screen) files_draw(); else { flat_begin(); logo_draw(); }
}

static void menu_screens(void) {
    REG_MASTER_BRIGHT = REG_MASTER_BRIGHT_SUB = 0x8010;
    videoSetMode(MODE_5_3D); videoSetModeSub(MODE_5_2D | DISPLAY_SPR_2D_BMP_256);
    vramSetBankC(VRAM_C_LCD); vramSetBankD(VRAM_D_LCD); vramSetBankE(VRAM_E_MAIN_BG); vramSetBankG(VRAM_G_LCD); vramSetBankH(VRAM_H_LCD); vramSetBankI(VRAM_I_LCD);
    REG_BG0CNT = BG_PRIORITY_1;
    REG_BG3CNT = BG_BMP8_256x256 | BG_BMP_BASE(0) | BG_PRIORITY_0; REG_BG3PA = REG_BG3PD = 256; REG_BG3PB = REG_BG3PC = 0; REG_BG3X = REG_BG3Y = 0; dmaFillWords(0, (void*)0x06000000, 0x10000);
    for (int i = 0; i < 256; i++) BG_PALETTE[i] = ((const u16*)part(PART_PALETTE))[i];
    REG_BG3CNT_SUB = BG_BMP16_256x256 | BG_BMP_BASE(0); REG_BG3PA_SUB = REG_BG3PD_SUB = 256; REG_BG3PB_SUB = REG_BG3PC_SUB = 0; REG_BG3X_SUB = REG_BG3Y_SUB = 0; REG_BLDCNT_SUB = 0;
    for (int i = 0; i < 128; i++) OAM_SUB[i * 4] = ATTR0_DISABLED;
    for (int i = 0; i < 12; i++) {
        OAM_SUB[i * 4] = ATTR0_BMP | (i / 4 * 64); OAM_SUB[i * 4 + 1] = ATTR1_SIZE_64 | (i % 4 * 64); OAM_SUB[i * 4 + 2] = ATTR2_ALPHA(15) | (i / 4 * 8 * 32 + i % 4 * 8);
    }
    memset(VRAM_C, 0, 256 * 192 * 2); memset(VRAM_D, 0, 256 * 192 * 2);
    glInit(); glEnable(GL_TEXTURE_2D | GL_ANTIALIAS | GL_BLEND);
}

// After a vblank began: the picture just made for this screen is shown by the main engine and kept, the other one by the lower engine
static void screens_turn(int screen) {
    if (screen) {                                          // the main engine has the lower screen
        REG_DISPCNT |= DISPLAY_BG3_ACTIVE; REG_BLDCNT = BLEND_ALPHA | BLEND_SRC_BG3 | BLEND_DST_BG0; REG_BLDALPHA = g_ui.alpha | (16 - g_ui.alpha) << 8;
        lcdMainOnBottom(); vramSetBankD(VRAM_D_LCD); vramSetBankC(VRAM_C_SUB_BG);
        REG_DISPCNT_SUB = (REG_DISPCNT_SUB & ~DISPLAY_SPR_ACTIVE) | DISPLAY_BG3_ACTIVE;
        REG_DISPCAPCNT = DCAP_BANK(3) | DCAP_SIZE(3) | DCAP_ENABLE;
    } else {
        REG_DISPCNT &= ~DISPLAY_BG3_ACTIVE; REG_BLDCNT = 0;
        lcdMainOnTop(); vramSetBankC(VRAM_C_LCD); vramSetBankD(VRAM_D_SUB_SPRITE);
        REG_DISPCNT_SUB = (REG_DISPCNT_SUB & ~DISPLAY_BG3_ACTIVE) | DISPLAY_SPR_ACTIVE;
        REG_DISPCAPCNT = DCAP_BANK(2) | DCAP_SIZE(3) | DCAP_ENABLE;
    }
}

static void pen_read(int frame) {
    int x = 0, y = 0; u16 keys = ds_keys(); bool down = ds_touch(&x, &y); (void)frame;
#ifdef MENU_KEYS
    static const struct { int frame; u16 keys; } strokes[] = {MENU_KEYS};       // test aid: {frame, keys}: held from then on for 6 frames
    for (unsigned i = 0; i < sizeof strokes / sizeof *strokes; i++) if (frame >= strokes[i].frame && frame < strokes[i].frame + 6) keys |= strokes[i].keys;
#endif
#ifdef MENU_TOUCH
    static const struct { int frame, x, y; } touches[] = {MENU_TOUCH};          // test aid: {frame, x, y}: the stylus from then on, x < 0: lifted
    for (unsigned i = 0; i < sizeof touches / sizeof *touches; i++) if (frame >= touches[i].frame) x = touches[i].x, y = touches[i].y, down = x >= 0;
#endif
    g_pen.x0 = g_pen.x; g_pen.y0 = g_pen.y; g_pen.was = g_pen.down;
    if (down) { if (!g_pen.was) g_pen.x0 = x, g_pen.y0 = y; g_pen.x = x; g_pen.y = y; }
    g_pen.down = down; g_pen.tap = down && !g_pen.was; g_pen.keys = keys & ~g_pen.held; g_pen.held = keys;
}

int menu_run(void) {
    ds_started(); screen_leave(); snd_init(); memset(&g_tune, 0, sizeof g_tune); g_tune.waiting = -1;
    memset(&g_ui, 0, sizeof g_ui); u8* room = gx_alloc(256 * 192 + 32); g_ui.picture = (u8*)(((u32)room + 31) & ~31u); if (!room) ds_die("no memory for the title");
    menu_load(); menu_screens();
#ifdef MENU_FILES                                          // test aid: every file in use, each with its own head
    for (int f = 0; f < SAVE_FILES; f++) {
        DsSave d = {.used = 1, .icon = f % 5, .lives = 42, .star_bits = 5678, .misses = 1234}; memset(d.stars, 255, f ? f * 2 : 15); d.stars[SAVE_LAST_GALAXY] = f == 0 || f == 3; save_store(f, &d);
    }
#endif
    memset(&g_m, 0, sizeof g_m); g_m.last = save_last(); g_m.bar_file = -1; go(TITLE_COMES);
    for (int i = 0; i < SAVE_FILES; i++) { g_item[i] = (Item){.scale = 1, .scale_step = 30, .change = -1, .kind = kind_of(i), .base = -4000, .speed = 0.5f, .angle = dice(-60, 60), .wait = dice(60, 300)}; item_place(i); }
    camera_to(-2); g_cam = *(typeof(g_cam)*)&g_goal; g_cam_step = 60; g_dice ^= ds_ticks(); g_ui.last = -1;
    u32 last = ds_ticks(); g_time = 0; int screen = 0, shown = 0, frame = 0; float due = 0;
#ifdef MENU_TIME
    g_time = MENU_TIME;
#endif
#ifdef MENU_SKIP                                            // test aid: frames that pass before the first picture
    for (; frame < MENU_SKIP; frame++) { pen_read(frame); page_frame(); }
#endif
    int fade = 16;
    while (!g_m.quit || fade < 16) {
        ds_step("title");
        u32 begun = ds_ticks();
        if (!screen) {                                      // both screens show the same moment
            bool fresh = true;
            for (; due >= 1; due -= 1, frame++) {
                if (fresh) pen_read(frame); else g_pen.keys = 0, g_pen.tap = false, g_pen.was = g_pen.down, g_pen.x0 = g_pen.x, g_pen.y0 = g_pen.y;
                fresh = false; page_frame(); g_time += 1;
            }
            g_focal += ((g_m.page <= TITLE_LEAVES ? 200 : 240) - g_focal) * 0.05f; view_set();
            sky_turn(g_time); page_show(); ui_draw();
#ifdef MENU_LIST
            if (frame > MENU_LIST) ui_tell();
#endif
        } else ui_send();
        screen_draw(screen);
        while (GFX_STATUS & BIT(27)) {}
        u32 took = ds_ticks() - begun; int polygons = GFX_POLYGON_RAM_USAGE, corners = GFX_VERTEX_RAM_USAGE;
        glFlush(0);
        ds_wait_vblank();
        screens_turn(screen);
        if (shown < 4) shown++;
        else {                                              // from black at first, to black when the game starts
            int want = g_m.page == STARTS ? (int)(16 * limit((g_m.step - 5) / 50.0f, 0, 1)) : 0; if (fade > want) fade--; else fade = want;
            REG_MASTER_BRIGHT = REG_MASTER_BRIGHT_SUB = 0x8000 | fade;
        }
        sounds_frame(); snd_update();
        u32 now = ds_ticks(); due += (now - last) / 558567.0f; last = now; if (due > 8) due = 8;
        (void)took; (void)polygons; (void)corners;
#ifdef SOUND_TEST
        { static char kept[400]; const char* heard = snd_test(); if (strstr(heard, "voice 0")) strncpy(kept, heard, 399); if (frame > MENU_HEARD) ds_die("%s", kept); }
#endif
#ifdef MENU_STATS
        static u32 worst[2]; static int most[2], points[2]; if (took > worst[screen]) worst[screen] = took; if (polygons > most[screen]) most[screen] = polygons; if (corners > points[screen]) points[screen] = corners;
        if (frame > MENU_STATS) { struct mallinfo i = mallinfo(); ds_die("worst %lu, %lu us\npolygons %d, %d\ncorners %d, %d\nframe %d, heap %d KB\nsound late %lu, at %lu\nvoices %d%d%d%d%d%d\n%s", timerTicks2usec(worst[0]), timerTicks2usec(worst[1]), most[0], most[1], points[0], points[1], frame, i.uordblks >> 10, g_snd_late, snd_place(0), snd_playing(0), snd_playing(1), snd_playing(2), snd_playing(3), snd_playing(4), snd_playing(5), snd_gaps()); }
#endif
        screen ^= 1;
    }
    REG_MASTER_BRIGHT = REG_MASTER_BRIGHT_SUB = 0x8010; for (int i = 0; i < SND_VOICES; i++) snd_stop(i);
    free(g_menu.room); free(room);
    REG_BLDCNT = 0; REG_DISPCAPCNT = 0; lcdMainOnTop();
    return g_m.item;
}
