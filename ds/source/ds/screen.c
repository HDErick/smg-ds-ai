// The 2D side: the picture behind the 3D scene, fades, windows, and the lower screen.
// The game still writes GBA display registers; they land in g_fake_io and are translated here once per frame.
#include <nds.h>
#include <string.h>
#include "ds.h"

extern const u16 game_palette[256];

static const void* g_shown;              // cartridge address of the picture in bank C
static bool g_wide;                      // 512x256 with palette, instead of 256x256 direct colour
static s32 g_x, g_y;
static s16 g_dx, g_dy;
static u16 g_lines[2][192] ALIGN(32);
static u8 g_line_set;
static const u16* volatile g_window;
static bool g_window_next, g_sprites_outside;
static void window_restart(void);

#define BACK ((u16*)0x06000000)
#define PANEL ((u16*)0x06200000)

void screen_init(void) {
    videoSetMode(MODE_5_3D | DISPLAY_SPR_ACTIVE | DISPLAY_SPR_1D | DISPLAY_SPR_1D_SIZE_32);
    vramSetBankC(VRAM_C_MAIN_BG_0x06000000);
    vramSetBankF(VRAM_F_MAIN_SPRITE_0x06400000);
    vramSetBankG(VRAM_G_MAIN_SPRITE_0x06404000);
    REG_BG0CNT = BG_PRIORITY_1;
    REG_BG3PB = REG_BG3PC = 0;
    static u16 palette[256];
    memcpy(palette, game_palette, sizeof palette);
    palette[0] = 0;
    for (int i = 0; i < 256; i++) BG_PALETTE[i] = palette[i];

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
    for (int i = 0; i < 256; i++) BG_PALETTE_SUB[i] = BG_PALETTE[i];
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
                u16 a = BG_PALETTE[row[x]], b = BG_PALETTE[row[(x + 1) & 127]];
                out[x * 2] = a | 0x8000; out[x * 2 + 1] = between(a, b) | 0x8000;
            }
            for (int x = 0; x < 256; x++) BACK[y * 256 + x] = out[x];
        }
        g_shown = sky; g_wide = false;
    }
    g_x = (yaw * -163 >> 8) * 256 - 8 * 256;
    g_y = (-pitch * 141 >> 8) * 256 + 64 * 256;
    g_dx = 256; g_dy = 171;
}

void screen_picture(const void* picture, int w, int h, int x16, int y16) {
    if (g_shown != picture) {
        static u8 row[512];
        REG_DISPCNT &= ~DISPLAY_BG3_ACTIVE;
        for (int y = 0; y < h && y < 256; y++) {
            rom_read(row, (const u8*)picture + y * w, w);
            for (int x = 0; x < 256; x++) BACK[y * 256 + x] = row[x * 2] | row[x * 2 + 1] << 8;
        }
        g_shown = picture; g_wide = true;
    }
    g_x = x16 * 16; g_y = y16 * 16;
    g_dx = 240; g_dy = 107;               // the GBA shows 240x80 of it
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
    if (text) videoSetModeSub(MODE_5_2D | DISPLAY_BG3_ACTIVE);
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
    u16 mix = g_fake_io[0x50 / 2], first = mix & BLEND_SRC_SPRITE, second = BLEND_DST_BG3 | BLEND_DST_BACKDROP;
    if (mix & 4) first |= BLEND_SRC_BG0 | BLEND_SRC_BG3;
    if (mix & 32) first |= BLEND_SRC_BACKDROP;
    if (mix & 0x0400) second |= BLEND_DST_BG0;
    if (!(mix & 0xC0)) first |= BLEND_SRC_BG0;       // see-through 3D surfaces in front of the sky
    REG_BLDCNT = first | (mix & 0xC0) | second;
    REG_BLDALPHA = g_fake_io[0x52 / 2];
    REG_BLDY = g_fake_io[0x54 / 2];

    if (g_shown) {
        REG_BG3CNT = (g_wide ? BG_BMP8_512x256 : BG_BMP16_256x256) | BG_BMP_BASE(0) | BG_WRAP_ON | BG_PRIORITY_3;
        REG_BG3PA = g_dx; REG_BG3PD = g_dy; REG_BG3X = g_x; REG_BG3Y = g_y;
        REG_DISPCNT |= DISPLAY_BG3_ACTIVE;
    }

    g_window = g_window_next ? g_lines[g_line_set] : NULL;
    window_restart();
}
