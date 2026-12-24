// Start-up, input, timing, statistics on the lower screen.
#include <nds.h>
#include <malloc.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ds.h"

uint16_t g_fake_io[0x200] ALIGN(4);
u32 g_stat_polys, g_stat_verts, g_stat_cut, g_stat_over;
uint32_t g_stat_parts[10];

void ds_die(const char* format, ...) {
    va_list args;
    va_start(args, format);
    static PrintConsole con;
    videoSetModeSub(MODE_0_2D);
    consoleInit(&con, 0, BgType_Text4bpp, BgSize_T_256x256, 15, 0, false, true);
    printf("\x1b[2J\x1b[0;0HSTOPPED\n\n");
    vprintf(format, args);
    va_end(args);
    for (;;) swiWaitForVBlank();
}

void ds_init(void) {
    screen_init();
#ifdef STATS
    for (u32* p = (u32*)0x2FF1000; p < (u32*)__builtin_frame_address(0) - 64; p++) *p = 0x57AC57AC;
#endif
    cpuStartTiming(0);
}

uint32_t ds_ticks(void) { return cpuGetTiming(); }
bool ds_touch(int* x, int* y) {
    TouchData t;
    if (!touchRead(&t)) return false;
    *x = t.px; *y = t.py;
    return true;
}
uint16_t ds_keys(void) { return ~REG_KEYINPUT & 0x3FF; }
void ds_wait_vblank(void) { swiWaitForVBlank(); }

typedef struct Block { struct Block* next; u32 pad[7]; } Block;
static Block* g_blocks;
void* level_alloc(uint32_t bytes) {
    Block* b = gx_alloc(sizeof *b + bytes);
    if (!b) ds_die("no memory for level data: %lu bytes", bytes);
    b->next = g_blocks; g_blocks = b;
    return b + 1;
}
void level_free_all(void) { while (g_blocks) { Block* b = g_blocks; g_blocks = b->next; free(b); } }

extern char *fake_heap_start, *fake_heap_end;
static u32 heap_size(void) { return fake_heap_end - fake_heap_start; }

static long stack_used(void) { const u32* p = (u32*)0x2FF1000; while (*p == 0x57AC57AC) p++; return 0x2FF3E80 - (long)p; }

// The frames that took longest, not counting level changes: {frame, logic, draw, reading, pages, of them new}
static u32 g_slow[8][6];
void ds_stats_slow(uint32_t logic, uint32_t draw) {
    extern uint32_t g_fetch_ticks, g_fetch_new;
    static u32 frame, ticks, misses, fresh;
    u32 row[6] = {++frame, logic, draw, g_fetch_ticks - ticks, g_rom_misses - misses, g_fetch_new - fresh};
    ticks = g_fetch_ticks; misses = g_rom_misses; fresh = g_fetch_new;
    int least = 0;
    for (int i = 1; i < 8; i++) if (g_slow[i][1] + g_slow[i][2] < g_slow[least][1] + g_slow[least][2]) least = i;
    if (frame > 60 && (frame & 31) > 3 && logic + draw > g_slow[least][1] + g_slow[least][2]) memcpy(g_slow[least], row, sizeof row);
}

// Every 32 frames: a new report, otherwise NULL.
const char* ds_stats(uint32_t logic, uint32_t draw, uint32_t total, const int32_t pos[3], int action) {
    static u32 frames, sum_logic, sum_draw, sum_total, worst, faults, misses, polys, verts;
    static char text[900];
    frames++; sum_logic += logic; sum_draw += draw; sum_total += total;
    if (logic + draw > worst) worst = logic + draw;
    if (g_stat_polys > polys) polys = g_stat_polys;
    if (g_stat_verts > verts) verts = g_stat_verts;
    if (frames < 32) return NULL;
    struct mallinfo mi = mallinfo();
    char* t = text;
    t += siprintf(t, "frame %lu  logic %lu  draw %lu  worst %lu us\n", timerTicks2usec(sum_total / frames),
                  timerTicks2usec(sum_logic / frames), timerTicks2usec(sum_draw / frames), timerTicks2usec(worst));
    t += siprintf(t, "polygons %lu  vertices %lu  heap %u of %u KB\n", polys, verts, mi.uordblks >> 10, (heap_size() - 1) >> 10);
    t += siprintf(t, "reads %lu/frame  pages %lu  detail %lu %d over %lu\n", (g_rom_faults - faults) / frames, g_rom_misses - misses, g_stat_cut, gx_reach(), g_stat_over);
    t += siprintf(t, "Mario %ld %ld %ld  action %d\n", pos[0], pos[1], pos[2], action);
    t += siprintf(t, "view %ld fig %ld cull %ld send %ld gx %ld\npose %ld mesh %ld collect %ld stack %ld\n", (g_stat_parts[1] - g_stat_parts[0]) / 33 / frames, (g_stat_parts[2] - g_stat_parts[1]) / 33 / frames,
                  (g_stat_parts[3] - g_stat_parts[2]) / 33 / frames, (g_stat_parts[4] - g_stat_parts[3]) / 33 / frames, (g_stat_parts[5] - g_stat_parts[4]) / 33 / frames,
                  g_stat_parts[6] / 33 / frames, g_stat_parts[7] / 33 / frames, g_stat_parts[8] / 33 / frames, stack_used());
#ifdef SLOW
    t = text;
    for (int i = 0; i < 8; i++)
        t += siprintf(t, "f%lu logic %lu draw %lu read %lu: %lu, %lu new\n", g_slow[i][0], timerTicks2usec(g_slow[i][1]), timerTicks2usec(g_slow[i][2]),
                      timerTicks2usec(g_slow[i][3]), g_slow[i][4], g_slow[i][5]);
#endif
    memset(g_stat_parts, 0, sizeof g_stat_parts);
#ifdef PROFILE
    for (int k = 0; k < 6; k++) {
        RomSpot* top = &g_rom_spots[0];
        for (int i = 1; i < ROM_SPOTS; i++) if (g_rom_spots[i].count > top->count) top = &g_rom_spots[i];
        t += siprintf(t, "%08lx %lu%s", top->pc, top->count / frames, k & 1 ? "\n" : "    "); top->count = 0;
    }
    memset(g_rom_spots, 0, sizeof g_rom_spots);
#endif
    faults = g_rom_faults; misses = g_rom_misses;
    frames = sum_logic = sum_draw = sum_total = worst = polys = verts = 0;
    return text;
}
