// The 2D side: the picture behind the 3D scene, fades, windows, and the lower screen.
// The game still writes GBA display registers; they land in g_fake_io and are translated here once per frame.
#include <nds.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "ds.h"

extern const u16 game_palette[256];

static const void* g_shown;              // cartridge address of the picture in bank C
static bool g_wide;                      // 512x256 with palette, instead of 256x256 direct colour
static s32 g_x, g_y;
static s16 g_dx, g_dy, g_down_x, g_right_y;       // how the picture lies on the screen: the last two only while it is turned
static u16 g_palette[256];               // the game's
static u16 g_lines[2][192] ALIGN(32);
static u8 g_line_set;
static const u16* volatile g_window;
static bool g_window_next, g_sprites_outside;
static void window_restart(void);
static void idle(void) {}

#define BACK ((u16*)0x06000000)
#define PANEL ((u16*)0x06200000)

void screen_init(void) {
    g_shown = NULL; g_window = NULL; g_window_next = false; REG_BLDCNT = 0;
    videoSetMode(MODE_5_3D | DISPLAY_SPR_ACTIVE | DISPLAY_SPR_1D | DISPLAY_SPR_1D_SIZE_32);
    vramSetBankC(VRAM_C_MAIN_BG_0x06000000);
    vramSetBankF(VRAM_F_MAIN_SPRITE_0x06400000);
    vramSetBankG(VRAM_G_MAIN_SPRITE_0x06404000);
    REG_BG0CNT = BG_PRIORITY_1;
    REG_BG3PB = REG_BG3PC = 0;
    memcpy(g_palette, game_palette, sizeof g_palette);
    g_palette[0] = 0;
    dmaCopy(g_palette, BG_PALETTE, sizeof g_palette);

    irqSet(IRQ_VBLANK, window_restart);
    irqEnable(IRQ_VBLANK);
}

// The lower screen for the game's picture, at first and after ds_step's text
static void panel_mode(void) {
    videoSetModeSub(MODE_5_2D);
    vramSetBankH(VRAM_H_SUB_BG);
    vramSetBankI(VRAM_I_SUB_BG_0x06208000);
    REG_BG3CNT_SUB = BG_BMP8_256x256 | BG_BMP_BASE(0);
    REG_BG3PA_SUB = REG_BG3PD_SUB = 256; REG_BG3PB_SUB = REG_BG3PC_SUB = 0;
    REG_BG3X_SUB = REG_BG3Y_SUB = 0;
    for (int i = 0; i < 256; i++) BG_PALETTE_SUB[i] = g_palette[i];
}

static u16 between(u16 a, u16 b) { return ((a & 0x7BDE) >> 1) + ((b & 0x7BDE) >> 1); }

void screen_sky(const void* sky, int32_t yaw, int32_t pitch) {
    if (g_shown != sky) {
        static u8 row[128];
        static u16 out[256];
        REG_DISPCNT &= ~DISPLAY_BG3_ACTIVE;
        for (int y = 0; y < 256; y++) {      // twice as wide, with in-between colours
            rom_read(row, (const u8*)sky + y * 128, 128);
            for (int x = 0; x < 128; x++) {
                u16 a = g_palette[row[x]], b = g_palette[row[(x + 1) & 127]];
                out[x * 2] = a | 0x8000; out[x * 2 + 1] = between(a, b) | 0x8000;
            }
            for (int x = 0; x < 256; x++) BACK[y * 256 + x] = out[x];
        }
        g_shown = sky; g_wide = false;
    }
    g_x = (yaw * -163 >> 8) * 256 - 8 * 256;
    g_y = (-pitch * 141 >> 8) * 256 + 64 * 256;
    g_dx = 256; g_dy = 171; g_down_x = g_right_y = 0;
}

// --- the galaxies' own skies, by tools/skies.py: all around at once, 512 pixels for the full turn and 256 from pole to pole -------------
#include "skies.h"
static const struct { const char *stage, *sky; bool lies; } g_skies[] = {SKIES {NULL, NULL}};
bool screen_sky_round(const char* stage, const int32_t front[3], const int32_t up[3], int lens) {
    static const void* found; static const char* asked; static bool lies;                 // lies: on its side, see skies.py
    s32 turned[2][3];
    if (asked != stage) {
        asked = stage; found = NULL;
        for (int i = 0; g_skies[i].stage; i++) if (!strcmp(g_skies[i].stage, stage)) { found = &g_skies[i].sky; lies = g_skies[i].lies; }
    }
    if (!found) return false;
    if (g_shown != found) {
        char path[48]; static u16 row[256] ALIGN(32);
        siprintf(path, "nitro:/skies/%s.bin", *(const char* const*)found);
        FILE* f = fopen(path, "rb");
        if (!f) { found = NULL; return false; }
        REG_DISPCNT &= ~DISPLAY_BG3_ACTIVE;
        fread(row, 1, 512, f); for (int i = 1; i < 256; i++) BG_PALETTE[i] = row[i];
        for (int y = 0; y < 256; y++) { fread(row, 1, 512, f); for (int x = 0; x < 256; x++) BACK[y * 256 + x] = row[x]; }
        fclose(f); g_shown = found; g_wide = true;
    }
    if (lies) {
        static const float way[2] = {SKY_LIES};
        for (int i = 0; i < 2; i++) {
            const s32* v = i ? up : front;
            turned[i][0] = -way[0] * v[0] + way[1] * v[1]; turned[i][1] = v[2]; turned[i][2] = way[1] * v[0] + way[0] * v[1];
        }
        front = turned[0]; up = turned[1];
    }
    // The picture is flat, the sky is not: it lies as the middle of the screen needs it. Short of the poles it stops
    float x = front[0], y = front[1], z = front[2], flat = sqrtf(x * x + y * y), all = sqrtf(flat * flat + z * z);
    if (flat < 0.001f * all) { x = 1; y = 0; flat = 1; }
    float side[3] = {y / flat, -x / flat, 0}, c = flat / all, s = z / all, north[3] = {-x / flat * s, -y / flat * s, c};
    float right[3] = {(float)front[1] * up[2] - (float)front[2] * up[1], (float)front[2] * up[0] - (float)front[0] * up[2], (float)front[0] * up[1] - (float)front[1] * up[0]};
    float a = right[0] * side[0] + right[1] * side[1], b = right[0] * north[0] + right[1] * north[1] + right[2] * north[2], n = sqrtf(a * a + b * b);
    if (n > 0) { a /= n; b /= n; } else a = 1;
    float step = 512 / 6.2831853f / (lens / 8.0f) * 256, wide = step / (c < 0.5f ? 0.5f : c), lat = asinf(s > 1 ? 1 : s < -1 ? -1 : s);
    lat = lat > 1.0f ? 1.0f : lat < -1.0f ? -1.0f : lat;
    g_dx = a * wide; g_right_y = -b * step; g_down_x = b * wide; g_dy = a * step;
    float u = 256 - atan2f(-x, y) * (512 / 6.2831853f), v = 128 - lat * (512 / 6.2831853f);
    g_x = (s32)(u * 256) - 128 * g_dx - 96 * g_down_x; g_y = (s32)(v * 256) - 128 * g_right_y - 96 * g_dy;
    return true;
}

#ifdef TEST_MENU
void screen_plain(u16 low, u16 high) {                       // from dark to light, for the comparison page
    static const u8 plain;
    static int again;                                        // melonDS at a higher resolution misses a part of what is written while the layer is off
    if (g_shown != &plain) again = 3;
    if (again) {
        if (again-- == 3) REG_DISPCNT &= ~DISPLAY_BG3_ACTIVE;
        for (int y = 0; y < 256; y++)
            for (int x = 0; x < 256; x++) {
                u16 c = 0x8000;
                for (int k = 0; k < 15; k += 5) c |= (((low >> k & 31) * (191 - (y < 191 ? y : 191)) + (high >> k & 31) * (y < 191 ? y : 191)) / 191) << k;
                BACK[y * 256 + x] = c;
            }
        g_shown = &plain; g_wide = false;
    }
    g_x = g_y = 0; g_dx = g_dy = 256; g_down_x = g_right_y = 0;
}
#endif

void screen_picture(const void* picture, int w, int h, int x16, int y16) {
    if (g_shown != picture) {
        static u8 row[512];
        REG_DISPCNT &= ~DISPLAY_BG3_ACTIVE;
        for (int y = 0; y < h && y < 256; y++) {
            rom_read(row, (const u8*)picture + y * w, w);
            for (int x = 0; x < 256; x++) BACK[y * 256 + x] = row[x * 2] | row[x * 2 + 1] << 8;
        }
        dmaCopy(g_palette, BG_PALETTE, sizeof g_palette);
        g_shown = picture; g_wide = true;
    }
    g_x = x16 * 16; g_y = y16 * 16;
    g_dx = 240; g_dy = 107; g_down_x = g_right_y = 0;               // the GBA shows 240x80 of it
}

void screen_window(const uint16_t* lines, bool sprites_outside) {
    g_window_next = lines != NULL;
    if (!lines) return;
    g_line_set ^= 1;
    u16* out = g_lines[g_line_set];
    for (int y = 0; y < 192; y++) {
        // bars fill the taller screen; the round wipe keeps its shape, like the 3D picture
        int from = sprites_outside ? y * 160 / 192 : (y - 96) * 15 / 16 + 80;
        from = from < 0 ? 0 : from > 159 ? 159 : from;
        u32 l = lines[from], a = (l >> 8) * 16 / 15, b = (l & 255) * 16 / 15;
        out[y] = a << 8 | (b > 255 ? 255 : b);
    }
    DC_FlushRange(out, sizeof g_lines[0]);
    g_sprites_outside = sprites_outside;
}

void screen_film(void (*vblank)(void)) {
    static u32 before;
    ds_wait_vblank();
    REG_MASTER_BRIGHT = 0x8010;
    if (vblank) {
        g_window = NULL; g_window_next = false; window_restart();
        before = REG_DISPCNT;
        REG_DISPCNT = (before & ~(DISPLAY_BG0_ACTIVE | DISPLAY_SPR_ACTIVE | DISPLAY_WIN0_ON)) | DISPLAY_BG3_ACTIVE;
        for (int i = 0; i < 256 * 192; i++) BACK[i] = 0x8000;
        REG_BG3CNT = BG_BMP16_256x256 | BG_BMP_BASE(0) | BG_PRIORITY_3;
        REG_BG3PA = REG_BG3PD = 256; REG_BG3PB = REG_BG3PC = 0; REG_BG3X = REG_BG3Y = 0; REG_BLDCNT = 0;
        REG_MASTER_BRIGHT_SUB = 0x8010;                 // nothing below either, unless the film has something for it
        irqSet(IRQ_VBLANK, vblank);
        REG_MASTER_BRIGHT = 0;
    } else {
        irqSet(IRQ_VBLANK, window_restart);
        REG_DISPCNT = before & ~DISPLAY_BG3_ACTIVE;
        g_shown = NULL;
        videoSetModeSub(MODE_5_2D);                     // without its layer: screen_panel sets it up again
        REG_MASTER_BRIGHT_SUB = 0;
    }
}

void screen_leave(void) {                    // before something else takes all of the 2D side; screen_init and screen_back return to the game
    g_window = NULL; window_restart(); irqSet(IRQ_VBLANK, idle);
}
void screen_back(void) { screen_init(); videoSetModeSub(MODE_5_2D); ds_screen_lost(); }        // screen_panel sets the lower one up again

void screen_panel(const uint8_t* picture) {
    bool text = !(REG_DISPCNT_SUB & DISPLAY_BG3_ACTIVE);
    if (text) panel_mode();
    for (int y = 0; y < 192; y++) {
        int sy = y - 16; sy = sy < 0 ? 0 : sy > 159 ? 159 : sy;
        const u16* from = (const u16*)(picture + sy * 240);
        u16* to = PANEL + y * 128;
        u16 left = (from[0] & 255) * 0x101, right = (from[119] >> 8) * 0x101;
        for (int x = 0; x < 4; x++) { to[x] = left; to[124 + x] = right; }
        for (int x = 0; x < 120; x++) to[4 + x] = from[x];
    }
    if (text) { videoSetModeSub(MODE_5_2D | DISPLAY_BG3_ACTIVE); REG_MASTER_BRIGHT_SUB = 0; }
}

// The table is read again for every picture, also when the game takes longer than one: hence an interrupt.
static void window_restart(void) {
    const u16* lines = g_window;
    DMA_CR(0) = 0;
    if (lines) {
        WIN0_Y0 = 0; WIN0_Y1 = 192;
        WIN_IN = 0x3F; WIN_OUT = g_sprites_outside ? 0x10 : 0;
        *(vu16*)0x04000040 = lines[0];
        DMA_SRC(0) = (u32)(lines + 1); DMA_DEST(0) = 0x04000040;
        DMA_CR(0) = DMA_ENABLE | DMA_REPEAT | DMA_START_HBL | DMA_16_BIT | DMA_SRC_INC | DMA_DST_FIX | 1;
        REG_DISPCNT |= DISPLAY_WIN0_ON;
    } else REG_DISPCNT &= ~DISPLAY_WIN0_ON;
}

void screen_vblank(void) {
    // fades and see-through sprites: the GBA's one picture layer is the 3D layer plus the picture behind it here
    u16 mix = g_fake_io[0x50 / 2], amount = g_fake_io[0x54 / 2] & 31; bool all = (mix & 0xB4) == 0xB4;
    // The 3D layer blends with what lies behind it and takes no part in fades: those of the whole picture go through the main brightness
    REG_MASTER_BRIGHT = all ? (mix & 0x40 ? 0x8000 : 0x4000) | (amount > 16 ? 16 : amount) : 0;
    if (all) mix = 0;
    u16 first = mix & BLEND_SRC_SPRITE, second = BLEND_DST_BG3 | BLEND_DST_BACKDROP;
    if (mix & 4) first |= BLEND_SRC_BG0 | BLEND_SRC_BG3;
    if (mix & 32) first |= BLEND_SRC_BACKDROP;
    if (mix & 0x0400) second |= BLEND_DST_BG0;
    if (!(mix & 0xC0)) first |= BLEND_SRC_BG0;       // see-through 3D surfaces in front of the sky
    REG_BLDCNT = first | (mix & 0xC0) | second;
    REG_BLDALPHA = g_fake_io[0x52 / 2];
    REG_BLDY = g_fake_io[0x54 / 2];

    if (g_shown) {
        REG_BG3CNT = (g_wide ? BG_BMP8_512x256 : BG_BMP16_256x256) | BG_BMP_BASE(0) | BG_WRAP_ON | BG_PRIORITY_3;
        REG_BG3PA = g_dx; REG_BG3PD = g_dy; REG_BG3PB = g_down_x; REG_BG3PC = g_right_y; REG_BG3X = g_x; REG_BG3Y = g_y;
        REG_DISPCNT |= DISPLAY_BG3_ACTIVE;
    }

    g_window = g_window_next ? g_lines[g_line_set] : NULL;
    window_restart();
}
