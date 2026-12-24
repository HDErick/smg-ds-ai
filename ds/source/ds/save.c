// Progress on the SD card: fat:/smg-ds.sav. A new file is written whole before it takes the place of the old one.
#include <nds.h>
#include <fat.h>
#include <stdio.h>
#include <string.h>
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

bool save_init(void) { return g_ready = fatInitDefault(); }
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
