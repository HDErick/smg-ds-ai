// DS replacement: hands the scene to the 3D hardware. Order does not matter, except that what comes first survives
// when a frame exceeds the polygon limit: characters, then level pieces from near to far.
__attribute__((noinline)) static bool view_sphere_visible(const CameraView* view, v3 centre, fx radius){
    v3 p = xform_point(&view->to_screen, centre);
    const m3* m = &view->to_screen.m;
    for(int axis = 0; axis < 2; axis++)
        for(int sign = -1; sign <= 1; sign += 2){
            v3 n = v3_sub(v3_scale(m->r[axis], sign * FX_ONE), m->r[2]);
            if(sign * (&p.x)[axis] - p.z > fx_mul(radius, v3_length_exact(n)) + 1) return false;
        }
    return p.z >= -fx_mul(radius, v3_length_exact(m->r[2]));
}

static const FigureOps* scene_figure_ops(const Figure* figure){
    uintptr_t offset = (uintptr_t)figure - (uintptr_t)&g_game.actors[0].figure;
    if(offset < sizeof g_game.actors){
        const Actor* owner = (const Actor*)((const uint8_t*)figure - offsetof(Actor, figure));
        return actor_kinds[owner->type].figure_ops;
    }
    for(unsigned i = 0; i < sizeof extra_figure_kinds / sizeof *extra_figure_kinds; i++)
        if(figure->model == (const FigureHeader*)extra_figure_kinds[i].model)
            return extra_figure_kinds[i].ops;
    return NULL;
}

__attribute__((noinline)) static void scene_draw_figure(uint8_t* framebuffer, Figure* figure,
                                                        const CameraView* view){
    const FigureOps* ops = scene_figure_ops(figure);
    if(ops && ops->draw && ops->draw(framebuffer, figure, view)) return;
    draw_figure(framebuffer, figure, view);
}

__attribute__((noinline)) static bool scene_figure_view_bounds(const Figure* f, const CameraView* view){
    if(extra_figure_is(f)) return true;                       // looked at with their whole size before: a road stays when its middle is out of view
    uintptr_t offset = (uintptr_t)f - (uintptr_t)&g_game.actors[0].figure;
    if(offset < sizeof g_game.actors && actor_kinds[((const Actor*)((const uint8_t*)f - offsetof(Actor, figure)))->type].draw_extent) return true;     // so does a pole without its foot
    const FigureOps* ops = scene_figure_ops(f);
    return ops && ops->view_bounds && ops->view_bounds(f, view);
}

__attribute__((noinline)) static bool scene_wide_figure_visible(
    const Figure* f, const CameraView* view, v3 position, fx depth){
    const FigureOps* ops = scene_figure_ops(f);
    return ops && ops->wide_visible && ops->wide_visible(f, view, position, depth);
}


// Objects coming into view read their model from the cartridge. A few a frame, so that no frame is dropped for them.
static bool g_frame_had_load;
static uint8_t s_drawn[MAX_ACTORS], s_draw_frame, s_settle, s_waits;
static bool s_waiting;

static void scene_loading_frame(void){
    s_draw_frame++;
    s_waits = s_waiting ? s_waits + 1 : 0;
    s_waiting = false;
    if(g_frame_had_load) s_settle = 2;                        // a new level shows complete
    else if(s_settle) s_settle--;
}

static bool scene_figure_may_load(const Figure* figure){
    uintptr_t offset = (uintptr_t)figure - (uintptr_t)&g_game.actors[0].figure;
    if(offset >= sizeof g_game.actors) return true;
    unsigned i = offset / sizeof(Actor);
    if(!s_settle && (uint8_t)(s_draw_frame - s_drawn[i]) > 2 && rom_busy() && s_waits < 8){
        s_waiting = true;
        return false;
    }
    if(s_waits >= 8) s_waits = 0;
    s_drawn[i] = s_draw_frame;
    return true;
}

#ifdef GALLERY
#ifndef GALLERY_HOLD
#define GALLERY_HOLD 90             // ticks each page stays
#endif
// Test aid: {first page}: the figures that have a rounder version, six a page, a second and a half each: the game's on the left, the new one next to it, then its simpler version
extern const uint32_t object_table_n;
extern const struct { const uint8_t *figure, *object, *middle; uint32_t texels; } object_table[];
static void gallery_draw(uint8_t* framebuffer, const Camera* c, const CameraView* view){
    static uint32_t frames;
    uint32_t page = GALLERY + frames++ / GALLERY_HOLD;
    v3 right = v3_cross14(c->front, c->up);
    for(uint32_t i = 0; i < 6 && page * 6 + i < object_table_n; i++)
        for(int side = 0; side < 3; side++){
            static Figure f;
            FigureHeader h;
            figure_init(&f, object_table[page * 6 + i].figure);
            rom_read(&h, f.model, sizeof h);
            int32_t most = 1, middle = 0;
            static int16_t p[FIGURE_MAX_POINTS][3];
            if(h.clip_count) f.pose = figure_clip_pose(f.model, page % h.clip_count, frames * 2 % 60 * FX_ONE / 10);
            const int16_t (*pose)[3] = model_resolve_pose(f.pose, 4);
            rom_read(p, pose, h.point_count * 6u);
            int32_t low = 32767, high = -32768;
            for(int k = 0; k < h.point_count; k++){
                if(p[k][2] < low) low = p[k][2];
                if(p[k][2] > high) high = p[k][2];
                for(int a = 0; a < 2; a++) most = fx_max(most, fx_abs(p[k][a]) * 2);
            }
            most = fx_max(most, high - low); middle = (high + low) / 2;
            fx scale = 80 * FX_ONE / most;
            f.scale = V3(scale, scale, scale);
            f.use_basis = true;
            f.basis_up = c->up;
            f.basis_front = v3_direction14(v3_sub(v3_scale14(right, 6000), v3_scale14(c->front, 14000)), c->front);
            f.position = v3_add(c->position, v3_add(v3_scale14(c->front, 480), v3_add(v3_scale14(right, -275 + (int)(i % 3) * 207 + side * 67),
                                                                                       v3_scale14(c->up, (i < 3 ? 95 : -95) - fx_mul(middle, scale)))));
            figure_update_transform(&f);
            g_gallery_new = side;
            draw_figure(framebuffer, &f, view);
        }
}
#endif

static int oceanbowl_dimming(void);
static void scene_draw_stage(bool far){
    const StageHeader* header = far ? g_far_stage.header : g_game.stage.header;
    STAT_LESS(8);
    int n = gx_stage_collect(far, g_visible_leaves, STAGE_MAX_LEAVES);
    STAT(8);
    n = parts_filter_leaves(header, g_visible_leaves, n);
    if(!far) n = occluder_filter_leaves(g_visible_leaves, n, g_game.camera.position);
    gx_stage_queue(far, g_visible_leaves, n, g_game.scenario, g_game.time);
}

#ifndef CORE_LOOK
#define CORE_LOOK fx_min(progress_grand_stars(), 6)
#endif
__attribute__((noinline)) static void draw_scene(uint8_t* framebuffer, Game* game){
    CameraView view;
    STAT(0);
    camera_build_view(&game->camera, &view);
    gx_view(&game->camera.position.x, &game->camera.front.x, &game->camera.up.x, game->stage.point_shift, scene_lens());
    gx_water(level_has(LEVEL_OCEAN_BOWL) ? oceanbowl_dimming() : game->camera_underwater ? -1 : 0);

#ifdef GALLERY
    gallery_draw(framebuffer, &game->camera, &view);
    gx_frame_end();
    return;
#endif
    const ViewMode* mode = view_mode();
    fx reach = mode->figure_depth * gx_reach() >> 8;
    if(megaleg_camera_on()) reach = fx_max(reach, 4 * FX(14000));                   // it is as tall as others are far away
    const v3 *arena = bowser_arena(), *web = tomb_arena(), *dump = clean_arena();
    if(web) arena = web;
    if(dump) arena = dump;
    gx_only(arena ? &arena->x : NULL, web ? FX(3500) : dump ? FX(CLEAN_ACROSS) : FX(1500));
    scene_loading_frame();
    scene_draw_stage(false);
    if(g_has_far_stage) scene_draw_stage(true);
    gx_ground_first();
    STAT(1);
    for(int i = 0; i < game->figure_count; i++){
        Figure* figure = game->figures[i];
        bool kept = scene_keeps(figure);                                            // part of a scene
        if(extra_figure_is(figure) && !kept && gx_crowded()) continue;                       // the last flames of many
        if(figure != &game->player.figure && !kept){
            if(arena && !scene_on() && v3_length_squared64(v3_sub(figure->position, *arena)) > (uint64_t)FX(6000) * FX(6000)) continue;
            v3 at = xform_point(&view.to_screen, v3_add(figure->position, V3(0, 0, FXC(0.4f))));
            if((((view_clip_mask(at) & CLIP_SIDES) && !scene_figure_view_bounds(figure, &view)) ||
                at.z > reach) &&
               !scene_wide_figure_visible(figure, &view, at, reach))
                continue;
        }
        if(!scene_figure_may_load(figure)) continue;
        if(figure->has_shadow) draw_shadow(figure, &view);
        scene_draw_figure(framebuffer, figure, &view);
    }
    fires_show(&view);
    tomb_web_show(&view);
    STAT(2);
    oceanbowl_queue(&view);
    rides_skins(&view);
    bowser_glass(&view);
    if(game->stage_index == STAGE_OBSERVATORY){
        static const int32_t middle[3] = {0, 0, 1075};
        gx_core(middle, CORE_LOOK);
    }
    STAT(3);
    gx_frame_end();
}

// Software path used by the Buoy Base water split (never active here: oceanbowl_begin is not called)
void engine_transform_points(const TransformJob* job){}
void engine_draw_figure_triangles(const FigureRasterJob* job){}
