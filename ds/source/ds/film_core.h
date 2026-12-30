// The films' own format, as both the encoder (tools/film.c) and the player (film.c) see it: the syntax is written once, and FILM_BIT
// either reads a bit or writes the one it is given. Pictures of 256x144 in Y, U, V (4:2:0); each is predicted from the one before in
// blocks of 16x16 or 8x8 moved by half pixels, or from its own neighbours; what is left goes through an 8x8 cosine transform.
// Everything is coded with adaptive chances (binary arithmetic coding) that are kept from picture to picture.
// Sound: one channel, 512 frequencies at a time (MDCT), coded the same way.
//   file:    FilmHead, then for each picture: u16 bytes of the picture, u16 bytes of sound, picture, sound
//   picture: u8 quantiser, then the coded bits; sound: 0 to 3 pieces, each u8 or 255 + u8 bytes, then the coded bits
#ifndef FILM_CORE_H
#define FILM_CORE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#define FILM_W 256
#define FILM_H 144
#define FILM_MW (FILM_W / 16)
#define FILM_MH (FILM_H / 16)
#define FILM_BYTES (FILM_W * FILM_H * 3 / 2)
#define FILM_TONE 512                       // samples of sound per piece
#define FILM_BANDS 21
#define FILM_MAGIC 0x314D4C46               // "FLM1"
typedef struct { uint32_t magic, pictures, rate_num, rate_den, sound_rate, largest; } FilmHead;     // pictures a second = num / den
#ifndef FILM_BIT_TYPE
typedef struct { uint16_t a, b; } FilmBit;  // chance of a 0, learnt fast and slowly
#endif
#define FILM_CHANCE(m) (((m)->a + (m)->b) >> 2)        // of 32768
#define FILM_LEARN(m, bit) do { if (bit) { (m)->a -= (m)->a >> 4; (m)->b -= (m)->b >> 7; } else { (m)->a += (65535 - (m)->a) >> 4; (m)->b += (65535 - (m)->b) >> 7; } } while (0)

typedef struct {
    FilmBit skip[3], intra[3], split[3], way[2][3], coded[3][3], moved[2][24], sig[2][16][3], last[2][16], more[2][2][3][14];
} FilmModel;
typedef struct { int16_t x, y; } FilmMove;   // in half pixels
typedef struct {                             // of each 8x8 block of brightness: what the smoothing of edges looks at
    FilmMove move[FILM_MH * 2][FILM_MW * 2];
    uint8_t rough[FILM_MH * 2][FILM_MW * 2]; // 0 nothing left over, 1 something, 2 predicted from its own picture
    uint8_t skipped[FILM_MW + 1], intra[FILM_MW + 1], split[FILM_MW + 1], coded[3][FILM_MW * 2 + 2];          // the row above and, first, the block to the left
    uint8_t left_skipped, left_intra, left_split, left_coded[3][2];
} FilmField;

static const uint8_t film_zigzag[64] = {0,1,8,16,9,2,3,10,17,24,32,25,18,11,4,5,12,19,26,33,40,48,41,34,27,20,13,6,7,14,21,28,35,42,49,56,57,50,43,36,29,22,15,23,30,37,44,51,58,59,52,45,38,31,39,46,53,60,61,54,47,55,62,63};
static const uint8_t film_zone[64] = {0,1,2,3,3,4,5,5,6,6,7,7,7,8,8,8,9,9,9,9,9,10,10,10,10,10,10,11,11,11,11,11,11,11,11,12,12,12,12,12,12,12,12,13,13,13,13,13,13,13,13,14,14,14,14,14,14,14,14,15,15,15,15,15};
static int32_t film_scale[2][64];            // of the current quantiser: brightness, colour; 1/16
static int film_soft;                        // how much the edges are smoothed

static void film_reset(FilmBit* m, size_t bytes) { for (size_t i = 0; i < bytes / sizeof *m; i++) m[i].a = m[i].b = 32768; }

static void film_quantiser(int q) {
    static const uint8_t sixth[6] = {40, 45, 50, 57, 64, 72};      // 16 * 0.625 * 2^(n/6) * 4
    for (int c = 0; c < 2; c++) {
        int k = c && q > 30 ? 30 + (q - 30) * 5 / 8 : q;
        for (int i = 0; i < 64; i++) {
            int far = (i & 7) + (i >> 3);
            film_scale[c][i] = (((sixth[k % 6] << (k / 6)) >> 2) * (32 + (far > 2 ? (far - 2) * 2 : 0))) >> 5;    // fine detail a little coarser
        }
    }
    film_soft = q;
}

// --- syntax: FILM_BIT(coder, model, bit) and FILM_RAW(coder, bit) return the bit
#define SYNTAX static inline __attribute__((always_inline))
SYNTAX int film_number(FILM_CODER* c, FilmBit* m, int most, int v) {      // 0, 1, 2 ...: length first
    int k = 0, x = v + 1;
    while (k < most && FILM_BIT(c, &m[k], (x >> (k + 1)) != 0)) k++;
    int out = 1;
    for (int i = k - 1; i >= 0; i--) out = out << 1 | (i == k - 1 ? FILM_BIT(c, &m[most + (k < 10 ? k : 10)], x >> i & 1) : FILM_RAW(c, x >> i & 1));
    return out - 1;
}
SYNTAX int film_move(FILM_CODER* c, FilmBit* m, int v) {
    int n = film_number(c, m + 1, 10, abs(v));
    if (!n) return 0;
    return FILM_RAW(c, v < 0) ? -n : n;
}
// q: 64 numbers in zigzag order, zero before reading. Returns how many of them count
static int film_block(FILM_CODER* c, FilmModel* m, int colour, int16_t* q) {
    int before = 0, two = 0, i = 0;
    for (;; i++) {
        int zone = film_zone[i], there = i == 63 || FILM_BIT(c, &m->sig[colour][zone][before], q[i] != 0);
        before = (before >> 1) + (there ? 1 : 0);
        if (before > 2) before = 2;
        if (!there) continue;
        FilmBit* more = m->more[colour][zone > 4][two];
        int size = abs(q[i]), n = 1;
        while (n < 15 && FILM_BIT(c, &more[n - 1], size > n)) n++;
        if (n == 15) { int k = 0, x = size - 14; while (FILM_RAW(c, (x >> (k + 1)) != 0)) k++; int o = 1; while (k--) o = o << 1 | FILM_RAW(c, x >> k & 1); n = 14 + o; }
        two = n > 2 ? 2 : n - 1;
        q[i] = FILM_RAW(c, q[i] < 0) ? -n : n;
        if (i == 63 || FILM_BIT(c, &m->last[colour][zone], film_is_last(c, q, i))) return i + 1;
    }
}

// --- pictures -----------------------------------------------------------------------------------------------------------
#ifndef FILM_FAST
#define FILM_FAST
#endif
static inline int film_clamp(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
// Whole numbers all the way, so that the player gets exactly the encoder's picture (Chen and Wang's transform)
#define W1 2841
#define W2 2676
#define W3 2408
#define W5 1609
#define W6 1108
#define W7 565
FILM_FAST static void film_back(int32_t* b, uint8_t* to, int stride, int rows) {     // rows: how many hold something
    for (int i = 0; i < 8; i++) {
        int32_t* p = b + 8 * i;
        int32_t x1 = p[4] << 11, x2 = p[6], x3 = p[2], x4 = p[1], x5 = p[7], x6 = p[5], x7 = p[3], x0, x8;
        if (i >= rows || !(x1 | x2 | x3 | x4 | x5 | x6 | x7)) { int v = i >= rows ? 0 : p[0] << 3; for (int k = 0; k < 8; k++) p[k] = v; continue; }
        x0 = (p[0] << 11) + 128;
        x8 = W7 * (x4 + x5); x4 = x8 + (W1 - W7) * x4; x5 = x8 - (W1 + W7) * x5;
        x8 = W3 * (x6 + x7); x6 = x8 - (W3 - W5) * x6; x7 = x8 - (W3 + W5) * x7;
        x8 = x0 + x1; x0 -= x1; x1 = W6 * (x3 + x2); x2 = x1 - (W2 + W6) * x2; x3 = x1 + (W2 - W6) * x3;
        x1 = x4 + x6; x4 -= x6; x6 = x5 + x7; x5 -= x7;
        x7 = x8 + x3; x8 -= x3; x3 = x0 + x2; x0 -= x2; x2 = (181 * (x4 + x5) + 128) >> 8; x4 = (181 * (x4 - x5) + 128) >> 8;
        p[0] = (x7 + x1) >> 8; p[1] = (x3 + x2) >> 8; p[2] = (x0 + x4) >> 8; p[3] = (x8 + x6) >> 8;
        p[4] = (x8 - x6) >> 8; p[5] = (x0 - x4) >> 8; p[6] = (x3 - x2) >> 8; p[7] = (x7 - x1) >> 8;
    }
    for (int i = 0; i < 8; i++) {
        int32_t* p = b + i; uint8_t* o = to + i;
        int32_t x1 = p[32] << 8, x2 = p[48], x3 = p[16], x4 = p[8], x5 = p[56], x6 = p[40], x7 = p[24], x0 = (p[0] << 8) + 8192, x8;
        x8 = W7 * (x4 + x5) + 4; x4 = (x8 + (W1 - W7) * x4) >> 3; x5 = (x8 - (W1 + W7) * x5) >> 3;
        x8 = W3 * (x6 + x7) + 4; x6 = (x8 - (W3 - W5) * x6) >> 3; x7 = (x8 - (W3 + W5) * x7) >> 3;
        x8 = x0 + x1; x0 -= x1; x1 = W6 * (x3 + x2) + 4; x2 = (x1 - (W2 + W6) * x2) >> 3; x3 = (x1 + (W2 - W6) * x3) >> 3;
        x1 = x4 + x6; x4 -= x6; x6 = x5 + x7; x5 -= x7;
        x7 = x8 + x3; x8 -= x3; x3 = x0 + x2; x0 -= x2; x2 = (181 * (x4 + x5) + 128) >> 8; x4 = (181 * (x4 - x5) + 128) >> 8;
#define PUT(row, v) do { int s = o[(row) * stride] + ((v) >> 14); if (s & ~255) s = s < 0 ? 0 : 255; o[(row) * stride] = s; } while (0)
        PUT(0, x7 + x1); PUT(1, x3 + x2); PUT(2, x0 + x4); PUT(3, x8 + x6); PUT(4, x8 - x6); PUT(5, x0 - x4); PUT(6, x3 - x2); PUT(7, x7 - x1);
#undef PUT
    }
}
FILM_FAST static void film_add(const int16_t* q, int count, int colour, uint8_t* to, int stride) {
    const int32_t* scale = film_scale[colour];
    if (count == 1) {                          // only the average differs: the same value everywhere
        int32_t v = ((q[0] * scale[0] + 8) >> 4) << 3; v = ((v << 8) + 8192) >> 14;
        for (int y = 0; y < 8; y++, to += stride) for (int x = 0; x < 8; x++) { int s = to[x] + v; if (s & ~255) s = s < 0 ? 0 : 255; to[x] = s; }
        return;
    }
    int32_t b[64]; memset(b, 0, sizeof b); int rows = 0;
    for (int i = 0; i < count; i++) if (q[i]) {
        int at = film_zigzag[i], v = (q[i] * scale[at] + 8) >> 4;
        b[at] = v < -2048 ? -2048 : v > 2047 ? 2047 : v;
        if (at >> 3 >= rows) rows = (at >> 3) + 1;
    }
    film_back(b, to, stride, rows);
}
// Four pixels at a time: `to` lies on a whole word, `from` anywhere. May read up to 4 bytes behind the last pixel
typedef uint32_t __attribute__((may_alias)) FilmWord;
#define FILM_MEAN(a, b) (((a) | (b)) - ((((a) ^ (b)) >> 1) & 0x7F7F7F7Fu))
FILM_FAST static void film_copy(uint8_t* to, const uint8_t* from, int stride, int mx, int my, int size, int from_stride) {
    from += (my >> 1) * from_stride + (mx >> 1);
    int kind = (mx & 1) | (my & 1) << 1, off = (int)((uintptr_t)from & 3) * 8, words = size >> 2;
    const FilmWord* f = (const FilmWord*)(from - (off >> 3)); FilmWord* o = (FilmWord*)to; stride >>= 2; from_stride >>= 2;
    if (kind == 0) {
        if (!off) for (int y = size; y--; o += stride, f += from_stride) {
            uint32_t a = f[0]; o[0] = a;
            if (words > 1) { a = f[1]; o[1] = a; if (words > 2) { a = f[2]; uint32_t b = f[3]; o[2] = a; o[3] = b; } }
        } else for (int y = size, up = 32 - off; y--; o += stride, f += from_stride) {
            uint32_t a = f[0], b = f[1]; o[0] = a >> off | b << up;
            if (words > 1) { a = f[2]; o[1] = b >> off | a << up; if (words > 2) { b = f[3]; o[2] = a >> off | b << up; a = f[4]; o[3] = b >> off | a << up; } }
        }
        return;
    }
#define AT(p, k) (off ? (p)[k] >> off | (p)[(k) + 1] << (32 - off) : (p)[k])
    if (kind == 1) {
        for (int y = size; y--; o += stride, f += from_stride) {
            uint32_t a = f[0];
            for (int k = 0; k < words; k++) {
                uint32_t n = f[k + 1], l = off ? a >> off | n << (32 - off) : a, r = off == 24 ? n : a >> (off + 8) | n << (24 - off);
                o[k] = FILM_MEAN(l, r); a = n;
            }
        }
        return;
    }
    for (int k = 0; k < words; k++) {            // a column of words, as the row above is needed again
        const FilmWord* p = f + k; FilmWord* q = o + k;
        if (kind == 2) {
            uint32_t a = AT(p, 0);
            for (int y = size; y--; q += stride) { p += from_stride; uint32_t b = AT(p, 0); *q = FILM_MEAN(a, b); a = b; }
            continue;
        }
#define PAIR(low, high) do { uint32_t a = p[0], n = p[1], l = off ? a >> off | n << (32 - off) : a, r = off == 24 ? n : a >> (off + 8) | n << (24 - off); \
        low = (l & 0x03030303u) + (r & 0x03030303u); high = (l >> 2 & 0x3F3F3F3Fu) + (r >> 2 & 0x3F3F3F3Fu); } while (0)
        uint32_t low, high; PAIR(low, high); low += 0x02020202u;
        for (int y = size; y--; q += stride) {
            uint32_t l2, h2; p += from_stride; PAIR(l2, h2);
            *q = high + h2 + ((low + l2) >> 2 & 0x03030303u); low = l2 + 0x02020202u; high = h2;
        }
#undef PAIR
    }
#undef AT
}
// Colour moves half as far; an odd half counts as a half
static inline int film_half(int v) { return (v >> 1) | (v & 1); }
static inline uint8_t* film_plane(uint8_t* picture, int p) { return picture + (p ? FILM_W * FILM_H + (p - 1) * (FILM_W * FILM_H / 4) : 0); }
static void film_moved(uint8_t* to, uint8_t* from, int mx, int my, const FilmMove move[4], bool split) {
    for (int k = 0; k < (split ? 4 : 1); k++) {
        int size = split ? 8 : 16, x = mx * 16 + (k & 1) * 8, y = my * 16 + (k >> 1) * 8;
        film_copy(to + y * FILM_W + x, from + y * FILM_W + x, FILM_W, move[k].x, move[k].y, size, FILM_W);
        int cx = film_half(move[k].x), cy = film_half(move[k].y);
        for (int p = 1; p < 3; p++) film_copy(film_plane(to, p) + y / 2 * (FILM_W / 2) + x / 2, film_plane(from, p) + y / 2 * (FILM_W / 2) + x / 2, FILM_W / 2, cx, cy, size / 2, FILM_W / 2);
    }
}
// From the neighbours in the same picture: 0 average, 1 across, 2 down, 3 between them
FILM_FAST static void film_guess(uint8_t* to, int stride, bool left, bool above, int way) {
    const uint8_t* up = to - stride; int l[8], sum = 0, n = 0;
    for (int i = 0; i < 8; i++) { l[i] = left ? to[i * stride - 1] : 128; if (left) sum += l[i], n++; if (above) sum += up[i], n++; }
    int mean = n == 16 ? (sum + 8) >> 4 : n ? (sum + 4) >> 3 : 128;
    if (way < 3) {
        uint32_t a = mean * 0x01010101u, b = a;
        if (way == 2) { a = b = 0x80808080u; if (above) a = ((const FilmWord*)up)[0], b = ((const FilmWord*)up)[1]; }
        for (int y = 0; y < 8; y++, to += stride) { if (way == 1) a = b = l[y] * 0x01010101u; ((FilmWord*)to)[0] = a; ((FilmWord*)to)[1] = b; }
        return;
    }
    int down[8], corner = above ? up[7] : 128, last = l[7]; for (int x = 0; x < 8; x++) down[x] = 7 * (above ? up[x] : 128) + last + 8;
    for (int y = 0; y < 8; y++, to += stride) {
        int side = 7 * l[y] + corner, step = corner - l[y];
        for (int x = 0; x < 8; x++, side += step) { to[x] = (side + down[x]) >> 4; down[x] += last - (above ? up[x] : 128); }
    }
}
static inline int film_middle(int a, int b, int c) { int lo = a < b ? a : b, hi = a < b ? b : a; return c < lo ? lo : c > hi ? hi : c; }
static FilmMove film_expect(const FilmField* f, int x, int y, int size) {       // in blocks of 8
    static const FilmMove none = {0, 0};
    FilmMove a = x ? f->move[y][x - 1] : none, b = y ? f->move[y - 1][x] : a, c = y && x + size < FILM_MW * 2 && !(size == 1 && (y & 1)) ? f->move[y - 1][x + size] : y && x ? f->move[y - 1][x - 1] : a;
    return (FilmMove){film_middle(a.x, b.x, c.x), film_middle(a.y, b.y, c.y)};
}
// Never past the edge of the picture
static FilmMove film_inside(FilmMove m, int x, int y, int size) {               // x, y, size in pixels
    int lx = -2 * x, hx = 2 * (FILM_W - size - x), ly = -2 * y, hy = 2 * (FILM_H - size - y);
    return (FilmMove){m.x < lx ? lx : m.x > hx ? hx : m.x, m.y < ly ? ly : m.y > hy ? hy : m.y};
}

// Smooths the edges of the blocks where something changed
#define FILM_EDGE(p1, p0, q0, q1, change) do { \
        int d = (int)(q0) - (int)(p0); if (!d || d >= near || d <= -near) break; \
        int e = (int)(p1) - (int)(p0), g = (int)(q1) - (int)(q0); if (e >= slope || e <= -slope || g >= slope || g <= -slope) break; \
        d = (4 * d + (int)(p1) - (int)(q1) + 4) >> 3; d = d < -most ? -most : d > most ? most : d; \
        if (d) { int a = (int)(p0) + d, b = (int)(q0) - d; a = film_clamp(a); b = film_clamp(b); change; } } while (0)
FILM_FAST static void film_edge_down(uint8_t* p, int stride, int count, int near, int slope, int most) {     // left | right
    for (; count--; p += stride) {
        uint32_t l = *(FilmWord*)(p - 4), r = *(FilmWord*)p;
        FILM_EDGE(l >> 16 & 255, l >> 24, r & 255, r >> 8 & 255, (p[-1] = a, p[0] = b));
    }
}
FILM_FAST static void film_edge_across(uint8_t* p, int stride, int count, int near, int slope, int most) {   // above / below
    for (; count; count -= 4, p += 4) {
        uint32_t p0 = *(FilmWord*)(p - stride), q0 = *(FilmWord*)p; if (p0 == q0) continue;
        uint32_t p1 = *(FilmWord*)(p - 2 * stride), q1 = *(FilmWord*)(p + stride);
        for (int k = 0; k < 4; k++, p0 >>= 8, q0 >>= 8, p1 >>= 8, q1 >>= 8) FILM_EDGE(p1 & 255, p0 & 255, q0 & 255, q1 & 255, (p[k - stride] = a, p[k] = b));
    }
}
FILM_FAST static void film_smooth(uint8_t* picture, const FilmField* f) {
    int q = film_soft; if (q < 16) return;
    int near = 4 + (q - 16) * (q - 16) / 9, slope = 3 + (q - 16) / 2, base = 1 + (q - 16) / 6; enum { S = FILM_MW * 2 };
    for (int y = 0; y < FILM_MH * 2; y++) {
        const uint8_t* rough = f->rough[y]; const FilmMove* move = f->move[y]; uint8_t* p = picture + y * 8 * FILM_W;
        for (int x = 0; x < S; x++, p += 8) for (int side = 0; side < 2; side++) {
            if (side ? !y : !x) continue;
            int o = side ? x - S : x - 1, a = rough[x], b = rough[o], how = a > b ? a : b;
            if (!how) { FilmMove m = move[x], n = move[o]; if ((unsigned)(m.x - n.x + 1) < 3 && (unsigned)(m.y - n.y + 1) < 3) continue; }
            int most = base + (how == 2 ? base / 2 + 1 : 0);
            if (side) film_edge_across(p, FILM_W, 8, near, slope, most); else film_edge_down(p, FILM_W, 8, near, slope, most);
            if ((side ? y : x) & 1) continue;
            for (int c = 1; c < 3; c++) {
                uint8_t* at = film_plane(picture, c) + y * 4 * (FILM_W / 2) + x * 4;
                if (side) film_edge_across(at, FILM_W / 2, 4, near, slope, most); else film_edge_down(at, FILM_W / 2, 4, near, slope, most);
            }
        }
    }
}

static void film_field_start(FilmField* f) { memset((uint8_t*)f + offsetof(FilmField, skipped), 0, sizeof *f - offsetof(FilmField, skipped)); }
static void film_row_start(FilmField* f) { f->left_skipped = f->left_intra = f->left_split = 0; memset(f->left_coded, 0, sizeof f->left_coded); }
typedef struct { uint8_t skip, intra, split, way[2]; FilmMove move[4]; uint8_t count[6]; int16_t q[6][64]; } FilmMacro;      // 16x16 pixels; q in zigzag order
static void film_mark(FilmField* f, int mx, int my, const FilmMacro* b) {
    static const FilmMove none = {0, 0};
    for (int k = 0; k < 4; k++) {
        int x = mx * 2 + (k & 1), y = my * 2 + (k >> 1);
        f->move[y][x] = b->intra ? none : b->move[b->split ? k : 0];
        f->rough[y][x] = b->intra ? 2 : b->count[k] != 0;
        f->coded[0][x] = f->left_coded[0][k >> 1] = b->count[k] != 0;
    }
    for (int p = 1; p < 3; p++) f->coded[p][mx] = f->left_coded[p][0] = b->count[3 + p] != 0;
    f->skipped[mx] = f->left_skipped = b->skip; f->intra[mx] = f->left_intra = b->intra; f->split[mx] = f->left_split = b->split;
}

// The syntax of one 16x16 block
static void film_macro(FILM_CODER* c, FilmModel* m, FilmField* f, int mx, int my, FilmMacro* b) {
    b->skip = FILM_BIT(c, &m->skip[f->left_skipped + f->skipped[mx]], b->skip);
    if (b->skip) {
        b->intra = b->split = 0; memset(b->count, 0, sizeof b->count);
        b->move[0] = film_inside(film_expect(f, mx * 2, my * 2, 2), mx * 16, my * 16, 16);
        return;
    }
    b->intra = FILM_BIT(c, &m->intra[f->left_intra + f->intra[mx]], b->intra);
    if (b->intra) {
        b->split = 0;
        for (int k = 0; k < 2; k++) { int hi = FILM_BIT(c, &m->way[k][0], b->way[k] >> 1); b->way[k] = hi << 1 | FILM_BIT(c, &m->way[k][1 + hi], b->way[k] & 1); }
    } else {
        b->split = FILM_BIT(c, &m->split[f->left_split + f->split[mx]], b->split);
        for (int k = 0; k < (b->split ? 4 : 1); k++) {
            int x = mx * 2 + (k & 1), y = my * 2 + (k >> 1); FilmMove e = film_expect(f, x, y, b->split ? 1 : 2);
            b->move[k].x = e.x + film_move(c, m->moved[0], b->move[k].x - e.x);
            b->move[k].y = e.y + film_move(c, m->moved[1], b->move[k].y - e.y);
            if (b->split) f->move[y][x] = b->move[k];
        }
    }
    uint8_t here[4];
    for (int k = 0; k < 6; k++) {
        int p = k < 4 ? 0 : k - 3, near = p ? f->left_coded[p][0] + f->coded[p][mx]
            : ((k & 1) ? here[k - 1] : f->left_coded[0][k >> 1]) + (k > 1 ? here[k - 2] : f->coded[0][mx * 2 + (k & 1)]);
        int some = FILM_BIT(c, &m->coded[p][near], b->count[k] != 0);
        if (k < 4) here[k] = some;
        b->count[k] = some ? film_block(c, m, p != 0, b->q[k]) : 0;
    }
}
// Its pixels
static void film_draw(uint8_t* to, uint8_t* from, int mx, int my, const FilmMacro* b) {
    if (!b->intra) film_moved(to, from, mx, my, b->move, b->split);
    for (int k = 0; k < 6; k++) {
        int p = k < 4 ? 0 : k - 3, stride = p ? FILM_W / 2 : FILM_W, x = p ? mx * 8 : mx * 16 + (k & 1) * 8, y = p ? my * 8 : my * 16 + (k >> 1) * 8;
        uint8_t* at = film_plane(to, p) + y * stride + x;
        if (b->intra) film_guess(at, stride, x > 0, y > 0, b->way[p != 0]);
        if (b->count[k]) film_add(b->q[k], b->count[k], p != 0, at, stride);
    }
}

// --- sound --------------------------------------------------------------------------------------------------------------
static const uint16_t film_band[FILM_BANDS + 1] = {0,4,8,12,16,20,24,30,36,44,52,64,78,96,118,144,176,214,260,316,384,470};      // of 512; nothing above
typedef struct { FilmBit band[FILM_BANDS][25], size[4][12][16], silent[FILM_BANDS][2]; } FilmToneModel;
typedef struct { int16_t level[FILM_TONE + 2]; int8_t step[FILM_BANDS]; uint8_t silent[FILM_BANDS]; } FilmTone;     // step: 2^(step/4) apart
static void film_tone(FILM_CODER* c, FilmToneModel* m, FilmTone* now, const FilmTone* old) {
    int above = 0;
    for (int b = 0; b < FILM_BANDS; b++) {      // how loud it is against the band below and the moment before
        int guess = b ? (old->step[b] * 3 + (above + old->step[b]) + 2) >> 2 : old->step[0], d = now->step[b] - guess;
        int n = film_number(c, m->band[b], 10, d > 0 ? 2 * d - 1 : -2 * d);
        now->step[b] = guess + (n & 1 ? (n + 1) >> 1 : -(n >> 1));
        above = now->step[b] - old->step[b];
        now->silent[b] = FILM_BIT(c, &m->silent[b][old->silent[b]], now->silent[b]);
        for (int k = film_band[b]; k < film_band[b + 1]; k++) {
            if (now->silent[b]) { now->level[k] = 0; continue; }
            int near = 2 * abs(k ? now->level[k - 1] : 0) + abs(k > 1 ? now->level[k - 2] : 0) + (k ? abs(old->level[k - 1]) : 0) + 2 * abs(old->level[k]) + abs(old->level[k + 1]);
            int size = abs(now->level[k]), n2 = 0; FilmBit* s = m->size[b < 5 ? 0 : b < 10 ? 1 : b < 15 ? 2 : 3][near > 11 ? near > 24 ? 11 : near > 16 ? 10 : 9 : near > 8 ? 8 : near];
            while (n2 < 15 && FILM_BIT(c, &s[n2], size > n2)) n2++;
            if (n2 == 15) { int j = 0, x = size - 14; while (FILM_RAW(c, (x >> (j + 1)) != 0)) j++; int o = 1; while (j--) o = o << 1 | FILM_RAW(c, x >> j & 1); n2 = 14 + o; }
            now->level[k] = n2 && FILM_RAW(c, now->level[k] < 0) ? -n2 : n2;
        }
    }
}
#define FILM_MUL(a, b) ((int32_t)(((int64_t)(a) * (b)) >> 32))        // the tables hold 31 bits: half the product
typedef struct { int32_t turn[FILM_TONE][2], round[128][2], window[FILM_TONE], step[128]; int32_t half[FILM_TONE]; uint32_t dice; } FilmHorn;       // tables; the half kept for the next piece
FILM_FAST static void film_waves(const FilmHorn* h, int32_t (*z)[2]) {          // 256 points, halved at each of the 8 steps
    for (int i = 0, j = 0; i < 256; i++) {
        if (i < j) { int32_t a = z[i][0], b = z[i][1]; z[i][0] = z[j][0]; z[i][1] = z[j][1]; z[j][0] = a; z[j][1] = b; }
        int k = 128; while (k && j & k) j ^= k, k >>= 1; j |= k;
    }
    for (int half = 1, step = 128; half < 256; half *= 2, step /= 2)
        for (int g = 0; g < half; g++) {
            int32_t c = h->round[g * step][0], s = h->round[g * step][1];
            for (int i = g; i < 256; i += 2 * half) {
                int32_t *a = z[i], *b = z[i + half], r = FILM_MUL(b[0], c) - FILM_MUL(b[1], s), m = FILM_MUL(b[0], s) + FILM_MUL(b[1], c), x, y;
                x = a[0] >> 1; y = a[1] >> 1; b[0] = x - r; b[1] = y - m; a[0] = x + r; a[1] = y + m;
            }
        }
}
FILM_FAST static void film_hear(FilmHorn* h, const FilmTone* t, int16_t* out) {
    int32_t x[FILM_TONE], z[FILM_TONE / 2][2];         // the DS has its stack in fast memory
    memset(x, 0, sizeof x);
    for (int b = 0; b < FILM_BANDS; b++) {
        int32_t step = h->step[t->step[b] & 127];
        for (int k = film_band[b]; k < film_band[b + 1]; k++) {
            if (t->level[k]) x[k] = t->level[k] * step;
            else { h->dice = h->dice * 1664525u + 1013904223u; int32_t r = (int32_t)h->dice >> 24; x[k] = t->silent[b] ? (int32_t)((int64_t)step * r >> 6) : (int32_t)((int64_t)step * r >> 9); }      // a little noise instead of nothing
        }
    }
    for (int n = 0; n < FILM_TONE / 2; n++) {
        int32_t a = x[2 * n], b = x[FILM_TONE - 1 - 2 * n], c = h->turn[n][0], s = h->turn[n][1];
        z[n][0] = FILM_MUL(a, c) - FILM_MUL(b, s); z[n][1] = FILM_MUL(a, s) + FILM_MUL(b, c);
    }
    film_waves(h, z);
    for (int k = 0; k < FILM_TONE / 2; k++) {
        int32_t a = z[k][0], b = z[k][1], c = h->turn[k][0], s = h->turn[k][1];
        x[2 * k] = FILM_MUL(a, c) - FILM_MUL(b, s); x[FILM_TONE - 1 - 2 * k] = -(FILM_MUL(a, s) + FILM_MUL(b, c));
    }
    enum { H = FILM_TONE / 2 };
    for (int n = 0; n < FILM_TONE; n++) {
        int32_t v = n < H ? x[H + n] : -x[3 * H - 1 - n], w = (FILM_MUL(v, h->window[n]) + h->half[n] + 1) >> 1;
        out[n] = w > 32767 ? 32767 : w < -32768 ? -32768 : w;
    }
    for (int n = 0; n < FILM_TONE; n++) { int32_t v = n < H ? -x[H - 1 - n] : -x[n - H]; h->half[n] = FILM_MUL(v, h->window[FILM_TONE - 1 - n]); }
}
#endif
