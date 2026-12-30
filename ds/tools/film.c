// Makes the small films of the port from those on the disc (MovieData/*.thp: 640x368 JPEG pictures, 60 a second, stereo sound).
// Or the credits: photos that stay for a while, with music (made by tools/films.py: "STIL", u32 length in 1/60 s, u32 changes, u32 photos,
// the music's path in 512 bytes, for each change u32 time, u32 photo; the photos, 256x144 RGB).
// film in.thp out.flm [quantiser 26] [sound 1.0] [pictures: every nth, 4] [first] [count] [show.ppm: every 1/12th picture, before and after]
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { int counts; double cost; uint64_t low; uint32_t range; int cache, pending, started; uint8_t* out; int n; } Coder;       // counts: only adds up what it would cost
#define FILM_CODER Coder
static float bit_cost[2049];
static void shift_low(Coder* c) {
    if ((uint32_t)c->low < 0xFF000000u || c->low >> 32) {
        int carry = c->low >> 32;
        if (c->started) c->out[c->n++] = c->cache + carry;
        for (; c->pending; c->pending--) c->out[c->n++] = 0xFF + carry;
        c->cache = c->low >> 24 & 255; c->started = 1;
    } else c->pending++;
    c->low = (uint32_t)c->low << 8;
}
struct FilmBitTag;
#define FILM_BIT(c, m, bit) put_bit(c, m, bit)
#define FILM_RAW(c, bit) put_raw(c, bit)
#define film_is_last(c, q, i) none_after(q, i)
static int none_after(const int16_t* q, int i) { for (i++; i < 64; i++) if (q[i]) return 0; return 1; }
static int put_bit(Coder* c, void* m, int bit);
static int put_raw(Coder* c, int bit) {
    bit = !!bit;
    if (c->counts) { c->cost += 1; return bit; }
    c->range >>= 1; if (bit) c->low += c->range;
    while (c->range < 1u << 24) { c->range <<= 8; shift_low(c); }
    return bit;
}
#include "../source/ds/film_core.h"
static int put_bit(Coder* c, void* model, int bit) {
    FilmBit* m = model; uint32_t chance = FILM_CHANCE(m); bit = !!bit;
    if (c->counts) { c->cost += bit_cost[(bit ? 32768 - chance : chance) >> 4]; return bit; }
    uint32_t bound = (c->range >> 15) * chance;
    if (bit) { c->low += bound; c->range -= bound; } else c->range = bound;
    FILM_LEARN(m, bit);
    while (c->range < 1u << 24) { c->range <<= 8; shift_low(c); }
    return bit;
}
static void start(Coder* c, uint8_t* out) { memset(c, 0, sizeof *c); c->range = 0xFFFFFFFFu; c->out = out; }
static int finish(Coder* c) {                 // the shortest end; what is missing reads as zeros
    for (int keep = 0; keep < 32; keep++) { uint64_t v = (c->low + ((1ull << (31 - keep)) - 1)) >> (31 - keep) << (31 - keep); if (v < c->low + c->range) { c->low = v; break; } }
    for (int i = 0; i < 5; i++) shift_low(c);
    while (c->n && !c->out[c->n - 1]) c->n--;
    return c->n;
}
static void* need(void* p) { if (!p) { fprintf(stderr, "film: out of memory\n"); exit(1); } return p; }
static void fail(const char* why) { fprintf(stderr, "film: %s\n", why); exit(1); }

// --- the disc's films ----------------------------------------------------------------------------------------------------
static uint32_t be32(const uint8_t* p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static int16_t be16(const uint8_t* p) { return p[0] << 8 | p[1]; }
typedef struct { uint8_t bits[65536], value[65536]; } Table;
typedef struct { const uint8_t *p, *end; uint64_t hold; int n; } Reader;
static int look(Reader* r) { while (r->n < 16) { r->hold = r->hold << 8 | (r->p < r->end ? *r->p : 0); r->p++; r->n += 8; } return r->hold >> (r->n - 16) & 0xFFFF; }
static int take(Reader* r, int n) { if (!n) return 0; int v = look(r) >> (16 - n); r->n -= n; return v; }
static double cosines[8][8];
static void jpeg(const uint8_t* d, int size, uint8_t* plane[3], int w, int h) {       // the picture's data holds no stuffing after FF
    static Table table[2][2]; static float quant[4][64]; int dc[3] = {0}, tq[3] = {0}, td[3] = {0}, ta[3] = {0}; const uint8_t *p = d + 2, *end = d + size;
    for (;;) {
        if (p + 4 > end || p[0] != 0xFF) fail("not a picture");
        int kind = p[1], n = (uint16_t)be16(p + 2); const uint8_t *q = p + 4, *stop = p + 2 + n; p = stop;
        if (kind == 0xDB) while (q < stop) { int t = *q++; for (int i = 0; i < 64; i++) quant[t & 3][film_zigzag[i]] = *q++; }
        else if (kind == 0xC4) while (q < stop) {
            int t = *q++; Table* e = &table[t >> 4 & 1][t & 1]; const uint8_t *counts = q, *v = q + 16; int code = 0; memset(e, 0, sizeof *e);
            for (int l = 1; l <= 16; l++) { for (int i = 0; i < counts[l - 1]; i++, v++, code++) for (int k = 0; k < 1 << (16 - l); k++) { e->bits[(code << (16 - l)) + k] = l; e->value[(code << (16 - l)) + k] = *v; } code <<= 1; }
            q = v;
        } else if (kind == 0xC0) { if (be16(q + 1) != h || be16(q + 3) != w || q[7] != 0x22 || q[10] != 0x11) fail("unexpected kind of picture"); for (int i = 0; i < 3; i++) tq[i] = q[8 + 3 * i]; }
        else if (kind == 0xDA) { for (int i = 0; i < 3; i++) { td[i] = q[2 + 2 * i] >> 4; ta[i] = q[2 + 2 * i] & 15; } break; }
    }
    Reader r = {p, end, 0, 0};
    for (int my = 0; my < h / 16; my++) for (int mx = 0; mx < w / 16; mx++) for (int k = 0; k < 6; k++) {
        int c = k < 4 ? 0 : k - 3, stride = c ? w / 2 : w; float b[64] = {0}, t[64];
        const Table* e = &table[0][td[c]]; int v = look(&r), s = e->value[v]; if (!e->bits[v]) fail("bad data"); r.n -= e->bits[v];
        int x = take(&r, s); if (s && x < 1 << (s - 1)) x -= (1 << s) - 1; dc[c] += x; b[0] = dc[c] * quant[tq[c]][0]; e = &table[1][ta[c]];
        for (int i = 1; i < 64; i++) {
            v = look(&r); s = e->value[v]; if (!e->bits[v]) fail("bad data"); r.n -= e->bits[v];
            if (!(s & 15)) { if (s != 0xF0) break; i += 15; continue; }
            i += s >> 4; s &= 15; x = take(&r, s); if (x < 1 << (s - 1)) x -= (1 << s) - 1; if (i < 64) b[film_zigzag[i]] = x * quant[tq[c]][film_zigzag[i]];
        }
        for (int y = 0; y < 8; y++) for (x = 0; x < 8; x++) { float a = 0; for (int u = 0; u < 8; u++) a += b[8 * y + u] * (float)cosines[u][x]; t[8 * y + x] = a; }
        uint8_t* o = plane[c] + (c ? my * 8 * stride + mx * 8 : (my * 16 + (k >> 1) * 8) * stride + mx * 16 + (k & 1) * 8);
        for (int y = 0; y < 8; y++) for (x = 0; x < 8; x++) { float a = 128.5f; for (int u = 0; u < 8; u++) a += t[8 * u + x] * (float)cosines[u][y]; o[y * stride + x] = a < 0 ? 0 : a > 255 ? 255 : a; }
    }
}
// 2.5 times smaller, every new pixel the average of what it covers; what is too high goes at the top and the bottom
static void shrink(const uint8_t* from, int w, int h, uint8_t* to, int tw, int th) {
    double scale = (double)w / tw, top = (h - th * scale) / 2; static float line[640][256];
    for (int y = 0; y < h; y++) for (int x = 0; x < tw; x++) {
        double a = x * scale, b = a + scale, sum = 0; for (int i = a; i < b; i++) sum += from[y * w + i] * (fmin(b, i + 1) - fmax(a, i)); line[y][x] = sum / scale;
    }
    for (int y = 0; y < th; y++) for (int x = 0; x < tw; x++) {
        double a = top + y * scale, b = a + scale, sum = 0; for (int i = a; i < b && i < h; i++) sum += line[i][x] * (fmin(b, i + 1) - fmax(a, i)); to[y * tw + x] = film_clamp(sum / scale + 0.5);
    }
}

// --- pictures ------------------------------------------------------------------------------------------------------------
static uint8_t *src, *now, *old; static FilmModel model; static FilmField field; static double lambda; static int quantiser; static bool same;       // same: nothing moves since the last picture
static void forward(const uint8_t* s, const uint8_t* p, int stride, float* out) {
    float t[64];
    for (int y = 0; y < 8; y++) { float d[8]; for (int x = 0; x < 8; x++) d[x] = s[y * stride + x] - p[y * stride + x]; for (int u = 0; u < 8; u++) { float a = 0; for (int x = 0; x < 8; x++) a += d[x] * (float)cosines[u][x]; t[8 * u + y] = a; } }
    for (int u = 0; u < 8; u++) for (int v = 0; v < 8; v++) { float a = 0; for (int y = 0; y < 8; y++) a += t[8 * u + y] * (float)cosines[v][y]; out[8 * v + u] = a; }
}
static double block_cost(int colour, int16_t* q) { Coder c = {.counts = 1}; film_block(&c, &model, colour, q); return c.cost; }
// Rounds, then takes away what costs more than it shows
static int choose(const float* f, int colour, int intra, int16_t* q) {
    int count = 0; float want[64], step[64];
    for (int i = 0; i < 64; i++) {
        int at = film_zigzag[i]; step[i] = film_scale[colour][at] / 16.0f; want[i] = fabsf(f[at]) / step[i];
        int n = want[i] + (intra ? 0.38f : 0.30f); if (n > 2000) n = 2000; q[i] = f[at] < 0 ? -n : n; if (n) count = i + 1;
    }
    if (!count) return 0;
    double all = 0, cost = block_cost(colour, q), most;
    for (int i = 0; i < count; i++) all += want[i] * want[i] * step[i] * step[i];                      // error of nothing at all
    for (int i = count - 1; i >= 0; i--) {
        if (!q[i]) continue;
        int n = abs(q[i]), less = n - 1; int16_t keep = q[i]; double worse = ((want[i] - less) * (want[i] - less) - (want[i] - n) * (want[i] - n)) * step[i] * step[i];
        if (worse > 12 * lambda) continue;
        q[i] = q[i] < 0 ? -less : less; int some = 0; for (int k = 0; k < count; k++) some |= q[k];
        double c = some ? block_cost(colour, q) : 0;
        if (worse + lambda * c < lambda * cost) cost = c; else q[i] = keep;
        if (!some && !q[i]) return 0;
    }
    count = 0; most = lambda * cost; for (int i = 0; i < 64; i++) { if (q[i]) count = i + 1; if (i < 64) most += (want[i] - abs(q[i])) * (want[i] - abs(q[i])) * step[i] * step[i]; else break; }
    double none = 0; for (int i = 0; i < 64; i++) none += want[i] * want[i] * step[i] * step[i]; (void)all;
    if (none <= most) { memset(q, 0, 128); return 0; }
    return count;
}
static double error_of(const uint8_t* a, const uint8_t* b, int stride, int size) { int e = 0; for (int y = 0; y < size; y++, a += stride, b += stride) for (int x = 0; x < size; x++) { int d = a[x] - b[x]; e += d * d; } return e; }
// Codes the block in one way into `now`; returns error and cost together
static double attempt(int mx, int my, FilmMacro* b) {
    double e = 0;
    if (!b->intra) film_moved(now, old, mx, my, b->move, b->split);
    memset(b->q, 0, sizeof b->q); memset(b->count, 0, sizeof b->count);
    for (int k = 0; k < 6; k++) {
        int p = k < 4 ? 0 : k - 3, stride = p ? FILM_W / 2 : FILM_W, x = p ? mx * 8 : mx * 16 + (k & 1) * 8, y = p ? my * 8 : my * 16 + (k >> 1) * 8, o = y * stride + x;
        uint8_t *at = film_plane(now, p) + o, *s = film_plane(src, p) + o; float f[64];
        if (b->intra) film_guess(at, stride, x > 0, y > 0, b->way[p != 0]);
        if (!b->skip) { forward(s, at, stride, f); b->count[k] = choose(f, p != 0, b->intra, b->q[k]); if (b->count[k]) film_add(b->q[k], b->count[k], p != 0, at, stride); }
        e += error_of(s, at, stride, 8) * (p ? 1.5 : 1);
    }
    Coder c = {.counts = 1}; film_macro(&c, &model, &field, mx, my, b);
    return e + lambda * c.cost;
}
static int apart(const uint8_t* a, const uint8_t* b, int size, int most) { int e = 0; for (int y = 0; y < size && e < most; y++, a += FILM_W, b += FILM_W) for (int x = 0; x < size; x++) e += abs(a[x] - b[x]); return e; }
static double move_cost(FilmMove m, FilmMove e) { return sqrt(lambda) * (2 * log2(1 + abs(m.x - e.x)) + 2 * log2(1 + abs(m.y - e.y)) + 2); }
static bool allowed(FilmMove m, int x, int y, int size) { FilmMove i = film_inside(m, x, y, size); return i.x == m.x && i.y == m.y; }
static double try_move(FilmMove m, int x, int y, int size, FilmMove expect, double best) {
    if (!allowed(m, x, y, size)) return 1e30;
    double c = move_cost(m, expect); if (c >= best) return 1e30;
    uint8_t t[16 * FILM_W] __attribute__((aligned(4))); const uint8_t* p = old + (y + (m.y >> 1)) * FILM_W + x + (m.x >> 1);
    if ((m.x | m.y) & 1) { film_copy(t, old + y * FILM_W + x, FILM_W, m.x, m.y, size, FILM_W); p = t; }
    return c + apart(src + y * FILM_W + x, p, size, best - c > 1e8 ? 100000000 : (int)(best - c) + 1);
}
static FilmMove search(int x, int y, int size, const FilmMove* first, int count, FilmMove expect, bool wide) {
    FilmMove at = {0, 0}; double best = try_move(at, x, y, size, expect, 1e30), v;
#define TRY(a, b) do { FilmMove m = {a, b}; v = try_move(m, x, y, size, expect, best); if (v < best) best = v, at = m; } while (0)
    for (int i = 0; i < count; i++) TRY(first[i].x, first[i].y);
    if (wide && best > size * size * 2) for (int dy = -24; dy <= 24; dy += 3) for (int dx = -36; dx <= 36; dx += 3) TRY(dx * 2, dy * 2);
    for (int step = 8; step; step /= 2) for (int turn = 0; turn < 12; turn++) {
        FilmMove m = at; for (int k = 0; k < 9; k++) if (k != 4) TRY(m.x + (k % 3 - 1) * step, m.y + (k / 3 - 1) * step);
        if (m.x == at.x && m.y == at.y) break;
    }
    return at;
}
static FilmMove before[FILM_MH * 2][FILM_MW * 2];
static int picture(uint8_t* out, bool first) {
    static uint8_t keep[FILM_BYTES]; static FilmMacro best, b; Coder c;
    memcpy(before, field.move, sizeof before); film_quantiser(quantiser); film_field_start(&field); out[0] = quantiser; start(&c, out + 1);
    for (int my = 0; my < FILM_MH; my++) {
        film_row_start(&field);
        for (int mx = 0; mx < FILM_MW; mx++) {
            double least = 1e30, j; int x = mx * 16, y = my * 16;
#define SAVE(to, from) do { for (int l = 0; l < 16; l++) memcpy(to + (y + l) * FILM_W + x, from + (y + l) * FILM_W + x, 16); for (int p = 1; p < 3; p++) for (int l = 0; l < 8; l++) memcpy(film_plane(to, p) + (y / 2 + l) * 128 + x / 2, film_plane(from, p) + (y / 2 + l) * 128 + x / 2, 8); } while (0)
#define KEEP() do { j = attempt(mx, my, &b); if (j < least) { least = j; best = b; SAVE(keep, now); } } while (0)
            if (!first) {
                FilmMove e = film_expect(&field, mx * 2, my * 2, 2), in = film_inside(e, x, y, 16);
                memset(&b, 0, sizeof b); b.skip = 1; b.move[0] = in; KEEP();
                if (least > lambda * 6 && !same) {
                    FilmMove some[6] = {in, before[my * 2][mx * 2], before[my * 2 + 1][mx * 2 + 1], mx + 1 < FILM_MW ? before[my * 2][mx * 2 + 2] : in, my + 1 < FILM_MH ? before[my * 2 + 2][mx * 2] : in, mx ? field.move[my * 2][mx * 2 - 1] : in};
                    FilmMove m = search(x, y, 16, some, 6, e, true);
                    memset(&b, 0, sizeof b); b.move[0] = m; KEEP();
                    memset(&b, 0, sizeof b); b.split = 1; some[0] = m;
                    for (int k = 0; k < 4; k++) { int bx = mx * 2 + (k & 1), by = my * 2 + (k >> 1); b.move[k] = search(bx * 8, by * 8, 8, some, 6, film_expect(&field, bx, by, 1), false); field.move[by][bx] = b.move[k]; }
                    if (b.move[0].x != b.move[1].x || b.move[0].y != b.move[1].y || b.move[2].x != b.move[1].x || b.move[2].y != b.move[1].y || b.move[3].x != b.move[1].x || b.move[3].y != b.move[1].y) KEEP();
                }
            }
            if (first || (least > lambda * 40 && !same)) {
                int way = 0; double lw = 1e30;
                for (int w = 0; w < 4; w++) { memset(&b, 0, sizeof b); b.intra = 1; b.way[0] = b.way[1] = w; double o = least; KEEP(); if (j < lw) lw = j, way = w; (void)o; }
                for (int w = 0; w < 4; w++) if (w != way) { memset(&b, 0, sizeof b); b.intra = 1; b.way[0] = way; b.way[1] = w; KEEP(); }
            }
            SAVE(now, keep);
            film_macro(&c, &model, &field, mx, my, &best); film_mark(&field, mx, my, &best);
        }
    }
    film_smooth(now, &field);
    return 1 + finish(&c);
}

// --- sound ---------------------------------------------------------------------------------------------------------------
static FilmHorn horn; static FilmToneModel tone_model; static FilmTone tone_old; static double loose = 1.0;
static void horn_tables(FilmHorn* h) {
#include "../source/ds/film_horn.h"
}
static int piece(const float* s, uint8_t* out) {              // 1024 samples, half of them new
    static double table[FILM_TONE][2 * FILM_TONE]; static int ready; double x[FILM_TONE]; static FilmTone t;
    if (!ready) { ready = 1; for (int k = 0; k < FILM_TONE; k++) for (int n = 0; n < 2 * FILM_TONE; n++) table[k][n] = sin(M_PI * (n + 0.5) / (2 * FILM_TONE)) * cos(M_PI / FILM_TONE * (n + 0.5 + FILM_TONE / 2.0) * (k + 0.5)); }
    for (int k = 0; k < FILM_TONE; k++) { double a = 0; for (int n = 0; n < 2 * FILM_TONE; n++) a += table[k][n] * s[n]; x[k] = a; }
    memset(&t, 0, sizeof t);
    double power[FILM_BANDS];
    for (int b = 0; b < FILM_BANDS; b++) { double e = 0; for (int k = film_band[b]; k < film_band[b + 1]; k++) e += x[k] * x[k]; power[b] = e / (film_band[b + 1] - film_band[b]) + 1e-3; }
    for (int b = 0; b < FILM_BANDS; b++) {       // noise that hides: under the band itself, and a little under its neighbours
        double hide = pow(power[b], 0.72) * pow(3000.0 * 3000.0, 0.28) * 0.012;
        if (b) hide = fmax(hide, power[b - 1] * 0.004); if (b + 1 < FILM_BANDS) hide = fmax(hide, power[b + 1] * 0.0006);
        hide = fmax(hide, b < 3 || b > 17 ? 6000 : 1500) * loose * (b > 15 ? 2.2 : b > 11 ? 1.5 : 1);
        double step = sqrt(12 * hide); int i, some = 0;
        i = lrint(4 * log2(step)) + 8; i = i < 0 ? 0 : i > 127 ? 127 : i; step = horn.step[i] / 16.0;
        for (int k = film_band[b]; k < film_band[b + 1]; k++) { int n = fabs(x[k]) / step + 0.36; if (n > 8000) n = 8000; t.level[k] = x[k] < 0 ? -n : n; some |= n; }
        if (!some) { t.silent[b] = 1; i = lrint(4 * log2(sqrt(power[b]) * 0.8 + 1e-9)) + 8; i = i < 0 ? 0 : i > 127 ? 127 : i; }
        t.step[b] = i;
    }
    Coder c; start(&c, out); film_tone(&c, &tone_model, &t, &tone_old); tone_old = t;
    return finish(&c);
}

static void show(FILE* f, const uint8_t* a, const uint8_t* b) {
    for (int y = 0; y < FILM_H; y++) for (int k = 0; k < 2; k++) for (int x = 0; x < FILM_W; x++) {
        const uint8_t* p = k ? b : a; int l = p[y * FILM_W + x], u = film_plane((uint8_t*)p, 1)[y / 2 * 128 + x / 2] - 128, v = film_plane((uint8_t*)p, 2)[y / 2 * 128 + x / 2] - 128;
        fputc(film_clamp(l + 1.402 * v), f); fputc(film_clamp(l - 0.344 * u - 0.714 * v), f); fputc(film_clamp(l + 1.772 * u), f);
    }
}
static uint32_t le32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
// One of the disc's streams: blocks of 16 bit samples, channel after channel
static float* stream(const char* path, long* count) {
    FILE* f = fopen(path, "rb"); uint8_t h[64]; if (!f || fread(h, 1, 64, f) != 64 || memcmp(h, "STRM", 4)) fail("cannot read the music");
    int channels = be16(h + 12), total = be32(h + 20), block = be32(h + 32); if (be16(h + 8) != 1 || channels < 2 || channels > 6 || be32(h + 16) != 32000 || block > 1 << 20) fail("unexpected kind of music");
    float* out = need(calloc(total + 65536, 4)); uint8_t* d = need(malloc(block)); long at = 0;
    while (at < total && fread(h, 1, 32, f) == 32 && !memcmp(h, "BLCK", 4)) {
        int bytes = be32(h + 4); if (bytes > block) fail("bad music");
        for (int c = 0; c < channels; c++) { if ((int)fread(d, 1, bytes, f) != bytes) fail("the music ends early"); if (c < 2) for (int i = 0; i < bytes / 2 && at + i < total; i++) out[at + i] += be16(d + 2 * i) * 0.5f; }
        at += bytes / 2;
    }
    fclose(f); *count = at < total ? at : total; return out;
}
static void still(const uint8_t* rgb) {
    static uint8_t full[3][FILM_W * FILM_H];
    for (int i = 0; i < FILM_W * FILM_H; i++) { double r = rgb[3 * i], g = rgb[3 * i + 1], b = rgb[3 * i + 2], y = 0.299 * r + 0.587 * g + 0.114 * b; full[0][i] = y + 0.5; full[1][i] = film_clamp(128.5 + 0.564 * (b - y)); full[2][i] = film_clamp(128.5 + 0.713 * (r - y)); }
    memcpy(src, full[0], FILM_W * FILM_H); for (int p = 1; p < 3; p++) shrink(full[p], FILM_W, FILM_H, film_plane(src, p), FILM_W / 2, FILM_H / 2);
}

int main(int argc, char** argv) {
    if (argc < 3) fail("film in.thp out.flm [quantiser] [sound] [every] [first] [count] [show.ppm]");
    double q = argc > 3 ? atof(argv[3]) : 30; loose = argc > 4 ? atof(argv[4]) : 1; int every = argc > 5 ? atoi(argv[5]) : 4, first = argc > 6 ? atoi(argv[6]) : 0, count = argc > 7 ? atoi(argv[7]) : 0;
    for (int i = 0; i <= 2048; i++) bit_cost[i] = i ? -log2(i / 2048.0) : 12;
    for (int u = 0; u < 8; u++) for (int x = 0; x < 8; x++) cosines[u][x] = cos((2 * x + 1) * u * M_PI / 16) * (u ? 0.5 : sqrt(0.125));
    horn_tables(&horn);
    FILE* f = fopen(argv[1], "rb"); if (!f) fail("cannot open the film"); uint8_t h[528]; if (fread(h, 1, 528, f) != 528) fail("not a film");
    bool stills = !memcmp(h, "STIL", 4); if (!stills && memcmp(h, "THP", 4)) fail("not a THP film");
    float rate = 60; int frames, size = 0, parts, at = 0, largest = 0, w = 640, hh = 368, changes = 0; uint8_t* photos = NULL;
    if (stills) { frames = le32(h + 4); changes = le32(h + 8); size_t n = changes * 8 + le32(h + 12) * (size_t)(FILM_W * FILM_H * 3); photos = need(malloc(n)); if (fread(photos, 1, n, f) != n) fail("photos missing"); }
    else {
        uint32_t v = be32(h + 16); memcpy(&rate, &v, 4); frames = be32(h + 20); size = be32(h + 24); parts = be32(h + 32); at = be32(h + 40); largest = be32(h + 8);
        if (parts > 256) fail("unexpected header");
        w = be32(h + parts + 20); hh = be32(h + parts + 24); if (w != 640 || hh > 480 || be32(h + parts + 32) != 2 || be32(h + parts + 36) != 32000) fail("unexpected size or sound");
    }
    int made = 0, total = (frames - first + every - 1) / every; if (count && count < total) total = count;
    uint8_t *data = need(malloc(largest + 65536)), *plane[3], *coded = need(malloc(1 << 20)); for (int i = 0; i < 3; i++) plane[i] = need(malloc(w * hh)); src = need(malloc(FILM_BYTES)); now = need(calloc(FILM_BYTES + 8, 1)); old = need(calloc(FILM_BYTES + 8, 1));
    float* sound = need(calloc((size_t)frames * 700 + 65536, 4)); long samples = 0; uint8_t* pictures = need(malloc((size_t)total * 40000 + 1000000)); int *sizes = need(calloc(total + 1, 4)); size_t filled = 0; double noise = 0; int worst = 0; uint32_t check = 0;
    film_reset((FilmBit*)&model, sizeof model); film_reset((FilmBit*)&tone_model, sizeof tone_model);
    FILE* s = argc > 8 ? fopen(argv[8], "wb") : NULL; int shown = total / 12 > 0 ? total / 12 : 1, rows = (total + shown - 1 - shown / 2) / shown; if (s) fprintf(s, "P6 %d %d 255\n", FILM_W * 2, FILM_H * rows);
    quantiser = q;
    lambda = 0.70 * pow(2, (q - 12) / 3.0);
    if (stills) sound = stream((char*)h + 16, &samples);
    for (int n = 0; n < frames; n++) {
        if (stills) {
            if (n % every) continue;
            static int before_on = -2; int now_on = -1; for (int i = 0; i < changes; i++) if (le32(photos + 8 * i) <= (uint32_t)n) now_on = le32(photos + 8 * i + 4);
            same = now_on == before_on; before_on = now_on;
            if (same) goto coded;
            if (now_on < 0) memset(src, 0, FILM_W * FILM_H), memset(src + FILM_W * FILM_H, 128, FILM_W * FILM_H / 2); else still(photos + changes * 8 + (size_t)now_on * (FILM_W * FILM_H * 3));
            goto coded;
        }
        if (fseek(f, at, SEEK_SET) || fread(data, 1, size, f) < 16) fail("the film ends early");
        int next = be32(data), image = be32(data + 8); const uint8_t* a = data + 16 + image; at += size; size = next;
        int bytes = be32(a), num = be32(a + 4); if (num > 700) fail("too much sound"); 
        for (int c = 0; c < 2; c++) {
            const uint8_t *t = a + 8 + 32 * c, *d = a + 80 + bytes * c; int h1 = be16(a + 72 + 4 * c), h2 = be16(a + 74 + 4 * c);
            for (int i = 0; i < num; i++) {
                const uint8_t* p = d + i / 14 * 8; int k = i % 14, b = p[1 + k / 2], e = k & 1 ? b & 15 : b >> 4; if (e > 7) e -= 16;
                int o = p[0] >> 4 & 7, y = ((e << (p[0] & 15)) * 2048 + be16(t + 4 * o) * h1 + be16(t + 4 * o + 2) * h2 + 1024) >> 11; y = y > 32767 ? 32767 : y < -32768 ? -32768 : y; h2 = h1; h1 = y;
                sound[samples + i] += y * 0.5f;
            }
        }
        if (n >= first) samples += num; else memset(sound, 0, num * 4);
        if (n < first || (n - first) % every || made == total) { if (made == total && n >= first + total * every) break; continue; }
        jpeg(data + 16, image, plane, w, hh);
        shrink(plane[0], w, hh, src, FILM_W, FILM_H); for (int p = 1; p < 3; p++) shrink(plane[p], w / 2, hh / 2, film_plane(src, p), FILM_W / 2, FILM_H / 2);
    coded:;
        uint8_t* t = old; old = now; now = t;
        sizes[made] = picture(pictures + filled, !made); filled += sizes[made]; if (sizes[made] > worst) worst = sizes[made];
        noise += error_of(src, now, FILM_W, FILM_H); for (int i = 0; i < FILM_BYTES; i++) check = check * 31 + now[i];
        if (s && made % shown == shown / 2) show(s, src, now);
        made++;
    }
    // two thirds of the rate, one channel
    long less = samples * 2 / 3, pieces = less / FILM_TONE + 1; float* low = need(calloc(less + 4096, 4));
    for (long i = 0; i < less; i++) { double c = i * 1.5, sum = 0, all = 0; for (long k = (long)c - 24; k <= (long)c + 25; k++) { double d = (k - c) * 0.64, g = (fabs(d) < 1e-9 ? 1 : sin(M_PI * d) / (M_PI * d)) * (0.5 + 0.5 * cos(M_PI * (k - c) / 26)); all += g; if (k >= 0 && k < samples) sum += g * sound[k]; } low[FILM_TONE + i] = sum / all; }
    FILE* o = fopen(argv[2], "wb"); if (!o) fail("cannot write"); double pictures_a_second = rate / every;
    FilmHead head = {FILM_MAGIC, made, lrint(pictures_a_second * 1000), 1000, 21333, 0}; fwrite(&head, sizeof head, 1, o); size_t from = 0; long said = 0, tones = 0; uint8_t* heard = need(malloc(1 << 16));
    for (int n = 0; n < made; n++) {
        int bytes = 0; while (said < pieces && said * FILM_TONE < (n + 1.5) / pictures_a_second * 21333) {
            int k = piece(low + said * FILM_TONE, coded); said++; if (k >= 255) { heard[bytes++] = 255; if (k > 510) fail("a piece of sound is too long"); heard[bytes++] = k - 255; } else heard[bytes++] = k; memcpy(heard + bytes, coded, k); bytes += k; }
        uint16_t two[2] = {sizes[n], bytes}; fwrite(two, 2, 2, o); fwrite(pictures + from, 1, sizes[n], o); fwrite(heard, 1, bytes, o); from += sizes[n]; tones += bytes; if (4 + sizes[n] + bytes > (int)head.largest) head.largest = 4 + sizes[n] + bytes;
    }
    long whole = ftell(o); fseek(o, 0, SEEK_SET); fwrite(&head, sizeof head, 1, o); fclose(o); if (s) fclose(s);
    double seconds = made / pictures_a_second, mse = noise / made / (FILM_W * FILM_H);
    printf("%s: %d pictures, %.1f s, %.2f MB (pictures %.0f, sound %.0f kbit/s), PSNR %.1f dB, largest picture %d, check %08x\n", argv[1] + (strlen(argv[1]) > 16 ? strlen(argv[1]) - 16 : 0), made, seconds, whole / 1048576.0, filled * 8 / seconds / 1000, tones * 8 / seconds / 1000, 10 * log10(255 * 255 / mse), worst, check);
    return 0;
}
