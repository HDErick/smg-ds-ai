// Progress on the SD card: fat:/smg-ds.sav. A new file is written whole before it takes the place of the old one.
#include <nds.h>
#include <fat.h>
#include <stdio.h>
#include <string.h>
#include <sys/iosupport.h>
#include "ds.h"

#define SAVE_NAME "fat:/smg-ds.sav"
#define SAVE_NEW  "fat:/smg-ds.new"
typedef struct { char magic[4]; u32 bytes; DsSave data; u32 sum; } File;
static bool g_ready;
static DsSave g_stored;

static u32 sum_of(const File* f) {
    u32 sum = 0x534D4744;
    const u8* p = (const u8*)f;
    for (u32 i = 0; i < offsetof(File, sum); i++) sum = (sum ^ p[i]) * 16777619;
    return sum;
}

static bool load(const char* name, DsSave* out) {
    File f;
    FILE* file = fopen(name, "rb");
    if (!file) return false;
    bool good = fread(&f, 1, sizeof f, file) == sizeof f && !memcmp(f.magic, "SMGS", 4) && f.bytes == sizeof f.data && f.sum == sum_of(&f);
    fclose(file);
    if (good) *out = g_stored = f.data;
    return good;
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
bool save_init(void) { return g_ready = FindDevice("fat:") >= 0; }
void save_assume(const DsSave* data) { g_stored = *data; }
bool save_ready(void) { return g_ready; }
bool save_load(DsSave* out) { return g_ready && (load(SAVE_NAME, out) || load(SAVE_NEW, out)); }

void save_store(const DsSave* data) {
    if (!g_ready || !memcmp(data, &g_stored, sizeof *data)) return;
    File f;
    memset(&f, 0, sizeof f);
    memcpy(f.magic, "SMGS", 4);
    f.bytes = sizeof f.data; f.data = *data; f.sum = sum_of(&f);
    FILE* file = fopen(SAVE_NEW, "wb");
    bool good = file && fwrite(&f, 1, sizeof f, file) == sizeof f;
    if (file && fclose(file)) good = false;
    if (!good) { g_ready = false; return; }        // full or locked card: the lower screen says so
    remove(SAVE_NAME);
    g_ready = !rename(SAVE_NEW, SAVE_NAME);
    g_stored = *data;
}
