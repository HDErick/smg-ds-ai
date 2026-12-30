// Shares the texture memory of a level out among its pictures: each gets the size and the number of colours (4 or 16) that
// bring it closest to the original, weighed by how much of it there is to see, until the memory is used up.
// usage: pictures <in> <out>
// in:  s32 pictures, bytes; then per picture s32 width, height, most width, most height, least texels, least bits; f32 weight; RGBA rows
//      (alpha below 128 is a hole)
// out: per picture s32 width, height, bits per texel, bytes; f32 error; u16 palette[16] (entry 0 is the hole, if there is one); texels
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { float c[3]; int hole; } Texel;
typedef struct { int w, h, bits, bytes; float error; uint16_t palette[16]; uint8_t* index; } Choice;
typedef struct { int w, h, most_w, most_h, least, least_bits; float weight; Texel* px; Choice* choice; int choice_n, now; } Picture;

#define FEW 2.5                // four colours look worse than the distance says: flat patches where there was a gentle change
static const float WEIGH[3] = {3 / 9.f, 4 / 9.f, 2 / 9.f};
static void die(const char* why) { fprintf(stderr, "pictures: %s\n", why); exit(1); }
static void* need(void* p) { if (!p) die("no memory"); return p; }
static void get(void* to, size_t n, FILE* f) { if (fread(to, 1, n, f) != n) die("short input"); }

static float apart(const float* a, const float* b) {
    float d = 0;
    for (int k = 0; k < 3; k++) d += WEIGH[k] * (a[k] - b[k]) * (a[k] - b[k]);
    return d;
}

static Texel* shrink(const Picture* p, int w, int h) {
    Texel* out = need(malloc(w * h * sizeof *out));
    int sx = p->w / w, sy = p->h / h;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        Texel t = {{0, 0, 0}, 0}; int solid = 0;
        for (int j = 0; j < sy; j++) for (int i = 0; i < sx; i++) {
            const Texel* s = &p->px[(y * sy + j) * p->w + x * sx + i];
            if (!s->hole) { solid++; for (int k = 0; k < 3; k++) t.c[k] += s->c[k]; }
        }
        if (solid) for (int k = 0; k < 3; k++) t.c[k] /= solid;
        t.hole = solid * 2 < sx * sy;
        out[y * w + x] = t;
    }
    return out;
}

// colours: the most different ones first, then each moved to the middle of the texels it stands for
static int palette_of(const Texel* px, int n, int most, float (*c)[3], uint8_t* index) {
    float* far = need(malloc(n * sizeof *far));
    int count = 0;
    double mean[3] = {0, 0, 0}; int solid = 0;
    for (int i = 0; i < n; i++) if (!px[i].hole) { solid++; for (int k = 0; k < 3; k++) mean[k] += px[i].c[k]; }
    if (!solid) { free(far); return 0; }
    for (int k = 0; k < 3; k++) c[0][k] = mean[k] / solid;
    count = 1;
    for (int i = 0; i < n; i++) { far[i] = px[i].hole ? -1 : apart(px[i].c, c[0]); index[i] = 0; }
    for (int round = 0; round < 40; round++) {
        if (count < most) {                              // split where the error is greatest: the worst texel of the worst colour
            double sum[16] = {0}; int worst = 0, at = -1;
            for (int i = 0; i < n; i++) if (far[i] > 0) sum[index[i]] += far[i];
            for (int k = 1; k < count; k++) if (sum[k] > sum[worst]) worst = k;
            float top = 0.02f;                           // of 31 steps, squared: nearer than the hardware's colours
            for (int i = 0; i < n; i++) if (index[i] == worst && far[i] > top) { top = far[i]; at = i; }
            if (at >= 0) { memcpy(c[count], px[at].c, sizeof c[0]); count++; }
        }
        double sum[16][4] = {{0}};
        for (int i = 0; i < n; i++) {
            if (px[i].hole) continue;
            float best = 1e30f;
            for (int k = 0; k < count; k++) { float d = apart(px[i].c, c[k]); if (d < best) { best = d; index[i] = k; } }
            far[i] = best;
            for (int k = 0; k < 3; k++) sum[index[i]][k] += px[i].c[k];
            sum[index[i]][3]++;
        }
        for (int k = 0; k < count; k++) if (sum[k][3] > 0) for (int j = 0; j < 3; j++) c[k][j] = sum[k][j] / sum[k][3];
    }
    for (int k = 0; k < count; k++) for (int j = 0; j < 3; j++) c[k][j] = floorf(fminf(fmaxf(c[k][j], 0), 31) + 0.5f);
    for (int i = 0; i < n; i++) {
        if (px[i].hole) continue;
        float best = 1e30f;
        for (int k = 0; k < count; k++) { float d = apart(px[i].c, c[k]); if (d < best) { best = d; index[i] = k; } }
    }
    free(far);
    return count;
}

static void consider(Picture* p, int w, int h, int bits) {
    Texel* px = shrink(p, w, h);
    int n = w * h, hole = 0;
    for (int i = 0; i < p->w * p->h; i++) hole |= p->px[i].hole;
    Choice q = {w, h, bits, n * bits / 8, 0, {0}, need(malloc(n))};
    float c[16][3];
    int count = palette_of(px, n, (1 << bits) - hole, c, q.index);
    for (int k = 0; k < count; k++) q.palette[k + hole] = (int)c[k][0] | (int)c[k][1] << 5 | (int)c[k][2] << 10;
    double error = 0;
    int sx = p->w / w, sy = p->h / h;
    for (int y = 0; y < p->h; y++) for (int x = 0; x < p->w; x++) {
        const Texel* s = &p->px[y * p->w + x]; int i = y / sy * w + x / sx;
        if (s->hole != px[i].hole) error += 60;
        else if (!s->hole) error += apart(s->c, c[q.index[i]]);
    }
    q.error = error / (p->w * p->h) * (bits == 2 ? FEW : 1);
    for (int i = 0; i < n; i++) q.index[i] = px[i].hole ? 0 : q.index[i] + hole;
    free(px);
    p->choice = need(realloc(p->choice, (p->choice_n + 1) * sizeof q));
    p->choice[p->choice_n++] = q;
}

// With a price per byte each picture takes what is cheapest for it
static long buy(Picture* p, int n, double price) {
    long bytes = 0;
    for (int i = 0; i < n; i++) {
        double best = 1e300;
        for (int k = 0; k < p[i].choice_n; k++) {
            const Choice* c = &p[i].choice[k]; double cost = c->error * (double)p[i].weight + price * c->bytes;
            if (cost < best) { best = cost; p[i].now = k; }
        }
        bytes += p[i].choice[p[i].now].bytes;
    }
    return bytes;
}

int main(int argc, char** argv) {
    FILE* f = argc == 3 ? fopen(argv[1], "rb") : NULL;
    if (!f) die("usage: pictures <in> <out>");
    int32_t head[2]; get(head, sizeof head, f);
    int n = head[0]; Picture* p = need(calloc(n ? n : 1, sizeof *p));
    for (int i = 0; i < n; i++) {
        int32_t v[6]; get(v, sizeof v, f); get(&p[i].weight, 4, f);
        p[i].w = v[0]; p[i].h = v[1]; p[i].most_w = v[2]; p[i].most_h = v[3]; p[i].least = v[4]; p[i].least_bits = v[5];
        int m = v[0] * v[1]; uint8_t* raw = need(malloc(m * 4)); get(raw, m * 4, f);
        p[i].px = need(malloc(m * sizeof *p[i].px));
        for (int k = 0; k < m; k++) { for (int j = 0; j < 3; j++) p[i].px[k].c[j] = raw[k * 4 + j] * 31 / 255.f; p[i].px[k].hole = raw[k * 4 + 3] < 128; }
        free(raw);
        for (int w = 8; w <= p[i].w; w *= 2) for (int h = 8; h <= p[i].h; h *= 2) {
            float shape = (float)w * p[i].h / ((float)h * p[i].w);
            if (shape < 0.4f || shape > 2.1f || w > p[i].most_w || h > p[i].most_h || w * h < p[i].least) continue;
            if (p[i].least_bits <= 2) consider(&p[i], w, h, 2);
            consider(&p[i], w, h, 4);
        }
        if (!p[i].choice_n) die("a picture without a size that fits");
    }
    fclose(f);
    double low = 0, high = 1e12;
    if (buy(p, n, 0) > head[1]) {
        if (buy(p, n, high) > head[1]) die("does not fit even at its smallest");
        low = 1e-9;
        for (int k = 0; k < 200; k++) { double mid = sqrt(low * high); if (buy(p, n, mid) > head[1]) low = mid; else high = mid; }
        buy(p, n, high);
    } else buy(p, n, 1e-9);                              // room enough: nothing larger than it helps
    f = fopen(argv[2], "wb"); if (!f) die("cannot write");
    for (int i = 0; i < n; i++) {
        const Choice* c = &p[i].choice[p[i].now]; int32_t v[4] = {c->w, c->h, c->bits, c->bytes};
        uint8_t* out = need(calloc(c->bytes, 1));
        for (int k = 0; k < c->w * c->h; k++) out[k * c->bits / 8] |= c->index[k] << (k % (8 / c->bits) * c->bits);
        fwrite(v, 4, 4, f); fwrite(&c->error, 4, 1, f); fwrite(c->palette, 2, 16, f); fwrite(out, 1, c->bytes, f); free(out);
    }
    if (fclose(f)) die("cannot write");
    return 0;
}
