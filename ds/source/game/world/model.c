static const int16_t (*model_rest_pose(const FigureHeader* f))[3] {
    return (const int16_t (*)[3])((const uint8_t*)f + f->points);
}

static const void* model_keyframe(const FigureHeader* f, int k){
    if(f->keyframe_count & FIGURE_PACKED_KEYS){
        const uint32_t* offsets = (const uint32_t*)((const uint8_t*)f + f->keyframes);

        return (const uint8_t*)f + offsets[k];
    }
    return (const int16_t (*)[3])((const uint8_t*)f + f->keyframes) + k * f->point_count;
}

// Slots 0-3 feed Mario's animation blend and must stay apart; slot 4 (everything else) goes through a small cache.
#define POSE_SLOTS 18
static int16_t g_pose_store[POSE_SLOTS][FIGURE_TRANSFORM_MAX_POINTS * 3];
static uintptr_t g_pose_key[POSE_SLOTS];
static uint8_t g_pose_next;
static bool g_pose_code_ready = true;
static void model_invalidate_pose_cache(void){ memset(g_pose_key, 0, sizeof g_pose_key); }

static const int16_t (*model_resolve_packed(uintptr_t address, unsigned slot))[3] {
    if(slot < 4){
        if(g_pose_key[slot] == address) return (const int16_t (*)[3])g_pose_store[slot];
        for(unsigned other = 0; other < 4; other++)
            if(g_pose_key[other] == address){
                memcpy(g_pose_store[slot], g_pose_store[other], sizeof g_pose_store[slot]);
                g_pose_key[slot] = address;
                return (const int16_t (*)[3])g_pose_store[slot];
            }
    } else {
        for(slot = 4; slot < POSE_SLOTS; slot++)
            if(g_pose_key[slot] == address) return (const int16_t (*)[3])g_pose_store[slot];
        slot = 4 + g_pose_next;
        g_pose_next = (g_pose_next + 1) % (POSE_SLOTS - 4);
    }
    pose_decode((const uint8_t*)(address & ~(uintptr_t)FIGURE_POSE_TAG), g_pose_store[slot]);
    g_pose_key[slot] = address;
    return (const int16_t (*)[3])g_pose_store[slot];
}

static inline const int16_t (*model_resolve_pose(const void* pose, unsigned slot))[3] {
    uintptr_t address = (uintptr_t)pose;
    return address & FIGURE_POSE_TAG ? model_resolve_packed(address, slot) : (const int16_t (*)[3])pose;
}

// The pose between two of a clip (figure_play), and out of that of the clip before
__attribute__((noinline)) static const int16_t (*model_smooth_pose(const Figure* f, int count))[3] {
    static int16_t mixed[FIGURE_TRANSFORM_MAX_POINTS * 3], other[FIGURE_TRANSFORM_MAX_POINTS * 3];
    const int16_t* a = &model_resolve_pose(f->pose, 4)[0][0];
    int n = count * 3, t = f->clip_part, fade = f->fade * 32;
    if((!t || f->clip_to == f->pose) && !fade) return (const int16_t (*)[3])a;
    if(rom_is(a)){ rom_read(mixed, a, (unsigned)n * 2); a = mixed; }
    if(t && f->clip_to != f->pose){
        const int16_t* b = &model_resolve_pose(f->clip_to, 4)[0][0];
        if(rom_is(b)){ rom_read(other, b, (unsigned)n * 2); b = other; }
        for(int i = 0; i < n; i++) mixed[i] = (int16_t)(a[i] + ((b[i] - a[i]) * t >> 8));
        a = mixed;
    }
    if(fade){
        const int16_t* b = &model_resolve_pose(f->fade_from, 4)[0][0];
        if(rom_is(b)){ rom_read(other, b, (unsigned)n * 2); b = other; }
        for(int i = 0; i < n; i++) mixed[i] = (int16_t)(a[i] + ((b[i] - a[i]) * fade >> 8));
        a = mixed;
    }
    return (const int16_t (*)[3])a;
}

static const FigureTriangle* model_triangles(const FigureHeader* f){
    return (const FigureTriangle*)((const uint8_t*)f + f->triangles);
}

static const uint16_t* model_draw_order(const FigureHeader* f, int k){
    return (const uint16_t*)((const uint8_t*)f + f->axes) + (k >> 1) * f->triangle_count;
}

static const TextureReference* model_textures(const FigureHeader* f){
    return (const TextureReference*)((const uint8_t*)f + f->textures);
}

static const FigureTriangle* model_lod_triangles(const FigureHeader* f){
    return (const FigureTriangle*)((const uint8_t*)f + f->lod_triangles);
}

static const uint16_t* model_lod_draw_order(const FigureHeader* f, int k){
    return (const uint16_t*)((const uint8_t*)f + f->lod_axes) + (k >> 1) * f->lod_triangle_count;
}

static const uint16_t* model_lod_points(const FigureHeader* f){
    return (const uint16_t*)((const uint8_t*)f + f->lod_points);
}

static const TextureReference* model_lod_textures(const FigureHeader* f){
    return (const TextureReference*)((const uint8_t*)f + f->lod_textures);
}

static void figure_init(Figure* figure, const uint8_t* model){
    *figure = (Figure){0};
    figure->model = (const FigureHeader*)model;
    figure->pose = model_rest_pose(figure->model);
    figure->scale = V3(FX_ONE, FX_ONE, FX_ONE);
    figure->up = V3(0, 0, FX_ONE);
    figure->transform_dirty = true;
}

static m3 m3_align_up(v3 up){
    fx c = up.z;
    if(c < FXC(-0.995f)) return (m3){{V3(FX_ONE, 0, 0), V3(0, -FX_ONE, 0), V3(0, 0, -FX_ONE)}};
    fx f = fx_recip(FX_ONE + c);
    return (m3){{V3(FX_ONE - fx_mul(fx_mul(f, up.x), up.x), fx_mul(fx_mul(-f, up.x), up.y), up.x),
                 V3(fx_mul(fx_mul(-f, up.x), up.y), FX_ONE - fx_mul(fx_mul(f, up.y), up.y), up.y),
                 V3(-up.x, -up.y, c)}};
}

static m3 m3_from_basis14(v3 front, v3 up){
    v3 right = v3_cross14(front, up);
    v3 r = v3_n14_to_fx(right), f = v3_n14_to_fx(front), u = v3_n14_to_fx(up);
    return (m3){{V3(r.x, f.x, u.x), V3(r.y, f.y, u.y), V3(r.z, f.z, u.z)}};
}

static void figure_update_transform(Figure* figure){
    if(!figure->transform_dirty) return;
    if(figure->use_basis){
        m3 m = m3_identity(), r;
        if(figure->local_pitch){
            r = m3_rotate_x(figure->local_pitch);
            m = m3_mul(&r, &m);
        }
        if(figure->local_roll){
            r = m3_rotate_y(figure->local_roll);
            m = m3_mul(&r, &m);
        }
        if(figure->local_yaw){
            r = m3_rotate_z(-figure->local_yaw);
            m = m3_mul(&r, &m);
        }
        m3 basis = m3_from_basis14(figure->basis_front, figure->basis_up);
        m = m3_mul(&basis, &m);
        v3 offset = V3(0, 0, 0);
        if(figure->rotation_pivot_height && (figure->local_pitch || figure->local_roll)){
            v3 pivot = V3(0, 0, figure->rotation_pivot_height);
            v3 rotated = m3_transform_vector(&m, pivot);
            v3 up_world = v3_n14_to_fx(figure->basis_up);
            offset = v3_sub(v3_scale(up_world, figure->rotation_pivot_height), rotated);
        }
        for(int i = 0; i < 3; i++) m.r[i] = v3_mul(m.r[i], figure->scale);
        figure->transform.m = m;
        figure->transform.o = v3_add(figure->position, offset);
        figure->transform_dirty = false;
        return;
    }
    v3 rot = v3_add(figure->orientation, figure->extra_rotation);
    m3 m = m3_identity(), r;
    r = m3_rotate_x(rot.y);
    m = m3_mul(&r, &m);
    r = m3_rotate_y(rot.z);
    m = m3_mul(&r, &m);
    r = m3_rotate_z(-rot.x);
    m = m3_mul(&r, &m);
    if(figure->up.x || figure->up.y || figure->up.z != FX_ONE){
        r = m3_align_up(figure->up);
        m = m3_mul(&r, &m);
    }

    v3 offset = V3(0, 0, 0);
    if(figure->rotation_pivot_height)
        offset = v3_scale(V3(-m.r[0].z, -m.r[1].z, FX_ONE - m.r[2].z), figure->rotation_pivot_height);
    for(int i = 0; i < 3; i++) m.r[i] = v3_scale(m.r[i], ((const fx*)&figure->scale)[i]);
    figure->transform.m = m;
    figure->transform.o = v3_add(figure->position, offset);
    figure->transform_dirty = false;
}
