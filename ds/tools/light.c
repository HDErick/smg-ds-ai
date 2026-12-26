// Fits light to a level: the colours at the corners of its triangles that come closest to the painted light on the
// finer models it was made from. Used by light.py.
// in:  int32 sources, classes, faces, wanted distance; sources: float p[3][3], light[3][3]; int32 texture
//      faces: float p[3][3]; int32 class[3], texture
// out: classes * float {r, g, b, weight}, faces * float how far the model lies above the middle of each side [3],
//      faces * float {brightness missing around the middle of the side, weight} [3]
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { float x, y, z; } V;
typedef struct { V p[3], c[3]; int32_t texture; } Source;
typedef struct { V p[3]; int32_t class[3], texture; } Face;
typedef struct { float lo[3], hi[3]; int32_t first, count, right; } Node;      // count 0: a branch, left child follows
typedef struct { float cost, distance; V at, colour; } Hit;

static V sub(V a, V b) { return (V){a.x - b.x, a.y - b.y, a.z - b.z}; }
static V add(V a, V b) { return (V){a.x + b.x, a.y + b.y, a.z + b.z}; }
static V mul(V a, float k) { return (V){a.x * k, a.y * k, a.z * k}; }
static float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V cross(V a, V b) { return (V){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static V unit(V a) { float n = sqrtf(dot(a, a)); return n > 0 ? mul(a, 1 / n) : a; }
static V mix(const V p[3], const float w[3]) { return add(add(mul(p[0], w[0]), mul(p[1], w[1])), mul(p[2], w[2])); }

static Source* g_src; static V* g_normal; static int32_t* g_order; static Node* g_nodes; static int g_node_n, g_axis;
static float middle(int i) { const float* p = &g_src[i].p[0].x; return p[g_axis] + p[3 + g_axis] + p[6 + g_axis]; }
static int by_middle(const void* a, const void* b) {
    float x = middle(*(const int32_t*)a), y = middle(*(const int32_t*)b);
    return x < y ? -1 : x > y ? 1 : *(const int32_t*)a - *(const int32_t*)b;
}
static void build(int first, int count) {
    Node* n = &g_nodes[g_node_n++];
    for (int k = 0; k < 3; k++) { n->lo[k] = 1e30f; n->hi[k] = -1e30f; }
    for (int i = first; i < first + count; i++)
        for (int k = 0; k < 9; k++) {
            float v = (&g_src[g_order[i]].p[0].x)[k];
            if (v < n->lo[k % 3]) n->lo[k % 3] = v;
            if (v > n->hi[k % 3]) n->hi[k % 3] = v;
        }
    n->first = first; n->count = count; n->right = 0;
    if (count <= 4) return;
    float e[3] = {n->hi[0] - n->lo[0], n->hi[1] - n->lo[1], n->hi[2] - n->lo[2]};
    g_axis = e[0] > e[1] ? (e[0] > e[2] ? 0 : 2) : e[1] > e[2] ? 1 : 2;
    qsort(g_order + first, count, sizeof *g_order, by_middle);
    n->count = 0;
    build(first, count / 2);
    n->right = g_node_n;
    build(first + count / 2, count - count / 2);
}

// The point of a triangle nearest to p, as weights of its corners (Ericson, Real-Time Collision Detection 5.1.5)
static void nearest(const V t[3], V p, float w[3]) {
    V ab = sub(t[1], t[0]), ac = sub(t[2], t[0]), ap = sub(p, t[0]);
    float d1 = dot(ab, ap), d2 = dot(ac, ap);
    if (d1 <= 0 && d2 <= 0) { w[0] = 1; w[1] = w[2] = 0; return; }
    V bp = sub(p, t[1]); float d3 = dot(ab, bp), d4 = dot(ac, bp);
    if (d3 >= 0 && d4 <= d3) { w[1] = 1; w[0] = w[2] = 0; return; }
    float vc = d1 * d4 - d3 * d2;
    if (vc <= 0 && d1 >= 0 && d3 <= 0) { w[1] = d1 - d3 > 0 ? d1 / (d1 - d3) : 0; w[0] = 1 - w[1]; w[2] = 0; return; }
    V cp = sub(p, t[2]); float d5 = dot(ab, cp), d6 = dot(ac, cp);
    if (d6 >= 0 && d5 <= d6) { w[2] = 1; w[0] = w[1] = 0; return; }
    float vb = d5 * d2 - d1 * d6;
    if (vb <= 0 && d2 >= 0 && d6 <= 0) { w[2] = d2 - d6 > 0 ? d2 / (d2 - d6) : 0; w[0] = 1 - w[2]; w[1] = 0; return; }
    float va = d3 * d6 - d5 * d4;
    if (va <= 0 && d4 - d3 >= 0 && d5 - d6 >= 0) { float s = d4 - d3 + d5 - d6; w[2] = s > 0 ? (d4 - d3) / s : 0; w[1] = 1 - w[2]; w[0] = 0; return; }
    float s = va + vb + vc; w[1] = vb / s; w[2] = vc / s; w[0] = 1 - w[1] - w[2];
}

// The nearest place on the models. Another texture or another direction counts like some extra distance.
static void search(int at, V p, V n, int texture, float bend, float strange, Hit* best) {
    const Node* o = &g_nodes[at];
    float d = 0;
    for (int k = 0; k < 3; k++) { float v = (&p.x)[k], e = v < o->lo[k] ? o->lo[k] - v : v > o->hi[k] ? v - o->hi[k] : 0; d += e * e; }
    if (d >= best->cost) return;
    if (!o->count) {
        const Node *a = &g_nodes[at + 1], *b = &g_nodes[o->right];
        float da = 0, db = 0;
        for (int k = 0; k < 3; k++) { float v = (&p.x)[k], x = (a->lo[k] + a->hi[k]) / 2 - v, y = (b->lo[k] + b->hi[k]) / 2 - v; da += x * x; db += y * y; }
        int first = da <= db ? at + 1 : o->right, second = da <= db ? o->right : at + 1;
        search(first, p, n, texture, bend, strange, best); search(second, p, n, texture, bend, strange, best);
        return;
    }
    for (int i = o->first; i < o->first + o->count; i++) {
        const Source* s = &g_src[g_order[i]];
        float turn = 1 - dot(g_normal[g_order[i]], n), w[3];
        nearest(s->p, p, w);
        V q = mix(s->p, w), e = sub(q, p);
        float real = dot(e, e), cost = real + turn * turn * bend * bend + (s->texture == texture ? 0 : strange * strange);
        if (cost < best->cost) *best = (Hit){cost, real, q, mix(s->c, w)};
    }
}

static void* get(FILE* f, size_t n, size_t size) {
    void* p = malloc(n * size + 1);
    if (!p || fread(p, size, n, f) != n) { fprintf(stderr, "light: short input\n"); exit(1); }
    return p;
}

int main(int argc, char** argv) {
    FILE* f = argc == 3 ? fopen(argv[1], "rb") : NULL;
    if (!f) { fprintf(stderr, "usage: light <in> <out>\n"); return 1; }
    int32_t* head = get(f, 4, 4); int sources = head[0], classes = head[1], faces = head[2]; float reach = head[3];
    g_src = get(f, sources, sizeof *g_src);
    Face* face = get(f, faces, sizeof *face);
    fclose(f);
    g_normal = malloc((sources + 1) * sizeof *g_normal); g_order = malloc((sources + 1) * 4); g_nodes = malloc((2 * sources + 2) * sizeof *g_nodes);
    for (int i = 0; i < sources; i++) { g_order[i] = i; g_normal[i] = unit(cross(sub(g_src[i].p[1], g_src[i].p[0]), sub(g_src[i].p[2], g_src[i].p[0]))); }
    if (sources) build(0, sources);

    float (*out)[4] = calloc(classes + 1, sizeof *out), (*bends)[3] = calloc(faces + 1, sizeof *bends);
    double (*sum)[4] = calloc(classes + 1, sizeof *sum);
    typedef struct { int32_t face; float w[3]; V c; float weight; } Sample;
    size_t n = 0, room = 1 << 16; Sample* sample = malloc(room * sizeof *sample);
    for (int i = 0; i < faces; i++) {
        const V* p = face[i].p; V c = cross(sub(p[1], p[0]), sub(p[2], p[0])), normal = unit(c);
        float area = sqrtf(dot(c, c)) / 2; int steps = (int)(sqrtf(area) / 35) + 2; if (steps > 9) steps = 9;
        for (int k = 0; k < 3; k++) {
            Hit h = {reach * reach, 0, {0, 0, 0}, {0, 0, 0}}; V m = mul(add(p[k], p[(k + 1) % 3]), 0.5f);
            if (sources) search(0, m, normal, face[i].texture, 60, 60, &h);
            bends[i][k] = h.cost < reach * reach ? dot(sub(h.at, m), normal) : 0;
        }
        int here = 0;
        for (int a = 0; a < steps; a++) for (int b = 0; b < steps - a; b++) for (int up = 0; up < 2; up++) {
            if (up && a + b >= steps - 1) continue;           // small triangles inside the face, both ways up
            float u = (a + (up ? 2 : 1) / 3.0f) / steps, v = (b + (up ? 2 : 1) / 3.0f) / steps;
            Sample s = {i, {1 - u - v, u, v}, {0, 0, 0}, 0};
            Hit h = {reach * reach, 0, {0, 0, 0}, {0, 0, 0}};
            if (sources) search(0, mix(p, s.w), normal, face[i].texture, 60, 60, &h);
            if (h.cost >= reach * reach) continue;
            s.c = h.colour; here++;
            if (n == room) sample = realloc(sample, (room *= 2) * sizeof *sample);
            sample[n++] = s;
        }
        for (int k = 1; k <= here; k++) sample[n - k].weight = (area + 1) / here;
    }
    // First the average around each corner, then steps towards the least squares, held back by that average
    for (size_t i = 0; i < n; i++) for (int k = 0; k < 3; k++) {
        double* s = sum[face[sample[i].face].class[k]]; double w = sample[i].weight * sample[i].w[k];
        s[0] += w * sample[i].c.x; s[1] += w * sample[i].c.y; s[2] += w * sample[i].c.z; s[3] += w;
    }
    V *start = calloc(classes + 1, sizeof *start), *now = calloc(classes + 1, sizeof *now); double (*step)[4] = malloc((classes + 1) * sizeof *step);
    for (int i = 0; i < classes; i++) if (sum[i][3] > 0) start[i] = now[i] = (V){sum[i][0] / sum[i][3], sum[i][1] / sum[i][3], sum[i][2] / sum[i][3]};
    for (int round = 0; round < 30; round++) {
        memset(step, 0, (classes + 1) * sizeof *step);
        for (size_t i = 0; i < n; i++) {
            const Sample* s = &sample[i]; const int32_t* c = face[s->face].class;
            V e = sub(s->c, add(add(mul(now[c[0]], s->w[0]), mul(now[c[1]], s->w[1])), mul(now[c[2]], s->w[2])));
            for (int k = 0; k < 3; k++) { double w = s->weight * s->w[k], *t = step[c[k]]; t[0] += w * e.x; t[1] += w * e.y; t[2] += w * e.z; t[3] += w; }
        }
        for (int i = 0; i < classes; i++) if (step[i][3] > 0)
            for (int k = 0; k < 3; k++) (&now[i].x)[k] += 0.9f * (step[i][k] / step[i][3] + 0.12f * ((&start[i].x)[k] - (&now[i].x)[k]));
    }
    for (int i = 0; i < classes; i++) { out[i][0] = now[i].x; out[i][1] = now[i].y; out[i][2] = now[i].z; out[i][3] = sum[i][3]; }
    float (*missing)[3][2] = calloc(faces + 1, sizeof *missing);
    for (size_t i = 0; i < n; i++) {
        const Sample* s = &sample[i]; const int32_t* c = face[s->face].class;
        V e = sub(s->c, add(add(mul(now[c[0]], s->w[0]), mul(now[c[1]], s->w[1])), mul(now[c[2]], s->w[2])));
        for (int k = 0; k < 3; k++) {
            float w = s->w[k] * s->w[(k + 1) % 3] * 4; w *= w * s->weight;
            missing[s->face][k][0] += w * (0.3f * e.x + 0.5f * e.y + 0.2f * e.z); missing[s->face][k][1] += w;
        }
    }
    f = fopen(argv[2], "wb");
    if (!f || fwrite(out, sizeof *out, classes, f) != (size_t)classes || fwrite(bends, sizeof *bends, faces, f) != (size_t)faces || fwrite(missing, sizeof *missing, faces, f) != (size_t)faces || fclose(f)) { fprintf(stderr, "light: cannot write\n"); return 1; }
    return 0;
}
