// Progress on the SD card: fat:/smg-ds.sav, six save files in one. A new file is written whole before it takes the place of the old one.
#include <nds.h>
#include <fat.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <sys/iosupport.h>
#include "ds.h"

#ifdef TEST_MENU                          // the ROM for trying levels leaves the real progress alone
#define SAVE_NAME "fat:/smg-ds-test.sav"
#define SAVE_NEW  "fat:/smg-ds-test.new"
#else
#define SAVE_NAME "fat:/smg-ds.sav"
#define SAVE_NEW  "fat:/smg-ds.new"
#endif
#define SAVE_VERSION 2
typedef struct { char magic[4]; u16 version, each; u8 files, last, pad[2]; DsSave data[SAVE_FILES]; u32 sum; } File;
typedef struct { char magic[4]; u32 bytes, stars[8]; s32 total, lives, star_bits, coins; u32 sum; } FirstFile;    // version 1: one game
static bool g_ready, g_newer, g_moved;
static File g_file;

static u32 sum_of(const void* data, u32 bytes) {
    u32 sum = 0x534D4744;
    for (u32 i = 0; i < bytes; i++) sum = (sum ^ ((const u8*)data)[i]) * 16777619;
    return sum;
}

static bool load(const char* name) {
    static union { u8 bytes[4096]; File now; FirstFile first; } in;
    FILE* file = fopen(name, "rb");
    if (!file) return false;
    u32 n = fread(&in, 1, sizeof in, file), sum;
    fclose(file);
    if (n < 16 || memcmp(in.bytes, "SMGS", 4)) return false;
    memcpy(&sum, in.bytes + n - 4, 4);
    if (sum != sum_of(&in, n - 4)) return false;
    memset(&g_file, 0, sizeof g_file);
    if (n == sizeof(FirstFile) && in.first.bytes == n - 12) {
        static const u8 place[7] = {2, 1, 13, 20, 31, 19, 17};      // in galaxy_table
        DsSave* to = &g_file.data[0];
        to->used = 1; to->lives = in.first.lives; to->star_bits = in.first.star_bits; to->coins = in.first.coins;
        for (int i = 0; i < 7; i++) to->stars[place[i]] = in.first.stars[i] >> 1;
        return true;
    }
    if (in.now.version > SAVE_VERSION) return g_newer = true;
    if (n != offsetof(File, data) + in.now.each * in.now.files + 4) return false;
    g_file.last = in.now.last < SAVE_FILES ? in.now.last : 0;
    for (int i = 0; i < SAVE_FILES && i < in.now.files; i++)
        memcpy(&g_file.data[i], in.bytes + offsetof(File, data) + i * in.now.each, in.now.each < sizeof(DsSave) ? in.now.each : sizeof(DsSave));
    return true;
}

// --- every access to the card passes here: noted for the freeze report, and tried again when it fails ------------------
extern volatile u32 g_card_busy, g_card_sector, g_card_count, g_card_reads, g_card_fails, g_card_since;
#define CARD_TRIES 5
#ifdef CARD_TEST
void card_delay(u32 sectors);
#else
#define card_delay(n) ((void)0)
#endif
#ifdef CARD_BAD                         // test aid {read number, times}: that read fails so often
#define card_bad(i) (g_card_reads == (const u32[]){CARD_BAD}[0] && (u32)(i) < (const u32[]){CARD_BAD}[1])
#else
#define card_bad(i) false
#endif
bool __real_blkDevReadSectors(BlkDevice dev, void* buffer, u32 first, u32 n);
bool __real_blkDevWriteSectors(BlkDevice dev, const void* buffer, u32 first, u32 n);
bool __wrap_blkDevReadSectors(BlkDevice dev, void* buffer, u32 first, u32 n) {
    bool ok = false;
    g_card_sector = first; g_card_count = n; g_card_since = ds_ticks(); g_card_busy = 1;
    for (int i = 0; i < CARD_TRIES && !(ok = !card_bad(i) && __real_blkDevReadSectors(dev, buffer, first, n)); i++) g_card_fails++;
    card_delay(n);
    g_card_busy = 0; g_card_reads++;
    return ok;
}
bool __wrap_blkDevWriteSectors(BlkDevice dev, const void* buffer, u32 first, u32 n) {
    bool ok = false;
    g_card_sector = first; g_card_count = n; g_card_since = ds_ticks(); g_card_busy = 2;
    for (int i = 0; i < CARD_TRIES && !(ok = __real_blkDevWriteSectors(dev, buffer, first, n)); i++) g_card_fails++;
    g_card_busy = 0;
    return ok;
}

// The card was set up by rom_init. A second time would start its driver again while the game is being read from it.
bool save_init(void) {
    g_ready = FindDevice("fat:") >= 0;
    if (g_ready && !load(SAVE_NAME)) load(SAVE_NEW);
    if (g_newer) g_ready = false;
    return g_ready;
}
bool save_ready(void) { return g_ready; }
bool save_newer(void) { return g_newer; }
int save_stars(const DsSave* s) { int n = 0; for (u32 i = 0; i < sizeof s->stars; i++) n += __builtin_popcount(s->stars[i]); return n; }
int save_crowns(const DsSave* s) { return save_stars(s) >= 120 ? 2 : s->stars[SAVE_LAST_GALAXY] & 1; }
const DsSave* save_file(int file) { return &g_file.data[file]; }
int save_last(void) { return g_file.last; }
void save_play(int file) { g_moved = file != g_file.last; g_file.last = file; }

#ifdef TEST_MENU
bool save_text_read(const char* name, char* text, uint32_t size) {
    text[0] = 0;
    if (FindDevice("fat:") < 0) return false;
    FILE* file = fopen(name, "rb");
    if (file) { text[fread(text, 1, size - 1, file)] = 0; fclose(file); }
    return true;
}
bool save_text_write(const char* name, const char* text) {
    FILE* file = FindDevice("fat:") < 0 ? NULL : fopen(name, "wb");
    bool good = file && fwrite(text, 1, strlen(text), file) == strlen(text);
    return file && !fclose(file) && good;
}
#endif

void save_store(int index, const DsSave* data) {
    DsSave now = *data; const DsSave* old = &g_file.data[index];
    memcpy(&now.year, &old->year, 5);
    if (!g_moved && !memcmp(&now, old, sizeof now)) return;
    time_t clock = time(NULL); const struct tm* t = localtime(&clock);
    if (now.used && t && t->tm_year >= 100) { now.year = t->tm_year - 100; now.month = t->tm_mon + 1; now.day = t->tm_mday; now.hour = t->tm_hour; now.minute = t->tm_min; }
    if (!now.used) memset(&now, 0, sizeof now);
    g_file.data[index] = now; g_moved = false;           // without a card it lasts until the DS is switched off
    if (!g_ready) return;
    memcpy(g_file.magic, "SMGS", 4);
    g_file.version = SAVE_VERSION; g_file.each = sizeof(DsSave); g_file.files = SAVE_FILES;
    g_file.sum = sum_of(&g_file, offsetof(File, sum));
    FILE* file = fopen(SAVE_NEW, "wb");
    bool good = file && fwrite(&g_file, 1, sizeof g_file, file) == sizeof g_file;
    if (file && fclose(file)) good = false;
    if (!good) { g_ready = false; return; }        // full or locked card: the lower screen says so
    remove(SAVE_NAME);
    g_ready = !rename(SAVE_NEW, SAVE_NAME);
}
