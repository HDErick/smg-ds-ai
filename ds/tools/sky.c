// Paints an original model seen from its middle, evaluating its materials as the console does: for the sky behind the title (menu.py).
// usage: sky <scene> <requests> <out>. scene: as menu.py writes it. requests: n, then n times 3x3 floats (rows: a direction becomes x, y in
// pixels and their divisor), width, height, samples per side. out: float r, g, b per pixel, 0..1
//        sky pack <width> <height> <pairs> <in> <out>. in: such a picture. out: the texels, the choice of colours for each 4x4 block, and the
// colours, in the format of the DS (4x4 compressed): blocks have two colours and two steps between them, and share them with others
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { int32_t w, h, wrap_s, wrap_t; uint8_t* px; } Tex;
typedef struct { int32_t color[4], cop[5], alpha[4], aop[5], coord, map, kcolor, kalpha, ras[4], tex[4]; } Stage;
typedef struct { int32_t gen_n, stage_n, cull, ztest, zwrite, blend, src, dst, acmp0, aref0, aop, acmp1, aref1; float reg[4][4], konst[4][4]; int32_t map[8]; Stage stage[8]; } Mat;
typedef struct { float p[3], c[4], t[4][3]; } Vert;                 // texture coordinates with their divisor
typedef struct { int32_t mat, first, count; } Shape;

static FILE* in; static Tex* tex; static Mat* mat; static Shape* shape; static Vert* vert;
static void get(void* to, size_t n) { if (fread(to, 1, n, in) != n) { fprintf(stderr, "sky: short file\n"); exit(1); } }
static int word(void) { int32_t v; get(&v, 4); return v; }
static float clamp(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

static int place(int v, int n, int how) {
    if (how == 0) return v < 0 ? 0 : v >= n ? n - 1 : v;
    if (how == 1) { v %= n; return v < 0 ? v + n : v; }
    v %= 2 * n; if (v < 0) v += 2 * n; return v >= n ? 2 * n - 1 - v : v;
}
static void sample(const Tex* t, float u, float v, float out[4]) {      // four texels blended, like the console
    float x = u * t->w - 0.5f, y = v * t->h - 0.5f; int xi = (int)floorf(x), yi = (int)floorf(y); float fx = x - xi, fy = y - yi;
    for (int k = 0; k < 4; k++) out[k] = 0;
    for (int j = 0; j < 2; j++) for (int i = 0; i < 2; i++) {
        const uint8_t* p = t->px + 4 * (place(yi + j, t->h, t->wrap_t) * t->w + place(xi + i, t->w, t->wrap_s));
        float f = (i ? fx : 1 - fx) * (j ? fy : 1 - fy) / 255; for (int k = 0; k < 4; k++) out[k] += f * p[k];
    }
}
static float konst(const Mat* m, int sel, int k) {
    if (sel < 8) return 1 - sel / 8.0f;
    if (sel >= 12 && sel < 16) return m->konst[sel - 12][k];
    if (sel >= 16 && sel < 32) return m->konst[sel & 3][(sel - 16) >> 2];
    return 1;
}
static float join(float a, float b, float c, float d, const int* op) {
    static const float bias[4] = {0, 0.5f, -0.5f, 0}, scale[4] = {1, 2, 4, 0.5f};
    a = clamp(a); b = clamp(b); c = clamp(c); float v = (1 - c) * a + c * b;
    v = ((op[0] == 1 ? d - v : d + v) + bias[op[1] & 3]) * scale[op[2] & 3];
    return op[3] ? clamp(v) : v < -4 ? -4 : v > 4 ? 4 : v;
}
static int passes(int how, float v, int ref) {
    int a = (int)(v * 255 + 0.5f);
    switch (how) { case 0: return 0; case 1: return a < ref; case 2: return a == ref; case 3: return a <= ref; case 4: return a > ref; case 5: return a != ref; case 6: return a >= ref; }
    return 1;
}
static int shade(const Mat* m, const float paint[4], float uv[4][3], float out[4]) {
    float reg[4][4]; memcpy(reg, m->reg, sizeof reg); for (int k = 0; k < 4; k++) { reg[0][k] = 0; }
    for (int s = 0; s < m->stage_n; s++) {
        const Stage* g = &m->stage[s]; float t[4] = {1, 1, 1, 1}, tx[4], ra[4], now[4];
        if (g->map < 8 && m->map[g->map] >= 0) {
            const float* c = uv[g->coord < 4 ? g->coord : 0]; float q = fabsf(c[2]) > 1e-9f ? c[2] : 1;
            sample(&tex[m->map[g->map]], c[0] / q, c[1] / q, t);
        }
        for (int k = 0; k < 4; k++) { tx[k] = t[g->tex[k]]; ra[k] = paint[g->ras[k]]; }
        for (int k = 0; k < 3; k++) {
            float src[16] = {reg[0][k], reg[0][3], reg[1][k], reg[1][3], reg[2][k], reg[2][3], reg[3][k], reg[3][3], tx[k], tx[3], ra[k], ra[3], 1, 0.5f, konst(m, g->kcolor, k), 0};
            now[k] = join(src[g->color[0]], src[g->color[1]], src[g->color[2]], src[g->color[3]], g->cop);
        }
        float as[8] = {reg[0][3], reg[1][3], reg[2][3], reg[3][3], tx[3], ra[3], konst(m, g->kalpha, 3), 0};
        now[3] = join(as[g->alpha[0]], as[g->alpha[1]], as[g->alpha[2]], as[g->alpha[3]], g->aop);
        for (int k = 0; k < 3; k++) reg[g->cop[4]][k] = now[k];
        reg[g->aop[4]][3] = now[3];
    }
    for (int k = 0; k < 4; k++) out[k] = clamp(reg[0][k]);
    int a = passes(m->acmp0, out[3], m->aref0), b = passes(m->acmp1, out[3], m->aref1);
    return m->aop == 0 ? a && b : m->aop == 1 ? a || b : m->aop == 2 ? a != b : a == b;
}
static float factor(int f, const float s[4], const float d[4], int k, int source) {
    switch (f) { case 0: return 0; case 1: return 1; case 2: return source ? d[k] : s[k]; case 3: return 1 - (source ? d[k] : s[k]); case 4: return s[3]; case 5: return 1 - s[3]; case 6: return d[3]; }
    return 1 - d[3];
}

static int W, H; static float *pic, *depth;
#define N 21
typedef struct { float v[N]; } Corner;                               // x, y, w; then what is spread over the triangle
static void triangle(const Mat* m, const Corner* a, const Corner* b, const Corner* c) {
    const Corner* v[3] = {a, b, c}; float x[3], y[3], iw[3];
    for (int i = 0; i < 3; i++) { iw[i] = 1 / v[i]->v[2]; x[i] = v[i]->v[0] * iw[i]; y[i] = v[i]->v[1] * iw[i]; }
    float area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
    if (fabsf(area) < 1e-9f || (m->cull == 2 && area < 0) || (m->cull == 1 && area > 0) || m->cull == 3) return;
    float lx = fminf(x[0], fminf(x[1], x[2])), hx = fmaxf(x[0], fmaxf(x[1], x[2])), ly = fminf(y[0], fminf(y[1], y[2])), hy = fmaxf(y[0], fmaxf(y[1], y[2]));
    if (hx < 0 || hy < 0 || lx > W || ly > H) return;
    int x0 = lx < 0 ? 0 : (int)lx, x1 = hx >= W ? W - 1 : (int)hx, y0 = ly < 0 ? 0 : (int)ly, y1 = hy >= H ? H - 1 : (int)hy;
    for (int py = y0; py <= y1; py++) for (int px = x0; px <= x1; px++) {
        float qx = px + 0.5f, qy = py + 0.5f, l1 = ((qx - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (qy - y[0])) / area, l2 = ((x[1] - x[0]) * (qy - y[0]) - (qx - x[0]) * (y[1] - y[0])) / area, l0 = 1 - l1 - l2;
        if (l0 < 0 || l1 < 0 || l2 < 0) continue;
        float g[3] = {l0 * iw[0], l1 * iw[1], l2 * iw[2]}, w = 1 / (g[0] + g[1] + g[2]); int at = py * W + px;
        if (m->ztest && w > depth[at]) continue;
        float s[N]; for (int k = 3; k < 19; k++) s[k] = w * (g[0] * v[0]->v[k] + g[1] * v[1]->v[k] + g[2] * v[2]->v[k]);
        float uv[4][3], out[4]; memcpy(uv, s + 7, sizeof uv);
        if (!shade(m, s + 3, uv, out)) continue;
        if (m->zwrite) depth[at] = w;
        float* d = pic + at * 4; float old[4] = {d[0], d[1], d[2], d[3]};
        for (int k = 0; k < 3; k++) d[k] = m->blend == 1 ? clamp(out[k] * factor(m->src, out, old, k, 1) + old[k] * factor(m->dst, out, old, k, 0)) : m->blend == 3 ? clamp(old[k] - out[k]) : out[k];
        d[3] = out[3];
    }
}


static int paint(char** argv) {
    if (!(in = fopen(argv[1], "rb"))) return 1;
    int tex_n = word(), mat_n = word(), shape_n = word(), vert_n = word();
    tex = calloc(tex_n, sizeof *tex); mat = calloc(mat_n, sizeof *mat); shape = calloc(shape_n, sizeof *shape); vert = calloc(vert_n, sizeof *vert);
    for (int i = 0; i < tex_n; i++) { get(&tex[i], 16); tex[i].px = malloc(tex[i].w * tex[i].h * 4); get(tex[i].px, tex[i].w * tex[i].h * 4); }
    get(mat, mat_n * sizeof *mat); get(shape, shape_n * sizeof *shape); get(vert, vert_n * sizeof *vert); fclose(in);
    in = fopen(argv[2], "rb"); FILE* out = fopen(argv[3], "wb"); if (!in || !out) return 1;
    for (int n = word(); n--;) {
        float turn[3][3]; int w, h, fine; get(turn, sizeof turn); w = word(); h = word(); fine = word();
        W = w * fine; H = h * fine; pic = calloc(W * H * 4, sizeof *pic); depth = malloc(W * H * sizeof *depth); for (int i = 0; i < W * H; i++) depth[i] = 1e30f;
        for (int s = 0; s < shape_n; s++) for (int t = 0; t < shape[s].count; t += 3) {
            Corner c[3], cut[5]; int k = 0;
            for (int i = 0; i < 3; i++) {
                const Vert* p = &vert[shape[s].first + t + i];
                for (int r = 0; r < 3; r++) c[i].v[r] = (turn[r][0] * p->p[0] + turn[r][1] * p->p[1] + turn[r][2] * p->p[2]) * (r < 2 ? fine : 1);
                memcpy(c[i].v + 3, p->c, 16); memcpy(c[i].v + 7, p->t, 48);
            }
            const float near = 1000;
            for (int i = 0; i < 3; i++) {
                const Corner *a = &c[i], *b = &c[(i + 1) % 3]; int ia = a->v[2] > near, ib = b->v[2] > near;
                if (ia) cut[k++] = *a;
                if (ia != ib) { float u = (near - a->v[2]) / (b->v[2] - a->v[2]); for (int j = 0; j < 19; j++) cut[k].v[j] = a->v[j] + u * (b->v[j] - a->v[j]); k++; }
            }
            for (int i = 2; i < k; i++) triangle(&mat[shape[s].mat], &cut[0], &cut[i - 1], &cut[i]);
        }
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            float sum[3] = {0}; for (int j = 0; j < fine; j++) for (int i = 0; i < fine; i++) for (int k = 0; k < 3; k++) sum[k] += pic[((y * fine + j) * W + x * fine + i) * 4 + k];
            for (int k = 0; k < 3; k++) sum[k] /= fine * fine;
            fwrite(sum, 4, 3, out);
        }
        free(pic); free(depth);
    }
    return fclose(out) != 0;
}

// --- 4x4 blocks -----------------------------------------------------------------------------------------------------------------
typedef struct { float px[16][3]; uint32_t pair; float cost; } Block;                  // colours 0..31; pair: two colours of 15 bits, the smaller first
static const float step_of[4] = {0, 1, 3 / 8.0f, 5 / 8.0f};
static void colour(uint32_t c, float* o) { for (int k = 0; k < 3; k++) o[k] = c >> 5 * k & 31; }
// How far the pixels are from the line between two colours, and how coarse the steps on it are
static float cost(const Block* b, uint32_t pair, float limit) {
    float a[3], e[3], len = 0, sum = 0; colour(pair & 0x7FFF, a); colour(pair >> 16, e);
    for (int k = 0; k < 3; k++) { e[k] -= a[k]; len += e[k] * e[k]; }
    for (int i = 0; i < 16 && sum < limit; i++) {
        float t = 0; if (len > 0) { for (int k = 0; k < 3; k++) t += (b->px[i][k] - a[k]) * e[k]; t = clamp(t / len); }
        for (int k = 0; k < 3; k++) { float d = b->px[i][k] - a[k] - t * e[k]; sum += d * d; }
    }
    return sum + len * 16 * 0.012f;
}
static uint32_t in_order(uint32_t a, uint32_t b) { return a < b ? a | b << 16 : b | a << 16; }
static void fit(Block* b) {
    float mean[3] = {0}, m[6] = {0}, axis[3] = {1, 1, 1}, lo = 1e9f, hi = -1e9f;
    for (int i = 0; i < 16; i++) for (int k = 0; k < 3; k++) mean[k] += b->px[i][k] / 16;
    for (int i = 0; i < 16; i++) { float d[3]; for (int k = 0; k < 3; k++) d[k] = b->px[i][k] - mean[k];
        m[0] += d[0] * d[0]; m[1] += d[0] * d[1]; m[2] += d[0] * d[2]; m[3] += d[1] * d[1]; m[4] += d[1] * d[2]; m[5] += d[2] * d[2]; }
    for (int n = 0; n < 12; n++) {
        float v[3] = {m[0] * axis[0] + m[1] * axis[1] + m[2] * axis[2], m[1] * axis[0] + m[3] * axis[1] + m[4] * axis[2], m[2] * axis[0] + m[4] * axis[1] + m[5] * axis[2]};
        float l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); if (l < 1e-6f) break; for (int k = 0; k < 3; k++) axis[k] = v[k] / l;
    }
    { float l = sqrtf(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]); for (int k = 0; k < 3; k++) axis[k] /= l; }
    for (int i = 0; i < 16; i++) { float t = 0; for (int k = 0; k < 3; k++) t += (b->px[i][k] - mean[k]) * axis[k]; if (t < lo) lo = t; if (t > hi) hi = t; }
    b->cost = 1e30f;
    for (int n = 0; n < 64; n++) {
        uint32_t c[2] = {0, 0};
        for (int e = 0; e < 2; e++) for (int k = 0; k < 3; k++) {
            float v = mean[k] + (e ? hi : lo) * axis[k]; int q = (int)floorf(v) + (n >> (e * 3 + k) & 1); c[e] |= (uint32_t)(q < 0 ? 0 : q > 31 ? 31 : q) << 5 * k;
        }
        uint32_t p = in_order(c[0], c[1]); float s = cost(b, p, b->cost); if (s < b->cost) { b->cost = s; b->pair = p; }
    }
}
typedef struct { uint32_t pair, uses; float rank; } Pair;
static int by_pair(const void* a, const void* b) { uint32_t x = *(const uint32_t*)a, y = *(const uint32_t*)b; return x < y ? -1 : x > y; }
static int by_uses(const void* a, const void* b) { float x = ((const Pair*)a)->rank, y = ((const Pair*)b)->rank; return x > y ? -1 : x < y; }
static int pack(char** argv) {
    int w = atoi(argv[2]), h = atoi(argv[3]), most = atoi(argv[4]), n = w * h / 16; float* px = malloc(w * h * 12); Block* b = calloc(n, sizeof *b);
    FILE* f = fopen(argv[5], "rb"); if (!f || fread(px, 12, w * h, f) != (size_t)(w * h)) return 1; fclose(f);
    for (int i = 0; i < n; i++) { for (int j = 0; j < 16; j++) for (int k = 0; k < 3; k++) b[i].px[j][k] = 31 * clamp(px[((i / (w / 4) * 4 + j / 4) * w + i % (w / 4) * 4 + j % 4) * 3 + k]); fit(&b[i]); }
    uint32_t* all = malloc(n * 4); for (int i = 0; i < n; i++) all[i] = b[i].pair; qsort(all, n, 4, by_pair);
    Pair* pair = calloc(n, sizeof *pair); int pairs = 0;
    for (int i = 0; i < n; i++) { if (!i || all[i] != all[i - 1]) pair[pairs++].pair = all[i]; pair[pairs - 1].uses++; }
    int before = pairs;
    if (pairs > most) {            // the rarest go, but rather those of dull blocks: these take the best of the others
        for (int i = 0; i < pairs; i++) { float a[3], e[3]; colour(pair[i].pair & 0x7FFF, a); colour(pair[i].pair >> 16, e); pair[i].rank = pair[i].uses + 0.02f * (fabsf(a[0] - e[0]) + fabsf(a[1] - e[1]) + fabsf(a[2] - e[2])); }
        qsort(pair, pairs, sizeof *pair, by_uses); pairs = most;
    }
    for (int i = 0; i < pairs; i++) all[i] = pair[i].pair;
    qsort(all, pairs, 4, by_pair);
    double lost = 0;
    for (int i = 0; i < n; i++) if (!bsearch(&b[i].pair, all, pairs, 4, by_pair)) {
        b[i].cost = 1e30f; for (int k = 0; k < pairs; k++) { float s = cost(&b[i], all[k], b[i].cost); if (s < b[i].cost) { b[i].cost = s; b[i].pair = all[k]; } }
    }
    static const uint8_t order[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    uint32_t* texel = malloc(n * 4); uint16_t* which = malloc(n * 2);
    for (int i = 0; i < n; i++) {
        int at = (uint32_t*)bsearch(&b[i].pair, all, pairs, 4, by_pair) - all; which[i] = 3 << 14 | at; texel[i] = 0; lost += b[i].cost;
        float a[3], e[3], len = 0; colour(b[i].pair & 0x7FFF, a); colour(b[i].pair >> 16, e); for (int k = 0; k < 3; k++) { e[k] -= a[k]; len += e[k] * e[k]; }
        for (int j = 0; j < 16; j++) {
            float t = 0; if (len > 0) { for (int k = 0; k < 3; k++) t += (b[i].px[j][k] - a[k]) * e[k]; t = clamp(t / len); }
            int low = t < step_of[2] ? 0 : t < step_of[3] ? 2 : 3, high = low == 0 ? 2 : low == 2 ? 3 : 1;
            float within = (t - step_of[low]) / (step_of[high] - step_of[low]);
            texel[i] |= (uint32_t)(within > (order[j] + 0.5f) / 16 ? high : low) << 2 * j;
        }
    }
    printf("sky: %d blocks, %d pairs of colours, %d kept, error %.2f\n", n, before, pairs, sqrt(lost / n / 48));
    f = fopen(argv[6], "wb"); if (!f) return 1;
    fwrite(texel, 4, n, f); fwrite(which, 2, n, f); fwrite(all, 4, pairs, f); return fclose(f) != 0;
}
int main(int argc, char** argv) { return argc == 7 && !strcmp(argv[1], "pack") ? pack(argv) : argc == 4 ? paint(argv) : 1; }
