// Start-up, input, timing, statistics on the lower screen.
#include <nds.h>
#include <malloc.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ds.h"
#define BUILD_NAME __DATE__ " " __TIME__      // tells which build a photo shows

uint16_t g_fake_io[0x200] ALIGN(4);
u32 g_stat_polys, g_stat_verts, g_stat_cut, g_stat_over;
uint32_t g_stat_parts[10];

// --- text on the lower screen: start-up steps, errors, the freeze report ----------------------------------------------
static bool g_text_on, g_starting = true, g_dead;
static volatile bool g_taken;
static const char* volatile g_step = "start";
static volatile u32 g_steps;
static Thread* g_main;
static Thread g_watch;
static u8 g_watch_stack[6144] ALIGN(8);
volatile u32 g_card_busy, g_card_sector, g_card_count, g_card_reads, g_card_fails, g_card_since;    // save.c

static void text_on(void) {
    static PrintConsole con;
    videoSetModeSub(MODE_0_2D);
    vramSetBankH(VRAM_H_SUB_BG);
    REG_MASTER_BRIGHT_SUB = 0;
    consoleInit(&con, 0, BgType_Text4bpp, BgSize_T_256x256, 15, 0, false, true);
    g_text_on = true;
}

void ds_step(const char* name) {
    g_step = name; g_steps++;
    if (g_starting) iprintf("%s\n", name);
    else if (g_text_on && !g_dead) { g_text_on = false; g_taken = true; }
}
void ds_started(void) { if (g_starting) { g_starting = g_text_on = false; g_taken = true; } }
void ds_screen_lost(void) { g_taken = true; }
bool ds_screen_taken(void) { bool t = g_taken; g_taken = false; return t; }

static int watch(void* unused) {
    u32 seen = 0, still = 0;
    for (;;) {
        threadWaitForVBlank();
        if (g_steps != seen) { seen = g_steps; still = 0; continue; }
        if (g_dead || ++still % 300) continue;                      // 5 seconds, then every 5 seconds
        if (!g_text_on || g_starting) text_on();
        const u32* r = g_main->ctx.r;
        iprintf("\x1b[2J\x1b[0;0HNOTHING HAPPENED FOR %lu SECONDS\nPlease take a photo of this.\n\n", still / 60);
        iprintf("step: %s\n(number %lu)\n\n", g_step, seen);
        iprintf("main %s\npc %08lx lr %08lx\nsp %08lx cpsr %08lx\n\n", g_main->status == ThrStatus_Running ? "running" : "waiting", r[15], r[14], r[13], g_main->ctx.psr);
        iprintf("card %s\nsector %lu, %lu long\nreads %lu, failed %lu\nwaiting %lu ms\n", g_card_busy == 1 ? "READING" : g_card_busy ? "WRITING" : "idle",
                g_card_sector, g_card_count, g_card_reads, g_card_fails, g_card_busy ? (ds_ticks() - g_card_since) / 33514 : 0);
        iprintf("pages %lu, faults %lu\n\n3D status %08lx\npolygons %d\n", g_rom_misses, g_rom_faults, (u32)GFX_STATUS, GFX_POLYGON_RAM_USAGE);
        const u32* s = (const u32*)(r[13] & ~3u);                   // return addresses are among these
        extern const u8 __game_code_start[], __exidx_start[];
        int n = 0;
        for (; s < (u32*)0x2FF3E80 && (u32)s >= 0x2FF0000 && n < 9; s++)
            if (*s - (u32)__game_code_start < (u32)(__exidx_start - __game_code_start)) iprintf("%08lx%s", *s, ++n % 3 ? " " : "\n");
    }
    return 0;
}

void ds_die(const char* format, ...) {
    va_list args;
    va_start(args, format);
    g_dead = true;
    text_on();
    iprintf("\x1b[2J\x1b[0;0HSTOPPED\n\n");
    viprintf(format, args);
    va_end(args);
    iprintf("\n\nstep: %s", g_step);
    iprintf("\ncard reads %lu, failed %lu", g_card_reads, g_card_fails);
    for (;;) swiWaitForVBlank();
}

#ifdef DIRTY
// Test aid: {seed}: leaves junk in all free memory, as a flashcard's menu does. An emulator starts with zeros.
#include <unistd.h>
static void make_dirty(void) {
    extern char* fake_heap_end;
    u32 x = DIRTY * 2654435769u + 1;
#define JUNK (x ^= x << 13, x ^= x >> 17, x ^= x << 5)
    for (u32* p = (u32*)(((u32)sbrk(0) + 3) & ~3u); p < (u32*)fake_heap_end; p++) *p = JUNK;
    for (u32* p = (u32*)0x2FF2400; p < (u32*)__builtin_frame_address(0) - 64; p++) *p = JUNK;
    vramSetBankA(VRAM_A_LCD); vramSetBankB(VRAM_B_LCD); vramSetBankC(VRAM_C_LCD); vramSetBankD(VRAM_D_LCD); vramSetBankE(VRAM_E_LCD);
    vramSetBankF(VRAM_F_LCD); vramSetBankG(VRAM_G_LCD); vramSetBankH(VRAM_H_LCD); vramSetBankI(VRAM_I_LCD);
    for (u32* p = (u32*)0x06800000; p < (u32*)0x068A4000; p++) *p = JUNK;
    for (u32* p = (u32*)0x05000000; p < (u32*)0x05000800; p++) *p = JUNK;
    for (u32* p = (u32*)0x07000000; p < (u32*)0x07000800; p++) *p = JUNK;
}
#endif

void ds_init(void) {
#ifdef DIRTY
    make_dirty();
#endif
    screen_init();
#ifdef STATS
    for (u32* p = (u32*)0x2FF2400; p < (u32*)__builtin_frame_address(0) - 64; p++) *p = 0x57AC57AC;
#endif
    cpuStartTiming(0);
    text_on();
    iprintf("SMG DS " BUILD_NAME "\n\n");
    g_main = threadGetSelf();
    threadPrepare(&g_watch, watch, NULL, g_watch_stack + sizeof g_watch_stack, 0x10);
    threadAttachLocalStorage(&g_watch, NULL);
    threadStart(&g_watch);
}

uint32_t ds_ticks(void) { return cpuGetTiming(); }
bool ds_touch(int* x, int* y) {
    TouchData t;
    if (!touchRead(&t)) return false;
    *x = t.px; *y = t.py;
    return true;
}
// libnds reads the console's escape sequences with this one. The library's version brings 30 KB of code and tables along
int siscanf(const char* s, const char* format, ...) {
    va_list to; va_start(to, format);
    int found = 0;
    for (; *format; format++) {
        if (*format != '%') { if (*s++ != *format) break; continue; }
        if (*++format == 'c') { if (!*s) break; *va_arg(to, char*) = *s++; found++; continue; }
        char* end; long n = strtol(s, &end, 10);
        if (end == s) break;
        *va_arg(to, int*) = n; s = end; found++;
    }
    va_end(to);
    return found;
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

static long stack_used(void) { const u32* p = (u32*)0x2FF2400; while (*p == 0x57AC57AC) p++; return 0x2FF3E80 - (long)p; }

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

#ifdef CARD_TEST
u32 g_start_ticks, g_start_pages, g_start_commands, g_start_sectors;
void ds_card_started(void) {
    extern u32 g_card_commands, g_card_sectors;
    if (g_start_ticks) return;
    g_start_ticks = ds_ticks(); g_start_pages = g_rom_misses; g_start_commands = g_card_commands; g_start_sectors = g_card_sectors;
}
#endif

#ifdef SAMPLE
// Test aid: {microseconds}: where the processor is during game logic, every fourth line of the screen, counted only for frames whose
// logic takes longer than that. The report lists the busiest pieces of 128 bytes; look them up in game.elf with nm.
static u8 g_sample_stack[2048] ALIGN(8);
static Thread g_sampler;
static volatile bool g_sampling;
static u32 g_sample_pc[1024], g_sample_frames;
static volatile int g_sample_n;
#ifdef SAMPLE_CALLS         // counts everything that is being called at that moment, not only the innermost function
#define SAMPLE_LINES 16
static void sample_calls(void) {
    static u16 seen[0x8000]; static u16 turn; turn++;
    const u32* sp = (const u32*)g_main->ctx.r[13];
    for (int i = 0; i < 1500 && ((u32)&sp[i] & 0x3FFF) != 0 && g_sample_n < 1024; i++) {
        u32 v = sp[i];
        if (v - 0x02000000 >= 0xA0000) continue;
        if (v & 1 ? (((const u16*)(v - 1))[-1] & 0xE800) != 0xE800 || (((const u16*)(v - 1))[-2] & 0xF800) != 0xF000
                  : (v & 3) || (((const u32*)v)[-1] >> 24 != 0xEB && ((const u32*)v)[-1] >> 25 != 0x7D)) continue;
        u32 b = (v - 0x02000000) >> 7;
        if (seen[b] == turn) continue;
        seen[b] = turn; g_sample_pc[g_sample_n++] = v;
    }
}
#else
#define SAMPLE_LINES 4
static void sample_calls(void) { if (g_sample_n < 1024) g_sample_pc[g_sample_n++] = g_main->ctx.r[15]; }
#endif
static u16 g_sample_count[0x8000 + 0x200];
static int sampler(void* unused) {
    REG_DISPSTAT |= DISP_HBLANK_IRQ;
    irqEnable(IRQ_HBLANK);
    for (;;) {
        threadIrqWait(true, IRQ_HBLANK);          // not all of them: that would slow the game down too much
        if (REG_VCOUNT % SAMPLE_LINES == 0 && g_sampling) sample_calls();
    }
}
void ds_sample(bool on) {
    static u32 start;
    if (on) {
        if (!g_sampler.ctx.r[13]) {
            threadPrepare(&g_sampler, sampler, NULL, g_sample_stack + sizeof g_sample_stack, 0x08);
            threadAttachLocalStorage(&g_sampler, NULL);
            threadStart(&g_sampler);
        }
        g_sample_n = 0; start = ds_ticks(); g_sampling = true; return;
    }
    g_sampling = false;
    if (timerTicks2usec(ds_ticks() - start) < SAMPLE) return;
    g_sample_frames++;
    for (int i = 0; i < g_sample_n; i++) {
        u32 pc = g_sample_pc[i];
        g_sample_count[pc >= 0x02000000 && pc < 0x02400000 ? (pc - 0x02000000) >> 7 : 0x8000 | (pc >> 7 & 0x1FF)]++;
    }
}
const char* ds_sample_report(void) {
    static char text[1000];
    static u16 shown[36];
    char* t = text + siprintf(text, "%lu slow frames\n", g_sample_frames);
    for (int k = 0; k < 36; k++) {
        int top = 0;
        for (int i = 1; i < 0x8200; i++) if (g_sample_count[i] > g_sample_count[top]) top = i;
        shown[k] = g_sample_count[top];
        t += siprintf(t, "%s%05x %u%s", top & 0x8000 ? "i" : "", (top & 0x7FFF) << 7, shown[k], k % 4 == 3 ? "\n" : " ");
        g_sample_count[top] = 0;
    }
    return text;
}
#endif

// Every 32 frames: a new report, otherwise NULL.
const char* ds_stats(uint32_t logic, uint32_t draw, uint32_t total, const int32_t pos[3], int action) {
    static u32 frames, sum_logic, sum_draw, sum_total, worst, faults, misses, polys, verts;
    static char text[900];
    frames++; sum_logic += logic; sum_draw += draw; sum_total += total;
    if (logic + draw > worst) worst = logic + draw;
    if (g_stat_polys > polys) polys = g_stat_polys;
    if (g_stat_verts > verts) verts = g_stat_verts;
#ifndef STATS_EVERY
#define STATS_EVERY 32      // writing the report costs a few frames itself
#endif
    if (frames < STATS_EVERY) return NULL;
    struct mallinfo mi = mallinfo();
    char* t = text;
    t += siprintf(t, "frame %lu  logic %lu  draw %lu  worst %lu us\n", timerTicks2usec(sum_total / frames),
                  timerTicks2usec(sum_logic / frames), timerTicks2usec(sum_draw / frames), timerTicks2usec(worst));
    t += siprintf(t, "polygons %lu  vertices %lu  heap %u/%u %dp\n", polys, verts, mi.uordblks >> 10, (heap_size() - 1) >> 10, rom_cache_slots());
    t += siprintf(t, "reads %lu/frame  pages %lu  detail %lu %d over %lu\n", (g_rom_faults - faults) / frames, g_rom_misses - misses, g_stat_cut, gx_reach(), g_stat_over);
#define PART(n) (g_stat_parts[n] / 33 / frames)
#define STEP(n) ((g_stat_parts[(n) + 1] - g_stat_parts[n]) / 33 / frames)
    t += siprintf(t, "collect %ld of %ld send %ld fig %ld\n", PART(8), STEP(2), STEP(3), STEP(1));
    t += siprintf(t, "view %ld gx %ld pose %ld mesh %ld stack %ld\n", STEP(0), STEP(4), PART(6), PART(7), stack_used());
    t += siprintf(t, "Mario %ld %ld %ld  action %d", pos[0], pos[1], pos[2], action);
    extern u32 g_stat_full;
    t += siprintf(t, "  full %lu\n", g_stat_full);
#ifdef TEST_NOTE
    extern char g_test_note[];            // test aid: text from a TEST_TICK
    t += siprintf(t, "%s", g_test_note);
#endif
#ifdef SOUND_GAPS
    t += siprintf(t, "%s", snd_gaps());
#endif
#ifdef CARD_TEST
    extern u32 g_card_commands, g_card_sectors, g_start_ticks, g_start_pages, g_start_commands, g_start_sectors;
    static u32 commands, sectors;
    t += siprintf(t, "start %lu ms: %lu pages, %lu reads, %lu sectors\nnow %lu reads, %lu sectors in 32 frames\n", g_start_ticks / 33514, g_start_pages,
                  g_start_commands, g_start_sectors, g_card_commands - commands, g_card_sectors - sectors);
    commands = g_card_commands; sectors = g_card_sectors;
#endif
#ifdef SLOW
    t = text;
    for (int i = 0; i < 8; i++)
        t += siprintf(t, "f%lu logic %lu draw %lu read %lu: %lu, %lu new\n", g_slow[i][0], timerTicks2usec(g_slow[i][1]), timerTicks2usec(g_slow[i][2]),
                      timerTicks2usec(g_slow[i][3]), g_slow[i][4], g_slow[i][5]);
#endif
    memset(g_stat_parts, 0, sizeof g_stat_parts);
#ifdef PROFILE
    for (int k = 0; k < 8; k++) {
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
