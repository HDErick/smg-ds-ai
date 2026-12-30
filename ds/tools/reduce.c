// Reduces the triangles of a level. A surface with a back made of triangles of its own counts as one, and gets its back again at the end. All its models come in together, so the budget goes where it shows most.
// Edges collapse onto one of their two points, cheapest first. The cost is the squared distance to the original surface
// (quadrics, Garland and Heckbert 1998), in position, texture and painted light at once: 8 dimensions. Rims only shorten
// along themselves, and no triangle turns over. Where a surface ends at a texture seam, its picture is continued to the new point. Pieces that hang together with nothing else can also go as a whole:
// that costs their size, squared, times their surface. Used by galaxy.py.
// Triangles can belong to objects. An object counts as much as its weight says, and a hole in it as much as all that it has lost already.
// in:  int32 triangles, wanted, objects, 1 if objects that touch do not hang together; float largest error, largest piece that may go, 0, 0; triangles: Corner[3], int32 material
//      texture coordinates and light are already scaled to units of length
//      int32 object of each triangle, or -1; float weight of each object
// out: int32 triangles; the triangles left, as above; int32 object of each
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { N = 8, A = N * (N + 1) / 2 };
typedef struct { float v[N]; } Corner;                      // x y z, u v, r g b
typedef struct { Corner c[3]; int32_t material; } Triangle;
typedef struct { double a[A], b[N], c, area; } Quadric;     // of squared distance times area, and the area
typedef struct { int point, material, n; double v[N]; Quadric q; } Wedge;       // a point as the triangles of one surface see it
typedef struct { int* v; int n, cap; } List;
typedef struct { double cost; int from, to; unsigned stamp; } Move;           // to < 0: all of piece "from" goes

static Wedge* g_wedge; static int g_wedge_n;
static List* g_around;                                      // triangles at a point
static int (*g_face)[3], g_point_n;                         // corners of a triangle as wedges; [0] < 0: gone
static double (*g_at)[3];
static unsigned* g_stamp;
static unsigned char* g_back;                               // 1: this triangle is seen from behind as well
static Move* g_heap; static int g_heap_n, g_heap_cap;

static void* need(void* p) { if (!p) { fprintf(stderr, "reduce: no memory\n"); exit(1); } return p; }
static void push(List* l, int v) {
    if (l->n == l->cap) l->v = need(realloc(l->v, sizeof(int) * (l->cap = l->cap ? 2 * l->cap : 8)));
    l->v[l->n++] = v;
}
static void drop(List* l, int v) { for (int i = 0; i < l->n; i++) if (l->v[i] == v) { l->v[i] = l->v[--l->n]; return; } }

static double dotn(const double* a, const double* b, int n) { double s = 0; for (int i = 0; i < n; i++) s += a[i] * b[i]; return s; }
static void sub3(const double* a, const double* b, double* r) { for (int k = 0; k < 3; k++) r[k] = a[k] - b[k]; }
static void cross(const double* a, const double* b, double* r) {
    r[0] = a[1] * b[2] - a[2] * b[1]; r[1] = a[2] * b[0] - a[0] * b[2]; r[2] = a[0] * b[1] - a[1] * b[0];
}

// The distance to the flat through p along the given directions (of length 1, at right angles)
static Quadric flat(const double* p, double e[][N], int n, double weight, double area) {
    Quadric q = {.area = area};
    double d[N];
    for (int k = 0; k < n; k++) d[k] = dotn(p, e[k], N);
    int at = 0;
    for (int i = 0; i < N; i++) {
        for (int j = i; j < N; j++) {
            double v = i == j;
            for (int k = 0; k < n; k++) v -= e[k][i] * e[k][j];
            q.a[at++] = v * weight;
        }
        double b = -p[i];
        for (int k = 0; k < n; k++) b += d[k] * e[k][i];
        q.b[i] = b * weight;
    }
    q.c = dotn(p, p, N);
    for (int k = 0; k < n; k++) q.c -= d[k] * d[k];
    q.c *= weight;
    return q;
}
static void add(Quadric* to, const Quadric* q) {
    for (int i = 0; i < A; i++) to->a[i] += q->a[i];
    for (int i = 0; i < N; i++) to->b[i] += q->b[i];
    to->c += q->c; to->area += q->area;
}
static double value(const Quadric* q, const double* p) {
    double s = q->c; int at = 0;
    for (int i = 0; i < N; i++) {
        double r = 2 * q->b[i] + q->a[at++] * p[i];
        for (int j = i + 1; j < N; j++) r += 2 * q->a[at++] * p[j];
        s += r * p[i];
    }
    return s;
}

static int corner_at(int face, int point) { for (int k = 0; k < 3; k++) if (g_wedge[g_face[face][k]].point == point) return k; return -1; }

// What moving point u onto v costs, or < 0 if it must not be. map: which wedge of v each wedge of u becomes; -1: a new one
enum { MOST = 64 };
typedef struct { int from, to; double v[N]; } Turn;
static void go_on(int wedge, int u, int v, double* out) {   // the picture's place at v, seen from the largest triangle with this wedge
    double most = -1; memcpy(out, g_wedge[wedge].v, sizeof(double) * N); memcpy(out, g_at[v], sizeof(double) * 3);
    for (int i = 0; i < g_around[u].n; i++) {
        int f = g_around[u].v[i], k = corner_at(f, u);
        if (g_face[f][k] != wedge) continue;
        const double *a = g_wedge[wedge].v, *b = g_wedge[g_face[f][(k + 1) % 3]].v, *c = g_wedge[g_face[f][(k + 2) % 3]].v;
        double x[3], y[3], d[3]; sub3(b, a, x); sub3(c, a, y); sub3(g_at[v], a, d);
        double xx = dotn(x, x, 3), xy = dotn(x, y, 3), yy = dotn(y, y, 3), det = xx * yy - xy * xy;
        if (det <= most || det <= 1e-6) continue;
        most = det;
        double dx = dotn(d, x, 3), dy = dotn(d, y, 3), s = (dx * yy - dy * xy) / det, t = (dy * xx - dx * xy) / det;
        for (int j = 3; j < 5; j++) out[j] = a[j] + s * (b[j] - a[j]) + t * (c[j] - a[j]);
    }
}
static double cost_of(int u, int v, Turn map[MOST], int* map_n, double* error) {
    int n = 0, shared = 0, ring[256], seen[256], ring_n = 0;
    List* l = &g_around[u];
    if (l->n > 84) return -1;
    for (int i = 0; i < l->n; i++) {
        int f = l->v[i], kv = corner_at(f, v), ku = corner_at(f, u);
        for (int k = 0; k < 3; k++) {
            if (k == ku) continue;
            int p = g_wedge[g_face[f][k]].point, r = 0;
            while (r < ring_n && ring[r] != p) r++;
            if (r == ring_n) { ring[ring_n] = p; seen[ring_n++] = 0; }
            seen[r]++;
        }
        if (kv < 0) continue;
        shared++;
        int a = g_face[f][ku], b = g_face[f][kv], m = 0;
        while (m < n && map[m].from != a) m++;
        if (m < n) continue;
        if (n == MOST) return -1;
        map[n].from = a; map[n++].to = b;
    }
    if (!shared) return -1;
    // both ends may only have the points opposite to the edge in common, or the surface would fold onto itself
    int common = 0, rim = 0;
    for (int r = 0; r < ring_n; r++) {
        if (seen[r] == 1) rim = 1;
        if (ring[r] == v) continue;
        List* o = &g_around[v];
        for (int i = 0; i < o->n; i++) if (corner_at(o->v[i], ring[r]) >= 0) { common++; break; }
    }
    if (common != shared || (rim && shared != 1)) return -1;
    for (int i = 0; i < l->n; i++) {
        int a = g_face[l->v[i]][corner_at(l->v[i], u)], m = 0;
        while (m < n && map[m].from != a) m++;
        if (m < n) continue;
        if (n == MOST) return -1;
        map[n].from = a; map[n].to = -1; go_on(a, u, v, map[n++].v);
    }
    double total = 0, area = 0, length = 0;
    for (int m = 0; m < n; m++) {
        const Wedge* w = &g_wedge[map[m].from];
        double c = value(&w->q, map[m].to < 0 ? map[m].v : g_wedge[map[m].to].v);
        total += c > 0 ? c : 0; area += w->q.area;
    }
    for (int k = 0; k < 3; k++) length += (g_at[u][k] - g_at[v][k]) * (g_at[u][k] - g_at[v][k]);
    for (int i = 0; i < l->n; i++) {
        int f = l->v[i], ku = corner_at(f, u);
        if (corner_at(f, v) >= 0) continue;
        const double *b = g_at[g_wedge[g_face[f][(ku + 1) % 3]].point], *c = g_at[g_wedge[g_face[f][(ku + 2) % 3]].point];
        double e[3], x[3], y[3], before[3], after[3];
        sub3(c, b, e); sub3(g_at[u], b, x); sub3(g_at[v], b, y);
        cross(e, x, before); cross(e, y, after);
        double lb = dotn(before, before, 3), la = dotn(after, after, 3), longest = dotn(e, e, 3), side = dotn(y, y, 3);
        if (side > longest) longest = side;
        if (dotn(before, after, 3) <= 0.3 * sqrt(lb * la)) return -1;
        if (la < 0.0009 * longest * longest && la < lb) return -1;                     // a needle
    }
    *map_n = n;
    *error = area > 0 ? sqrt(total / area) : 0;
    return total + 1e-5 * length * area;
}

static int* g_piece;                                        // of a point; the first of its points stands for a piece
static int piece_of(int p) { while (g_piece[p] != p) p = g_piece[p] = g_piece[g_piece[p]]; return p; }
typedef struct { double lo[3], hi[3], area; int left, of; } Piece;
typedef struct { double lo[3], hi[3], area, lost; } Object;

#define PIECE_COST(p) (((p)->hi[0] - (p)->lo[0]) * ((p)->hi[0] - (p)->lo[0]) + ((p)->hi[1] - (p)->lo[1]) * ((p)->hi[1] - (p)->lo[1]) + ((p)->hi[2] - (p)->lo[2]) * ((p)->hi[2] - (p)->lo[2]))
static double hole(const Piece* p, const Object* object, const float* weight) {     // what leaving a piece out costs for each of its triangles
    double wide = PIECE_COST(p), heavy = 1;
    if (p->of >= 0) {
        const Object* o = &object[p->of]; double all = PIECE_COST(o), part = (o->lost + p->area) / (o->area > 0 ? o->area : 1);
        if (all > wide) wide += (all - wide) * (part < 1 ? part : 1);
        heavy = weight[p->of];
    }
    return wide / 4 * p->area * 2 / p->left * heavy;
}

static int before(const Move* a, const Move* b) { return a->cost != b->cost ? a->cost < b->cost : a->from < b->from; }
static void heap_put(Move m) {
    if (g_heap_n == g_heap_cap) g_heap = need(realloc(g_heap, sizeof(Move) * (g_heap_cap = g_heap_cap ? 2 * g_heap_cap : 4096)));
    int i = g_heap_n++;
    for (; i && before(&m, &g_heap[(i - 1) / 2]); i = (i - 1) / 2) g_heap[i] = g_heap[(i - 1) / 2];
    g_heap[i] = m;
}
static Move heap_take(void) {
    Move top = g_heap[0], m = g_heap[--g_heap_n];
    int i = 0;
    for (int k; (k = 2 * i + 1) < g_heap_n; i = k) {
        if (k + 1 < g_heap_n && before(&g_heap[k + 1], &g_heap[k])) k++;
        if (!before(&g_heap[k], &m)) break;
        g_heap[i] = g_heap[k];
    }
    g_heap[i] = m;
    return top;
}

static void look(int u) {                                   // the best move of a point
    Move best = {.cost = -1, .from = u, .stamp = g_stamp[u]};
    Turn map[MOST]; int n; double error;
    for (int i = 0; i < g_around[u].n; i++)
        for (int k = 0; k < 3; k++) {
            int v = g_wedge[g_face[g_around[u].v[i]][k]].point;
            if (v == u) continue;
            double c = cost_of(u, v, map, &n, &error);
            if (c >= 0 && (best.cost < 0 || c < best.cost || (c == best.cost && v < best.to))) { best.cost = c; best.to = v; }
        }
    if (best.cost >= 0) heap_put(best);
}

typedef struct { int64_t key[4]; int id; } Slot;
static int find(Slot* table, size_t size, const int64_t key[4], int* count) {
    uint64_t h = 1469598103934665603u;
    for (int k = 0; k < 4; k++) { h = (h ^ (uint64_t)key[k]) * 1099511628211u; h ^= h >> 29; }
    size_t i = h & (size - 1);
    while (table[i].id >= 0 && memcmp(table[i].key, key, 32)) i = (i + 1) & (size - 1);
    if (table[i].id < 0) { memcpy(table[i].key, key, 32); table[i].id = (*count)++; }
    return table[i].id;
}
static Slot* table_of(size_t size) { Slot* t = need(malloc(size * sizeof *t)); for (size_t i = 0; i < size; i++) t[i].id = -1; return t; }

int main(int argc, char** argv) {
    int32_t head[4]; float limits[4];
    FILE* f = argc == 3 ? fopen(argv[1], "rb") : NULL;
    if (!f || fread(head, 4, 4, f) != 4 || fread(limits, 4, 4, f) != 4) { fprintf(stderr, "usage: reduce <in> <out>\n"); return 1; }
    int n = head[0], left = 0;
    Triangle* t = need(malloc(sizeof *t * (n + 1)));
    if (fread(t, sizeof *t, n, f) != (size_t)n) { fprintf(stderr, "reduce: file too short\n"); return 1; }
    int objects = head[2]; int32_t* of = need(malloc(sizeof *of * (n + 1))); float* weight = need(malloc(sizeof *weight * (objects + 1)));
    if (fread(of, 4, n, f) != (size_t)n || fread(weight, 4, objects, f) != (size_t)objects) { fprintf(stderr, "reduce: file too short\n"); return 1; }
    fclose(f);

    size_t size = 1024;
    while (size < 8 * (size_t)n) size *= 2;
    Slot *points = table_of(size), *wedges = table_of(size);
    size_t wedge_cap = 3 * (size_t)n + 1;
    g_wedge = need(calloc(wedge_cap, sizeof *g_wedge)); g_at = need(calloc(3 * (size_t)n + 1, sizeof *g_at));
    g_face = need(calloc(n + 1, sizeof *g_face)); g_back = need(calloc(n + 1, 1));
    for (int i = 0; i < n; i++) {
        int p[3];
        for (int k = 0; k < 3; k++) {
            const float* v = t[i].c[k].v;
            int64_t where[4] = {llround(v[0] * 4.0), llround(v[1] * 4.0), llround(v[2] * 4.0), head[3] ? of[i] + 1 : 0};
            int known = g_point_n; p[k] = find(points, size, where, &g_point_n);
            if (g_point_n > known) for (int j = 0; j < 3; j++) g_at[p[k]][j] = v[j];
            int64_t which[4] = {p[k], t[i].material, llround(v[3] * 4.0), llround(v[4] * 4.0)};
            known = g_wedge_n; int w = find(wedges, size, which, &g_wedge_n);
            Wedge* g = &g_wedge[w];
            if (g_wedge_n > known) { g->point = p[k]; g->material = t[i].material; }
            for (int j = 0; j < N; j++) g->v[j] += v[j];
            g->n++; g_face[i][k] = w;
        }
        if (p[0] == p[1] || p[1] == p[2] || p[2] == p[0]) g_face[i][0] = -1;
    }
    free(points);
    for (int w = 0; w < g_wedge_n; w++) {
        for (int j = 0; j < N; j++) g_wedge[w].v[j] /= g_wedge[w].n;
        for (int j = 0; j < 3; j++) g_wedge[w].v[j] = g_at[g_wedge[w].point][j];
    }
    int32_t* behind = need(malloc(sizeof *behind * (n + 1)));      // the material of its back
    g_around = need(calloc(g_point_n + 1, sizeof *g_around)); g_stamp = need(calloc(g_point_n + 1, sizeof *g_stamp));
    for (int i = 0; i < n; i++) {
        if (g_face[i][0] < 0) continue;
        int p[3]; for (int k = 0; k < 3; k++) p[k] = g_wedge[g_face[i][k]].point;
        List* l = &g_around[p[0]]; int twice = 0, back = -1;           // the same triangle twice is of no use
        for (int k = 0; k < l->n && !twice; k++) {
            const int* o = g_face[l->v[k]]; int c = corner_at(l->v[k], p[0]);
            twice = g_wedge[o[(c + 1) % 3]].point == p[1] && g_wedge[o[(c + 2) % 3]].point == p[2];
            if (g_wedge[o[(c + 1) % 3]].point == p[2] && g_wedge[o[(c + 2) % 3]].point == p[1]) back = l->v[k];
        }
        if (!twice && back >= 0) { g_back[back] = 1; behind[back] = t[i].material; twice = 1; }
        if (twice) { g_face[i][0] = -1; continue; }
        left++;
        for (int k = 0; k < 3; k++) push(&g_around[p[k]], i);
    }
    for (int i = 0; i < n; i++) if (g_face[i][0] >= 0) left += g_back[i];
    int start = left;
    for (int i = 0; i < n; i++) {
        if (g_face[i][0] < 0) continue;
        Wedge* w[3]; for (int k = 0; k < 3; k++) w[k] = &g_wedge[g_face[i][k]];
        double e[3][N], c[3], x[3], y[3];
        sub3(w[1]->v, w[0]->v, x); sub3(w[2]->v, w[0]->v, y); cross(x, y, c);
        double area = sqrt(dotn(c, c, 3)) / 2, s;
        for (int j = 0; j < N; j++) { e[0][j] = w[1]->v[j] - w[0]->v[j]; e[1][j] = w[2]->v[j] - w[0]->v[j]; }
        s = sqrt(dotn(e[0], e[0], N)); for (int j = 0; j < N; j++) e[0][j] /= s > 0 ? s : 1;
        s = dotn(e[1], e[0], N); for (int j = 0; j < N; j++) e[1][j] -= s * e[0][j];
        s = sqrt(dotn(e[1], e[1], N)); for (int j = 0; j < N; j++) e[1][j] /= s > 1e-9 ? s : 1;
        double heavy = of[i] < 0 ? 1 : weight[of[i]];
        Quadric q = flat(w[0]->v, e, 2, area * heavy, area * heavy);
        for (int k = 0; k < 3; k++) {
            add(&w[k]->q, &q);
            // a side without a neighbour, or one with another surface: keeps its line
            int a = w[k]->point, b = w[(k + 1) % 3]->point, others = 0, same = 0;
            for (int j = 0; j < g_around[a].n; j++) {
                int o = g_around[a].v[j], ka = corner_at(o, a), kb = corner_at(o, b);
                if (o == i || kb < 0) continue;
                others++; same |= g_face[o][ka] == g_face[i][k] && g_face[o][kb] == g_face[i][(k + 1) % 3];
            }
            if (same) continue;
            double line[6][N] = {{0}}, p[N] = {0}, d[3];
            sub3(g_at[b], g_at[a], d); s = dotn(d, d, 3);
            for (int j = 0; j < 3; j++) { line[0][j] = d[j] / sqrt(s); p[j] = g_at[a][j]; }
            for (int j = 0; j < 5; j++) line[1 + j][3 + j] = 1;
            Quadric r = flat(p, line, 6, s * (others ? 0.7 : 2) * heavy, 0);
            add(&w[k]->q, &r); add(&w[(k + 1) % 3]->q, &r);
        }
    }
    for (int u = 0; u < g_point_n; u++) if (g_around[u].n) look(u);
    g_piece = need(malloc(sizeof(int) * (g_point_n + 1)));
    for (int p = 0; p < g_point_n; p++) g_piece[p] = p;
    for (int i = 0; i < n; i++) if (g_face[i][0] >= 0) for (int k = 1; k < 3; k++) g_piece[piece_of(g_wedge[g_face[i][k]].point)] = piece_of(g_wedge[g_face[i][0]].point);
    Piece* pieces = need(calloc(g_point_n + 1, sizeof *pieces));
    Object* object = need(calloc(objects + 1, sizeof *object));
    List* members = need(calloc(g_point_n + 1, sizeof *members));
    if (limits[1] > 0) for (int i = 0; i < n; i++) {
        if (g_face[i][0] < 0) continue;
        int at = piece_of(g_wedge[g_face[i][0]].point); Piece* p = &pieces[at]; push(&members[at], i);
        double x[3], y[3], c[3]; const double* q[3];
        for (int k = 0; k < 3; k++) {
            q[k] = g_at[g_wedge[g_face[i][k]].point];
            for (int j = 0; j < 3; j++) { if ((!p->left && !k) || q[k][j] < p->lo[j]) p->lo[j] = q[k][j]; if ((!p->left && !k) || q[k][j] > p->hi[j]) p->hi[j] = q[k][j]; }
        }
        sub3(q[1], q[0], x); sub3(q[2], q[0], y); cross(x, y, c); double area = sqrt(dotn(c, c, 3)) / 2 * (1 + g_back[i]); p->area += area; p->of = of[i];
        if (of[i] >= 0) {
            Object* o = &object[of[i]];
            for (int k = 0; k < 3; k++) for (int j = 0; j < 3; j++) {
                if ((!o->area && !k) || q[k][j] < o->lo[j]) o->lo[j] = q[k][j];
                if ((!o->area && !k) || q[k][j] > o->hi[j]) o->hi[j] = q[k][j];
            }
            o->area += area;
        }
        p->left += 1 + g_back[i];
    }
    for (int p = 0; p < g_point_n; p++) if (pieces[p].left && PIECE_COST(&pieces[p]) <= limits[1] * limits[1]) heap_put((Move){.cost = hole(&pieces[p], object, weight), .from = p, .to = -1});
    double worst = 0, largest = 0; int gone = 0;
    while (left > head[1] && g_heap_n) {
        Move m = heap_take();
        if (m.to < 0) {
            Piece* p = &pieces[m.from];
            if (!p->left) continue;
            double cost = hole(p, object, weight);      // fewer triangles than when it was looked at: less to win
            if (cost > m.cost * 1.01) { m.cost = cost; heap_put(m); continue; }
            for (int i = 0; i < members[m.from].n; i++) {
                int t = members[m.from].v[i];
                if (g_face[t][0] < 0) continue;
                for (int k = 0; k < 3; k++) { int q = g_wedge[g_face[t][k]].point; g_around[q].n = 0; g_stamp[q]++; }
                g_face[t][0] = -1; left -= 1 + g_back[t];
            }
            if (p->of >= 0) object[p->of].lost += p->area;
            p->left = 0; gone++;
            if (sqrt(PIECE_COST(p)) > largest) largest = sqrt(PIECE_COST(p));
            continue;
        }
        if (m.stamp != g_stamp[m.from] || !g_around[m.from].n) continue;
        Turn map[MOST]; int map_n; double error, c = cost_of(m.from, m.to, map, &map_n, &error);
        if (c < 0) { g_stamp[m.from]++; look(m.from); continue; }
        if (limits[0] > 0 && error > limits[0]) continue;
        if (error > worst) worst = error;
        for (int k = 0; k < map_n; k++) {
            int material = g_wedge[map[k].from].material;
            for (int i = 0; i < g_around[m.to].n && map[k].to < 0; i++) {         // one that is there already?
                int w = g_face[g_around[m.to].v[i]][corner_at(g_around[m.to].v[i], m.to)];
                if (g_wedge[w].material == material && fabs(g_wedge[w].v[3] - map[k].v[3]) + fabs(g_wedge[w].v[4] - map[k].v[4]) < 1) map[k].to = w;
            }
            if (map[k].to < 0) {
                if ((size_t)g_wedge_n == wedge_cap) g_wedge = need(realloc(g_wedge, sizeof *g_wedge * (wedge_cap *= 2)));
                Wedge* w = &g_wedge[map[k].to = g_wedge_n++];
                memset(w, 0, sizeof *w); w->point = m.to; w->material = material; memcpy(w->v, map[k].v, sizeof w->v);
            }
            add(&g_wedge[map[k].to].q, &g_wedge[map[k].from].q);
        }
        List* l = &g_around[m.from];
        for (int i = 0; i < l->n; i++) {
            int t = l->v[i], ku = corner_at(t, m.from);
            if (corner_at(t, m.to) >= 0) {
                for (int k = 0; k < 3; k++) if (k != ku) drop(&g_around[g_wedge[g_face[t][k]].point], t);
                g_face[t][0] = -1; left -= 1 + g_back[t]; pieces[piece_of(m.to)].left -= 1 + g_back[t];
                continue;
            }
            for (int k = 0; k < map_n; k++) if (map[k].from == g_face[t][ku]) { g_face[t][ku] = map[k].to; break; }
            push(&g_around[m.to], t);
        }
        l->n = 0;
        // every point next to the change looks for its best move again
        List near = {0}; push(&near, m.to);
        for (int i = 0; i < g_around[m.to].n; i++) for (int k = 0; k < 3; k++) push(&near, g_wedge[g_face[g_around[m.to].v[i]][k]].point);
        for (int i = 0; i < near.n; i++) {
            int again = 0; for (int k = 0; k < i && !again; k++) again = near.v[k] == near.v[i];
            if (!again) { g_stamp[near.v[i]]++; look(near.v[i]); }
        }
        free(near.v);
    }
    f = fopen(argv[2], "wb"); if (!f) { fprintf(stderr, "reduce: cannot write\n"); return 1; }
    int32_t out = left; fwrite(&out, 4, 1, f);
    for (int i = 0; i < n; i++) {
        if (g_face[i][0] < 0) continue;
        Triangle r = {.material = t[i].material};
        for (int k = 0; k < 3; k++) for (int j = 0; j < N; j++) r.c[k].v[j] = (float)g_wedge[g_face[i][k]].v[j];
        fwrite(&r, sizeof r, 1, f);
        if (g_back[i]) { Corner c = r.c[1]; r.c[1] = r.c[2]; r.c[2] = c; r.material = behind[i]; fwrite(&r, sizeof r, 1, f); }
    }
    for (int i = 0; i < n; i++) for (int k = 0; g_face[i][0] >= 0 && k <= g_back[i]; k++) fwrite(&of[i], 4, 1, f);
    fclose(f);
    printf("%d of %d triangles, at most %.1f units off", left, start, worst);
    if (gone) printf(", %d small pieces left out, at most %.0f units across", gone, largest);
    printf("\n");
    return 0;
}
