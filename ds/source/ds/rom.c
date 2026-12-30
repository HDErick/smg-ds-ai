// Cartridge window: 72 MB of addresses backed by nitro:/rom.bin through a cache of 4 KB pages.
#include <nds.h>
#include <filesystem.h>
#include <malloc.h>
#include <stdlib.h>
#include <string.h>
#include "ds.h"

#define PAGE_SHIFT 12
#define PAGE_BYTES (1u << PAGE_SHIFT)
#define PAGES (ROM_WINDOW_SIZE >> PAGE_SHIFT)
#ifndef ROM_SLOTS
#define ROM_SLOTS 80
#endif

uint32_t g_rom_faults, g_rom_misses;
static u8 g_slot_of[PAGES];              // 0 = not in RAM, else slot + 1
#define MOST_SLOTS 255                   // the first ROM_SLOTS always, the others while a level leaves memory for them
static u16 g_page_in[MOST_SLOTS];
static u8 g_recent[MOST_SLOTS];
static u8* g_mem[MOST_SLOTS];
static u8* g_more;
static int g_slots = ROM_SLOTS;
static u32 g_frame_misses;
static int g_hand;
static NitroRom* g_card;
static int g_file;
static u32 g_size;

#ifdef PROFILE
RomSpot g_rom_spots[ROM_SPOTS];
#endif

#ifdef CARD_TEST
// Test aid: {microseconds per command, per sector}: opens the game from the SD card as a flashcard does, with its delays.
u32 g_card_commands, g_card_sectors;
void card_delay(u32 n) {
    static const u32 delay[] = {CARD_TEST};
    u32 t = ds_ticks(), wait = (delay[0] + delay[1] * n) * 33;
    while (ds_ticks() - t < wait);
    g_card_commands++; g_card_sectors += n;
#ifdef CARD_HANG                        // {command number}: the card never answers it
    while (g_card_commands >= CARD_HANG) threadSleep(1000);
#endif
}
#endif

void rom_init(void) {
#ifdef CARD_TEST
    static char* arguments[] = {"fat:/" CARD_NAME, NULL};
    g_envNdsArgvHeader->argv = arguments; g_envNdsArgvHeader->argc = 1;
#endif
    if (!nitroFSInit(NULL)) ds_die("NitroFS failed");
    g_card = nitroromGetSelf();
    g_file = g_card ? nitroromResolvePath(g_card, NITROROM_ROOT_DIR, "rom.bin") : -1;
    if (g_file < 0) ds_die("rom.bin missing");
    g_size = nitroromGetFileSize(g_card, g_file);
    u8* pool = memalign(32, ROM_SLOTS * PAGE_BYTES);
    if (!pool) ds_die("no memory for the page cache");
    for (int i = 0; i < ROM_SLOTS; i++) g_mem[i] = pool + i * PAGE_BYTES;
    memset(g_page_in, 0xFF, sizeof g_page_in);
}

#ifdef STATS
uint32_t g_fetch_ticks, g_fetch_new;
static u8 g_ever[PAGES / 8];
#endif

static void fetch(u8* to, u32 at) {
#ifdef STATS
    u32 t = ds_ticks(), page = at >> PAGE_SHIFT;
    if (!(g_ever[page >> 3] >> (page & 7) & 1)) g_fetch_new++;
    g_ever[page >> 3] |= 1 << (page & 7);
#endif
    u32 n = g_size - at < PAGE_BYTES ? (g_size - at + 3) & ~3u : PAGE_BYTES;
    if (!nitroromReadFile(g_card, g_file, at, to, n)) ds_die("card read failed\nat %08lx", at);
#ifdef STATS
    g_fetch_ticks += ds_ticks() - t;
#endif
}

// Memory the level leaves over holds more pages; `reserve` bytes stay free for character meshes.
void rom_cache_grow(u32 reserve) {
    if (g_more) return;
    void* volatile keep = malloc(reserve);      // volatile: the compiler drops a malloc whose memory is only freed again
    int n = MOST_SLOTS - ROM_SLOTS;
    while (keep && n > 0 && !(g_more = memalign(32, n * PAGE_BYTES))) n -= 8;
    free(keep);
    if (!g_more) return;
    for (int i = 0; i < n; i++) {
        g_mem[ROM_SLOTS + i] = g_more + i * PAGE_BYTES;
        g_page_in[ROM_SLOTS + i] = 0xFFFF;
        g_recent[ROM_SLOTS + i] = 0;
    }
    g_hand = ROM_SLOTS;
    g_slots = ROM_SLOTS + n;
}

int rom_cache_slots(void) { return g_slots; }

// Gives half of it back, or the rest once that is little
bool rom_cache_shrink(void) {
    if (!g_more) return false;
    int left = (g_slots - ROM_SLOTS) / 2;
    if (left < 8) left = 0;
    for (int i = ROM_SLOTS + left; i < g_slots; i++) if (g_page_in[i] != 0xFFFF) g_slot_of[g_page_in[i]] = 0;
    g_slots = ROM_SLOTS + left; g_hand = 0;
    if (left) {
        u8* same = realloc(g_more, left * PAGE_BYTES);     // stays in place, as it only gets shorter
        if (same == g_more) return true;
        if (same) g_more = same;
    }
    for (int i = ROM_SLOTS; i < g_slots; i++) if (g_page_in[i] != 0xFFFF) g_slot_of[g_page_in[i]] = 0;
    g_slots = ROM_SLOTS;
    free(g_more); g_more = NULL;
    return true;
}

// A page takes 0.7 ms to read. Past two in one frame, whatever can wait should.
void rom_frame(void) { g_frame_misses = g_rom_misses; }
bool rom_busy(void) { return g_rom_misses - g_frame_misses >= 2; }

static __attribute__((noinline)) const u8* page_miss(u32 page) {
    g_rom_misses++;
    while (g_recent[g_hand]) { g_recent[g_hand] = 0; g_hand = (g_hand + 1) % g_slots; }
    int s = g_hand;
    g_hand = (g_hand + 1) % g_slots;
    if (g_page_in[s] != 0xFFFF) g_slot_of[g_page_in[s]] = 0;
    fetch(g_mem[s], page << PAGE_SHIFT);
    g_page_in[s] = page;
    g_slot_of[page] = s + 1;
    g_recent[s] = 1;
    return g_mem[s];
}

static inline const u8* at(u32 offset) {
    u32 page = offset >> PAGE_SHIFT;
    int s = g_slot_of[page];
    if (!s) return page_miss(page) + (offset & (PAGE_BYTES - 1));
    g_recent[s - 1] = 1;
    return g_mem[s - 1] + (offset & (PAGE_BYTES - 1));
}

void rom_read(void* to, const void* from, u32 bytes) {
    if (!rom_is(from)) { memcpy(to, from, bytes); return; }
    u32 offset = (u32)from - ROM_WINDOW;
    u8* out = to;
    if (offset + bytes > g_size) ds_die("read past the cartridge data: %08lx", (u32)from);
    while (bytes) {
        u32 n = PAGE_BYTES - (offset & (PAGE_BYTES - 1));
        if (n > bytes) n = bytes;
        if (n == PAGE_BYTES && !((u32)out & 31) && !g_slot_of[offset >> PAGE_SHIFT]) { snd_keep(); fetch(out, offset); }
        else memcpy(out, at(offset), n);
        out += n; offset += n; bytes -= n;
    }
}

__attribute__((noinline, noreturn)) static void crash(const u32* f, u32 address) {
    static const char* const kinds[] = {"data abort", "undefined instruction", "prefetch abort"};
    ds_die("%s\naddress %08lx pc %08lx\nlr %08lx sp %08lx cpsr %08lx\n"
           "r0 %08lx r1 %08lx r2 %08lx\nr3 %08lx r4 %08lx r5 %08lx\nr6 %08lx r7 %08lx r8 %08lx\nr9 %08lx ra %08lx rb %08lx",
           kinds[f[17]], address, f[15], f[14], f[13], f[16], f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7], f[8], f[9], f[10], f[11]);
}

// Library copies are not prepared for the window, so structures the game copies out of it take this way.
void* __real_memcpy(void* to, const void* from, size_t bytes);
void* __wrap_memcpy(void* to, const void* from, size_t bytes) {
    if (!rom_is(from)) return __real_memcpy(to, from, bytes);
    rom_read(to, from, bytes);
    return to;
}

static inline bool in_game(u32 pc) {
    extern const u8 __game_code_start[], __game_code_end[], __game_itcm_start[], __game_itcm_end[];
    return pc - (u32)__game_code_start < (u32)(__game_code_end - __game_code_start) ||
           pc - (u32)__game_itcm_start < (u32)(__game_itcm_end - __game_itcm_start);
}

ITCM_CODE __attribute__((target("arm"))) void rom_fault(u32* f) {
    enum { U8, S8, U16, S16, U32, MANY, TWO, BAD } kind = BAD;
    u32 pc = f[15], a = 0, list = 0;
    int rd = 0;
    if (f[17] || (f[16] & 31) != 31) crash(f, 0);
    g_rom_faults++;
#ifdef PROFILE
    for (u32 h = pc >> 1, i = 0; i < 8; i++) {
        RomSpot* s = &g_rom_spots[(h + i) % ROM_SPOTS];
        if (s->pc == pc || !s->pc) { s->pc = pc; s->count++; break; }
    }
#endif
    // Only game code is prepared for this (tools/keep_base.py): a register that the load also overwrites is in r9.
    if (f[16] & 32 || !in_game(pc)) crash(f, 0);
    u32 op = *(const u32*)pc;
    int rn = op >> 16 & 15, rm = op & 15;
    bool pre = op >> 24 & 1, up = op >> 23 & 1, back = op >> 21 & 1, load = op >> 20 & 1;
    u32 base = f[rn], off = 0;
    rd = op >> 12 & 15;
    if ((op >> 25 & 7) == 4 && load) {
        list = op & 0xFFFF; kind = MANY;
        if (back || list >> rn & 1) base = f[9];
        u32 bytes = 4 * __builtin_popcount(list);
        a = up ? base + (pre ? 4 : 0) : base - bytes + (pre ? 0 : 4);
        if (back) f[rn] = up ? base + bytes : base - bytes;
    } else {
        bool half = (op >> 25 & 7) == 0 && (op & 0x90) == 0x90;
        int sh = op >> 5 & 3;
        bool by_register = half ? !(op >> 22 & 1) : op >> 25 & 1;
        if ((op >> 26 & 3) == 1 && load) kind = op >> 22 & 1 ? U8 : U32;
        else if (half) kind = load ? (sh == 1 ? U16 : sh == 2 ? S8 : sh == 3 ? S16 : BAD) : sh == 2 ? TWO : BAD;
        if (!pre || back || rn == rd || (kind == TWO && rn == rd + 1)) base = f[9];
        if (by_register) {
            off = rm == rd || (kind == TWO && rm == rd + 1) ? f[9] : f[rm];
            if (!half) {
                int by = op >> 7 & 31;
                if (sh == 0) off <<= by;
                else if (sh == 1) off = by ? off >> by : 0;
                else if (sh == 2) off = (s32)off >> (by ? by : 31);
                else kind = BAD;
            }
        } else off = half ? (op >> 4 & 0xF0) | (op & 15) : op & 0xFFF;
        u32 moved = up ? base + off : base - off;
        a = pre ? moved : base;
        if (kind != BAD && (!pre || back)) f[rn] = moved;
    }
    f[15] = pc + 4;
    u32 o = a - ROM_WINDOW;
    if (kind == BAD || o >= g_size) { f[15] = pc; crash(f, a); }
    switch (kind) {
    case U8: f[rd] = *at(o); break;
    case S8: f[rd] = (s32) * (const s8*)at(o); break;
    case U16: f[rd] = *(const u16*)at(o & ~1u); break;
    case S16: f[rd] = (s32) * (const s16*)at(o & ~1u); break;
    case U32: { u32 v = *(const u32*)at(o & ~3u); int r = (o & 3) * 8; f[rd] = r ? v >> r | v << (32 - r) : v; break; }
    case TWO: f[rd] = *(const u32*)at(o); f[rd + 1] = *(const u32*)at(o + 4); break;
    default:
        for (int r = 0; r < 16; r++) if (list >> r & 1) { f[r] = *(const u32*)at(o & ~3u); o += 4; }
        if (list >> 15) { f[16] = (f[16] & ~32u) | (f[15] & 1) << 5; f[15] &= ~1u; }
    }
    if (kind != MANY && rd == 15) { f[16] = (f[16] & ~32u) | (f[15] & 1) << 5; f[15] &= ~1u; }
}
