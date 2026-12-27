// DS replacement: figures go to the 3D hardware with their pose as vertices and their transform as a matrix.
static EWRAM_BSS FramePoint g_figure_points[FIGURE_MAX_POINTS];
static void* geometry_figure_scratch(void){ return g_figure_points; }
static void* geometry_figure_draw_tail(unsigned bytes){
    return (uint8_t*)(g_figure_points + FIGURE_MAX_POINTS) - bytes;
}
static CollisionTriangle g_icestep_triangles[ICESTEP_SLOTS * ICESTEP_PRISMS];
static void* geometry_icestep_triangle_scratch(void){ return g_icestep_triangles; }
__attribute__((noinline)) static void geometry_icestep_clear_point_marks(void){}
static uint32_t g_figure_screen_positions[FIGURE_SCREEN_POINT_LIMIT];

__attribute__((noinline)) static void figure_render_sources(const Figure* f, bool lod){
    const FigureHeader* model = f->model;
    const FigureHeader* bank = model;
    if(f == &g_game.player.figure && model == (const FigureHeader*)figure_mario && !lod){
        if(mario_power_mode() == 2) bank = (const FigureHeader*)figure_mariofire;
        if(mario_power_mode() == 3) bank = (const FigureHeader*)figure_marioice;
    }

    g_figure_draw_triangles = lod ? model_lod_triangles(bank) : model_triangles(bank);
    g_figure_draw_textures = lod ? model_lod_textures(bank) : model_textures(bank);
}

static EWRAM_BSS FigureOrder g_figure_order;
static void figure_clipped(int face){}

__attribute__((noinline)) static const uint16_t* figure_minus_orders(const FigureHeader* model){
#define X(figure, orders) \
    if(model == (const FigureHeader*)figure) return orders;
    FIGURE_MINUS_ORDER_MODELS
#undef X
    return NULL;
}

static EWRAM_BSS uint32_t g_actor_far_lod[(MAX_ACTORS + 31) / 32];
static inline int figure_lod_factor(const Figure* figure, int lod_k){
    uintptr_t offset = (uintptr_t)figure - (uintptr_t)&g_game.actors[0].figure;
    if(offset >= sizeof g_game.actors) return lod_k;
    unsigned i = offset / sizeof(Actor);
    return g_actor_far_lod[i >> 5] >> (i & 31) & 1 ? lod_k >> 1 : lod_k;
}


// The game's matrices have 8 fraction bits, less the scale: enough for 120 columns, visibly shaky at 256.
// Returns the same transform with 16, local-to-world, rows first.
static void figure_matrix16(const Figure* figure, int32_t m[9]){
    const m3* low = &figure->transform.m;
    if(!figure->use_basis || figure->local_pitch || figure->local_roll || figure->local_yaw){
        for(int r = 0; r < 3; r++){
            m[r * 3] = low->r[r].x << 8;
            m[r * 3 + 1] = low->r[r].y << 8;
            m[r * 3 + 2] = low->r[r].z << 8;
        }
        return;
    }
    v3 f = figure->basis_front, u = figure->basis_up, r = v3_cross14(f, u), s = figure->scale;
    const fx* axis[3] = {&r.x, &f.x, &u.x};
    for(int i = 0; i < 3; i++)
        for(int k = 0; k < 3; k++) m[i * 3 + k] = (int32_t)((int64_t)axis[k][i] * (&s.x)[k] >> 6);
}

// Bushes whose leaves lost their holes in the source data: the black between them was never meant to be seen.
static bool figure_black_is_hole(const FigureHeader* model){
    static const void* const bushes[] = {figure_cutbush, figure_flower, figure_flowerblue, figure_plant, figure_planttop};
    for(unsigned i = 0; i < sizeof bushes / sizeof *bushes; i++)
        if(model == bushes[i]) return true;
    return false;
}

#define FINE_DEPTH 10            // times its size: about 25 pixels on the screen
#ifdef GALLERY
static bool g_gallery_new;
#endif
#define DETAILED_DEPTH 10000     // a quarter of that in world units: Mario is a dozen pixels tall there; bosses are larger
__attribute__((noinline)) static void draw_figure(uint8_t* framebuffer, const Figure* figure, const CameraView* cv){
    FigureHeader model;
    rom_read(&model, figure->model, sizeof model);
    v3 view_origin = xform_point(&cv->to_screen, figure->position);
    fx height = fx_mul((fx)model.extent, figure->scale.z);
    // simpler models from twice the original distance on, for twice the resolution; from the original one when it gets crowded
    int lod_k = view_mode()->figure_lod * (gx_reach() - 56) / 100;
    bool lod = model.lod_triangle_count && lod_k && view_origin.z > height * figure_lod_factor(figure, lod_k);

    STAT_LESS(6);
    const int16_t (*pose)[3] = model_resolve_pose(figure->pose, 4);
    bool still = figure->pose == (const void*)((const uint8_t*)figure->model + model.points);
    STAT(6);
    int32_t m[9];
    figure_matrix16(figure, m);
    int detailed = figure->model == (const FigureHeader*)figure_mario ? GX_MARIO
                 : figure->model == (const FigureHeader*)figure_mariobee ? GX_BEE
                 : figure->model == (const FigureHeader*)figure_ghostmario ? GX_GHOST
                 : figure->model == (const FigureHeader*)figure_earthenpipe ? GX_PIPE
                 : g_local_figure && figure->model == (const FigureHeader*)g_local_figure ? GX_LOCAL : -1;
    // objects and enemies: the rounder version while they are large on the screen
    bool fine = !lod && detailed < 0 && !g_figure_order && !g_additive_rows && view_origin.z < (height * FINE_DEPTH >> 8) * gx_fine() && gx_has_object(figure->model);
#ifdef GALLERY
    lod = false; fine = g_gallery_new && !g_figure_order && !g_additive_rows; if(!g_gallery_new) detailed = -1;
#endif
#ifdef OLD_MODELS
    detailed = -1; fine = false;
#endif
    if(detailed >= 0 && !g_additive_rows && view_origin.z < (detailed == GX_LOCAL ? 4 : 1) * DETAILED_DEPTH){
        int look = detailed == GX_MARIO && figure == &g_game.player.figure ? mario_power_mode() - 1 : 0;
        int count;
        if(g_figure_order && g_figure_order(figure, 0, false, &count)) look = 1;       // the Mandibug without its child
        if(g_local_figure == figure_otaking && figure->model == figure_otaking && otaking_bareheaded(figure)) look = 1;
        STAT_LESS(7);
        uint32_t sky = 0;
        if(detailed == GX_GHOST) rom_read(&sky, model_textures(figure->model), sizeof sky);
        gx_model(detailed, look < 0 || look > 2 ? 0 : look, sky, pose, m, &figure->transform.o.x);
        STAT(7);
        return;
    }
    if(fine){
        STAT_LESS(7);
        bool done = gx_object(figure->model, model_textures(figure->model), model.texture_count, pose, still, m, &figure->transform.o.x);
        STAT(7);
        if(done) return;
    }
    figure_render_sources(figure, lod);
    DsMesh mesh = {.triangles = g_figure_draw_triangles, .textures = g_figure_draw_textures,
                   .triangle_count = lod ? model.lod_triangle_count : model.triangle_count,
                   .texture_count = lod ? model.lod_texture_count : model.texture_count,
                   .point_count = model.point_count, .alpha = g_additive_rows ? 10 : 0, .cutout = figure_black_is_hole(figure->model), .still = still && rom_is(pose)};
    if(g_figure_order){
        int count = mesh.triangle_count;
        mesh.only = g_figure_order(figure, 0, lod, &count);
        mesh.only_count = (uint16_t)count;
    }
    STAT_LESS(7);
    gx_figure(&mesh, pose, m, &figure->transform.o.x);
    STAT(7);
    g_additive_rows = NULL;
}

__attribute__((noinline)) static void draw_shadow(const Figure* figure, const CameraView* view){
    const fx radius = FXC(0.2f);
    v3 up = figure == &g_game.player.figure ? g_game.player.up : V3(0, 0, N14_ONE);
    v3 t1 = v3_tangent14(g_game.camera.up, up, V3(N14_ONE, 0, 0));
    v3 t2 = v3_cross14(up, t1);
    v3 g = v3_add(figure->shadow, v3_scale14(up, 6));
    v3 e1 = v3_scale14(t1, radius), e2 = v3_scale14(t2, radius);
    v3 corner[4] = {v3_sub(v3_sub(g, e1), e2), v3_sub(v3_add(g, e1), e2), v3_add(v3_add(g, e1), e2),
                    v3_add(v3_sub(g, e1), e2)};
    gx_shadow((const int32_t(*)[3])corner);
}

__attribute__((noinline)) static void draw_figure_part(uint8_t* framebuffer, const Figure* figure,
                                                       const CameraView* cv){
    xform t = xform_compose(&figure->transform, &cv->to_screen);
    int64_t e = (int64_t)figure->model->extent;
    fx margin[3];
    for(int a = 0; a < 3; a++)
        margin[a] = (fx)((e * (fx_abs(t.m.r[a].x) + fx_abs(t.m.r[a].y) + fx_abs(t.m.r[a].z))) >> 8) + 4;
    v3 c = t.o;
    if(c.x - c.z > margin[0] + margin[2] || -c.x - c.z > margin[0] + margin[2] ||
       c.y - c.z > margin[1] + margin[2] || -c.y - c.z > margin[1] + margin[2])
        return;
    draw_figure(framebuffer, figure, cv);
}
