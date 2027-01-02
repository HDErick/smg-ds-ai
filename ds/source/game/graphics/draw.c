// DS replacement: figures go to the 3D hardware with their pose as vertices and their transform as a matrix.
static EWRAM_BSS FramePoint g_figure_points[FIGURE_MAX_POINTS];
static void* geometry_figure_scratch(void){ return g_figure_points; }
static void* geometry_figure_draw_tail(unsigned bytes){
    return (uint8_t*)(g_figure_points + FIGURE_MAX_POINTS) - bytes;
}
static CollisionTriangle* g_icestep_triangles;                 // only in a level where the Ice Flower freezes water: 15 KB (stage.c)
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
__attribute__((noinline)) static bool figure_in(const FigureHeader* model, const void* const* list, unsigned n){
    while(n--) if(model == list[n]) return true;
    return false;
}
#define FIGURE_IN(model, list) figure_in(model, (const void* const*)list, sizeof list / sizeof *list)
// Pictures rather than bodies: the original always turns them to the camera
__attribute__((noinline)) static bool figure_is_flat(const FigureHeader* model){
    static const void* const flat[] = {figure_blackhole, figure_fire_bar_ball, figure_itembubble, figure_airbubble, figure_waterbullet, figure_note_red, figure_note_yellow, figure_note_green, figure_note_cyan, figure_note_violet};
    return FIGURE_IN(model, flat);
}
// The number in a prize ring faces the camera, the ring does not: its points are turned before the figure is drawn
__attribute__((noinline)) static const int16_t (*figure_ring_number(const Figure* figure, const FigureHeader* model, const int16_t (*pose)[3]))[3]{
    static const void* const rings[] = {figure_prizering1, figure_prizering2, figure_prizering3, figure_prizering4, figure_prizering5, figure_prizering6, figure_prizering7, figure_prizering8};
    static int16_t turned[100][3], rest[100][3];
    if(figure->model == figure_kingfin) return fin_bent(figure, pose, model->point_count);
    if(model->point_count > 100 || !figure->use_basis || !FIGURE_IN(figure->model, rings)) return pose;
    rom_read(turned, pose, model->point_count * 6);
    rom_read(rest, (const uint8_t*)figure->model + model->points, sizeof *rest * model->point_count);
    v3 f = figure->basis_front, u = figure->basis_up, r = v3_cross14(f, u), cf = v3_neg(g_game.camera.front), cu = g_game.camera.up, cr = v3_cross14(cf, cu);
    for(int i = 0; i < model->point_count; i++){
        int32_t x = rest[i][0], y = rest[i][1], z = rest[i][2];
        if(x * x + y * y + z * z > 780 * 780) continue;          // the ring
        v3 p = v3_add(v3_scale14(cr, turned[i][0]), v3_add(v3_scale14(cf, turned[i][1]), v3_scale14(cu, turned[i][2])));
        turned[i][0] = v3_dot14(p, r); turned[i][1] = v3_dot14(p, f); turned[i][2] = v3_dot14(p, u);
    }
    return turned;
}
static void figure_matrix16(const Figure* figure, int32_t m[9]){
    const m3* low = &figure->transform.m;
    bool flat = figure_is_flat(figure->model);
    if(!flat && (!figure->use_basis || figure->local_pitch || figure->local_roll || figure->local_yaw)){
        for(int r = 0; r < 3; r++){
            m[r * 3] = low->r[r].x << 8;
            m[r * 3 + 1] = low->r[r].y << 8;
            m[r * 3 + 2] = low->r[r].z << 8;
        }
        return;
    }
    v3 f = flat ? v3_neg(g_game.camera.front) : figure->basis_front, u = flat ? g_game.camera.up : figure->basis_up, r = v3_cross14(f, u), s = figure->scale;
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

__attribute__((noinline)) static bool starbit_simpler(const void* model){
    for(int i = 0; i < 6; i++) if(model == starbit_figures[i]) return gx_simpler(28);
    return false;
}

// Enemies, bosses and what they throw keep their detail longer than anything else
__attribute__((noinline)) static bool figure_fine(const Figure* figure, fx depth, fx most){ int wanted = scene_detail(figure); return wanted ? wanted == 2 : depth < most; }
__attribute__((noinline)) static bool figure_foremost(const Figure* figure){
    static const void* const thrown[] = {figure_fireball_hot, figure_fireball, figure_lavabubble, figure_meteor, figure_coconut, figure_cannon_shell, figure_homingkiller, figure_bowser_shell, figure_bowser_rock,
        figure_bossstinkbugbomb, figure_koura, figure_bosskameck, figure_kameck, figure_bosskameckfireball, figure_icemeramera, figure_space_mine, figure_jr_pod, figure_runaway, figure_rolling_block, figure_rock};
    uintptr_t offset = (uintptr_t)figure - (uintptr_t)&g_game.actors[0].figure;
    if(offset < sizeof g_game.actors && actor_kinds[g_game.actors[offset / sizeof(Actor)].type].flags & KIND_ENEMY) return true;
    return FIGURE_IN(figure->model, thrown);
}

#ifdef FIGURE_LIST
// Test aid: {frame}: which version of every figure was drawn in that picture, on the lower screen: address, D Mario and others of their own,
// F full, M simpler, G the game's, g the game's simplest, X had no room for its pictures; how far away in units, how far the full one goes
static char g_figure_list[1400]; static int g_figure_list_n;
static void figure_note(const Figure* f, char kind, fx z, fx most){
    extern int siprintf(char*, const char*, ...); extern void ds_die(const char*, ...); extern uint32_t g_stat_polys;
    static uint32_t frame, last; if(last != g_game.tick){ last = g_game.tick; frame++; if(frame == (FIGURE_LIST) + 1) ds_die("%lu polygons fine %d reach %d\n%s", g_stat_polys, gx_fine(), gx_reach(), g_figure_list); }
    if(frame == (FIGURE_LIST) && g_figure_list_n < 1360) g_figure_list_n += siprintf(g_figure_list + g_figure_list_n, "%lx%c%ld/%ld ", (unsigned long)f->model & 0x3FFFFFF, kind, (long)z >> 2, (long)most >> 2);
}
#else
#define figure_note(f, kind, z, most)
#endif
#define FINE_DEPTH 40            // times its size: about 18 pixels on the screen; less when it gets crowded (gx_fine)
#define FINE_CROWDED 96          // below this of 256 the game's simplest figures help out in the distance
#ifdef GALLERY
static int g_gallery_new;          // 0 the game's figure, 1 the better one, 2 its simpler version
#endif
#define DETAILED_DEPTH 10000     // a quarter of that in world units: Mario is a dozen pixels tall there; bosses are larger
// The bosses who lose something: the crown, or all but the staff
__attribute__((noinline)) static int boss_look(const Figure* figure){
    if(figure->model == figure_otaking) return otaking_bareheaded(figure);
    if(figure->model == figure_kingfin) return fin_look(figure);
    return figure->model == figure_kamella && kamella_look(figure);
}
__attribute__((noinline)) static void draw_figure(uint8_t* framebuffer, const Figure* figure, const CameraView* cv){
    FigureHeader model;
    rom_read(&model, figure->model, sizeof model);
    v3 view_origin = xform_point(&cv->to_screen, figure->position);
    fx height = fx_mul((fx)model.extent, figure->scale.z);
    // simpler models from twice the original distance on, for twice the resolution; from the original one when it gets crowded
    int lod_k = view_mode()->figure_lod * (gx_reach() - 56) / 100;
    bool lod = model.lod_triangle_count && lod_k && view_origin.z > height * figure_lod_factor(figure, lod_k);

    STAT_LESS(6);
    bool moves = figure->pose == figure->clip_pose && figure->clip_model == figure->model && view_origin.z < (height * FINE_DEPTH >> 8) * 256;      // far off nobody sees the difference
    const int16_t (*pose)[3] = moves ? model_smooth_pose(figure, model.point_count) : model_resolve_pose(figure->pose, 4);
    bool still = figure->pose == (const void*)((const uint8_t*)figure->model + model.points);
    const int16_t (*own)[3] = figure_ring_number(figure, &model, pose);
    if(own != pose){ pose = own; still = false; }
    STAT(6);
    int32_t m[9];
    figure_matrix16(figure, m);
    int detailed = figure->model == (const FigureHeader*)figure_mario ? GX_MARIO
                 : figure->model == (const FigureHeader*)figure_mariobee ? GX_BEE
                 : figure->model == (const FigureHeader*)figure_ghostmario ? GX_GHOST
                 : figure->model == (const FigureHeader*)figure_earthenpipe ? GX_PIPE
                 : g_local_figure && figure->model == (const FigureHeader*)g_local_figure ? GX_LOCAL : -1;
    // objects and enemies: the rounder version while they are large on the screen
    int better = detailed >= 0 || g_figure_order || g_additive_rows ? 0 : gx_has_object(figure->model);
    bool foremost = better && figure_foremost(figure);
    if(lod && !foremost && (better < 2 || (better == 2 && gx_fine() < FINE_CROWDED))) better = 0;      // 3: takes less than the game's own
    if(better == 1 && starbit_simpler(figure->model)) better = 0;
    bool fine = better && figure_fine(figure, view_origin.z, (height * FINE_DEPTH >> 8) * (foremost ? 256 + gx_fine() : gx_fine()));
#ifdef GALLERY
    lod = false; better = g_gallery_new && !g_figure_order && !g_additive_rows ? gx_has_object(figure->model) : 0; fine = better && g_gallery_new < 2; if(!g_gallery_new) detailed = -1;
#endif
#ifdef TEST_MENU
    if(g_game.scene == SCENE_COMPARE){ lod = false; detailed = -1; fine = better; }
#endif
#ifdef OLD_MODELS
    detailed = -1; fine = false; better = 0;
#endif
#ifdef FIGURE_NOTE
    { extern int siprintf(char*, const char*, ...); extern char g_test_note[];
      if(figure->model == (const FigureHeader*)FIGURE_NOTE) siprintf(g_test_note, "z %ld h %ld ext %ld sc %ld lod%d k%d tri %d\nbetter%d fine%d fn%d ord%d", (long)view_origin.z, (long)height, (long)model.extent, (long)figure->scale.z, lod, lod_k, model.lod_triangle_count, better, fine, gx_fine(), g_figure_order != 0); }
#endif
    if(detailed >= 0 && !g_additive_rows && ((g_luigi && detailed <= GX_GHOST) || view_origin.z < (detailed == GX_LOCAL ? 4 : 1) * DETAILED_DEPTH)){      // the simple figure is always Mario
        int look = detailed == GX_MARIO && figure == &g_game.player.figure ? mario_power_mode() - 1 : 0;
        int count;
        if(g_figure_order && g_figure_order(figure, 0, false, &count)) look = 1;       // the Mandibug without its child
        if(detailed == GX_LOCAL) look |= boss_look(figure);
        STAT_LESS(7);
        uint32_t sky = 0;
        if(detailed == GX_GHOST) rom_read(&sky, model_textures(figure->model), sizeof sky);
        figure_note(figure, 'D', view_origin.z, 0);
        gx_model(detailed, look < 0 || look > 2 ? 0 : look, sky, pose, m, &figure->transform.o.x);
        STAT(7);
        return;
    }
    if(fine || better >= 2){
        STAT_LESS(7);
        bool done = gx_object(figure->model, !fine, model_textures(figure->model), model.texture_count, pose, still, m, &figure->transform.o.x);
        STAT(7);
#ifdef FIGURE_NOTE
        { extern int siprintf(char*, const char*, ...); extern char g_test_note[]; extern unsigned strlen(const char*); if(figure->model == (const FigureHeader*)FIGURE_NOTE) siprintf(g_test_note + strlen(g_test_note), " done%d", done); }
#endif
        figure_note(figure, done ? fine ? 'F' : 'M' : 'X', view_origin.z, (height * FINE_DEPTH >> 8) * gx_fine());
        if(done) return;
    }
    else figure_note(figure, lod ? 'g' : 'G', view_origin.z, better);
    figure_render_sources(figure, lod);
    DsMesh mesh = {.triangles = g_figure_draw_triangles, .textures = g_figure_draw_textures,
                   .triangle_count = lod ? model.lod_triangle_count : model.triangle_count,
                   .texture_count = lod ? model.lod_texture_count : model.texture_count,
                   .point_count = model.point_count, .alpha = g_additive_rows ? kamella_glow() : 0, .faded = extra_faded(figure), .cutout = figure_black_is_hole(figure->model), .still = still && rom_is(pose)};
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
