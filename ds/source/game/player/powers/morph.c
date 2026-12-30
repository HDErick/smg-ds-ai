// Boo Mario and Spring Mario: a body of their own (tools/bosses.py) that floats and hops. States and numbers follow the original
// (MarioTeresa, MarioRabbit). They are powers 4 and 5 of power.c, without a time limit: damage, water, light, a launch star or a star end them.
enum { POWER_BOO = 4, POWER_SPRING = 5 };
#define BOO_WAIT_HEIGHT FX(50)
#define BOO_PASS_TICKS 90
#define SPRING_LANDING 10
#define SPRING_CHARGE 23
typedef struct {
    Figure figure;
    fx frame;                    // of its animation
    int16_t clip;
    uint8_t mode;
    // Boo
    v3 before;                   // how fast, before he met a wall
    uint8_t pass, press, push, dizzy, met, drop;
    int8_t fade;                 // how far he has faded, 0 to 32
    // Spring
    uint8_t landed, charged, asked, blocked, thrown, second;
    int16_t lights[12];
    uint8_t light_n;
} Morph;
static EWRAM_BSS Morph g_morph;

static bool morphed(void){ return g_power.mode >= POWER_BOO; }
static bool morph_is(int mode){ return g_power.mode == mode; }
static const FigureHeader* morph_model(void){
    return (const FigureHeader*)(morph_is(POWER_BOO) ? (g_luigi ? figure_luigiboo : figure_marioboo) : (g_luigi ? figure_luigispring : figure_mariospring));
}
static void morph_clip(int clip){ if(g_morph.clip != clip){ g_morph.clip = (int16_t)clip; g_morph.frame = 0; } }
static void morph_clip_again(int clip){ g_morph.clip = (int16_t)clip; g_morph.frame = 0; }
static bool morph_clip_done(void){
    const AnimClip* c = &figure_clips(morph_model())[g_morph.clip];
    return !c->loop && g_morph.frame >> 8 >= (c->key_count - 1) * c->ticks_per_key;
}

static void morph_begin(int mode){
    Player* p = &g_game.player;
    MarioPhysics* m = &g_mario;
    g_morph = (Morph){.mode = (uint8_t)mode};
    g_morph.clip = mode == POWER_BOO ? ANIM_MARIOBOO_CHANGE : ANIM_MARIOSPRING_HOP;
    for(uint32_t i = 0; i < g_game.stage.header->object_count && mode == POWER_BOO; i++){
        const StageObject* o = &g_game.stage.objects[i];
        if(o->type == OBJ_GLARINGLIGHT && (!g_game.scenario || o->scenarios >> (g_game.scenario - 1) & 1) && g_morph.light_n < 12) g_morph.lights[g_morph.light_n++] = (int16_t)i;
    }
    if(p->action == MA_WALL_SLIDE || p->action == MA_HIPDROP || p->action == MA_HIPDROP_START || mode == POWER_BOO){
        if(mode == POWER_BOO) mario_take_off(JUMP_FIRST, V3(0, 0, 0), true);
        mario_set_action(MA_FALL);
    }
    m->squat = m->skidding = false;
    m->spin_timer = 0;
    mario_stop_walk();
    sound_here(SE_SY_MORPH);
}

// Mario again: he falls from where he is
static void morph_over(void){
    Player* p = &g_game.player;
    MarioPhysics* m = &g_mario;
    if(p->action == MA_DEATH || p->action == MA_STAR_GET || p->action == MA_STAR_LAUNCH || g_mario_held) return;
    mario_take_off(JUMP_FIRST, m->jump_vec, true);
    m->hold = false;
    mario_set_action(MA_FALL);
    mario_restart_anim(ANIM_MARIO_FALL);
}

static bool morph_lit(void){
    v3 at = g_game.player.figure.position;
    for(int i = 0; i < g_morph.light_n; i++){
        const StageObject* o = &g_game.stage.objects[g_morph.lights[i]];
        v3 up = v3_from_i16(o->up), d = v3_sub(at, V3(o->position[0], o->position[1], o->position[2]));
        int32_t high = v3_dot14(d, up);
        if(high < 0 || high > 500 * o->scale[1] / 256) continue;
        fx wide = 500 * o->scale[0] / 256;
        if(v3_length_squared64(v3_reject14(d, up)) < (uint64_t)((int64_t)wide * wide)) return true;
    }
    return false;
}

static void morph_turn(int32_t rate){
    Player* p = &g_game.player;
    MarioPhysics* m = &g_mario;
    p->front = v3_tangent14(v3_blend14(p->front, m->move_dir, rate), p->up, p->front);
}
static v3 morph_limit(v3 h, int32_t most){
    if(v3_length_squared64(h) > (uint64_t)((int64_t)most * most)) return v3_set_length(h, most, h);
    return h;
}

// --- Boo -----------------------------------------------------------------------------------------------------------------------
static bool boo_passes(const CollisionTriangle* t){ return t->wall_code == 4 && g_morph.pass && morph_is(POWER_BOO); }

static v3 boo_rise(v3 v, v3 up, int32_t more){             // upwards; how fast he may rise and drop
    int32_t vs = vertical_speed(v, up) + more, drop = G(16.0f);
    if(g_morph.drop) drop += drop / 2 * fx_sin((fx)((int64_t)FX_TAU / 2 * g_morph.pass / BOO_PASS_TICKS)) / FX_ONE;
    return v3_add(horizontal(v, up), v3_scale14(up, fx_clamp(vs, -drop, G(8.0f))));
}

static v3 boo_reflect(v3 v, v3 normal){
    int32_t into = v3_dot14(v, normal);
    v = v3_sub(v, v3_scale14(normal, into));
    v = v3_add(v, v3_scale14(normal, into < 0 ? -into : into * 3 / 2));
    if(!g_morph.met){
        sound_here(SE_PM_TERESA_MARIO_BOUND);
        sound_here(SE_PV_GUARD);
        morph_clip_again(ANIM_MARIOBOO_HIT);
        g_morph.dizzy = 10;
        g_morph.pass = 0;
    }
    if(g_morph.met < 100) g_morph.met++;
    return v;
}

static v3 fan_wind(v3 at);
static v3 boo_move(const KeyState* keys){
    Player* p = &g_game.player;
    MarioPhysics* m = &g_mario;
    Morph* b = &g_morph;
    v3 up = p->up, v = m->jump_vec;
    fx high = p->has_floor_below ? p->height_above_ground : FX(900);
    m->jumping = true;
    p->action = MA_FALL;
    if(!b->pass) b->drop = false;
    bool first = false;
    if(keys->pressed & KEY_A){ first = !b->press; b->press = 2; }
    if(b->press) b->press--;

    RayHit hit;
    v3 middle = v3_add(p->figure.position, v3_scale14(up, FX(100)));
    if(vertical_speed(v, up) > 0 && collision_ray(middle, v3_add(middle, v3_scale14(up, FX(120))), &hit, 0) && v3_dot14(hit.normal, up) < -R14(0.17f)) v = boo_reflect(v, hit.normal);
    else if(p->on_wall) v = boo_reflect(b->before, p->wall_normal);
    else b->met = 0;

    if(b->dizzy){ b->dizzy--; b->push = 0; v = v3_scale14(v, R14(0.98f)); }
    if(!m->stick) v = v3_scale14(v, R14(0.99f));

    if(b->pass < BOO_PASS_TICKS - 30 && ((b->press && !b->dizzy) || b->push)){
        v = boo_rise(v, up, first ? (vertical_speed(v, up) < 0 ? G(2.0f) : G(0.4f)) : G(0.25f));
        if(b->press){
            sound_hold(SE_PM_LV_AIR_WALK, p->figure.position, 256, 128);
            if(first) b->push = 8;
            else if(b->push < 15) b->push = 2;
        }
        if(b->push) b->push--;
    }
    int32_t vs = vertical_speed(v, up);
    if(high > BOO_WAIT_HEIGHT){                              // sinks slowly, slower still near the ground
        fx far = high - BOO_WAIT_HEIGHT;
        v = boo_rise(v, up, -(b->drop ? G(0.25f) : G(0.1f)) * fx_min(far, FX(100)) / FX(100));
        vs = vertical_speed(v, up);
        if(-vs * 3 / 2 > far << 8) v = v3_add(horizontal(v, up), v3_scale14(up, vs * 3 / 4));
    } else if(vs < G(2.0f)) v = v3_add(horizontal(v, up), v3_scale14(up, fx_min(BOO_WAIT_HEIGHT - high, FX(8)) << 6));

    if(!b->dizzy && m->stick){
        morph_turn(R14(0.08f));
        v3 h = v3_add(horizontal(v, up), v3_scale14(m->move_dir, b->pass > BOO_PASS_TICKS / 2 ? G(2.0f) : G(0.3f)));
        v = v3_add(morph_limit(h, G(10.0f)), v3_scale14(up, vertical_speed(v, up)));
    }
    if(keys->pressed & KEY_R){
        if(vertical_speed(v, up) > 0) v = horizontal(v, up);
        morph_clip_again(ANIM_MARIOBOO_QUICK);
        sound_here(SE_PV_LIFT_UP);
    }
    if(keys->pressed & KEY_B && !b->pass){                    // through walls that let ghosts pass
        b->pass = BOO_PASS_TICKS;
        b->drop = !m->stick && vertical_speed(v, up) < -G(1.0f) && v3_length_exact(horizontal(v, up)) < -vertical_speed(v, up);
        sound_here(SE_PM_TERESA_MARIO_VANISH);
        sound_here(SE_PV_TWIST_START);
        morph_clip_again(ANIM_MARIOBOO_SPIN);
    } else if(b->pass && !--b->pass) sound_here(SE_PM_TERESA_MARIO_APPEAR);
    b->fade = (int8_t)fx_clamp(b->fade + (b->pass ? 2 : -1), 0, 32);
    if(!b->met) sound_hold(SE_PM_LV_TERESA_MARIO_FLY, p->figure.position, 256, 128);

    // his animation
    vs = vertical_speed(v, up);
    bool busy = (b->clip == ANIM_MARIOBOO_HIT || b->clip == ANIM_MARIOBOO_SPIN || b->clip == ANIM_MARIOBOO_CHANGE || b->clip == ANIM_MARIOBOO_QUICK) && !morph_clip_done();
    if(!busy){
        if(b->press || b->push) morph_clip(ANIM_MARIOBOO_FLY);
        else if(vs <= -G(1.0f)) morph_clip(ANIM_MARIOBOO_FALL);
        else morph_clip(v3_length_squared64(horizontal(v, up)) > (uint64_t)G(4.0f) * G(4.0f) ? ANIM_MARIOBOO_RUN : ANIM_MARIOBOO_WAIT);
    }
    v3 blow = fan_wind(p->figure.position);                   // the fans carry him along
    int32_t strong = v3_length_exact(blow);
    if(strong) sound_hold(SE_PM_LV_T_MARIO_RIDE_WIND, p->figure.position, fx_min(strong / 64, 256), 128);
    v = v3_add(v, v3_scale14(blow, R14(0.2f) >> 6));
    m->jump_vec = b->before = v;
    m->air_frames++;
    if(b->light_n && morph_lit()) mario_power_end();
    return v;
}

// --- Spring --------------------------------------------------------------------------------------------------------------------
static v3 spring_move(const KeyState* keys){
    Player* p = &g_game.player;
    MarioPhysics* m = &g_mario;
    Morph* s = &g_morph;
    v3 up = p->up, none = V3(0, 0, 0);
    bool ask = keys->pressed & KEY_A;
    if(s->asked) s->asked--;
    if(!m->jumping){                                         // stands on the spring: soon off again, after a wait higher
        if(!s->landed){
            s->charged = s->thrown = 0;
            sound_here(SE_PM_HOPPER_BOUND);
            morph_clip_again(s->second ? ANIM_MARIOSPRING_HOPB : ANIM_MARIOSPRING_HOP);
        }
        s->landed++;
        mario_stop_walk();
        m->ratio = 0;
        p->action = MA_WAIT;
        if(s->landed < SPRING_LANDING){
            if((ask || s->asked) && !s->charged){ s->charged = 1; morph_clip_again(s->second ? ANIM_MARIOSPRING_HIGHB : ANIM_MARIOSPRING_HIGH); }
            return none;
        }
        if(s->charged && s->landed < SPRING_CHARGE){ sound_hold(SE_PM_LV_HOPPER_PRE_JUMP, p->figure.position, 256, 128); return none; }
        v3 h = morph_limit(horizontal(s->before, up), G(20.0f));
        h = V3(h.x / 2, h.y / 2, h.z / 2);
        mario_take_off(JUMP_FIRST, v3_add(h, v3_scale14(up, s->charged ? G(60.0f) : G(22.0f))), true);
        if(s->charged){ sound_here(SE_PV_JUMP_JOY); sound_here(SE_PM_HOPPER_JUMP); }
        else if(m->stick) morph_clip_again(s->second ? ANIM_MARIOSPRING_GOB : ANIM_MARIOSPRING_GO);
        if(s->charged || m->stick) s->second ^= 1;
        s->landed = 0;
        p->action = MA_JUMP;
    }
    s->landed = 0;
    if(ask) s->asked = 3;
    int32_t vs = vertical_speed(m->jump_vec, up);
    v3 h = horizontal(m->jump_vec, up);
    if(p->on_wall && s->asked && p->wall_code != 1 && p->wall_code != 8 && p->height_above_ground > FX(30)){      // off a wall
        s->asked = 0; s->thrown = 1; s->blocked = 60; s->charged = 0;
        vs = G(5.5f) + fx_max(vs, 0);
        h = v3_scale14(p->wall_normal, G(11.0f));
        p->front = v3_tangent14(p->wall_normal, up, p->front);
        morph_clip_again(ANIM_MARIOSPRING_WALL);
        sound_here(SE_PM_HOPPER_BOUND);
    }
    v3 displacement = v3_add(h, v3_scale14(up, vs));
    if(m->stick){
        if(s->blocked) s->blocked--;
        else {
            morph_turn(s->charged ? R14(0.2f) : R14(0.08f));
            h = v3_add(h, v3_scale14(p->front, !s->charged ? G(0.5f) : vs > 0 ? G(0.075f) : G(0.25f)));
        }
    }
    if(!s->thrown) h = morph_limit(h, G(10.0f));
    if(s->charged) vs -= vs > 0 ? G(1.2f) : G(1.0f);
    else vs -= vs > 0 ? G(1.0f) : G(0.75f);
    m->jump_vec = s->before = v3_add(h, v3_scale14(up, fx_max(vs, -G(50.0f))));
    p->action = vs > 0 ? MA_JUMP : MA_FALL;
    m->air_frames++;
    if(keys->pressed & KEY_R && p->height_above_ground >= C_HIPDROP_MIN_HEIGHT){
        mario_start_hipdrop();
        morph_clip_again(ANIM_MARIOSPRING_DROPSTART);
        s->charged = 0;
        return none;
    }
    return displacement;
}

// --- called from mario.c, power.c and game.c --------------------------------------------------------------------------------------
static bool morph_move(const KeyState* keys, v3* displacement){
    Player* p = &g_game.player;
    if(!morphed()) return false;
    if(p->water_state != WATER_DRY || water_query(p->figure.position, p->gravity_up, NULL)){ mario_power_end(); return false; }
    if(morph_is(POWER_BOO)){ *displacement = boo_move(keys); return true; }
    if(p->action == MA_HIPDROP_START || p->action == MA_HIPDROP){
        if(p->action == MA_HIPDROP) morph_clip(ANIM_MARIOSPRING_DROP);
        g_morph.landed = 0;
        g_morph.before = V3(0, 0, 0);
        return false;
    }
    *displacement = spring_move(keys);
    return true;
}
static bool morph_landing(void){                              // mario_land does nothing but note it
    if(!morphed() || g_game.player.action == MA_HIPDROP) return false;
    g_game.player.on_ground = true;
    return true;
}
static void morph_tick(void){                                  // what ends it, whatever Mario does
    int action = g_game.player.action;
    if(morphed() && (action == MA_STAR_LAUNCH || action == MA_STAR_GET || action == MA_DEATH || g_mario_held)) mario_power_end();
}

// His figure in the place of Mario's
static Figure* morph_figure(void){
    if(!morphed()) return NULL;
    const Figure* p = &g_game.player.figure;
    Morph* g = &g_morph;
    Figure* f = &g->figure;
    const FigureHeader* model = morph_model();
    if(f->model != model) figure_init(f, (const uint8_t*)model);
    f->use_basis = true;
    f->scale = p->scale; f->position = p->position; f->basis_front = p->basis_front; f->basis_up = p->basis_up;
    f->has_shadow = p->has_shadow; f->shadow = p->shadow; f->hidden = p->hidden; f->transform_dirty = true;
    const AnimClip* c = &figure_clips(model)[g->clip];
    int length = (c->loop ? c->key_count : c->key_count - 1) * c->ticks_per_key << 8;
    if(g_game.scene != SCENE_PAUSE && !cutscene_blocks(BLOCK_MARIO_ANIM)) g->frame += FX_ONE;
    if(g->frame >= length) g->frame = c->loop ? g->frame - length : length;
    figure_play(f, model, g->clip, g->frame);
    figure_update_transform(f);
    gx_see_through(g->fade);
    return f;
}
