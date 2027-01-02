// The gunner under glass: with a cannon of water in Gold Leaf, one of electricity in Toy Time. Aiming, solid hull, hits and water bullets are the
// engine's own (water_bazooka.c, which Deep Dark uses); here are the finer models, the glass that cracks, the electric kind, the sounds and the star
#define GUN_BALLS 5
#define GUN_BROKEN 79                     // ticks that his pieces fly
typedef enum { GN_WAIT, GN_SHOT, GN_TIRE, GN_LAUGH, GN_SHOCK, GN_PANIC, GN_ANGRY, GN_STORM_SIGN, GN_STORM, GN_DOWN } GunnerMood;
static EWRAM_BSS struct {
    int16_t actor;                        // + 1; 0: none
    uint8_t mood, started;
    int16_t mood_ticks, leak;             // leak: 0..599, -1 while he does not
    v3 rest, looks;                       // where the foot of the cannon faces; where he himself does
    struct { v3 at, way; int16_t ticks; } ball[GUN_BALLS];           // at: 1/256 units; ticks 0: none
} g_gun;

static void gunner_reset(void){ memset(&g_gun, 0, sizeof g_gun); }
static bool gunner_electric(const Actor* a){ return a->type == OBJ_ELBAZOOKA; }
static Actor* gunner_actor(void){
    Actor* a = g_gun.actor ? &g_game.actors[g_gun.actor - 1] : NULL;
    return a && a->active && (a->type == OBJ_BAZOOKA || a->type == OBJ_ELBAZOOKA) ? a : NULL;
}
static void gunner_init(Actor* a, const StageObject* o){
    (void)o;
    a->health = 3;
    a->args[0] = 0;
    a->args[1] = a->args[2] = -1;
    a->value = -1;
    a->home = a->position;
    a->target = a->front;
    gunner_reset();
    g_gun.actor = (int16_t)(actor_index(a) + 1);
    g_gun.rest = g_gun.looks = a->front;
    g_gun.leak = -1;
    actor_set_state(a, WATER_BAZOOKA_WAIT, ANIM_BAZOOKA_WAIT);
}
static bool gunner_hidden(const Actor* a){ return a->state == WATER_BAZOOKA_EXPLODE || a->state == WATER_BAZOOKA_BREAKEND; }
static fx gunner_extent(const Actor* a){ (void)a; return FX(900); }
static bool gunner_leaks(void){ return g_gun.leak >= 420; }
static void gunner_pose(const Actor* a, Figure* f){           // the barrel dips towards Mario
    int32_t s = v3_dot14(a->target, a->up);
    f->rotation_pivot_height = FX(WATER_BAZOOKA_CANNON_Y);
    f->local_pitch = s / 64 + (int32_t)((int64_t)s * s / 16384 * s / 16384) / 384;
}
static void gunner_be(Actor* a, int state, int anim){
    actor_set_state(a, state, anim);
    if(anim >= 0) actor_restart_anim(a, anim);
}

// --- balls of electricity: slow, but they turn after Mario -------------------------------------------------------------------------------
static v3 gun_ball_at(int i){ return V3(g_gun.ball[i].at.x >> 8, g_gun.ball[i].at.y >> 8, g_gun.ball[i].at.z >> 8); }
static void gun_ball_ends(int i){
    sound_play(SE_EM_ELECBUBLLET_BREAK, gun_ball_at(i));
    burst_from(gun_ball_at(i), V3(0, 0, 0), g_game.player.up, 60, 16);
    g_gun.ball[i].ticks = 0;
}
static void gun_balls_tick(void){
    Player* p = &g_game.player;
    v3 mario = v3_add(p->figure.position, v3_scale14(p->up, FX(70)));
    for(int i = 0; i < GUN_BALLS; i++){
        if(!g_gun.ball[i].ticks) continue;
        int t = g_gun.ball[i].ticks++;
        v3 at = gun_ball_at(i);
        if(t >= 10 && t < 150 && t % 5 == 0) g_gun.ball[i].way = fin_turned(g_gun.ball[i].way, v3_direction14(v3_sub(mario, at), g_gun.ball[i].way), DEG(4));
        g_gun.ball[i].at = v3_add(g_gun.ball[i].at, v3_scale14(g_gun.ball[i].way, 12 * 256));
        sound_hold(SE_EM_LV_ELECBUBLLET_FLY, at, 200, 128);
        v3 next = gun_ball_at(i);
        RayHit hit;
        if(t >= 360 || (pointer_pressed() && pointer_is_pointing_at(next, FX(130), v3_neg(g_game.camera.front))) ||
           collision_ray(at, v3_add(next, v3_scale14(g_gun.ball[i].way, FX(90))), &hit, COL_NO_CAMERA)){ gun_ball_ends(i); continue; }
        if(p->action != MA_DEATH && !g_mario_held && p->invincible_timer <= 0 && v3_length_exact(v3_sub(mario, next)) < FX(150)){ mario_damage(next, 1); gun_ball_ends(i); }
    }
}
static void gunner_fires(Actor* a){
    if(!gunner_electric(a)){ water_bazooka_shoot(a); return; }
    sound_play(SE_EM_WATERBAZ_SHOT, a->position);
    for(int i = 0; i < GUN_BALLS; i++) if(!g_gun.ball[i].ticks){
        v3 at = v3_add(water_bazooka_point(a, WATER_BAZOOKA_CANNON_Y), v3_scale14(a->target, FX(550)));
        g_gun.ball[i].at = V3(at.x << 8, at.y << 8, at.z << 8);
        g_gun.ball[i].way = a->target;
        g_gun.ball[i].ticks = 1;
        return;
    }
}

// --- he himself --------------------------------------------------------------------------------------------------------------------------
static void gunner_feels(GunnerMood mood){ if(g_gun.mood != mood){ g_gun.mood = mood; g_gun.mood_ticks = 0; } }
static void gunner_mood(Actor* a){
    bool caught = g_mario_link.bind >= 0, panic = a->state == WATER_BAZOOKA_PANIC || a->state == WATER_BAZOOKA_STORM;
    int t = ++g_gun.mood_ticks;
    if(g_gun.mood != GN_DOWN){                                // turns to Mario, as far as the seat lets him
        g_gun.looks = fin_turned(g_gun.looks, v3_direction14(v3_reject14(v3_sub(g_game.player.figure.position, a->home), a->up), g_gun.looks), DEG(1));
        if(v3_dot14(g_gun.looks, a->front) < R14(.866f)){
            v3 side = v3_cross14(a->up, a->front);
            g_gun.looks = v3_add(v3_scale14(a->front, R14(.866f)), v3_scale14(side, v3_dot14(g_gun.looks, side) >= 0 ? R14(.5f) : -R14(.5f)));
        }
    }
    switch(g_gun.mood){
    case GN_WAIT:
        if(caught) gunner_feels(GN_LAUGH);
        else if(panic) gunner_feels(GN_SHOCK);
        else if(a->state == WATER_BAZOOKA_TIRE) gunner_feels(GN_TIRE);
        else if(a->state == WATER_BAZOOKA_SHOT && a->timer <= 1) gunner_feels(GN_SHOT);
        break;
    case GN_SHOT: if(caught) gunner_feels(GN_LAUGH); else if(t >= 65) gunner_feels(GN_WAIT); break;
    case GN_TIRE: if(panic) gunner_feels(GN_SHOCK); else if(a->state != WATER_BAZOOKA_TIRE) gunner_feels(GN_WAIT); break;
    case GN_LAUGH: if(t >= 120) gunner_feels(GN_WAIT); break;
    case GN_SHOCK: if(t >= 19) gunner_feels(GN_PANIC); break;
    case GN_PANIC:
        sound_hold(SE_EM_LV_WATERBAZ_PANIC, a->position, 256, 128);
        if(!panic && !water_bazooka_in_demo(a) && g_game.player.on_ground) gunner_feels(GN_WAIT);
        break;
    case GN_ANGRY: if(!water_bazooka_in_demo(a)) gunner_feels(GN_WAIT); break;
    case GN_STORM: if(a->state != WATER_BAZOOKA_STORM) gunner_feels(GN_WAIT); break;
    case GN_STORM_SIGN: if(!panic) gunner_feels(GN_WAIT); break;
    default: break;
    }
}

// --- the fight ---------------------------------------------------------------------------------------------------------------------------
static void gunner_throws_off(Actor* a){
    static const int16_t drops[4][3] = {{-4899, 33872, 0}, {-4294, 34486, 0}, {-3639, 33892, 0}, {-4294, 33181, 0}};       // Toy Time has four places for it
    if(!water_bazooka_mario_on_top(a)) return;
    Player* p = &g_game.player;
    v3 here = p->figure.position, best = v3_add(a->home, v3_scale14(v3_direction14(v3_reject14(v3_sub(here, a->home), a->up), a->front), FX(800)));
    if(g_game.stage_index == STAGE_TOYTIME){
        fx least = INT32_MAX;
        for(int i = 0; i < 4; i++){
            v3 d = v3_reject14(v3_sub(V3(FX(drops[i][0]), FX(drops[i][1]), here.z), here), a->up);
            fx far = v3_length_exact(d);
            if(far < least){ least = far; best = v3_add(here, d); }
        }
    }
    v3 flat = v3_reject14(v3_sub(best, here), a->up);
    fx far = v3_length_exact(flat);
    mario_take_off(JUMP_FORCED, v3_add(v3_scale14(v3_direction14(flat, a->front), V16(20)), v3_scale14(a->up, V16(10) + far * 4)), true);
    mario_set_action(MA_FALL);
    mario_restart_anim(ANIM_MARIO_FALL);
}
static void gunner_hurt(Actor* a){
    v3 glass = water_bazooka_point(a, WATER_BAZOOKA_TOP_Y + 70);
    g_gun.leak = -1;
    camera_shake(1);
    burst_from(glass, V3(0, 0, 0), a->up, 120, 24);
    sound_play(a->health > 1 ? SE_EM_WATERBAZ_CAPSULE_DAMAGE : SE_EM_WATERBAZ_CAPSULE_BREAK, glass);
    sound_play(SE_EM_WATERBAZ_DAMAGE, glass);
    for(int i = 0; i < GUN_BALLS; i++) if(g_gun.ball[i].ticks) gun_ball_ends(i);
    if(a->health == 3){ gunner_be(a, WATER_BAZOOKA_CRACK, ANIM_BAZOOKA_HURT); gunner_feels(GN_SHOCK); }
    else if(a->health == 2){ gunner_be(a, WATER_BAZOOKA_ANGER, ANIM_BAZOOKA_HURT2); gunner_feels(GN_ANGRY); }
    else { gunner_be(a, WATER_BAZOOKA_BREAKWAIT, -1); gunner_feels(GN_PANIC); }
    a->health--;
    gunner_throws_off(a);
}
static bool gunner_struck(v3 at){                             // a shell that flies, for finds.c
    Actor* a = gunner_actor();
    if(!a || water_bazooka_in_demo(a) || gunner_leaks()) return false;
    if(v3_length_exact(v3_sub(at, water_bazooka_point(a, WATER_BAZOOKA_CANNON_Y))) > FX(380) && v3_length_exact(v3_sub(at, water_bazooka_point(a, WATER_BAZOOKA_TOP_Y + 70))) > FX(230)) return false;
    gunner_hurt(a);
    return true;
}
static void gunner_think(Actor* a){
    Player* p = &g_game.player;
    int step = a->timer - 1;
    bool electric = gunner_electric(a), pinch = a->health <= 1, on_top = water_bazooka_mario_on_top(a), laughs = g_gun.mood == GN_LAUGH, stamped = p->action == MA_HIPDROP || p->action == MA_HIPDROP_LAND || p->action == MA_HIPDROP_START;
    if(!g_gun.actor) gunner_init(a, NULL);
    gun_balls_tick();
    if(electric && pinch && g_gun.leak >= 0 && !water_bazooka_in_demo(a)){
        if(++g_gun.leak >= 600) g_gun.leak = 0;
        if(gunner_leaks()) sound_hold(SE_EM_LV_ELECBAZ_ELEC_LEAK, a->position, 256, 128);
        else if(g_gun.leak >= 300) sound_hold(SE_EM_LV_ELECBAZ_PRE_ELEC_LEAK, a->position, 256, 128);
        v3 d = v3_sub(p->figure.position, a->home);
        fx high = v3_dot14(d, a->up);
        if(gunner_leaks() && !stamped && p->invincible_timer <= 0 && p->action != MA_DEATH && high > -FX(50) && high < FX(700) && v3_length_exact(v3_reject14(d, a->up)) < FX(360)) mario_damage(a->home, 1);
    }
    if(!water_bazooka_in_demo(a) && a->state != WATER_BAZOOKA_PANIC && a->state != WATER_BAZOOKA_STORM && on_top){
        gunner_be(a, WATER_BAZOOKA_PANIC, ANIM_BAZOOKA_WAIT);
        a->args[0] = 0;
        step = 0;
    }
    if(water_bazooka_was_hit(a)){ gunner_hurt(a); gunner_mood(a); return; }
    switch(a->state){
    case WATER_BAZOOKA_WAIT:
        if(laughs){ gunner_be(a, WATER_BAZOOKA_LAUGH, -1); break; }
        if(actor_has_switch(a, SWITCH_A) && !actor_switch_on(a, SWITCH_A)) break;          // Mario is not there yet
        if(step > 0 && p->action != MA_DEATH && !p->figure.hidden) gunner_be(a, WATER_BAZOOKA_AIM, ANIM_BAZOOKA_SWING);
        break;
    case WATER_BAZOOKA_AIM:
        sound_hold(SE_EM_LV_WATERBAZ_TURN, a->position, 256, 128);
        if(water_bazooka_aim(a) || step >= 60){ gunner_be(a, WATER_BAZOOKA_AIMEND, ANIM_BAZOOKA_STOP); sound_play(SE_EM_WATERBAZ_TURN_END, a->position); }
        break;
    case WATER_BAZOOKA_AIMEND:
        if(!actor_anim_done(a)) break;
        if(pinch && !electric) gunner_be(a, WATER_BAZOOKA_SHOTNM, ANIM_BAZOOKA_SHORT);
        else { gunner_be(a, WATER_BAZOOKA_SHOT, ANIM_BAZOOKA_SHOT); a->args[0]++; }
        break;
    case WATER_BAZOOKA_SHOT:
        if(step == 30) gunner_fires(a);
        if(step < 77) break;
        if(a->args[0] >= 3){ a->args[0] = 0; gunner_be(a, WATER_BAZOOKA_TIRE, ANIM_BAZOOKA_TIRE); }
        else gunner_be(a, WATER_BAZOOKA_LAUGH, -1);
        break;
    case WATER_BAZOOKA_SHOTNM:
        if(step == 0){ a->args[0]++; gunner_fires(a); }
        water_bazooka_aim(a);
        if(laughs){ gunner_be(a, WATER_BAZOOKA_LAUGH, -1); break; }
        if(step < 30) break;
        if(a->args[0] >= 5){ a->args[0] = 0; gunner_be(a, WATER_BAZOOKA_TIRE, ANIM_BAZOOKA_TIRE); }
        else gunner_be(a, WATER_BAZOOKA_SHOTNM, ANIM_BAZOOKA_SHORT);
        break;
    case WATER_BAZOOKA_TIRE:
        if(laughs) gunner_be(a, WATER_BAZOOKA_LAUGH, -1);
        else if(step >= 120) gunner_be(a, WATER_BAZOOKA_WAIT, ANIM_BAZOOKA_WAIT);
        break;
    case WATER_BAZOOKA_LAUGH:
        if(laughs) a->args[0] = 0;
        else gunner_be(a, WATER_BAZOOKA_WAIT, ANIM_BAZOOKA_WAIT);
        break;
    case WATER_BAZOOKA_CRACK:
    case WATER_BAZOOKA_ANGER: {
        bool first = a->state == WATER_BAZOOKA_CRACK;
        if(step == (first ? 27 : 20)) sound_play(first ? SE_EV_MOGUBAZ_ANGRY1 : SE_EV_MOGUBAZ_ANGRY2, a->position);
        if(electric && !first) sound_hold(step < 60 ? SE_EM_LV_ELECBAZ_PRE_ELEC_LEAK : SE_EM_LV_ELECBAZ_ELEC_LEAK, a->position, 256, 128);
        if(step < (first ? WATER_BAZOOKA_DAMAGE_FRAMES : 130)) break;
        collectibles_pop(OBJ_STARBIT, v3_add(a->home, v3_scale14(a->up, FX(600))), a->up, first ? 8 : 16);
        sound_play(SE_OJ_STAR_PIECE_BURST_W_F, a->position);
        if(electric && !first) g_gun.leak = 0;
        gunner_be(a, WATER_BAZOOKA_WAIT, ANIM_BAZOOKA_WAIT);
        break; }
    case WATER_BAZOOKA_BREAKWAIT:
        if(step < 5) break;
        gunner_be(a, WATER_BAZOOKA_BREAKSIGN, ANIM_BAZOOKA_DOWN);
        gunner_throws_off(a);
        break;
    case WATER_BAZOOKA_BREAKSIGN:
        sound_hold(SE_EM_LV_WATERBAZ_PRE_EXPLODE, a->position, 256, 128);
        if(step % 24 == 0) burst_from(v3_add(water_bazooka_point(a, 250 + step * 37 % 260), v3_scale14(v3_rotate_axis14(a->front, a->up, DEG(77) * (step / 24)), FX(260))), V3(0, 0, 0), a->up, 90, 20);
        if(step < 230) break;
        gunner_be(a, WATER_BAZOOKA_EXPLODE, -1);
        gunner_feels(GN_DOWN);
        audio_stop_music();
        sound_play(SE_EM_WATERBAZ_EXPLODE, a->position);
        sound_play(SE_EV_MOGUBAZ_DEAD, a->position);
        puff_at(FIRE_SPIDER, water_bazooka_point(a, 300), a->up, a->front, 64);
        camera_shake(2);
        break;
    case WATER_BAZOOKA_EXPLODE:
        if(step == 53){
            v3 at = water_bazooka_point(a, WATER_BAZOOKA_COCKPIT_Y);
            if(!boss_power_star_appear(a, at, FX(3000), true, BOSS_AFTER_BGM)) power_stars_reveal_near(a, FX(3000));
        }
        if(step >= GUN_BROKEN) gunner_be(a, WATER_BAZOOKA_BREAKEND, -1);
        break;
    case WATER_BAZOOKA_BREAKEND:
        if(step < 60) break;
        water_bazooka_collision(a, false, false);
        if(actor_has_switch(a, SWITCH_DEAD)) switch_set(actor_switch_key(a, SWITCH_DEAD), true);
        gunner_reset();
        a->active = 0;
        return;
    case WATER_BAZOOKA_PANIC:
        water_bazooka_aim(a);
        if(!on_top && p->on_ground){ gunner_be(a, WATER_BAZOOKA_WAIT, ANIM_BAZOOKA_WAIT); break; }
        if(step == 180){ gunner_feels(GN_STORM_SIGN); sound_play(SE_EV_MOGUBAZ_PRE_STORM, a->position); }
        if(step >= 180) sound_hold(SE_EM_LV_WATERBAZ_PRE_STORM, a->position, 256, 128);
        if(step >= 300){ gunner_be(a, WATER_BAZOOKA_STORM, -1); gunner_feels(GN_STORM); }
        break;
    case WATER_BAZOOKA_STORM: {
        int32_t t = fx_min(step, 150) * N14_ONE / 150;
        fx turn = DEG(25) - mul14(DEG(25), fx_sin(mul14(t, FX_PI / 2)) << 6);
        a->target = v3_rotate_axis14(a->target, a->up, turn);
        sound_hold(SE_EM_LV_WATERBAZ_STORM, a->position, 256, 128);
        if(on_top && p->action != MA_DEATH) gunner_throws_off(a);
        if(step >= 150) gunner_be(a, WATER_BAZOOKA_WAIT, ANIM_BAZOOKA_WAIT);
        break; }
    }
    if(electric && (a->state == WATER_BAZOOKA_AIM || a->state == WATER_BAZOOKA_AIMEND || a->state == WATER_BAZOOKA_SHOT) && a->timer > 10) sound_hold(SE_EM_LV_ELECBAZ_PRE_SHOOT, a->position, 200, 128);
    if(a->health < 3 && a->state < WATER_BAZOOKA_EXPLODE && g_game.tick % (a->health == 2 ? 50 : 26) == 0) burst_from(water_bazooka_point(a, 430), V3(0, 0, 0), a->up, 50, 24);       // it smokes
    if(a->state < WATER_BAZOOKA_EXPLODE || a->state > WATER_BAZOOKA_BREAKEND) water_bazooka_collision(a, true, !water_bazooka_in_demo(a));
    else water_bazooka_collision(a, false, false);
    a->front = v3_direction14(v3_reject14(a->target, a->up), a->front);
    gunner_mood(a);
}
static void gunner_figures(const CameraView* view){
    static const uint8_t moods[] = {ANIM_GUNNER_WAIT, ANIM_GUNNER_SHOT, ANIM_GUNNER_TIRE, ANIM_GUNNER_LAUGH, ANIM_GUNNER_SHOCK, ANIM_GUNNER_PANIC, ANIM_GUNNER_ANGRY, ANIM_GUNNER_SPINSTART, ANIM_GUNNER_SPIN, ANIM_GUNNER_DOWN};
    for(int i = 0; i < GUN_BALLS; i++){
        if(!g_gun.ball[i].ticks || !view_sphere_visible(view, gun_ball_at(i), FX(150))) continue;
        Figure* f = extra_figure(figure_shockball, gun_ball_at(i), v3_rotate_axis14(g_game.camera.up, g_game.camera.front, DEG(7) * (g_gun.ball[i].ticks % 360) % FX_TAU), v3_neg(g_game.camera.front));
        if(f) extra_figure_show(f);
    }
    const Actor* a = gunner_actor();
    if(!a || !view_sphere_visible(view, a->position, FX(1000))) return;
    bool electric = gunner_electric(a);
    Figure* f;
    if(a->state == WATER_BAZOOKA_EXPLODE){
        f = extra_figure(electric ? figure_elbazookabreak : figure_bazookabreak, a->home, a->up, g_gun.rest);
        if(f){ figure_play(f, (const FigureHeader*)f->model, ANIM_BAZOOKABREAK_BREAK, fx_min(a->timer, GUN_BROKEN - 1) << 8); extra_figure_show(f); }
    } else if(a->state != WATER_BAZOOKA_BREAKEND){
        f = extra_figure(electric ? figure_elbazookabase : figure_bazookabase, a->home, a->up, g_gun.rest);
        if(f) extra_figure_show(f);
        if(a->health > 0){                                    // the glass is the last thing that is left whole
            v3 top = water_bazooka_point(a, WATER_BAZOOKA_TOP_Y);
            f = extra_figure(figure_domeframe, top, a->up, a->front);
            if(f) extra_figure_show(f);
            if(a->health < 3){ f = extra_figure(figure_domecrack, top, a->up, a->front); if(f) extra_figure_show(f); }
            f = extra_figure(figure_domeglass, top, a->up, a->front);
            if(f){ g_extras_faded[f - g_extras] = 9; extra_figure_show(f); }
        }
    }
    if(a->state == WATER_BAZOOKA_BREAKEND || (g_gun.mood == GN_DOWN && g_gun.mood_ticks > 48)) return;
    f = extra_figure(figure_gunner, water_bazooka_point(a, WATER_BAZOOKA_COCKPIT_Y), a->up, g_gun.looks);
    if(!f) return;
    figure_play(f, (const FigureHeader*)figure_gunner, g_gun.mood == GN_WAIT && a->health <= 1 ? ANIM_GUNNER_PINCH : moods[g_gun.mood], g_gun.mood_ticks << 8);
    extra_figure_show(f);
}
