// Drawing with the DS geometry engine.
// Units: world coordinates are divided by 2^shift (the level's point shift); 256 of those are 1.0 for the hardware.
// Level vertices go out unchanged and the matrix scales them by 16.
#include <nds.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ds.h"

typedef struct { s32 x, y, z; } vec;
typedef struct { s16 middle[3], half[3]; u16 skip, leaf; } Chunk;       // a box and what lies in it
typedef struct {
    char magic[4];
    struct { u32 chunks, leaves, segments, lists; } part[2];     // near, far
    u32 palettes, texels;
    u32 shift[2], chunk_n[2], palette_bytes, texel_bytes;
    s16 scroll[4][2];
} Level;
typedef struct { u32 first; u16 words; u8 missions, kind; } Segment;   // kind: scroll number + 1, SEG_GLASS
#define SEG_SCROLL 7
#define SEG_GLASS 0x80

#define LEAF_NONE 0xFFFF
#define BUCKETS 256
#define MAX_DRAWN 3072

// cut: least distance of full detail, 1.0 = 1024; gx_tune extends it while the hardware keeps up
// water: opacity of moving surfaces, 31 = solid
#define CUT_MOST 14000
#include "levels_gen.h"           // NEW_LEVELS, by tools/tables.py
static const struct { const char* name; s16 cut; u8 water; } stages[] = {
    {"observatory", 3500, 31}, {"honeyhive", 3500, 24}, {"goodegg", 3500, 31}, {"honeyhive_tower", 3500, 24},
    {"beachbowl", 2000, 20}, {"freezeflame", 3500, 31}, {"buoybase", 3500, 31}, {"deepdark", 2000, 31},
    {"gustygarden", 3500, 31}, {"astrodome", 3500, 31}, NEW_LEVELS {NULL, 0, 0}};

const char* gx_stage_name(int stage) { return stages[stage].name; }

static u8* g_file;
static const Level* g_level;
static s32 g_cut, g_cut_least, g_reach = 256;   // g_reach: how far objects are drawn, of 256
static s32 g_only[3], g_only_reach;      // gx_only: in the units of the chunks, reach 0 = off
static int g_fight;                      // 1: full detail up to 5000 units and nothing beyond 18000, as what goes on nearby needs the polygons; 2: only the latter; 3: a scene, where 30 pictures a second do
static s32 g_fine = 256;                 // how far their rounder versions are used, of 256
#ifndef REACH_LEAST
#define REACH_LEAST 156          // 3200 units, the original range
#endif
static u8 g_water;
static s32 g_tan_x, g_tan_y;             // half field of view, 10-bit fraction
static s32 g_scroll[4][2];               // in 1/16 texel
static vec g_eye, g_right, g_up, g_front;
static int g_shift;
extern u32 g_stat_polys;
static u16 g_bucket[BUCKETS];
static struct { const u32* list; u16 words, next; u8 kind, far; } g_drawn[MAX_DRAWN];
static int g_drawn_n;
static u8 g_leaf_bucket[8192];

static vec unit(vec a) { s32 v[3] = {a.x, a.y, a.z}; normalizef32(v); return (vec){v[0], v[1], v[2]}; }
static s32 dot(vec a, vec b) { return (s32)(((s64)a.x * b.x + (s64)a.y * b.y + (s64)a.z * b.z) >> 12); }
static vec cross(vec a, vec b) {
    return (vec){mulf32(a.y, b.z) - mulf32(a.z, b.y), mulf32(a.z, b.x) - mulf32(a.x, b.z), mulf32(a.x, b.y) - mulf32(a.y, b.x)};
}

// fifo.s
void fifo_words(const u32* from, u32 count);
const u32* fifo_strips(const u32* corners, const void* points, u32 strips);
const u32* fifo_plain_strips(const u32* corners, const void* points, u32 strips);
void fifo_triangles(const void* corners, u32 triangles, const void* points);
void sum_points(const u32* links, u32 count, const void* points, void* out);
#define POINTS_MOST 1100          // also in tools/hires.py; 8.6 KB of the fast memory that the stack lies in too: it has 7 KB left and uses up to 3.7
#define POSE_MOST 832             // of the game's own figures
static DTCM_BSS u32 g_points[POINTS_MOST][2];     // of the figure being drawn: x | y << 16, z

static void points_widen(const s16 (*from)[3], int n, u32 (*to)[2]) {
    for (; n--; from++, to++) { (*to)[0] = (u16)(*from)[0] | (u32)(u16)(*from)[1] << 16; (*to)[1] = (u16)(*from)[2]; }
}

// A pose in main memory: one that lies in the cartridge is copied
static const s16 (*pose_near(const s16 (*pose)[3], int n))[3] {
    static s16 copy[POSE_MOST][3];
    if (!rom_is(pose)) return pose;
    rom_read(copy, pose, n * 6);
    return (const s16 (*)[3])copy;
}

// --- character textures: 8 bits per texel with the game's own palette, cached in bank D ---------------------------------
#define TEX_SLOTS 128
#define TEX_AT 0x60000u           // bank D inside texture memory
#define PALETTE_AT 0xFE00u        // the game palette, last 512 bytes of bank E
#define STAGED 24
#define RAMPS 24                 // up to PALETTE_AT
#define RAMPS_AT 0xF800u           // 32-colour palettes for flames, new every frame
static u16 g_ramp[RAMPS][32] ALIGN(32);
static int g_ramp_n, g_flame_n;
static u8 g_ramp_look[RAMPS][8];         // of the flames: light, dark, whether it is light, 1. The same colours are used again
u32 g_stat_full;                         // for STATS: how often no room was left for a picture
static u32 g_tex_of[TEX_SLOTS];          // what begins in each slot, 0 = nothing
static u8 g_tex_size[TEX_SLOTS];         // and how many slots it takes
static u32 g_tex_used[TEX_SLOTS];
static u8 g_staged[STAGED][1024] ALIGN(32);
static u8 g_staged_slot[STAGED];
static int g_staged_n;
static u32 g_frame = 16;

// How a slot is filled from the cartridge
enum { TEX_PLAIN, TEX_CUTOUT, TEX_GLOW, TEX_LIGHT };      // the low bits of the address: textures are word aligned
static u8 g_dark[256];                         // palette entries that count as black
static u16 g_glow_size[2];

static void texture_fill(u8* to, u32 key) {
    const u8* from = (const u8*)(key & ~3u);
    if ((key & 3) < TEX_GLOW) {
        rom_read(to, from, 1024);
        if ((key & 3) == TEX_CUTOUT) for (int i = 0; i < 1024; i++) if (g_dark[to[i]]) to[i] = 0;
        return;
    }
    static u8 row[64 * 4];                     // RGBA to 5 bits of brightness and 3 of opacity
    int w = g_glow_size[0], h = g_glow_size[1];
    for (int y = 0; y < 32; y++) {
        rom_read(row, from + y * h / 32 * w * 4, w * 4);
        for (int x = 0; x < 32; x++) { 
            const u8* p = row + x * w / 32 * 4;
            int opacity = (key & 3) == TEX_LIGHT ? p[0] * p[3] / 255 - 16 : p[3];
            *to++ = p[0] >> 3 | (opacity + 16 > 255 ? 255 : opacity + 16) >> 5 << 5;
        }
    }
}

// Pictures of `size` KB (1, 2, 4 or 8) lie at a multiple of that. Returns the first slot, -1: next frame, then, or -2: all are in use.
#define SLOT_FORMAT(slot, holes) ((TEX_AT + (slot) * 1024) >> 3 | 3 << 16 | 2 << 20 | 2 << 23 | 4 << 26 | (u32)(holes) << 29)
static int texture_find(u32 address, int size) {
    int oldest = -1; u32 age = 0;
    static u8 where[256];                      // the slot each address was last found in
    u8* hint = &where[address * 0x9E3779B1u >> 24];
    if (g_tex_of[*hint] == address) { g_tex_used[*hint] = g_frame; return *hint; }
    for (int i = 0; i < TEX_SLOTS; i++) if (g_tex_of[i] == address) { *hint = i; g_tex_used[i] = g_frame; return i; }
    // the place that nothing used for longest: g_tex_used counts at the first slot of a picture. All that lie idle for a second are
    // as good: of those the small pictures take the first and the large ones the last, or no room of 8 KB would be left in one piece
    for (int n = 0; n < TEX_SLOTS; n += size) {
        int i = size < 4 ? n : TEX_SLOTS - size - n;
        u32 last = 0;
        for (int k = i & ~7; k < i + size; k++)
            if (g_tex_of[k] && k + g_tex_size[k] > i && g_tex_used[k] > last) last = g_tex_used[k];
        if (last + 60 < g_frame) last = 0;
        if (oldest < 0 || last < age) { oldest = i; age = last; }
    }
    if (age && age + 2 > g_frame) { g_stat_full++; return -2; }
    if (g_staged_n + size > STAGED) return -1;
    if (size == 1) texture_fill(g_staged[g_staged_n], address);
    else rom_read(g_staged[g_staged_n], (const void*)address, size * 1024);
    for (int k = oldest & ~7; k < oldest + size; k++) if (g_tex_of[k] && k + g_tex_size[k] > oldest) g_tex_of[k] = 0;
    for (int k = 0; k < size; k++) g_staged_slot[g_staged_n++] = oldest + k;
    g_tex_of[oldest] = address; g_tex_size[oldest] = size; g_tex_used[oldest] = g_frame; *hint = oldest;
    return oldest;
}
static int texture_slot(u32 address) { return texture_find(address, 1); }

#define CORE_AT 0x3D000u           // the energy ball's pictures, at the end of bank B: noise of 128x128 with 16 steps, halo
#define CORE_TEXELS 8192
static u8 g_core_halo[1024] ALIGN(32);     // a quarter of it, 32x32: 5 bits of opacity, 3 of colour
static bool g_core_drawn;

#ifdef TEST_MENU
#define VERSIONS_AT 0xE000u        // colours of the comparison page: as in tools/objects.py
static u16 g_version_colours[1024] ALIGN(32);
static bool g_version_moved;
#endif

void gx_vblank(void) {
    if (g_staged_n) {
        DC_FlushRange(g_staged, g_staged_n * 1024);
        vramSetBankD(VRAM_D_LCD);
        for (int i = 0; i < g_staged_n; i++) dmaCopyWords(3, g_staged[i], (u8*)VRAM_D + g_staged_slot[i] * 1024, 1024);
        vramSetBankD(VRAM_D_TEXTURE_SLOT3);
        g_staged_n = 0;
    }
    if (g_core_drawn) {
        DC_FlushRange(g_core_halo, sizeof g_core_halo);
        vramSetBankB(VRAM_B_LCD);
        dmaCopyWords(3, g_core_halo, (u8*)VRAM_A + CORE_AT + CORE_TEXELS, sizeof g_core_halo);
        vramSetBankB(VRAM_B_TEXTURE_SLOT1);
        g_core_drawn = false;
    }
#ifdef TEST_MENU
    if (g_version_moved) {
        DC_FlushRange(g_version_colours, sizeof g_version_colours);
        vramSetBankE(VRAM_E_LCD);
        dmaCopyWords(3, g_version_colours, (u8*)VRAM_E + VERSIONS_AT, sizeof g_version_colours);
        vramSetBankE(VRAM_E_TEX_PALETTE);
        g_version_moved = false;
    }
#endif
    if (g_ramp_n) {
        DC_FlushRange(g_ramp, sizeof g_ramp);
        vramSetBankE(VRAM_E_LCD);
        dmaCopyWords(3, g_ramp, (u8*)VRAM_E + RAMPS_AT, g_ramp_n * 64);
        memset(g_ramp_look, 0, sizeof g_ramp_look);
        vramSetBankE(VRAM_E_TEX_PALETTE);
        g_ramp_n = 0;
    }
    g_frame++;
}

#define SOLID (POLY_ALPHA(31) | POLY_CULL_BACK | POLY_FOG)

// --- character meshes: triangles sorted by texture, built once per model ----------------------------------------------
typedef struct { u32 uv, point; } Corner;             // point * 8
typedef struct { u32 texture; u16 alpha, count; } Group;
typedef struct Mesh {
    const void* key; struct Mesh* next; u32 used; u16 group_n, variant;
    const Group* groups;
    const u32 (*points)[2];       // of figures that never change their shape, else NULL
    bool strips;                  // groups of triangle strips as fifo_plain_strips takes them, else of single triangles
    Corner corners[];
} Mesh;
static Mesh* g_meshes;

// Makes room by dropping the character meshes unused for longest
void* gx_alloc(uint32_t bytes) {
    for (;;) {
        void* p = malloc(bytes);
        if (p) return p;
        Mesh **oldest = NULL;
        for (Mesh** m = &g_meshes; *m; m = &(*m)->next) if ((*m)->used < g_frame && (!oldest || (*m)->used < (*oldest)->used)) oldest = m;
        if (!oldest && rom_cache_shrink()) continue;
        if (!oldest) return NULL;
        Mesh* dead = *oldest; *oldest = dead->next; free(dead);
    }
}

// Before a level is loaded: left where they are, those of the last one would split the memory its large blocks need
void gx_meshes_drop(void) { while (g_meshes) { Mesh* dead = g_meshes; g_meshes = dead->next; free(dead); } }

// Turns triangles into strips, as make_strips in tools/convert.py does. Returns their number, 0 if they do not fit.
#define STRIP_TRIANGLES 512
#define STRIP_MOST 24             // corners, so that one always fits into the command queue
static u32 strips_make(const Corner* c, u32 n, u32** out, const u32* end) {
    static u16 first[256], next[STRIP_TRIANGLES * 3];       // the triangles' edges by hash, + 1
    static u8 used[STRIP_TRIANGLES], trying[STRIP_TRIANGLES];
    #define SAME(a, b) ((a)->point == (b)->point && (a)->uv == (b)->uv)
    #define EDGE_HASH(a, b) (((a)->point * 5 + ((b)->point >> 3) * 31) & 255)
    if (n > STRIP_TRIANGLES) return 0;
    memset(first, 0, sizeof first); memset(used, 0, n); memset(trying, 0, n);
    for (u32 e = 0; e < n * 3; e++) {
        u16* h = &first[EDGE_HASH(c + e, c + (e % 3 == 2 ? e - 2 : e + 1))];
        next[e] = *h; *h = e + 1;
    }
    u32 strips = 0, *to = *out;
    u8 mark = 0;
    for (u32 t = 0; t < n; t++) {
        if (used[t]) continue;
        const Corner* best[STRIP_MOST]; u16 best_of[STRIP_MOST];
        int best_n = 0;
        for (int turn = 0; turn < 3; turn++) {
            const Corner* s[STRIP_MOST] = {c + t * 3 + turn, c + t * 3 + (turn + 1) % 3, c + t * 3 + (turn + 2) % 3};
            u16 of[STRIP_MOST];                             // the triangle that corner k + 2 completes
            int k = 3;
            if (++mark == 0) { memset(trying, 0, n); mark = 1; }
            trying[t] = mark; of[0] = t;
            while (k < STRIP_MOST) {
                const Corner *a = s[k - (k & 1 ? 1 : 2)], *b = s[k - (k & 1 ? 2 : 1)];
                u32 e = first[EDGE_HASH(a, b)];
                for (; e; e = next[e - 1]) {
                    u32 f = (e - 1) / 3, at = (e - 1) % 3;
                    if (used[f] || trying[f] == mark || !SAME(c + e - 1, a) || !SAME(c + f * 3 + (at + 1) % 3, b)) continue;
                    s[k] = c + f * 3 + (at + 2) % 3;
                    of[k - 2] = f; trying[f] = mark;
                    break;
                }
                if (!e) break;
                k++;
            }
            if (k > best_n) { best_n = k; memcpy(best, s, k * sizeof *s); memcpy(best_of, of, (k - 2) * sizeof *of); }
        }
        if (to + 1 + best_n * 2 > end) return 0;
        *to++ = best_n;
        for (int k = 0; k < best_n; k++) { *to++ = best[k]->uv; *to++ = best[k]->point; }
        for (int k = 0; k < best_n - 2; k++) used[best_of[k]] = 1;
        strips++;
    }
    *out = to;
    return strips;
}

static const Mesh* mesh_get(const DsMesh* in, const s16 (*pose)[3]) {
    u32 variant = (in->only != NULL) | in->cutout << 1 | (in->alpha != 0) << 2;
    if (!rom_is(in->triangles))            // built by the game each frame: never reuse
        for (Mesh** m = &g_meshes; *m; m = &(*m)->next)
            if ((*m)->key == in->triangles) { Mesh* dead = *m; *m = dead->next; free(dead); break; }
    for (Mesh** m = &g_meshes; *m; m = &(*m)->next)
        if ((*m)->key == in->triangles && (*m)->variant == variant) {
            Mesh* hit = *m;
            *m = hit->next; hit->next = g_meshes; g_meshes = hit;   // most recent first
            hit->used = g_frame;
            return hit;
        }
    typedef struct { u16 v[9], texture, flags; } Triangle;
    u32 n = in->triangle_count;
    Triangle* t = gx_alloc(n * sizeof *t + in->texture_count * 8);
    if (!t) return NULL;
    if (in->only) {
        static u16 keep[512];
        u32 k = in->only_count < 512 ? in->only_count : 512;
        rom_read(keep, in->only, k * 2);
        for (u32 i = 0; i < n; i++) t[i].flags |= 0x8000;
        while (k--) if (keep[k] < n) t[keep[k]].flags &= 0x7FFF;
        for (u32 i = 0; i < n; i++) if (t[i].flags & 0x8000) t[i].texture = 0xFFFF;
    }
    u32* refs = (u32*)(((u32)(t + n) + 3) & ~3u);
    rom_read(t, in->triangles, n * sizeof *t);
    rom_read(refs, in->textures, in->texture_count * 8 - ((u32)refs - (u32)(t + n)));
    u32 room = in->texture_count * 2;          // groups, then corners
    Mesh* m = gx_alloc(sizeof *m + room * sizeof(Group) + n * 3 * sizeof(Corner) + (in->still ? in->point_count * 8 : 0));
    Corner* loose = m ? gx_alloc(n * 3 * sizeof(Corner) + 4) : NULL;
    if (!loose) { free(m); free(t); return NULL; }
    m->key = in->triangles; m->variant = variant; m->used = g_frame; m->group_n = 0;
    Group* groups = (Group*)m->corners;
    Corner* c = loose;
    for (u32 key = 0; key < room; key++) {
        u32 count = 0;
        for (u32 i = 0; i < n; i++) {
            if (t[i].texture != key >> 1 || (t[i].flags >> 3 & 1) != (key & 1)) continue;
            for (int k = 0; k < 3; k++) *c++ = (Corner){t[i].v[k * 3 + 1] | (u32)t[i].v[k * 3 + 2] << 16, t[i].v[k * 3] * 8};
            count++;
        }
        if (count) groups[m->group_n++] = (Group){refs[(key >> 1) * 2] | (in->cutout ? TEX_CUTOUT : TEX_PLAIN), (key & 1) | in->cutout, count};
    }
    free(t);
    // As strips, where that takes less, which is nearly everywhere. Not for what is made anew each frame.
    u32 *start = (u32*)(groups + m->group_n), *to = start, *end = to + (c - loose) * 2;
    m->strips = rom_is(in->triangles) && !in->alpha;
    const Corner* from = loose;
    u16 strips[64];
    for (u32 i = 0; i < m->group_n && m->strips; from += groups[i++].count * 3)
        if (i >= 64 || !(strips[i] = strips_make(from, groups[i].count, &to, end))) m->strips = false;
    if (m->strips) for (u32 i = 0; i < m->group_n; i++) groups[i].count = strips[i];
    else { memcpy(start, loose, (u8*)c - (u8*)loose); to = end; }
    free(loose);
    u32 points_at = to - (u32*)m;
    if (in->still) { points_widen(pose_near(pose, in->point_count), in->point_count, (u32 (*)[2])to); to += in->point_count * 2; }
    Mesh* fit = realloc(m, (u8*)to - (u8*)m);
    if (fit) m = fit;
    m->groups = (const Group*)m->corners;
    m->points = in->still ? (const u32 (*)[2])((u32*)m + points_at) : NULL;
    m->next = g_meshes; g_meshes = m;
    return m;
}

void gx_figure(const DsMesh* in, const int16_t (*pose)[3], const int32_t m[9], const int32_t o[3]) {
    const Mesh* mesh = mesh_get(in, pose);
    if (!mesh) return;
    const void* points = in->still ? mesh->points : NULL;
    if (!points) { points_widen(pose_near(pose, in->point_count), in->point_count, g_points); points = g_points; }
    glPushMatrix();
    int s = g_shift;
    m4x3 t = {{m[0] >> s, m[3] >> s, m[6] >> s, m[1] >> s, m[4] >> s, m[7] >> s, m[2] >> s, m[5] >> s, m[8] >> s,
               o[0] * 16 >> s, o[1] * 16 >> s, o[2] * 16 >> s}};
    glMultMatrix4x3(&t);
    GFX_COLOR = in->alpha ? RGB15(18 + in->alpha * 3 / 4, 2 + in->alpha, 31) : 0x7FFF;      // see-through: only Kamella's barrier, a purple glow
    if (in->alpha | in->faded) glPolyFmt(POLY_ALPHA(in->alpha | in->faded) | POLY_CULL_BACK | POLY_ID(3) | POLY_FOG);
    const void* c = mesh->groups + mesh->group_n;
    for (u32 i = 0; i < mesh->group_n; i++) {
        const Group* g = &mesh->groups[i];
        int slot = texture_slot(g->texture);
        if (slot >= 0) {
            GFX_TEX_FORMAT = in->alpha ? 0 : SLOT_FORMAT(slot, g->alpha);
            GFX_PAL_FORMAT = PALETTE_AT >> 4;
        }
        if (mesh->strips) {
            if (slot >= 0) c = fifo_plain_strips(c, points, g->count);
            else for (int k = 0; k < g->count; k++) c = (const u32*)c + 1 + *(const u32*)c * 2;
            continue;
        }
        if (slot >= 0) { GFX_BEGIN = GL_TRIANGLES; fifo_triangles(c, g->count, points); }
        c = (const Corner*)c + g->count * 3;
    }
    if (in->alpha | in->faded) glPolyFmt(SOLID);
    glPopMatrix(1);
}

// --- detailed models made by tools/hires.py ----------------------------------------------------------------------------
// Their points are fixed, or weighted sums of the points of the game's own model, which carry the animation.
// Banks A and B are one room for textures: the level's from the start, before the energy ball's those of the models that are
// always there, and below them those of the level's own model. tools/room.py checks at build time that all of it fits.
#define MODEL_PALETTES_AT 0xF000u          // four palettes of 256 colours, below the flames'
typedef struct { u32 texture[3]; u16 strips, pad; } ModelGroup;
typedef struct { char magic[4]; u16 point_n, source_n, group_n, look_n; u32 points, groups, corners, texels, palettes, end; } Model;
static const Model* g_models[GX_MODELS];
static u16 g_model_texels[GX_MODELS], g_model_palettes[GX_MODELS];      // where each one's textures went: / 8, / 16

static u32 g_local_texels, g_local_palettes;                            // where the textures of the level's own model end, and its palette goes
static u32 g_level_texels;

#define MODEL_PIECE 4096u
static void* g_player_room[GX_PIPE];      // stays where it is, whoever plays: large enough for Mario and for Luigi
static void model_load(int which, const char* name, u32* texels_at, u32* palettes_at) {
    char path[64];
    siprintf(path, "nitro:/models/%s.bin", name);
    FILE* f = fopen(path, "rb");
    Model h;
    if (!f || fread(&h, 1, sizeof h, f) != sizeof h || memcmp(h.magic, "SMHD", 4) || h.point_n > POINTS_MOST) ds_die("bad model file %s", path);
    u32 texels = h.palettes - h.texels, palettes = h.end - h.palettes;
    if (texels + g_level_texels > *texels_at || *palettes_at + palettes > RAMPS_AT) ds_die("model textures too large: %s", name);
    *texels_at -= texels;
    Model* m = which < GX_PIPE ? g_player_room[which] : gx_alloc(h.texels);
    u8* piece = gx_alloc(MODEL_PIECE);
    fseek(f, 0, SEEK_SET);
    if (!m || !piece) ds_die("no memory left for %s\nit takes %lu bytes", path, h.texels);
    if (fread(m, 1, h.texels, f) != h.texels) ds_die("short read in %s", path);
    for (u32 at = 0, n; texels && at < texels + palettes; at += n) {            // piece by piece: whole, the pictures of a boss no longer fit beside a large level
        bool colours = at >= texels;
        n = (colours ? texels + palettes : texels) - at;
        if (n > MODEL_PIECE) n = MODEL_PIECE;
        if (fread(piece, 1, n, f) != n) ds_die("short read in %s", path);
        DC_FlushRange(piece, n);
        vramSetBankA(VRAM_A_LCD); vramSetBankB(VRAM_B_LCD); vramSetBankE(VRAM_E_LCD);
        dmaCopyWords(3, piece, colours ? (u8*)VRAM_E + *palettes_at + at - texels : (u8*)VRAM_A + *texels_at + at, n);
        vramSetBankA(VRAM_A_TEXTURE_SLOT0); vramSetBankB(VRAM_B_TEXTURE_SLOT1); vramSetBankE(VRAM_E_TEX_PALETTE);
    }
    fclose(f);
    free(piece);
    g_models[which] = m;
    g_model_texels[which] = *texels_at >> 3; g_model_palettes[which] = *palettes_at >> 4;
    *palettes_at += palettes;
}

static void core_load(void);
static bool g_luigi_now;
static const char* const g_model_names[2][GX_LOCAL] = {{"mario", "mariobee", "ghostmario", "pipe"}, {"luigi", "luigibee", "ghostluigi"}};
void gx_models_load(void) {
    g_local_texels = CORE_AT; g_local_palettes = MODEL_PALETTES_AT;
    for (int i = 0; i < GX_PIPE; i++) {
        u32 most = 0;
        for (int k = 0; k < 2; k++) {
            char path[64]; Model h;
            siprintf(path, "nitro:/models/%s.bin", g_model_names[k][i]);
            FILE* f = fopen(path, "rb");
            if (!f || fread(&h, 1, sizeof h, f) != sizeof h) ds_die("bad model file %s", path);
            fclose(f);
            if (h.texels > most) most = h.texels;
        }
        if (!g_player_room[i]) g_player_room[i] = gx_alloc(most);       // the title takes all pictures out of the memory of the 3D hardware
    }
    free((void*)g_models[GX_PIPE]); g_models[GX_PIPE] = NULL; g_luigi_now = false;
    for (int i = 0; i < GX_LOCAL; i++) model_load(i, g_model_names[0][i], &g_local_texels, &g_local_palettes);
    core_load();
}
void gx_player(bool luigi) {
    if (luigi == g_luigi_now) return;
    g_luigi_now = luigi;
    ds_wait_vblank();
    REG_MASTER_BRIGHT = 0x8010;            // black until the next picture
    u32 texels = CORE_AT, palettes = MODEL_PALETTES_AT;
    for (int i = 0; i < GX_PIPE; i++) {    // their pictures are equally large, so what lies below stays where it is: tools/room.py checks it
        model_load(i, g_model_names[luigi][i], &texels, &palettes);
    }
}

#define RING_TEXELS 0x7000u                // as in tools/room.py; made by oceanring() in tools/hires.py
static u32 g_ring_at;                      // 0: this level has none
void gx_local_model(const char* name) {
    free((void*)g_models[GX_LOCAL]);
    g_models[GX_LOCAL] = NULL;
    u32 texels = g_local_texels, palettes = g_local_palettes;
    if (g_ring_at) texels = g_ring_at;
    if (name) model_load(GX_LOCAL, name, &texels, &palettes);
}

// --- rings of water -----------------------------------------------------------------------------------------------------
static u16 g_ring_colours[4][16];
static u32 g_ring_palette, g_sea, g_sea_opacity;           // g_sea: the format of the small picture, 0 = those of gx_ring_load
static int g_ring_look;
void gx_ring_load(bool there) {
    g_ring_at = there ? g_local_texels - RING_TEXELS : 0;
    if (!there) return;
    u8* data = gx_alloc(sizeof g_ring_colours + RING_TEXELS);
    FILE* f = fopen("nitro:/models/oceanring.bin", "rb");
    if (!data || !f || fread(data, 1, sizeof g_ring_colours + RING_TEXELS, f) != sizeof g_ring_colours + RING_TEXELS) ds_die("pictures of the water");
    fclose(f);
    memcpy(g_ring_colours, data, sizeof g_ring_colours);
    DC_FlushRange(data, sizeof g_ring_colours + RING_TEXELS);
    vramSetBankA(VRAM_A_LCD); vramSetBankB(VRAM_B_LCD);
    dmaCopyWords(3, data + sizeof g_ring_colours, (u8*)VRAM_A + g_ring_at, RING_TEXELS);
    vramSetBankA(VRAM_A_TEXTURE_SLOT0); vramSetBankB(VRAM_B_TEXTURE_SLOT1);
    free(data);
}
static void ring_place(const int32_t c[3]) {
    int s = g_shift;
    glPushMatrix();
    m4x3 t = {{0x20000 >> s, 0, 0, 0, 0x20000 >> s, 0, 0, 0, 0x20000 >> s, c[0] * 16 >> s, c[1] * 16 >> s, c[2] * 16 >> s}};
    glMultMatrix4x3(&t);
    g_ring_look = -1;
}
void gx_sea_begin(const int32_t c[3], const uint8_t* picture, const uint16_t* colours, int opacity) {
    int slot = texture_find((u32)picture, 4);
    g_sea_opacity = opacity; g_ring_palette = 0; g_sea = 1;             // one colour until the picture is there
    if (slot >= 0 && g_ramp_n < RAMPS) {
        memset(g_ramp_look[g_ramp_n], 0xFF, 8);
        rom_read(g_ramp[g_ramp_n], colours, 8);
        g_ring_palette = RAMPS_AT + g_ramp_n++ * 64;
        g_sea = (TEX_AT + slot * 1024) >> 3 | 3 << 16 | 4 << 20 | 4 << 23 | GL_RGB4 << 26;
    }
    ring_place(c);
}
void gx_ring_begin(const int32_t c[3]) {
    g_ring_palette = g_sea = 0;
    if (g_ramp_n + 2 <= RAMPS) {
        memcpy(g_ramp[g_ramp_n], g_ring_colours, sizeof g_ring_colours);
        g_ring_palette = RAMPS_AT + g_ramp_n * 64;
        g_ramp_n += 2;
    }
    ring_place(c);
}
void gx_ring_look(int look) {
    if (look == g_ring_look) return;
    g_ring_look = look;
    static const struct { u16 at; u8 wide, high, format; u32 poly; } looks[] = {      // at: in steps of 64
        {0, 5, 5, GL_RGB4, 23 << 16 | POLY_CULL_NONE | 2 << 24}, {0x100, 4, 4, GL_RGB16, 31 << 16 | POLY_CULL_BACK}, {0x180, 4, 2, GL_RGB16, 31 << 16 | POLY_CULL_FRONT},
        {0x1A0, 3, 3, GL_RGB16, 31 << 16 | POLY_CULL_NONE}, {0, 0, 0, 0, 31 << 16 | POLY_CULL_NONE}};
    if (g_sea) {
        glPolyFmt(POLY_ALPHA(g_sea_opacity) | POLY_CULL_NONE | POLY_ID(2) | POLY_FOG);
        GFX_TEX_FORMAT = g_ring_palette ? g_sea : 0; GFX_PAL_FORMAT = g_ring_palette >> 3;
        return;
    }
    glPolyFmt(looks[look].poly | POLY_FOG);
    GFX_TEX_FORMAT = looks[look].format && g_ring_palette ? (g_ring_at + looks[look].at * 64) >> 3 | 3 << 16 | looks[look].wide << 20 | looks[look].high << 23 | (u32)looks[look].format << 26 : 0;
    GFX_PAL_FORMAT = (g_ring_palette + look % 4 * 32) >> (looks[look].format == GL_RGB4 ? 3 : 4);
}
void gx_ring_strip(const GxRingPoint* a, const GxRingPoint* b, int count, int t_a, int t_b) {
    bool turned = g_ring_look == GX_RING_OUTSIDE;             // its picture lies the other way round: 128 dots along, 32 around
    GFX_BEGIN = GL_QUAD_STRIP;
    for (int i = 0; i < count; i++)
        for (int k = 0; k < 2; k++) {
            const GxRingPoint* p = k ? b + i : a + i;
            int t = k ? t_b : t_a;
            GFX_COLOR = p->colour;
            if (g_sea) GFX_TEX_COORD = (u16)(p->s >> 1) | (u32)(u16)(t >> 1) << 16;
            else GFX_TEX_COORD = turned ? (u16)t | (u32)(u16)p->s << 16 : (u16)(g_ring_look == GX_RING_INSIDE ? p->s * 6 : p->s) | (u32)(u16)t << 16;
            glVertex3v16(p->at[0], p->at[1], p->at[2]);
        }
}
void gx_ring_end(void) { glPolyFmt(SOLID); glPopMatrix(1); }

// --- the energy ball of the Observatory -----------------------------------------------------------------------------------
// The original adds its light to the picture: a ball of noise that flows downwards, a glow before it, and rings of light that
// run outwards. The DS cannot add, so the light goes over the picture with as much opacity as it is bright.
typedef struct { u16 ramp[16]; u8 glow[3], ring[3], haze[3], pad; u16 radius; } CoreLook;
static CoreLook g_core_look[7];
#define CORE_ROUND 16
#define CORE_HIGH 8
static s16 g_core_ball[CORE_HIGH + 1][CORE_ROUND + 1][3];
static u8 g_core_far[1024];                // distance of each halo texel from the middle, 63 = the rim

static void core_load(void) {
    FILE* f = fopen("nitro:/models/core.bin", "rb");
    void* texels = malloc(CORE_TEXELS);
    if (!f || !texels || fread(g_core_look, sizeof g_core_look, 1, f) != 1 || fread(texels, CORE_TEXELS, 1, f) != 1) ds_die("bad model file core");
    fclose(f);
    DC_FlushRange(texels, CORE_TEXELS);
    vramSetBankB(VRAM_B_LCD);
    dmaCopyWords(3, texels, (u8*)VRAM_A + CORE_AT, CORE_TEXELS);
    vramSetBankB(VRAM_B_TEXTURE_SLOT1);
    free(texels);
    for (int i = 0; i <= CORE_HIGH; i++)
        for (int j = 0; j <= CORE_ROUND; j++) {
            int down = i * (DEGREES_IN_CIRCLE / 2) / CORE_HIGH, round = j * DEGREES_IN_CIRCLE / CORE_ROUND, wide = sinLerp(down);
            g_core_ball[i][j][0] = wide * cosLerp(round) >> 12;
            g_core_ball[i][j][1] = wide * sinLerp(round) >> 12;
            g_core_ball[i][j][2] = cosLerp(down);
        }
    for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
        u32 r = sqrt32(((2 * x + 1) * (2 * x + 1) + (2 * y + 1) * (2 * y + 1)) << 8) >> 4;      // 64 = the rim
        g_core_far[y * 32 + x] = r > 63 ? 63 : r;
    }
}

#define HALO_WIDE 1890                     // its radius, of 1024 = that of the ball
static void core_halo(const CoreLook* look, u16 colours[8]) {
    static const u8 blob[11] = {255, 233, 202, 164, 124, 88, 59, 37, 21, 12, 6};      // the glow's picture, from the middle outwards
    u8 texel[2][64];
    u32 flow = g_frame % 30 * 256 / 30;    // four rings in two seconds
    int sum[3] = {0, 0, 0};
    for (int i = 0; i < 64; i++) {
        int r = i * HALO_WIDE / 64, light[3], top = 1;
        int glow = r < 1000 ? blob[r / 100] + (blob[r / 100 + 1 > 10 ? 10 : r / 100 + 1] - blob[r / 100]) * (r % 100) / 100 : 0;
        int side = 0, ring = 0, haze = 0;
        if (r < 1024) {                    // the ball's own rim shines where it turns away from the eye
            int away = 1024 - sqrt32((1024 * 1024 - r * r)); side = away * (1024 - away) >> 12;     // at most 64
        } else {
            int fade = (HALO_WIDE - r) * 256 / (HALO_WIDE - 924);
            int wave = 255 - ((r * 5 * 256 / HALO_WIDE + 256 - flow) & 255);
            ring = wave * fade >> 8; haze = (HALO_WIDE - r) * 255 / HALO_WIDE * fade >> 8;
        }
        for (int k = 0; k < 3; k++) {
            light[k] = (look->glow[k] * glow >> 9) + side * 2 + ((look->ring[k] * ring + look->haze[k] * haze) >> 8);
            if (light[k] > top) top = light[k];
            sum[k] += light[k];
        }
        if ((i & 7) == 7) {                // a colour for each eighth, as bright as it gets: the opacity does the rest
            int most = sum[0] > sum[1] ? sum[0] : sum[1];
            if (sum[2] > most) most = sum[2];
            if (!most) most = 1;
            colours[i >> 3] = RGB15(sum[0] * 31 / most, sum[1] * 31 / most, sum[2] * 31 / most);
            sum[0] = sum[1] = sum[2] = 0;
        }
        for (int d = 0; d < 2; d++) {
            int a = (top * 31 * 2 / 255 + d) >> 1;
            texel[d][i] = (i == 63 ? 0 : a > 26 ? 26 : a) << 3 | i >> 3;
        }
    }
    for (int i = 0; i < 1024; i++) g_core_halo[i] = texel[(i ^ i >> 5) & 1][g_core_far[i]];
}

void gx_core(const int32_t c[3], int which) {
    const CoreLook* look = &g_core_look[which];
    int s = g_shift, size = look->radius * 16 >> s;
    vec at = {c[0] * 16 >> s, c[1] * 16 >> s, c[2] * 16 >> s}, to = {g_eye.x - at.x, g_eye.y - at.y, g_eye.z - at.z};
    s32 depth = -dot(to, g_front), aside = abs(dot(to, g_right)), wide = size * HALO_WIDE >> 10;
    if (g_ramp_n == RAMPS || depth < -size || aside > (depth * g_tan_x >> 10) + wide * 2) return;
    u16* ramp = g_ramp[g_ramp_n];
    memcpy(ramp, look->ramp, sizeof look->ramp);
    core_halo(look, ramp + 16);
    u32 palette = (RAMPS_AT + g_ramp_n++ * 64) >> 4;
    g_core_drawn = true;

    glPushMatrix();
    m4x3 t = {{size, 0, 0, 0, size, 0, 0, 0, size, at.x, at.y, at.z}};
    glMultMatrix4x3(&t);
    glPolyFmt(SOLID);
    GFX_COLOR = 0x7FFF;
    GFX_TEX_FORMAT = CORE_AT >> 3 | 3 << 16 | 4 << 20 | 4 << 23 | GL_RGB16 << 26;
    GFX_PAL_FORMAT = palette;
    int flow = g_frame % 120 * (128 * 16) / 120;
    for (int i = 0; i < CORE_HIGH; i++) {
        GFX_BEGIN = GL_QUAD_STRIP;
        for (int j = 0; j <= CORE_ROUND; j++)
            for (int k = 0; k < 2; k++) {
                const s16* p = g_core_ball[i + k][j];
                GFX_TEX_COORD = (u16)(j * (3 * 128 * 16) / CORE_ROUND) | (u32)(u16)((i + k) * (128 * 16) / CORE_HIGH - flow) << 16;
                glVertex3v16(p[0], p[1], p[2]);
            }
    }
    glPopMatrix(1);

    s32 distance = sqrtf32(dot(to, to));
    s32 nearer = distance > 0 ? divf32(size + (size >> 4), distance) : 4096;         // just before the ball, and smaller to match
    if (nearer < 3300) {
        glPushMatrix();
        m4x3 h = {{4096, 0, 0, 0, 4096, 0, 0, 0, 4096, at.x + mulf32(to.x, nearer), at.y + mulf32(to.y, nearer), at.z + mulf32(to.z, nearer)}};
        glMultMatrix4x3(&h);
        glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(7) | POLY_FOG);
        GFX_TEX_FORMAT = (CORE_AT + CORE_TEXELS) >> 3 | 15 << 16 | 2 << 20 | 2 << 23 | GL_RGB8_A5 << 26;
        GFX_PAL_FORMAT = palette + 2;
        wide = mulf32(wide, 4096 - nearer);
        vec r = {mulf32(g_right.x, wide), mulf32(g_right.y, wide), mulf32(g_right.z, wide)}, u = {mulf32(g_up.x, wide), mulf32(g_up.y, wide), mulf32(g_up.z, wide)};
        static const s8 corner[4][2] = {{-1, 1}, {-1, -1}, {1, -1}, {1, 1}};
        GFX_BEGIN = GL_QUADS;
        for (int k = 0; k < 4; k++) {
            int a = corner[k][0], b = corner[k][1];
            GFX_TEX_COORD = (u16)(a * 512) | (u32)(u16)(b * 512) << 16;
            glVertex3v16(r.x * a + u.x * b, r.y * a + u.y * b, r.z * a + u.z * b);
        }
        glPopMatrix(1);
    }
    glPolyFmt(SOLID);
}

// Points of a detailed model, and the matrix that goes with them
static const void* model_place(const void* points, int point_n, int source_n, const int16_t (*pose)[3], const int32_t m[9], const int32_t o[3]) {
    int s = g_shift;
    if (source_n) {
        static u32 wide[256][2];
        pose = pose_near(pose, source_n);
        // the sums have 4 more fraction bits than the game's points; large figures have fewer, to stay within 16 bits
        s32 most = 0;
        for (int i = 0; i < source_n; i++) for (int k = 0; k < 3; k++) most |= pose[i][k] < 0 ? ~pose[i][k] : pose[i][k];
        int less = 0;
        while (most >> less >= 1536) less++;
        if (!less) points_widen(pose, source_n, wide);
        else for (int i = 0; i < source_n; i++) {
            wide[i][0] = (u16)(pose[i][0] >> less) | (u32)(pose[i][1] >> less) << 16;
            wide[i][1] = (u16)(pose[i][2] >> less);
        }
        sum_points(points, point_n, wide, g_points);
        points = g_points;
        s += 4 - less;
    }
    glPushMatrix();
    int up = s < 0 ? -s : 0; s += up;               // small galaxies have no shift of their own, and the largest figures take five away
#define TURNED(k) (m[k] * (1 << up) >> s)
    m4x3 t = {{TURNED(0), TURNED(3), TURNED(6), TURNED(1), TURNED(4), TURNED(7), TURNED(2), TURNED(5), TURNED(8),
               o[0] * 16 >> g_shift, o[1] * 16 >> g_shift, o[2] * 16 >> g_shift}};
#undef TURNED
    glMultMatrix4x3(&t);
    return points;
}

static int g_faded;
void gx_see_through(int fade) { g_faded = fade; }
void gx_model(int which, int look, uint32_t texture, const int16_t (*pose)[3], const int32_t m[9], const int32_t o[3]) {
    const Model* h = g_models[which];
    const u8* base = (const u8*)h;
    const void* points = model_place(base + h->points, h->point_n, h->source_n, pose, m, o);
    const ModelGroup* g = (const ModelGroup*)(base + h->groups);
    const u32* c = (const u32*)(base + h->corners);
    bool faded = which == GX_LOCAL && g_faded > 0;
    if (faded) glPolyFmt(POLY_ALPHA(31 - g_faded * 2 / 3) | POLY_CULL_BACK | POLY_ID(5) | POLY_FOG);
    int slot = texture ? texture_slot(texture) : -1;
    if (look >= h->look_n) look = 0;
    GFX_PAL_FORMAT = slot >= 0 ? PALETTE_AT >> 4 : g_model_palettes[which] + (look == 2 ? 512 >> 4 : 0);
    for (int i = 0; i < h->group_n; i++, g++) {
        if (g->texture[look] == 0xFFFFFFFF) {                 // not in this look
            for (int k = 0; k < g->strips; k++) c += 1 + *c * 2;
            continue;
        }
        GFX_TEX_FORMAT = slot >= 0 ? SLOT_FORMAT(slot, 0) : g->texture[look] ? g->texture[look] + g_model_texels[which] : 0;
        c = fifo_strips(c, points, g->strips);
    }
    if (faded) glPolyFmt(SOLID);
    glPopMatrix(1);
}

// --- rounder objects made by tools/objects.py, read from the cartridge when first seen and kept like the meshes ----------
typedef struct { u32 bytes; u16 point_n, source_n, group_n, triangles; } Object;   // then points or links, groups, strips
typedef struct { union { struct { u16 texture, holes; }; u32 format; }; u16 strips, palette; } ObjectGroup;
// texels: the figure's own pictures, their size in KB in the low bits; then its groups have a format (with the place in them) and
// a palette. Without them it wears the pictures of the game's figure. middle: a simpler version, or NULL; + 1 if that is lighter than the game's own even far away
typedef struct { const void *figure; const Object *object, *middle; u32 texels; } ObjectEntry;
extern const u32 object_table_n, object_palettes_size;
extern const ObjectEntry object_table[];
extern const u8 object_palettes[];
#define OBJECT_PALETTES_AT 0x4000u       // as in tools/room.py: the level's palettes lie before them, those of the models behind
static u16 g_object_of[1024];            // by figure address: 1 + place in the table
#define OBJECT_HASH(p) ((u32)(p) * 2654435769u >> 22)

static void objects_index(void) {
    static u8 pass[2048] ALIGN(32);
    if (OBJECT_PALETTES_AT + object_palettes_size > MODEL_PALETTES_AT) ds_die("too many palettes of objects");
    vramSetBankE(VRAM_E_LCD);
    for (u32 at = 0; at < object_palettes_size; at += sizeof pass) {
        rom_read(pass, object_palettes + at, sizeof pass);
        DC_FlushRange(pass, sizeof pass);
        dmaCopyWords(3, pass, (u8*)VRAM_E + OBJECT_PALETTES_AT + at, sizeof pass);
    }
    vramSetBankE(VRAM_E_TEX_PALETTE);
    if (object_table_n > 700) ds_die("too many detailed objects");
    memset(g_object_of, 0, sizeof g_object_of);
    for (u32 i = 0; i < object_table_n; i++) {
        u32 k = OBJECT_HASH(object_table[i].figure);
        while (g_object_of[k]) k = (k + 1) & 1023;
        g_object_of[k] = i + 1;
    }
}

#ifdef TEST_MENU
static const GxVersion* g_version;
void gx_version(const GxVersion* v) { g_version = v; }
void gx_version_colours(const void* colours) { rom_read(g_version_colours, colours, sizeof g_version_colours); g_version_moved = true; }
#endif

static const ObjectEntry* object_find(const void* figure) {
#ifdef TEST_MENU
    if (g_version) return g_version->object ? (const ObjectEntry*)g_version : NULL;
#endif
    for (u32 k = OBJECT_HASH(figure); g_object_of[k]; k = (k + 1) & 1023)
        if (object_table[g_object_of[k] - 1].figure == figure) return &object_table[g_object_of[k] - 1];
    return NULL;
}

int gx_has_object(const void* figure) {
    const ObjectEntry* e = object_find(figure);
    return !e ? 0 : (u32)e->middle & 1 ? 3 : e->middle ? 2 : 1;
}

static const Object* object_get(const Object* from) {
    for (Mesh** m = &g_meshes; *m; m = &(*m)->next)
        if ((*m)->key == from) {
            Mesh* hit = *m;
            *m = hit->next; hit->next = g_meshes; g_meshes = hit;
            hit->used = g_frame;
            return (const Object*)hit->corners;
        }
    Object h;
    rom_read(&h, from, sizeof h);
    if (h.point_n > POINTS_MOST || h.source_n > 256) return NULL;
    Mesh* m = gx_alloc(sizeof *m + h.bytes);
    if (!m) return NULL;
    *m = (Mesh){.key = from, .next = g_meshes, .used = g_frame, .variant = 0xFFFF};
    rom_read(m->corners, from, h.bytes);
    g_meshes = m;
    return (const Object*)m->corners;
}

static bool object_draw(const ObjectEntry* e, bool middle, const void* textures, uint32_t texture_count, const int16_t (*pose)[3], bool own_pose, const int32_t m[9], const int32_t o[3]) {
    const Object* h = e ? object_get(middle ? (const Object*)((u32)e->middle & ~3u) : e->object) : NULL;
    if (!h || (!h->source_n && !own_pose)) return false;
    const u8* at = (const u8*)(h + 1);
    const ObjectGroup* g = (const ObjectGroup*)(at + h->point_n * (h->source_n ? 24 : 8));
    const u32* c = (const u32*)(g + h->group_n);
    int own = e->texels ? texture_find(e->texels & ~15u, e->texels & 15) : -1;
    if (e->texels && own < 0) return own == -1;     // its pictures come with the next frame; without room the game's figure does
    const void* points = model_place(at, h->point_n, h->source_n, pose, m, o);
    if (e->texels) {
        for (int i = 0; i < h->group_n; i++, g++) {
            bool clear = g->format >> 30 & 1;           // crystal: what lies behind shows through
            if (clear) glPolyFmt(POLY_ALPHA(17) | POLY_CULL_BACK | POLY_ID(4) | POLY_FOG);
            GFX_TEX_FORMAT = (g->format & ~(1u << 30)) + ((TEX_AT + own * 1024) >> 3);
            GFX_PAL_FORMAT = g->palette;
            c = fifo_strips(c, points, g->strips);
            if (clear) glPolyFmt(SOLID);
        }
        glPopMatrix(1);
        return true;
    }
    GFX_PAL_FORMAT = PALETTE_AT >> 4;
    for (int i = 0; i < h->group_n; i++, g++) {
        u32 texture;
        rom_read(&texture, (const u8*)textures + g->texture * 8, 4);
        int slot = g->texture < texture_count ? texture_slot(texture) : -1;
        if (slot >= 0) {
            GFX_TEX_FORMAT = SLOT_FORMAT(slot, g->holes);
            c = fifo_strips(c, points, g->strips);
        } else for (int k = 0; k < g->strips; k++) c += 1 + *c * 2;
    }
    glPopMatrix(1);
    return true;
}

// Large objects that the game has in pieces: every piece stands for the whole, and the first one draws it for all in that place
bool gx_object(const void* figure, bool middle, const void* textures, uint32_t texture_count, const int16_t (*pose)[3], bool own_pose, const int32_t m[9], const int32_t o[3]) {
    static struct { const Object* object; u32 frame; s32 at[3], turn[9]; bool done; } last[8];
    static u32 next;
    const ObjectEntry* e = object_find(figure);
    if (!e) return false;
    if (!own_pose) return object_draw(e, middle, textures, texture_count, pose, own_pose, m, o);
    for (int i = 0; i < 8; i++)
        if (last[i].object == e->object && last[i].frame == g_frame && !memcmp(last[i].at, o, sizeof last[i].at) && !memcmp(last[i].turn, m, sizeof last[i].turn)) return last[i].done;
    int i = next++ & 7;
    last[i].object = e->object; last[i].frame = g_frame;
    memcpy(last[i].at, o, sizeof last[i].at); memcpy(last[i].turn, m, sizeof last[i].turn);
    return last[i].done = object_draw(e, middle, textures, texture_count, pose, own_pose, m, o);
}

void gx_shadow(const int32_t p[4][3]) {
    glPushMatrix();
    int s = g_shift;
    m4x3 t = {{4096, 0, 0, 0, 4096, 0, 0, 0, 4096, p[0][0] * 16 >> s, p[0][1] * 16 >> s, p[0][2] * 16 >> s}};
    glMultMatrix4x3(&t);
    glPolyFmt(POLY_ALPHA(14) | POLY_CULL_NONE | POLY_ID(1) | POLY_FOG);
    GFX_COLOR = 0; GFX_TEX_FORMAT = 0;
    // an octagon: the corners of the square cut off
    vec a = {(p[1][0] - p[0][0]) * 16 >> s, (p[1][1] - p[0][1]) * 16 >> s, (p[1][2] - p[0][2]) * 16 >> s};
    vec b = {(p[3][0] - p[0][0]) * 16 >> s, (p[3][1] - p[0][1]) * 16 >> s, (p[3][2] - p[0][2]) * 16 >> s};
    static const u8 ring[8][2] = {{75, 0}, {181, 0}, {255, 75}, {255, 181}, {181, 255}, {75, 255}, {0, 181}, {0, 75}};
    static const u8 order[3][4] = {{0, 1, 2, 7}, {7, 2, 3, 6}, {6, 3, 4, 5}};
    GFX_BEGIN = GL_QUADS;
    for (int q = 0; q < 3; q++)
        for (int k = 0; k < 4; k++) {
            const u8* r = ring[order[q][k]];
            glVertex3v16((a.x * r[0] + b.x * r[1]) >> 8, (a.y * r[0] + b.y * r[1]) >> 8, (a.z * r[0] + b.z * r[1]) >> 8);
        }
    glPolyFmt(SOLID);
    glPopMatrix(1);
}

// Plain shapes in world coordinates, sent like level vertices
static void shape_begin(uint16_t colour, u32 format, int kind) {
    glPushMatrix();
    glScalef32(inttof32(16), inttof32(16), inttof32(16));
    glPolyFmt(format | POLY_FOG);
    GFX_TEX_FORMAT = 0; GFX_COLOR = colour;
    GFX_BEGIN = kind;
}
static void shape_point(const int32_t p[3]) { glVertex3v16(p[0] >> g_shift, p[1] >> g_shift, p[2] >> g_shift); }
static void shape_end(void) { glPolyFmt(SOLID); glPopMatrix(1); }

void gx_fan(const int32_t (*p)[3], int count, uint16_t colour, int alpha, bool both) {
    shape_begin(colour, POLY_ALPHA(alpha) | (both ? POLY_CULL_NONE : POLY_CULL_BACK) | POLY_ID(alpha < 31 ? 2 : 0), GL_TRIANGLES);
    for (int i = 1; i + 1 < count; i++) { shape_point(p[0]); shape_point(p[i]); shape_point(p[i + 1]); }
    shape_end();
}

void gx_line(const int32_t a[3], const int32_t b[3], uint16_t colour) {
    shape_begin(colour, POLY_ALPHA(31) | POLY_CULL_NONE, GL_TRIANGLES);
    shape_point(a); shape_point(b); shape_point(b);
    shape_end();
}

void gx_flame(const DsFlame* f, const int32_t c[3], int half_x, int half_y) {
    if (f->alpha < 8 || f->width > 64) return;
    u8 look[8] = {f->light[0], f->light[1], f->light[2], f->dark[0], f->dark[1], f->dark[2], f->additive, 1};
    int known = 0;
    while (known < g_ramp_n && memcmp(g_ramp_look[known], look, 8)) known++;
    if (known == RAMPS) {                      // none left: the most similar one
        int best = 1 << 30;
        for (int i = 0; i < RAMPS; i++) {
            if (!g_ramp_look[i][7] || g_ramp_look[i][6] != look[6]) continue;
            int off = 0;
            for (int k = 0; k < 6; k++) off += abs(g_ramp_look[i][k] - look[k]);
            if (off < best) { best = off; known = i; }
        }
        if (known == RAMPS) return;
    }
    g_glow_size[0] = f->width; g_glow_size[1] = f->height;
    int slot = f->ready ? texture_find((u32)f->rgba, 4) : texture_slot((u32)f->rgba | (f->additive ? TEX_LIGHT : TEX_GLOW));   // ready: 64 x 64, as the hardware has it
    if (slot < 0) return;
    u16* ramp = g_ramp[known];
    if (known == g_ramp_n) { memcpy(g_ramp_look[g_ramp_n++], look, 8); for (int i = 0; i < 32; i++) {
        int v[3];
        for (int k = 0; k < 3; k++) v[k] = (f->dark[k] * (31 - i) + f->light[k] * i) / (31 * 8);
        int top = v[0] > v[1] ? v[0] : v[1];
        if (v[2] > top) top = v[2];
        if (f->additive && top) for (int k = 0; k < 3; k++) v[k] = v[k] * 31 / top;
        ramp[i] = RGB15(v[0], v[1], v[2]);
    } }
    glPushMatrix();
    int s = g_shift, larger = 0, wide = f->ready;
    while ((half_x + half_y) * 16 >> s > 32000) { half_x >>= 1; half_y >>= 1; larger++; }      // its corners would not fit into 16 bits
    m4x3 t = {{4096 << larger, 0, 0, 0, 4096 << larger, 0, 0, 0, 4096 << larger, c[0] * 16 >> s, c[1] * 16 >> s, c[2] * 16 >> s}};
    glMultMatrix4x3(&t);
    glPolyFmt(POLY_ALPHA(f->alpha >> 3) | POLY_CULL_NONE | POLY_ID(8 + g_flame_n++ % 48) | POLY_FOG);
    GFX_COLOR = 0x7FFF;
    GFX_TEX_FORMAT = (TEX_AT + slot * 1024) >> 3 | (2 + wide) << 20 | (2 + wide) << 23 | GL_RGB32_A3 << 26;
    GFX_PAL_FORMAT = (RAMPS_AT + known * 64) >> 4;
    vec r = {g_right.x * half_x >> 8 >> s, g_right.y * half_x >> 8 >> s, g_right.z * half_x >> 8 >> s};
    vec u = {g_up.x * half_y >> 8 >> s, g_up.y * half_y >> 8 >> s, g_up.z * half_y >> 8 >> s};
    GFX_BEGIN = GL_QUADS;
    static const s8 corner[4][2] = {{-1, 1}, {-1, -1}, {1, -1}, {1, 1}};
    for (int k = 0; k < 4; k++) {
        int a = corner[k][0], b = corner[k][1];
        GFX_TEX_COORD = (a > 0 ? 512 << wide : 0) | (b < 0 ? 512 << wide : 0) << 16;
        glVertex3v16(r.x * a + u.x * b, r.y * a + u.y * b, r.z * a + u.z * b);
    }
    glPolyFmt(SOLID);
    glPopMatrix(1);
}

// Picture and colours of a card where the hardware has them: 0 if there is no room
static bool card_look(const uint8_t* picture, const uint16_t* colours, int* slot, int* known) {
    u8 look[8] = {0, 0, 0, 0, 2, 0, 0, 1};             // the colours themselves are the mark
    u32 mark = (u32)colours; memcpy(look, &mark, 4);
    *known = 0; *slot = texture_find((u32)picture, 4);
    while (*known < g_ramp_n && memcmp(g_ramp_look[*known], look, 8)) ++*known;
    if (*slot < 0 || *known == RAMPS) return false;
    if (*known == g_ramp_n) { memcpy(g_ramp_look[g_ramp_n++], look, 8); rom_read(g_ramp[*known], colours, 64); }
    return true;
}
void gx_card(const uint8_t* picture, const uint16_t* colours, const int32_t c[3], int half, int cosine, int sine) {
    int slot, known;
    if (!card_look(picture, colours, &slot, &known)) return;
    glPushMatrix();
    int s = g_shift, larger = 0;
    while (half * 24 >> s > 32000) { half >>= 1; larger++; }      // its corners would not fit into 16 bits
    m4x3 t = {{4096 << larger, 0, 0, 0, 4096 << larger, 0, 0, 0, 4096 << larger, c[0] * 16 >> s, c[1] * 16 >> s, c[2] * 16 >> s}};
    glMultMatrix4x3(&t);
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(8 + g_flame_n++ % 48) | POLY_FOG);
    GFX_COLOR = 0x7FFF;
    GFX_TEX_FORMAT = (TEX_AT + slot * 1024) >> 3 | 3 << 20 | 3 << 23 | GL_RGB32_A3 << 26;
    GFX_PAL_FORMAT = (RAMPS_AT + known * 64) >> 4;
    GFX_BEGIN = GL_QUADS;
    static const s8 corner[4][2] = {{-1, 1}, {-1, -1}, {1, -1}, {1, 1}};
    for (int k = 0; k < 4; k++) {
        int a = corner[k][0], b = corner[k][1], x = (a * cosine - b * sine) / 16 * half / 1024, y = (a * sine + b * cosine) / 16 * half / 1024;
        GFX_TEX_COORD = (a > 0 ? 1024 : 0) | (b < 0 ? 1024 : 0) << 16;
        glVertex3v16((g_right.x * x + g_up.x * y) >> 8 >> s, (g_right.y * x + g_up.y * y) >> 8 >> s, (g_right.z * x + g_up.z * y) >> 8 >> s);
    }
    glPolyFmt(SOLID);
    glPopMatrix(1);
}

void gx_cloth(const uint8_t* picture, const uint16_t* colours, const int32_t c[3], const int16_t (*at)[3], const uint8_t* light, int wide, int high) {
    int slot, known, s = g_shift;
    if (!card_look(picture, colours, &slot, &known)) return;
    glPushMatrix();
    m4x3 t = {{4096, 0, 0, 0, 4096, 0, 0, 0, 4096, c[0] * 16 >> s, c[1] * 16 >> s, c[2] * 16 >> s}};
    glMultMatrix4x3(&t);
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(8 + g_flame_n++ % 48) | POLY_FOG);
    GFX_TEX_FORMAT = (TEX_AT + slot * 1024) >> 3 | 3 << 20 | 3 << 23 | GL_RGB32_A3 << 26;
    GFX_PAL_FORMAT = (RAMPS_AT + known * 64) >> 4;
    for (int row = 0; row + 1 < high; row++) {
        GFX_BEGIN = GL_QUAD_STRIP;
        for (int k = 0; k < wide * 2; k++) {
            int p = (row + (k & 1)) * wide + (k >> 1);
            GFX_COLOR = light[p] * 0x421;
            GFX_TEX_COORD = (k >> 1) * 1023 / (wide - 1) | ((row + (k & 1)) * 1023 / (high - 1)) << 16;
            glVertex3v16(at[p][0] * 16 >> s, at[p][1] * 16 >> s, at[p][2] * 16 >> s);
        }
    }
    glPolyFmt(SOLID);
    glPopMatrix(1);
}

// --- level --------------------------------------------------------------------------------------------------------------
void gx_stage_drop(void) { free(g_file); g_file = NULL; g_level = NULL; }
bool gx_stage_load(int index) {
    char path[64];
    gx_stage_drop();
    if (!stages[index].name) return false;
    siprintf(path, "nitro:/stages/%s.bin", stages[index].name);
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    Level h;
    if (fread(&h, 1, sizeof h, f) != sizeof h || memcmp(h.magic, "SMG3", 4)) ds_die("bad level file %s", path);
    g_file = gx_alloc(h.palettes);     // the geometry stays, textures only pass through
    if (!g_file) ds_die("no memory for level geometry: %lu KB", h.palettes >> 10);
    fseek(f, 0, SEEK_SET);
    if (fread(g_file, 1, h.palettes, f) != h.palettes) ds_die("short read in %s", path);
    fseek(f, h.palettes, SEEK_SET);
    g_level = (const Level*)g_file;
    for (int k = 0; k < 2; k++) if ((h.part[k].segments - h.part[k].leaves) / 2 > sizeof g_leaf_bucket) ds_die("too many leaves");
    g_level_texels = h.texel_bytes;
    if (h.texel_bytes > g_local_texels || h.palette_bytes > OBJECT_PALETTES_AT) ds_die("level textures too large");
    static u8 pass[4096] ALIGN(32);
    ds_wait_vblank();
    REG_MASTER_BRIGHT = 0x8010;        // black until the new level's first picture: the old one is losing its textures
    vramSetBankA(VRAM_A_LCD); vramSetBankB(VRAM_B_LCD); vramSetBankE(VRAM_E_LCD);
    for (u32 part = 0; part < 2; part++) {
        u8* to = part ? (u8*)VRAM_A : (u8*)VRAM_E;
        for (u32 left = part ? h.texel_bytes : h.palette_bytes; left;) {
            u32 n = left < sizeof pass ? left : sizeof pass;
            if (fread(pass, 1, n, f) != n) ds_die("short read in %s", path);
            DC_FlushRange(pass, sizeof pass);
            dmaCopyWords(3, pass, to, (n + 3) & ~3u);
            to += n; left -= n;
        }
    }
    fclose(f);
    vramSetBankA(VRAM_A_TEXTURE_SLOT0); vramSetBankB(VRAM_B_TEXTURE_SLOT1); vramSetBankE(VRAM_E_TEX_PALETTE);
    g_cut = g_cut_least = stages[index].cut; g_reach = 160; g_fine = 256; g_water = stages[index].water;
    return true;
}

// A tree walk: depth first, because most branches lie beyond the cut or behind the camera, then the sides of the view,
// which need no more tests below a branch that is completely inside.
ITCM_CODE __attribute__((target("arm"), optimize("O3"), noinline)) int gx_stage_collect(bool far, uint16_t* leaves, int limit) {
    if (!g_level) return 0;
    const Chunk* first = (const Chunk*)(g_file + g_level->part[far].chunks);
    const Chunk *c = first, *end = first + g_level->chunk_n[far], *inside = first;
    int count = 0;
    s32 cut = g_fight == 1 && g_cut > 5000 >> g_shift ? 5000 >> g_shift : g_cut, far_most = g_fight == 1 || g_fight == 2 ? 18000 >> g_shift : 1 << 28;
    s32 only = g_only_reach, only_x = g_only[0], only_y = g_only[1], only_z = g_only[2];
    if (only) { if (far) return 0; cut = 1 << 24; }
    s32 fx = g_front.x >> 2, fy = g_front.y >> 2, fz = g_front.z >> 2, afx = abs(fx), afy = abs(fy), afz = abs(fz);
    s32 rx = g_right.x >> 2, ry = g_right.y >> 2, rz = g_right.z >> 2, arx = abs(rx), ary = abs(ry), arz = abs(rz);
    s32 ux = g_up.x >> 2, uy = g_up.y >> 2, uz = g_up.z >> 2, aux = abs(ux), auy = abs(uy), auz = abs(uz);
    s32 ox = g_eye.x >> 4, oy = g_eye.y >> 4, oz = g_eye.z >> 4, tan_x = g_tan_x, tan_y = g_tan_y;
    while (c < end) {
        s32 mx = c->middle[0] - ox, my = c->middle[1] - oy, mz = c->middle[2] - oz, ex = c->half[0], ey = c->half[1], e3 = c->half[2];
        s32 z = (fx * mx + fy * my + fz * mz) >> 10, ez = (afx * ex + afy * ey + afz * e3) >> 10;
        if (z + ez < 0 || (far ? z + ez < cut || z - ez > far_most : z - ez > cut)) { c = first + c->skip; continue; }
        if (only && (abs(c->middle[0] - only_x) - ex > only || abs(c->middle[1] - only_y) - ey > only || abs(c->middle[2] - only_z) - e3 > only)) { c = first + c->skip; continue; }
        if (c >= inside) {               // the sides of the view: how far off its middle line, against its width at that depth
            s32 off = abs(rx * mx + ry * my + rz * mz) >> 10, slack = ((arx * ex + ary * ey + arz * e3) >> 10) + (ez * tan_x >> 10) + 2;
            s32 wide = z * tan_x >> 10;
            if (off > wide + slack) { c = first + c->skip; continue; }
            bool all = off <= wide - slack;
            off = abs(ux * mx + uy * my + uz * mz) >> 10; slack = ((aux * ex + auy * ey + auz * e3) >> 10) + (ez * tan_y >> 10) + 2;
            wide = z * tan_y >> 10;
            if (off > wide + slack) { c = first + c->skip; continue; }
            if (all && off <= wide - slack) inside = first + c->skip;
        }
        if (c->leaf != LEAF_NONE && (!far || z > cut) && count < limit) {
            s32 b = (z - ez) >> 6;
            g_leaf_bucket[c->leaf] = b < 0 ? 0 : b >= BUCKETS ? BUCKETS - 1 : b;
            leaves[count++] = c->leaf;
        }
        c++;
    }
    return count;
}

void gx_stage_queue(bool far, const uint16_t* leaves, int count, int mission, int32_t time) {
    if (!g_level) return;
    const u16* first = (const u16*)(g_file + g_level->part[far].leaves);
    const Segment* segments = (const Segment*)(g_file + g_level->part[far].segments);
    const u32* lists = (const u32*)(g_file + g_level->part[far].lists);
    u32 other = mission ? 1u << (mission - 1) : 0;
    for (int k = 0; k < 4; k++)
        for (int i = 0; i < 2; i++) g_scroll[k][i] = (s32)(((s64)g_level->scroll[k][i] * time >> 8) % 65536) >> 4;
    for (int i = 0; i < count; i++) {
        u32 l = leaves[i];
        for (const Segment *s = segments + first[l], *end = segments + first[l + 1]; s < end; s++) {
            if (!s->words || (s->missions && !(s->missions & other)) || g_drawn_n == MAX_DRAWN) continue;
            u16* b = &g_bucket[g_leaf_bucket[l]];
            g_drawn[g_drawn_n].list = lists + s->first; g_drawn[g_drawn_n].words = s->words;
            g_drawn[g_drawn_n].kind = s->kind & SEG_SCROLL; g_drawn[g_drawn_n].far = far;
            g_drawn[g_drawn_n].next = *b;
            *b = g_drawn_n++;
        }
    }
}

void gx_stage_hide_glass(const int32_t centre[3], int radius) {
    if (!g_level) return;
    for (int far = 0; far < 2; far++) {
        const Chunk* c = (const Chunk*)(g_file + g_level->part[far].chunks);
        const u16* first = (const u16*)(g_file + g_level->part[far].leaves);
        Segment* segments = (Segment*)(g_file + g_level->part[far].segments);
        for (u32 i = 0; i < g_level->chunk_n[far]; i++) {
            if (c[i].leaf == LEAF_NONE) continue;
            s64 d = 0;
            for (int k = 0; k < 3; k++) { s32 e = (c[i].middle[k] << g_level->shift[far]) - centre[k]; d += (s64)e * e; }
            if (d > (s64)radius * radius) continue;
            for (u32 s = first[c[i].leaf]; s < first[c[i].leaf + 1]; s++) if (segments[s].kind & SEG_GLASS) segments[s].words = 0;
        }
    }
}

static int g_water_now = -2;
void gx_water(int density) {
    if (density == g_water_now) return;
    g_water_now = density;
    if (density) glEnable(GL_FOG); else glDisable(GL_FOG);
    if (density < 0) glFogColor(5, 12, 20, 31); else glFogColor(0, 0, 16, 31);
    for (int i = 0; i < 32; i++) glFogDensity(i, density < 0 ? 46 : density);
    // The background is clear so that the sky layer shows. Dimming goes over it too: fog gives the background its own alpha.
    if (density < 0) GFX_CLEAR_COLOR = RGB15(4, 9, 16) | 31 << 16 | 63 << 24;
    else GFX_CLEAR_COLOR = RGB15(0, 0, 16) | (density ? 1 << 15 : 0) | 63 << 24;
}

void gx_view(const int32_t eye[3], const int32_t front14[3], const int32_t up14[3], int shift, int lens) {
    g_shift = shift;
    g_tan_x = (1 << 20) / lens; g_tan_y = g_tan_x * 3 / 4;
    const s32 near = 410 >> g_shift, far = 200 << 12;          // 26 units in every level, however widely it is spread out
    m4x4 p = {{lens * 4, 0, 0, 0, 0, lens * 16 / 3, 0, 0, 0, 0, -divf32(far + near, far - near), -4096, 0, 0, -divf32(2 * mulf32(far, near), far - near), 0}};
    glMatrixMode(GL_PROJECTION);
    glLoadMatrix4x4(&p);
    g_eye = (vec){eye[0] * 16 >> shift, eye[1] * 16 >> shift, eye[2] * 16 >> shift};
    g_front = unit((vec){front14[0] >> 2, front14[1] >> 2, front14[2] >> 2});
    g_right = unit(cross(g_front, (vec){up14[0] >> 2, up14[1] >> 2, up14[2] >> 2}));
    g_up = cross(g_right, g_front);
    m4x3 m = {{g_right.x, g_up.x, -g_front.x, g_right.y, g_up.y, -g_front.y, g_right.z, g_up.z, -g_front.z,
               -dot(g_eye, g_right), -dot(g_eye, g_up), dot(g_eye, g_front)}};
    glMatrixMode(GL_MODELVIEW);
    glLoadMatrix4x3(&m);
    glPolyFmt(SOLID);
    memset(g_bucket, 0xFF, sizeof g_bucket);
    g_drawn_n = 0;
}

void gx_stuck(void) { ds_die("3D hardware stuck\nstatus %08lx control %04x\npolygons %d vertices %d", (u32)GFX_STATUS, GFX_CONTROL, GFX_POLYGON_RAM_USAGE, GFX_VERTEX_RAM_USAGE); }

// The level's pieces, nearest first, so an overflow only loses the distance. What has been sent leaves its bucket
static void scenery_send(u32 polygons, u32 vertices) {
    glPushMatrix();
    glScalef32(inttof32(16), inttof32(16), inttof32(16));
    for (int k = 0; k < BUCKETS; k++)
        for (int i; (i = g_bucket[k]) != 0xFFFF; g_bucket[k] = g_drawn[i].next) {
            if (GFX_POLYGON_RAM_USAGE >= polygons || GFX_VERTEX_RAM_USAGE >= vertices) goto full;    // the rest would be thrown away
            int scroll = g_drawn[i].kind;
            if (scroll) {
                const s32* d = g_scroll[scroll - 1];
                m4x4 m = {{4096, 0, 0, 0, 0, 4096, 0, 0, 0, 0, 0, 0, d[0] << 12 >> g_drawn[i].far, d[1] << 12 >> g_drawn[i].far, 0, 0}};
                glMatrixMode(GL_TEXTURE);
                glLoadMatrix4x4(&m);
                glMatrixMode(GL_MODELVIEW);
                if (g_water < 31) glPolyFmt(POLY_ALPHA(g_water) | POLY_CULL_BACK | POLY_ID(2) | POLY_FOG);
            }
            fifo_words(g_drawn[i].list, g_drawn[i].words);
            if (scroll && g_water < 31) glPolyFmt(SOLID);
        }
full:
    glPopMatrix(1);
}

// The ground nearest to the eye goes before all figures: however many there are, Mario never stands on nothing
void gx_ground_first(void) { scenery_send(g_fine < 256 || g_stat_polys > 1900 ? 420 : 0, 1500); }
bool gx_crowded(void) { return GFX_POLYGON_RAM_USAGE > 1560 || GFX_VERTEX_RAM_USAGE > 4700; }

void gx_frame_end(void) {
    scenery_send(2047, 6140);
    STAT(4);
    for (u32 t = ds_ticks(); GFX_STATUS & BIT(27);) if (ds_ticks() - t > 33514 * 500) gx_stuck();
    STAT(5);
    extern u32 g_stat_polys, g_stat_verts;
    g_stat_polys = GFX_POLYGON_RAM_USAGE; g_stat_verts = GFX_VERTEX_RAM_USAGE;
    glFlush(GL_WBUFFERING);
}

static bool g_tight;
static u32 g_saved;
bool gx_simpler(int saves) {
    if (g_tight) g_saved += saves;
    return g_tight;
}

// The limits are 2048 polygons, 6144 vertices and 560000 ticks. Growing slowly inside a wide margin keeps it from swinging.
// Under pressure the level gives way first, down to its own least distance, then the distance
// objects are drawn to, then the level once more.
void gx_tune(uint32_t ticks) {
    extern u32 g_stat_polys, g_stat_verts, g_stat_cut, g_stat_over;
    bool over = g_stat_polys > 2000 || g_stat_verts > 6000;
    bool tight = g_stat_polys + g_saved > 1840 || g_stat_verts + g_saved * 2 > 5500, first = tight && !g_tight;    // with what they save, or they would flicker
    g_tight = tight; g_saved = 0;
    if (first) return;                     // all else gives way only if that was not enough
    if (over) g_stat_over++;
    // Enemies and what they throw matter most: the distance gives way first, then how far objects are seen, and only then their detail.
    // Time alone (more than 60 pictures a second allow) takes no more than what the scenery had gained; all else only from 30 a second on
    if (over || g_stat_polys > 1900 || g_stat_verts > 5650 || ticks > 1040000) {
        if (g_cut > g_cut_least * 5 / 8) g_cut -= g_cut >> (over ? 2 : 5);
        else if (g_reach > REACH_LEAST) g_reach -= over ? 16 : 2;
        else if (g_fine > 0) g_fine -= over ? 24 : 4;
    } else if (ticks > (g_fight == 3 ? 900000 : 460000)) {
        if (g_cut > g_cut_least) g_cut -= g_cut >> 5;
    } else if (g_stat_polys < 1760 && g_stat_verts < 5250 && ticks < (g_fight == 3 ? 850000 : 400000)) {
        if (g_fine < 256) g_fine += 4;
        else if (g_cut < g_cut_least) g_cut += g_cut >> 6;
        else {                             // quickly while there is plenty of room, as after a level change
            bool room = g_stat_polys < 1300 && g_stat_verts < 3900 && ticks < 330000;
            if (g_reach < 256) g_reach += room ? 8 : 1;
            if (g_reach >= 256 || room) g_cut += g_cut >> (room ? 4 : 6);
        }
    }
    g_cut = g_cut < g_cut_least * 5 / 8 ? g_cut_least * 5 / 8 : g_cut > CUT_MOST ? CUT_MOST : g_cut;
    g_reach = g_reach < REACH_LEAST ? REACH_LEAST : g_reach > 256 ? 256 : g_reach;
    g_fine = g_fine < 0 ? 0 : g_fine > 256 ? 256 : g_fine;
    g_stat_cut = g_cut;
}

int gx_reach(void) { return g_reach; }
void gx_near(int fight) { g_fight = fight; }
void gx_only(const int32_t middle[3], int radius) {
    g_only_reach = middle && g_level ? radius >> g_level->shift[0] : 0;
    if (g_only_reach) for (int k = 0; k < 3; k++) g_only[k] = middle[k] >> g_level->shift[0];
}
int gx_fine(void) { return g_fine; }

void gx_init(void) {
    objects_index();
    extern const u16 game_palette[256];
    static u16 palette[256] ALIGN(32);
    glInit();
    glEnable(GL_TEXTURE_2D | GL_ANTIALIAS | GL_BLEND);
    glClearPolyID(63); glClearDepth(0x7FFF); glViewport(0, 0, 255, 191);
    glFogShift(5); glFogOffset(0);
    g_water_now = -2; gx_water(0);              // also after the title, which had it otherwise
    memcpy(palette, game_palette, sizeof palette);
    for (int i = 0; i < 256; i++) g_dark[i] = (palette[i] & 31) + (palette[i] >> 5 & 31) + (palette[i] >> 10 & 31) < 9;
    DC_FlushRange(palette, sizeof palette);
    vramSetBankE(VRAM_E_LCD);
    dmaCopyWords(3, palette, (u8*)VRAM_E + PALETTE_AT, sizeof palette);
    vramSetBankE(VRAM_E_TEX_PALETTE);
    vramSetBankD(VRAM_D_TEXTURE_SLOT3);
    memset(g_tex_of, 0, sizeof g_tex_of); g_staged_n = g_ramp_n = 0; g_core_drawn = false;      // the title had that memory
}
