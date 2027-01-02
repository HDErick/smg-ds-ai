// Rings of water: bands that wind through the air in a trough of their own, along a path from the disc (rides_gen.h).
// Rays swim in them (surf.c), and so can Mario. The waves are the original's: two sines, one of them slanted.
typedef struct { v3 at; int16_t side[3], up[3], half; } RingRow;       // one every RING_STEP units; side: to the right of the path
typedef struct { const RingCourse* course; RingRow* rows; int count; int32_t water, inside, outside; } Ring;       // how far its pictures go per row, in 1/256
typedef struct {
    int ring, row;
    fx part, across, half, depth, wave;  // part: way from this row to the next. depth: how far below the surface, less than 0 above it
    v3 surface, normal, way;
} RingSpot;
#define RINGS_MOST 2
#define RING_FINE 15                     // rows on either side of the player that have waves
static Ring g_ring[RINGS_MOST];
static int g_ring_n;
static int16_t g_ring_near[RINGS_MOST];  // the row next to the player

static int ring_number(const Ring* r, int i){                 // no more than two laps ahead, so that nothing has to be divided
    if(!r->course->closed) return fx_clamp(i, 0, r->count - 1);
    while(i < 0) i += r->count;
    while(i >= r->count) i -= r->count;
    return i;
}
static RingRow* ring_row(const Ring* r, int i){ return &r->rows[ring_number(r, i)]; }
static void ocean_ring_load(void){                            // once the level and its gravity are there
    g_ring_n = 0;
    for(unsigned c = 0; c < sizeof ring_courses / sizeof ring_courses[0]; c++){
        const RingCourse* course = &ring_courses[c];
        if(course->stage != g_game.stage_index || g_ring_n == RINGS_MOST) continue;
        Ring* r = &g_ring[g_ring_n];
        r->course = course;
        r->count = course->count;
        int lap = r->count * RING_STEP;                       // a whole number of times around, or there would be a seam
        r->water = (int32_t)((int64_t)fx_max(lap * 2 / 16384, 1) * 16384 * 256 / r->count);                       // 2048 units; far away, 8192
        r->inside = (int32_t)((int64_t)fx_max(lap / 2048, 1) * 2048 * 256 / r->count);
        r->outside = (int32_t)((int64_t)fx_max(lap / 8192, 1) * 2048 * 256 / r->count);
        r->rows = level_alloc(course->count * sizeof(RingRow));
        for(int i = 0; i < r->count; i++){
            const int16_t* p = ring_points[course->first + i];
            r->rows[i].at = V3(course->at[0] + p[0], course->at[1] + p[1], course->at[2] + p[2]);
            r->rows[i].half = p[3];
        }
        v3 up = V3(0, 0, N14_ONE), side = V3(N14_ONE, 0, 0);
        for(int i = 0; i < r->count; i++){
            RingRow* row = &r->rows[i];
            v3 way = v3_direction14(v3_sub(ring_row(r, i + 1)->at, ring_row(r, i - 1)->at), V3(0, N14_ONE, 0));
            up = gravity_up_at(row->at, up);
            side = v3_direction14(v3_cross14(way, up), side);
            v3 above = v3_direction14(v3_cross14(side, way), up);
            row->side[0] = (int16_t)side.x; row->side[1] = (int16_t)side.y; row->side[2] = (int16_t)side.z;
            row->up[0] = (int16_t)above.x; row->up[1] = (int16_t)above.y; row->up[2] = (int16_t)above.z;
        }
        g_ring_near[g_ring_n++] = 0;
    }
}

// Height of the waves at a place of the ring, and how steep they are there (of 16384)
static fx ring_wave(const Ring* r, fx along, fx across, fx half, int32_t* steep_across, int32_t* steep_along){
    int kind = r->course->kind, h1 = kind <= 0 ? 80 : kind == 2 ? 20 : 50, h2 = kind <= 0 ? 100 : kind == 2 ? 30 : 80;
    int32_t calm = (half - fx_abs(across)) * 7 * 128 / half;  // flat at the edge
    calm = fx_clamp(calm, 0, 256);
    fx a = (fx)(((int64_t)across * 197 + (int64_t)along * 20 - (int64_t)g_game.tick * 2621) >> 8), b = (fx)(((int64_t)along * 164 - (int64_t)g_game.tick * 3932) >> 8);
    a %= FX_TAU; b %= FX_TAU;
    if(steep_across) *steep_across = calm * h1 * fx_cos(a) / 256 * 49 / 256;             // 0.003 of 16384
    if(steep_along) *steep_along = calm * (h1 * fx_cos(a) / 10 + h2 * fx_cos(b)) / 256 * 41 / 256;
    return calm * (h1 * fx_sin(a) + h2 * fx_sin(b)) / 65536;
}

static int32_t ring_far(const RingRow* row, v3 p){           // squared, in units of 16
    int32_t x = (row->at.x - p.x) >> 4, y = (row->at.y - p.y) >> 4, z = (row->at.z - p.z) >> 4;
    if(fx_abs(x) > 16000 || fx_abs(y) > 16000 || fx_abs(z) > 16000) return INT32_MAX;
    return x * x + y * y + z * z;
}
static int ring_nearest(const Ring* r, v3 p, int hint, int32_t* far){
    int best = 0;
    *far = INT32_MAX;
    if(hint < 0)
        for(int i = 0; i < r->count; i += 4){                 // every fourth first: they are closer together than the ring is wide
            int32_t d = ring_far(&r->rows[i], p);
            if(d < *far){ *far = d; best = i; }
        }
    else best = hint;
    for(int i = best - 4, end = best + 4; i <= end; i++){
        int k = ring_number(r, i);
        int32_t d = ring_far(&r->rows[k], p);
        if(d < *far){ *far = d; best = k; }
    }
    return best;
}
// Where a place is in the ring next to it. True: in the water. hint: a spot close by, if one is known
static bool ring_spot(v3 p, RingSpot* s, const RingSpot* hint){
    int32_t least = INT32_MAX;
    s->ring = -1;
    for(int k = 0; k < g_ring_n; k++){
        if(hint && hint->ring >= 0 && hint->ring != k) continue;
        int32_t far;
        int i = ring_nearest(&g_ring[k], p, hint && hint->ring == k ? hint->row : -1, &far);
        if(far < least){ least = far; s->ring = k; s->row = i; }
    }
    if(s->ring < 0) return false;
    const Ring* r = &g_ring[s->ring];
    const RingRow *a = &r->rows[s->row], *b = ring_row(r, s->row + 1);
    v3 way = v3_direction14(v3_sub(b->at, a->at), V3(0, N14_ONE, 0));
    fx on = v3_dot14(v3_sub(p, a->at), way);
    if(on < 0 && (r->course->closed || s->row)){              // it lies between the row before and this one
        s->row = r->course->closed ? (s->row + r->count - 1) % r->count : s->row - 1;
        b = a;
        a = &r->rows[s->row];
        way = v3_direction14(v3_sub(b->at, a->at), way);
        on = v3_dot14(v3_sub(p, a->at), way);
    }
    fx length = fx_max(v3_length_exact(v3_sub(b->at, a->at)), 1);
    int32_t t = fx_clamp((int64_t)on * N14_ONE / length, 0, N14_ONE);
    v3 up = v3_direction14(v3_blend14(v3_from_i16(a->up), v3_from_i16(b->up), t), v3_from_i16(a->up));
    v3 side = v3_direction14(v3_cross14(way, up), v3_from_i16(a->side)), middle = v3_add(a->at, v3_scale14(v3_sub(b->at, a->at), t)), d = v3_sub(p, middle);
    s->way = way;
    s->part = on;
    s->across = v3_dot14(d, side);
    s->half = a->half + (b->half - a->half) * t / N14_ONE;
    int32_t steep[2];
    fx wave = ring_wave(r, s->row * RING_STEP + on, s->across, s->half, &steep[0], &steep[1]);
    s->normal = v3_direction14(v3_sub(up, v3_add(v3_scale14(side, steep[0]), v3_scale14(way, steep[1]))), up);
    s->wave = wave;
    s->depth = wave - v3_dot14(d, up);
    s->surface = v3_add(p, v3_scale14(up, s->depth));
    return s->depth >= 0 && s->depth < s->half + FX(100) && fx_abs(s->across) < s->half && on >= -FX(200) && on <= length + FX(200);
}
static const OceanBall* ocean_ball(void){
    for(unsigned i = 0; i < sizeof ocean_balls / sizeof *ocean_balls; i++) if(ocean_balls[i].stage == g_game.stage_index) return &ocean_balls[i];
    return NULL;
}
static bool ocean_ring_water(v3 p, WaterSample* sample){     // for water_query_raw in water.c
    const OceanBall* ball = ocean_ball();
    if(ball){
        v3 middle = V3(ball->at[0], ball->at[1], ball->at[2]), d = v3_sub(p, middle);
        if(fx_abs(d.x) > ball->radius || fx_abs(d.y) > ball->radius || fx_abs(d.z) > ball->radius) return false;
        v3 out = v3_direction14(d, V3(0, 0, N14_ONE));
        fx depth = ball->radius - v3_length_exact(d);
        if(depth < 0) return false;
        if(sample) *sample = (WaterSample){v3_add(middle, v3_scale14(out, ball->radius)), out, depth, false};
        return true;
    }
    RingSpot s;
    if(!g_ring_n || g_ring[0].course->stage != g_game.stage_index || !ring_spot(p, &s, NULL)) return false;
    if(sample) *sample = (WaterSample){s.surface, s.normal, s.depth, false};
    return true;
}

// --- drawing ------------------------------------------------------------------------------------------------------------------
#define RING_ACROSS 6                    // points from edge to edge next to the player
#define RING_ROUND 5                     // points around the trough there
typedef struct { GxRingPoint water[RING_ACROSS], low[RING_ACROSS], pipe[RING_ROUND], pipe_low[RING_ROUND]; int waters, rounds, row, off; bool seen, made; } RingCut;

// The edges of the picture. There are hundreds of places to look at, so what is the same for all of them is worked out once
static struct { v3 n; int32_t length, at; } g_ring_edge[5];
static void ring_edges(const CameraView* view){
    const xform* x = &view->to_screen;
    for(int i = 0; i < 5; i++){
        int axis = i >> 1, sign = i & 1 ? 1 : -1;
        v3 n = i == 4 ? v3_neg(x->m.r[2]) : v3_sub(v3_scale(x->m.r[axis], sign * FX_ONE), x->m.r[2]);
        g_ring_edge[i].n = n;
        g_ring_edge[i].length = v3_length_exact(n);
        g_ring_edge[i].at = i == 4 ? -x->o.z : sign * (&x->o.x)[axis] - x->o.z;
    }
}
static bool ring_seen(v3 c, fx radius){
    for(int i = 0; i < 5; i++){
        v3 n = g_ring_edge[i].n;
        int32_t out = (int32_t)(((int64_t)n.x * c.x + (int64_t)n.y * c.y + (int64_t)n.z * c.z - (int64_t)radius * g_ring_edge[i].length) >> 8);
        if(out + g_ring_edge[i].at > 1) return false;
    }
    return true;
}

static inline v3 ring_part(v3 a, fx x, v3 b, fx y){            // a * x + b * y, for lengths of the ring: they fit without 64 bits
    return V3((a.x * x >> 14) + (b.x * y >> 14), (a.y * x >> 14) + (b.y * y >> 14), (a.z * x >> 14) + (b.z * y >> 14));
}
static inline void ring_point(GxRingPoint* to, v3 d, v3 at, int s, uint16_t colour){           // at: from the middle of the picture
    to->at[0] = (int16_t)((at.x + d.x) >> 1); to->at[1] = (int16_t)((at.y + d.y) >> 1); to->at[2] = (int16_t)((at.z + d.z) >> 1);
    to->s = (int16_t)s;
    to->colour = colour;
}
static void ring_cut(const Ring* r, int i, int from_player, RingCut* cut){
    const RingRow* row = ring_row(r, i);
    cut->row = i;
    cut->off = from_player;
    cut->made = false;
    cut->seen = ring_seen(row->at, row->half + FX(500));
    cut->waters = fx_abs(from_player) < RING_FINE ? RING_ACROSS : 3;
}
static void ring_make(const Ring* r, v3 middle, RingCut* cut){
    if(cut->made) return;
    cut->made = true;
    int i = cut->row, off = fx_abs(cut->off);
    const RingRow* row = ring_row(r, i);
    v3 side = v3_from_i16(row->side), up = v3_from_i16(row->up), at = v3_sub(row->at, middle);
    fx half = row->half;
    if(cut->waters == RING_ACROSS){                           // the same waves as ring_wave(), but what the whole row shares is worked out once
        static const int16_t calm[RING_ACROSS] = {0, 256, 256, 256, 256, 0}, part[RING_ACROSS] = {-16384, -9830, -3277, 3277, 9830, 16384};
        int kind = r->course->kind, h1 = kind <= 0 ? 80 : kind == 2 ? 20 : 50, h2 = kind <= 0 ? 100 : kind == 2 ? 30 : 80, strong = fx_min((RING_FINE - off) * 64, 256);
        fx along = ring_number(r, i) * RING_STEP;
        fx a = (fx)(((int64_t)along * 20 - (int64_t)g_game.tick * 2621) >> 8) % FX_TAU, b = (fx)(((int64_t)along * 164 - (int64_t)g_game.tick * 3932) >> 8) % FX_TAU;
        int long_wave = h2 * fx_sin(b);
        for(int k = 0; k < RING_ACROSS; k++){
            fx across = half * part[k] >> 14;
            int high = calm[k] * strong / 256 * (h1 * fx_sin(a + (across * 197 >> 8)) + long_wave) >> 16, light = fx_clamp(25 + (high >> 4), 19, 31);
            ring_point(&cut->water[k], ring_part(side, across, up, high), at, across * 2, (uint16_t)(light | light << 5 | 31 << 10));
        }
        cut->low[0] = cut->water[0];                          // the same edge with fewer points, for the next piece
        cut->low[2] = cut->water[RING_ACROSS - 1];
        for(int k = 0; k < 3; k++) cut->low[1].at[k] = (int16_t)((cut->low[0].at[k] + cut->low[2].at[k]) / 2);
        cut->low[1].s = 0;
        cut->low[0].s /= 4; cut->low[2].s /= 4;
        cut->low[1].colour = cut->water[2].colour;
    } else for(int k = 0; k < 3; k++) ring_point(&cut->low[k], ring_part(side, half * (k - 1), up, 0), at, half * (k - 1) / 2, (uint16_t)(25 | 25 << 5 | 31 << 10));
    cut->rounds = r->course->kind > 0 ? 0 : RING_ROUND;
    if(!cut->rounds) return;
    static const int16_t aside[RING_ROUND] = {-16384, -11585, 0, 11585, 16384}, down[RING_ROUND] = {0, -11585, -16384, -11585, 0};
    static const uint8_t lit[RING_ROUND] = {31, 23, 17, 23, 31};                                     // brighter towards its edges
    bool fine = cut->waters == RING_ACROSS;
    for(int k = 0; k < RING_ROUND; k += fine ? 1 : 2){
        ring_point(&cut->pipe[k], ring_part(side, half * aside[k] >> 14, up, half * down[k] >> 14), at, k * 32 * 16 / (RING_ROUND - 1), (uint16_t)(lit[k] * 0x421));
        if(!(k & 1)) cut->pipe_low[k >> 1] = cut->pipe[k];
    }
}
static void ring_piece(const Ring* r, v3 middle, RingCut* a, RingCut* b, int row, int step, bool back){
    if(!a->seen && !b->seen) return;
    ring_make(r, middle, a);
    ring_make(r, middle, b);
    if(back){ RingCut* c = a; a = b; b = c; row -= step; }                 // always along the path, so that the faces turn the same way
    int drift = (int)(g_game.tick % 16384);
    bool fine = a->waters == RING_ACROSS && b->waters == RING_ACROSS;
    gx_ring_look(GX_RING_WATER);                              // far away the picture is four times as big, or it would glitter
    int from = (row * r->water >> 8) - drift * 5, to = from + (step * r->water >> 8), t;
    if(!fine){ from >>= 2; to >>= 2; }
    t = from & 4095;
    gx_ring_strip(fine ? a->water : a->low, fine ? b->water : b->low, fine ? RING_ACROSS : 3, t, t + to - from);
    if(!a->rounds) return;
    if(fine){
        gx_ring_look(GX_RING_INSIDE);
        t = ((row * r->inside >> 8) - drift * 6) & 2047;
        gx_ring_strip(a->pipe, b->pipe, RING_ROUND, t, t + (step * r->inside >> 8));
    }
    gx_ring_look(GX_RING_OUTSIDE);
    t = ((row * r->outside >> 8) + drift) & 2047;
    gx_ring_strip(fine ? a->pipe : a->pipe_low, fine ? b->pipe : b->pipe_low, fine ? RING_ROUND : 3, t, t + (step * r->outside >> 8));
}
static void ring_flag(const RingRow* row, bool left, v3 middle, int number){
    v3 up = V3(0, 0, N14_ONE), foot = v3_add(v3_sub(row->at, middle), v3_scale14(v3_from_i16(row->side), left ? -row->half : row->half)), way = V3(-N14_ONE, 0, 0), aside = V3(0, N14_ONE, 0);
    GxRingPoint a[3], b[3];
    v3 thick = v3_scale14(v3_direction14(v3_cross14(foot, up), way), FX(9));
    ring_point(&a[0], v3_sub(foot, thick), V3(0, 0, 0), 0, 0x7FFF); ring_point(&a[1], v3_add(foot, thick), V3(0, 0, 0), 0, 0x7FFF);
    ring_point(&b[0], v3_add(v3_sub(foot, thick), v3_scale14(up, FX(500))), V3(0, 0, 0), 0, 0x7FFF); ring_point(&b[1], v3_add(v3_add(foot, thick), v3_scale14(up, FX(500))), V3(0, 0, 0), 0, 0x7FFF);
    gx_ring_look(GX_RING_PLAIN);
    gx_ring_strip(a, b, 2, 0, 0);
    gx_ring_look(GX_RING_FLAG);
    for(int k = 0; k < 3; k++){                               // the cloth blows in the wind
        fx blow = k * 14 * fx_sin((DEG(8) * (g_game.tick % 45) + DEG(110) * k + DEG(77) * number) % FX_TAU) / FX_ONE;
        v3 p = v3_add(foot, v3_add(v3_scale14(way, FX(150) * k), v3_scale14(aside, blow)));
        uint16_t light = k == 1 ? 0x6F7B : 0x7FFF;
        ring_point(&a[k], v3_add(p, v3_scale14(up, FX(490))), V3(0, 0, 0), k * 32 * 16, light);
        ring_point(&b[k], v3_add(p, v3_scale14(up, FX(290))), V3(0, 0, 0), k * 32 * 16, light);
    }
    gx_ring_strip(a, b, 3, 0, 64 * 16);
}
// The sea in a bowl (Beach Bowl): a round surface with finer pieces around Mario. The original has 24 x 24 pieces of 200 units around him, with the
// same two waves, but only half as high here, as Mario swims at the level of the calm sea
#define SEA_LINES 15
static int sea_opacity(void);
static void bowl_sea_draw(void){
    static const int16_t lines[SEA_LINES] = {-14400, -6000, -4200, -2900, -1900, -1100, -500, 0, 500, 1100, 1900, 2900, 4200, 6000, 14400};
    static GxRingPoint row[2][SEA_LINES] EWRAM_BSS;
    if(g_game.camera_underwater || level_has(LEVEL_OCEAN_BOWL)) return;
    const WaterVolume* w = NULL;
    for(unsigned i = 0; i < sizeof water_volumes / sizeof water_volumes[0]; i++) if(water_volumes[i].kind == 3 && water_volumes[i].stage == g_game.stage_index) w = &water_volumes[i];
    if(!w) return;
    v3 at = V3(w->origin[0], w->origin[1], w->origin[2]), d = v3_sub(g_game.player.figure.position, at), eye = g_game.camera.position;
    fx radius = w->size[0];
    if(fx_abs(d.x) > radius + FX(9000) || fx_abs(d.y) > radius + FX(9000) || fx_abs(d.z) > radius + FX(9000)) return;
    int x0 = fx_clamp(d.x, -radius, radius) / 500 * 500, y0 = fx_clamp(d.y, -radius, radius) / 500 * 500, last = 0, last_t = 0;
    int drift = (int)(g_game.tick * 3 % 4096);
    fx turn = (fx)(((int64_t)g_game.tick * 2621) >> 8) % FX_TAU;                    // 0.04 a tick
    v3 off = v3_sub(at, eye);
    gx_sea_begin(&eye.x, sea_picture, sea_colours, sea_opacity());
    gx_ring_look(GX_RING_WATER);
    for(int j = 0, now = 0; j < SEA_LINES; j++){
        int y = fx_clamp(y0 + lines[j], -radius, radius), wide = (int)isqrt64((int64_t)radius * radius - (int64_t)y * y), t = y * 2 + drift;
        if(j && y == last) continue;
        for(int i = 0; i < SEA_LINES; i++){
            int x = fx_clamp(x0 + lines[i], -wide, wide), far = fx_max(fx_abs(x - x0), fx_abs(y - y0)), strong = fx_clamp((3400 - far) / 6, 0, 256);
            fx a = (fx)(((int64_t)(x + y) * 197) >> 8), b = (fx)(((int64_t)y * 197) >> 8);
            int high = strong * (15 * fx_sin((a - turn) % FX_TAU) + 20 * fx_sin((b - turn) % FX_TAU)) >> 16, light = 27 + high / 9;
            ring_point(&row[now][i], V3(x, y, high), off, x * 2 + drift, (uint16_t)(light | light << 5 | 31 << 10));
        }
        if(j) gx_ring_strip(row[now ^ 1], row[now], SEA_LINES, last_t, t);
        last = y; last_t = t; now ^= 1;
    }
    gx_ring_end();
}
// A sea that is a ball, from outside: the half that faces the camera
static void ball_sea_draw(void){
    enum { ROUND = 13, DOWN = 9 };
    static GxRingPoint row[2][ROUND] EWRAM_BSS;
    const OceanBall* ball = ocean_ball();
    if(!ball || g_game.camera_underwater) return;
    v3 middle = V3(ball->at[0], ball->at[1], ball->at[2]), eye = g_game.camera.position, off = v3_sub(middle, eye);
    fx far = v3_length_exact(off);
    int drift = (int)(g_game.tick * 3 % 4096);
    gx_sea_begin(&eye.x, sea_picture, sea_colours, 21);
    gx_ring_look(GX_RING_WATER);
    bool seen[2][ROUND];
    for(int j = 0, now = 0; j < DOWN; j++, now ^= 1){
        fx down = FX_TAU / 2 * j / (DOWN - 1), high = fx_cos(down), wide = fx_sin(down);
        for(int i = 0; i < ROUND; i++){
            fx turn = (fx)(FX_TAU * i / (ROUND - 1)) % FX_TAU;
            v3 out = V3((fx)((int64_t)wide * fx_cos(turn) >> 2), (fx)((int64_t)wide * fx_sin(turn) >> 2), high * 64);
            v3 p = v3_scale14(out, ball->radius);
            seen[now][i] = -v3_dot14(off, out) > ball->radius - FX(900) || far < ball->radius;          // on this side
            ring_point(&row[now][i], p, off, i * 1024 + drift, (uint16_t)(27 | 27 << 5 | 31 << 10));
        }
        if(!j) continue;
        for(int i = 0, n; i < ROUND - 1; i += n ? n : 1){
            for(n = 0; i + n < ROUND && (seen[0][i + n] || seen[1][i + n]); n++){}
            if(n > 1) gx_ring_strip(&row[now ^ 1][i], &row[now][i], n, (j - 1) * 1024 + drift, j * 1024 + drift);
        }
    }
    gx_ring_end();
}
static int ring_step(const RingRow* row, v3 eye, int from_player){          // longer pieces far away
    if(from_player < RING_FINE) return 1;
    v3 d = v3_sub(row->at, eye);
    fx far = fx_max(fx_max(fx_abs(d.x), fx_abs(d.y)), fx_abs(d.z));
    return far < FX(7000) ? 1 : far < FX(14000) ? 2 : far < FX(28000) ? 4 : 6;
}
// The original's camera dives with Mario. Here it may stay above him, and he has to be seen: the deeper he is, the clearer the surface
static int sea_opacity(void){
    WaterSample w;
    if(!water_query(g_game.player.figure.position, g_game.player.gravity_up, &w)) return 21;
    return fx_clamp(21 - (w.depth - FX(130)) / 16, 7, 21);
}
static void ocean_rings_draw(const CameraView* view){        // before the level: if a picture gets too full, it is the far ends of that which go
#ifdef NO_RING
    return;                                                   // test aid: what does the rest of the picture take?
#endif
    if(!g_ring_n || g_ring[0].course->stage != g_game.stage_index) return;
    v3 eye = g_game.camera.position, middle = eye;
    ring_edges(view);
    if(g_ring[0].course->kind > 0) gx_sea_begin(&middle.x, sea_picture, sea_colours, sea_opacity());
    else gx_ring_begin(&middle.x);
    for(int n = 0; n < g_ring_n; n++){
        const Ring* r = &g_ring[n];
        int32_t far;
        int start = g_ring_near[n] = (int16_t)ring_nearest(r, g_game.player.figure.position, -1, &far);
        if(far == INT32_MAX || far > 3000 * 3000) continue;                      // the other place of the galaxy
        RingCut cut[2];
        for(int way = -1; way <= 1; way += 2){
            int left = r->course->closed ? way > 0 ? r->count / 2 : r->count - r->count / 2 : way > 0 ? r->count - 1 - start : start, off = 0, now = 0;
            ring_cut(r, start, 0, &cut[0]);
            while(left > 0){
                int step = fx_min(ring_step(ring_row(r, start + way * off), eye, off), left);
                off += step;
                left -= step;
                ring_cut(r, start + way * off, off, &cut[now ^ 1]);
                ring_piece(r, middle, &cut[now], &cut[now ^ 1], start + way * (off - step) + r->count, step, way < 0);
                now ^= 1;
            }
        }
        if(r->course->kind > 0) continue;
        for(int i = 0; i < r->count; i += 5){                 // flags on its edges, where down is down
            const RingRow* row = &r->rows[i];
            v3 d = v3_sub(row->at, eye);
            if(row->up[2] < R14(0.9f) || fx_abs(d.x) > FX(9000) || fx_abs(d.y) > FX(9000) || fx_abs(d.z) > FX(9000)) continue;
            if(ring_seen(row->at, row->half + FX(500))) ring_flag(row, i & 1, middle, i);
        }
    }
    gx_ring_end();
}
