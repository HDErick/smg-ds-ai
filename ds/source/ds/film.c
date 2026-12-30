// Plays the films (nitro:/films, made by tools/film.c): 256x144 pictures and one channel of sound. The sound sets the time.
// With FILM_CHECK this is a program for the PC that reads a film and tells whether the pictures are the encoder's.
#ifndef FILM_CHECK
#include <nds.h>
#include <malloc.h>
#include "ds.h"
#define FILM_FAST ITCM_CODE __attribute__((noinline))       // all of this file is ARM code (build.sh)
#else
#define FILM_FAST
#endif
#include <stdint.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined FILM_STATS && !defined FILM_CHECK
static u32 g_part[8];                              // time by step: reading, prediction and transform, edges, colours, sound
#define PART(n) (g_part[n] += ds_ticks())
#define PART_LESS(n) (g_part[n] -= ds_ticks())
#else
#define PART(n) ((void)0)
#define PART_LESS(n) ((void)0)
#endif
typedef struct { const uint8_t *p, *end; uint32_t code, range; } Reader;
#define FILM_CODER Reader
#define FILM_BIT(c, m, bit) ((void)(bit), get_bit(c, m))
#define FILM_RAW(c, bit) ((void)(bit), get_raw(c))
#define film_is_last(c, q, i) 0          // what these say about the value to write is not looked at
#define FILL(c) do { while ((c)->range < 1u << 24) { (c)->range <<= 8; (c)->code = (c)->code << 8 | ((c)->p < (c)->end ? *(c)->p++ : 0); } } while (0)
typedef struct { uint16_t a, b; } FilmBit;
#define FILM_BIT_TYPE
static inline __attribute__((always_inline)) int get_bit(Reader* c, FilmBit* m) {
    uint32_t a = m->a, b = m->b, bound = (c->range >> 15) * ((a + b) >> 2);
    int bit = c->code >= bound;
    if (bit) { c->code -= bound; c->range -= bound; m->a = a - (a >> 4); m->b = b - (b >> 7); }
    else { c->range = bound; m->a = a + ((65535 - a) >> 4); m->b = b + ((65535 - b) >> 7); }
    FILL(c);
    return bit;
}
static inline __attribute__((always_inline)) int get_raw(Reader* c) {
    c->range >>= 1; int bit = c->code >= c->range; if (bit) c->code -= c->range;
    FILL(c);
    return bit;
}
#include "film_core.h"

typedef struct {
    FilmHead head; FilmModel* model; FilmField field; FilmToneModel tones; FilmTone tone[2]; FilmHorn horn; FilmMacro* macro;           // model and macro: in fast memory
    uint8_t *now, *old; int tone_now, quantiser;
} Film;

static void reader(Reader* c, const uint8_t* p, int bytes) {
    c->p = p; c->end = p + bytes; c->code = 0; c->range = 0xFFFFFFFFu;
    for (int i = 0; i < 4; i++) c->code = c->code << 8 | (c->p < c->end ? *c->p++ : 0);
}
static void film_start(Film* f) {
    film_reset((FilmBit*)f->model, sizeof *f->model); film_reset((FilmBit*)&f->tones, sizeof f->tones);
    memset(&f->field, 0, sizeof f->field); memset(f->tone, 0, sizeof f->tone); memset(f->macro, 0, sizeof *f->macro);
    memset(f->horn.half, 0, sizeof f->horn.half); f->horn.dice = 1; f->tone_now = 0; f->quantiser = -1;
    memset(f->now, 0, FILM_BYTES); memset(f->old, 0, FILM_BYTES);
}
FILM_FAST static void film_rows(Reader* c, Film* f, int my) {
    film_row_start(&f->field);
    for (int mx = 0; mx < FILM_MW; mx++) {
        FilmMacro* b = f->macro;
        PART_LESS(0);
        film_macro(c, f->model, &f->field, mx, my, b);
        film_mark(&f->field, mx, my, b);
        PART(0); PART_LESS(1);
        film_draw(f->now, f->old, mx, my, b);
        PART(1);
        if (!b->skip) for (int k = 0; k < 6; k++) if (b->count[k]) memset(b->q[k], 0, sizeof b->q[k]);
    }
}
static void film_picture(Film* f, const uint8_t* p, int bytes) {
    uint8_t* t = f->old; f->old = f->now; f->now = t;
    if (p[0] != f->quantiser) film_quantiser(f->quantiser = p[0]);
    Reader c; reader(&c, p + 1, bytes - 1); film_field_start(&f->field);
    for (int my = 0; my < FILM_MH; my++) film_rows(&c, f, my);
    PART_LESS(2);
    film_smooth(f->now, &f->field);
    PART(2);
}
FILM_FAST static void film_piece(Film* f, const uint8_t* p, int bytes, int16_t* out) {
    Reader c; reader(&c, p, bytes); FilmTone *now = &f->tone[f->tone_now], *old = &f->tone[f->tone_now ^= 1];
    film_tone(&c, &f->tones, now, old);
    film_hear(&f->horn, now, out);
}

#ifdef FILM_CHECK
#include <math.h>
static void horn_tables(FilmHorn* h) {
#include "film_horn.h"
}
int main(int argc, char** argv) {
    static Film f; static FilmModel model; static FilmMacro macro; f.model = &model; f.macro = &macro; FILE *in = fopen(argv[1], "rb"), *wav = argc > 2 ? fopen(argv[2], "wb") : NULL; if (!in || fread(&f.head, sizeof f.head, 1, in) != 1 || f.head.magic != FILM_MAGIC) return 1;
    f.now = calloc(FILM_BYTES + 8, 1); f.old = calloc(FILM_BYTES + 8, 1); horn_tables(&f.horn); film_start(&f);
    uint8_t* d = malloc(f.head.largest); uint32_t sum = 0; long samples = 0; if (wav) fseek(wav, 44, SEEK_SET);
    for (unsigned n = 0; n < f.head.pictures; n++) {
        uint16_t two[2]; if (fread(two, 2, 2, in) != 2 || fread(d, 1, two[0] + two[1], in) != (size_t)two[0] + two[1]) return 2;
        film_picture(&f, d, two[0]); for (int i = 0; i < FILM_BYTES; i++) sum = sum * 31 + f.now[i];
        for (uint8_t *p = d + two[0], *end = p + two[1]; p < end;) { int k = *p++; if (k == 255) k += *p++; int16_t o[FILM_TONE]; film_piece(&f, p, k, o); p += k; if (wav) fwrite(o, 2, FILM_TONE, wav); samples += FILM_TONE; }
    }
    if (wav) { uint32_t h[11] = {0x46464952, samples * 2 + 36, 0x45564157, 0x20746D66, 16, 0x00010001, f.head.sound_rate, f.head.sound_rate * 2, 0x00100002, 0x61746164, samples * 2}; fseek(wav, 0, SEEK_SET); fwrite(h, 44, 1, wav); fclose(wav); }
    printf("read %u pictures, %ld samples, check %08x\n", f.head.pictures, samples, sum);
    return 0;
}
#else
// ---------------------------------------------------------------------------------------------------------------- the player
#define BACK ((u16*)0x06000000)
#define TOP ((192 - FILM_H) / 2)
#define QUEUE 5                                    // pictures made ahead, for the moments that take longer
static void horn_tables(FilmHorn* h) {
#include "film_horn.h"
}
static u8* g_five;          // of 256 more or less than there are: 5 bits

FILM_FAST static void colours(const Film* f, u16* out) {
    const u8 *u = film_plane(f->now, 1), *v = film_plane(f->now, 2), *five = g_five + 256;
    for (int y = 0; y < FILM_H; y += 2, u += FILM_W / 2, v += FILM_W / 2) {
        const u8 *a = f->now + y * FILM_W, *b = a + FILM_W; u16 *o = out + y * FILM_W, *p = o + FILM_W;
        for (int x = 0; x < FILM_W / 2; x++, o += 2, p += 2) {
            u32 ya = ((const u16*)a)[x], yb = ((const u16*)b)[x];
            int cu = u[x] - 128, cv = v[x] - 128;
            const u8 *r = five + (359 * cv >> 8), *g = five + (-(88 * cu + 183 * cv) >> 8), *bl = five + (454 * cu >> 8);
#define ONE(at) ((u32)r[at] | g[at] << 5 | bl[at] << 10)
            u32 k = ya & 255, m = (ya >> 8) + 4; *(vu32*)o = ONE(k) | ONE(m) << 16 | 0x80008000u;
            k = (yb & 255) + 6; m = (yb >> 8) + 2; *(vu32*)p = ONE(k) | ONE(m) << 16 | 0x80008000u;
#undef ONE
        }
    }
}

// --- words -----------------------------------------------------------------------------------------------------------------
// nitro:/films/<name>.txt: pictures of text in 4 shades, made by tools/films.py. Either lines below the film at their times, or, for
// the credits, one long picture that rolls over the lower screen while the film above shows photos; then the times are theirs.
typedef struct { u16 rolls, rows, count, from60, to60, spare; } WordsHead;
typedef struct { u16 start60, length60, row, rows; } Words;
typedef struct { WordsHead head; const Words* list; const u8** row; u8* data; int shown, drawn; } Text;
static const u16 shade[4] = {0x8000, 0x8000 | 10 | 10 << 5 | 11 << 10, 0x8000 | 21 | 21 << 5 | 22 << 10, 0xFFFF};
#define LETTERS ((u32*)0x06200000)                 // tiles of 16 colours, one for every place on the map: 256x256 pixels
#define LETTER_MAP ((u16*)0x06208000)

static bool text_open(Text* t, const char* name) {
    char path[48]; snprintf(path, sizeof path, "nitro:/films/%s.txt", name);
    memset(t, 0, sizeof *t); t->shown = -1;
    FILE* in = fopen(path, "rb"); if (!in) return false;
    fseek(in, 0, SEEK_END); long size = ftell(in); fseek(in, 0, SEEK_SET);
    t->data = gx_alloc(size);
    if (!t->data || fread(t->data, 1, size, in) != (size_t)size) ds_die("cannot read %s", path);
    fclose(in);
    memcpy(&t->head, t->data, sizeof t->head); t->list = (const Words*)(t->data + sizeof t->head);
    t->row = gx_alloc(t->head.rows * sizeof *t->row); if (!t->row) ds_die("no memory for text");
    const u8* p = (const u8*)(t->list + t->head.count);
    for (int i = 0; i < t->head.rows; i++) { t->row[i] = p; p += 2 + p[1]; }         // first byte that is not empty, how many, they
    if (!t->head.rolls) return true;
    videoSetModeSub(MODE_0_2D | DISPLAY_BG0_ACTIVE);
    vramSetBankH(VRAM_H_SUB_BG); vramSetBankI(VRAM_I_SUB_BG_0x06208000);
    REG_BG0CNT_SUB = BG_32x32 | BG_COLOR_16 | BG_TILE_BASE(0) | BG_MAP_BASE(16) | BG_PRIORITY_0; REG_BG0HOFS_SUB = REG_BG0VOFS_SUB = 0;
    for (int i = 0; i < 32 * 1024 / 4; i++) LETTERS[i] = 0;
    for (int i = 0; i < 1024; i++) LETTER_MAP[i] = i;
    for (int i = 0; i < 4; i++) BG_PALETTE_SUB[i] = i ? shade[i] : 0;
    REG_MASTER_BRIGHT_SUB = 0;
    return true;
}
static void text_close(Text* t) { free(t->row); free(t->data); }
static u32 text_place(const Text* t, u32 time) {                                     // rows that have come in from below
    if (time <= t->head.from60) return 0;
    if (time > t->head.to60) time = t->head.to60;
    return (time - t->head.from60) * (t->head.rows + 192) / (t->head.to60 - t->head.from60);
}
static void text_tend(Text* t, u32 time) {
    if (!t->data) return;
    if (t->head.rolls) {                           // draws the next rows below the edge of the screen
        int until = text_place(t, time) + 32;
        for (; t->drawn < until; t->drawn++) {
            int y = t->drawn & 255; u32* to = LETTERS + (y >> 3) * 256 + (y & 7); u32 line[32] = {0};
            if (t->drawn < t->head.rows) {
                const u8* p = t->row[t->drawn];
                for (int i = 0; i < p[1]; i++) { u32 b = p[2 + i], x = p[0] + i; line[x >> 1] |= ((b & 3) | (b & 12) << 2 | (b & 48) << 4 | (b & 192) << 6) << (x & 1) * 16; }
            }
            for (int x = 0; x < 32; x++) to[x * 8] = line[x];
        }
        return;
    }
    int now = -1;
    for (int i = 0; i < t->head.count; i++) if (time >= t->list[i].start60 && time < (u32)t->list[i].start60 + t->list[i].length60) now = i;
    if (now == t->shown) return;
    t->shown = now;
    for (int y = 0; y < TOP; y++) {
        u16* to = BACK + (TOP + FILM_H + y) * 256; int r = now < 0 ? TOP : y - (TOP - t->list[now].rows) / 2;
        for (int x = 0; x < 256; x++) to[x] = 0x8000;
        if (now < 0 || r < 0 || r >= t->list[now].rows) continue;
        const u8* p = t->row[t->list[now].row + r];
        for (int i = 0; i < p[1] * 4; i++) to[p[0] * 4 + i] = shade[p[2 + i / 4] >> (i & 3) * 2 & 3];
    }
}
static int text_dark(const Text* t, u32 time) {   // photos come and go in half a second
    int dark = 16;
    for (int i = 0; i < t->head.count; i++) {
        int in = (int)time - t->list[i].start60, left = t->list[i].length60 - in;
        if (in < 0 || left <= 0) continue;
        int d = 16 - (in < left ? in : left) / 2; dark = d < 0 ? 0 : d;
    }
    return dark;
}

// --- the film ---------------------------------------------------------------------------------------------------------------
uint32_t g_film_worst, g_film_late;
static struct { u16 *ready[QUEUE], *block[QUEUE]; u32 due[QUEUE]; int places; volatile u32 made, shown; u32 rate; const Text* text; } g_show;
static void show(void) {                           // every vblank, whatever the program is at
    u32 time = snd_time(SND_MUSIC), k = g_show.shown % g_show.places;
    if (g_show.text->head.rolls) {
        u32 t = (u64)time * 60 / g_show.rate;
        REG_BG0VOFS_SUB = text_place(g_show.text, t) - 192;
        int dark = text_dark(g_show.text, t); REG_MASTER_BRIGHT = dark ? 0x8000 | dark : 0;
    }
    if (g_show.shown == g_show.made || !time || time < g_show.due[k]) return;
    dmaCopyWords(2, g_show.ready[k], BACK + TOP * 256, FILM_W * FILM_H * 2);
    g_show.shown++;
}

bool film_play(const char* name) {
    char path[48]; snprintf(path, sizeof path, "nitro:/films/%s.flm", name);
    FILE* in = fopen(path, "rb"); if (!in) return false;
    for (int i = 0; i < SND_VOICES; i++) snd_stop(i);
    Film* f = gx_alloc(sizeof *f); u8* pictures = gx_alloc(2 * FILM_BYTES + 8);
    if (!f || !pictures || fread(&f->head, sizeof f->head, 1, in) != 1 || f->head.magic != FILM_MAGIC) ds_die("bad film or no memory\n%s", path);
    u8* data = gx_alloc(f->head.largest);
    memset(&g_show, 0, sizeof g_show);
    while (g_show.places < QUEUE && (g_show.block[g_show.places] = gx_alloc(FILM_W * FILM_H * 2 + 32))) {
        g_show.ready[g_show.places] = (u16*)(((u32)g_show.block[g_show.places] + 31) & ~31u); g_show.places++;
    }
    if (!data || g_show.places < 2) ds_die("no memory for a film");
    u8 five[768]; FilmModel model; FilmMacro macro; g_five = five; f->model = &model; f->macro = &macro;        // the stack is the fastest memory
    f->now = pictures; f->old = pictures + FILM_BYTES; horn_tables(&f->horn); film_start(f);
    for (int i = 0; i < 768; i++) { int v = i - 256; g_five[i] = v < 0 ? 0 : v > 255 ? 31 : v >> 3; }
    u32 rate = g_show.rate = f->head.sound_rate, due = 0, late = 0, worst = 0, all = 0, made = 0; Text text;
    static s16 piece[FILM_TONE];
#define DUE(n) ((u64)(n) * f->head.rate_den * rate / f->head.rate_num)
    g_show.text = &text; memset(&text, 0, sizeof text);
    screen_film(show); text_open(&text, name);
    if (text.head.rolls) REG_MASTER_BRIGHT = 0x8010;
    snd_open(SND_MUSIC, (16756991 + rate / 2) / rate, 2047);
    u8 *p = NULL, *end = NULL; u32 end_time = DUE(f->head.pictures); u16 held = ds_keys();
    for (;;) {
        ds_step("a film");
        while (p < end && snd_room(SND_MUSIC) >= FILM_TONE) {
            int k = *p++; if (k == 255) k += *p++;
            PART_LESS(4); film_piece(f, p, k, piece); PART(4); p += k; snd_give(SND_MUSIC, piece, FILM_TONE);
        }
#ifdef FILM_COUNT
        if (made >= FILM_COUNT) break;                 // test aid: a shorter film
#endif
        bool full = g_show.made - g_show.shown == (u32)g_show.places, over = made == f->head.pictures;
        if (p == end && !full && !over) {
            u16 two[2]; u32 t = ds_ticks();
            if (fread(two, 2, 2, in) != 2 || 4u + two[0] + two[1] > f->head.largest || fread(data, 1, two[0] + two[1], in) != (size_t)two[0] + two[1]) ds_die("bad film %s", path);
            p = data + two[0]; end = p + two[1]; due = DUE(made++);
            film_picture(f, data, two[0]);
            if (snd_time(SND_MUSIC) > due + rate / 15) late++;       // its time is over: the next one shows it all
            else {
                u32 k = g_show.made % g_show.places; u16* to = g_show.ready[k];
                PART_LESS(3); colours(f, to); PART(3); DC_FlushRange(to, FILM_W * FILM_H * 2);
                g_show.due[k] = due; g_show.made++;
            }
            t = ds_ticks() - t; if (t > worst) worst = t;
            all += t >> 8;
        } else if ((full || over) && !snd_time(SND_MUSIC)) snd_begin(SND_MUSIC);
        else ds_wait_vblank();
        snd_tend(SND_MUSIC);
        text_tend(&text, (u64)snd_time(SND_MUSIC) * 60 / rate);
        u16 keys = ds_keys();
#ifdef FILM_SKIP
        if (made >= FILM_SKIP) keys |= KEY_START;      // test aid
#endif
        u16 pressed = keys & ~held; held = keys;
        if (pressed & KEY_START || (over && snd_time(SND_MUSIC) >= end_time)) break;
    }
    g_film_worst = worst; g_film_late = late; (void)all;
#ifdef FILM_STATS
    ds_die("%s: %lu pictures\naverage %lu us, worst %lu us\nlate %lu, sound at %lu of %lu\nread %lu draw %lu edges %lu\ncolours %lu sound %lu us", name, made, (u32)((u64)(all << 8) * 1000 / 33514 / made), (u32)((u64)worst * 1000 / 33514), late, snd_time(SND_MUSIC), end_time,
           g_part[0] / made / 33, g_part[1] / made / 33, g_part[2] / made / 33, g_part[3] / made / 33, g_part[4] / made / 33);
#endif
    snd_stop(SND_MUSIC); screen_film(NULL); fclose(in); text_close(&text);
    for (int i = 0; i < g_show.places; i++) free(g_show.block[i]);
    free(data); free(pictures); free(f);
    return true;
}
#endif
