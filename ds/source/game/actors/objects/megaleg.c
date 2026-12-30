// Megaleg, the walking machine at the end of dome 1. Its parts come from the disc: tools/galaxy.py puts them together by joint
// ("machine" in galaxies.json) and moving_parts.c draws them and makes them solid. How it moves and fights is written anew, to play like
// the original: it walks around the little planet and stamps on Mario. Its parts have a gravity of their own, so he can jump onto a
// foot and run up the leg to its head. There it fires Bullet Bills, and those have to be led into the glass dome on top.
enum { MEGA_AWAY = 64, MEGA_FALLS, MEGA_WALKS, MEGA_ENDS, MEGA_LANDS, MEGA_GONE };
enum { MEGA_BODY, MEGA_UPPER, MEGA_LOWER, MEGA_FOOT, MEGA_SHELL, MEGA_CORE };      // the order in galaxies.json; + 10 for every leg
#define MEGA_HIGH FX(5265)                // its middle above the planet's, and its ankles: as in the original's skeleton
#define MEGA_ANKLE FX(2998)
#define MEGA_LIMB FX(4000)
#define MEGA_HIP FX(2700)
#define MEGA_DOME FX(2960)
#define MEGA_PULL FX(220)
#define MEGA_STEP_TICKS 84
#define MEGA_BILLS 3
#define MEGA_HITS 3
static EWRAM_BSS struct {
    v3 up, front, middle, ankle[3], knee[3], hip[3], out[3], across[3], from, to, look;     // across: along the width of the shin
    struct { v3 at, way; int16_t age; } bill[MEGA_BILLS];
    int16_t rest, step, reload, fall;
    int8_t foot, last;                    // the foot in the air, -1: none; the one before
    bool on, ridden, there;               // Mario belongs to it; he stands on it
} g_mega;
static v3 mega_planet;

static void megaleg_reset(void){
    memset(&g_mega, 0, sizeof g_mega);
    g_mega.foot = g_mega.last = -1;
}
static void megaleg_init(Actor* a, const StageObject* o){
    (void)o;
    a->health = 0;
    a->home = mega_planet = a->position;
    actor_set_state(a, MEGA_AWAY, -1);
}
static const Actor* megaleg_here(void){
    if(g_game.stage_index != STAGE_ROBOTREACTOR) return NULL;
    for(int i = 0; i < g_game.actor_count; i++) if(g_game.actors[i].active && g_game.actors[i].type == OBJ_MEGALEG) return &g_game.actors[i];
    return NULL;
}
static v3 mega_from_planet(v3 p){ return v3_direction14(v3_sub(p, mega_planet), g_mega.up); }
static v3 mega_side(void){ return v3_cross14(g_mega.up, g_mega.front); }
static v3 mega_outward(int k){            // where a leg points, seen from the middle
    v3 x = mega_side();
    return k == 0 ? v3_neg(x) : v3_direction14(v3_add(v3_scale14(x, R14(0.5f)), v3_scale14(g_mega.front, k == 1 ? R14(0.866f) : -R14(0.866f))), x);
}
static v3 mega_ideal(int k){ return v3_direction14(v3_add(v3_scale14(g_mega.up, R14(0.259f)), v3_scale14(mega_outward(k), R14(0.966f))), g_mega.up); }

static void mega_pose(fx high){
    g_mega.middle = v3_add(mega_planet, v3_scale14(g_mega.up, MEGA_HIGH + high));
    for(int k = 0; k < 3; k++){
        v3 out = g_mega.out[k] = mega_outward(k), hip = g_mega.hip[k] = v3_add(g_mega.middle, v3_scale14(out, MEGA_HIP));
        v3 d = v3_sub(g_mega.ankle[k], hip), way = v3_direction14(d, v3_neg(g_mega.up)), bend = v3_tangent14(out, way, g_mega.up);
        fx half = fx_min(v3_length_exact(d) / 2, MEGA_LIMB - FX(60));
        g_mega.knee[k] = v3_add(v3_add(hip, v3_scale14(d, N14_ONE / 2)), v3_scale14(bend, (fx)isqrt32_arm((uint32_t)(MEGA_LIMB * MEGA_LIMB - half * half))));
        g_mega.across[k] = v3_cross14(v3_direction14(v3_sub(g_mega.knee[k], g_mega.ankle[k]), g_mega.up), v3_tangent14(v3_sub(g_mega.knee[k], hip), v3_direction14(v3_sub(g_mega.knee[k], g_mega.ankle[k]), g_mega.up), out));
    }
}

// For moving_parts.c
static bool megaleg_part_there(int part){
    const Actor* a = megaleg_here();
    if(!a || !g_mega.there) return false;
    return part == MEGA_SHELL ? a->health == 0 : true;
}
static void megaleg_part(int part, v3* at, v3* up, v3* front){
    int k = part / 10;
    *up = g_mega.up;
    *front = g_mega.front;
    v3 shin = v3_direction14(v3_sub(g_mega.knee[k], g_mega.ankle[k]), g_mega.up), thigh = v3_direction14(v3_sub(g_mega.knee[k], g_mega.hip[k]), g_mega.out[k]);
    switch(part % 10){
    case MEGA_BODY: *at = g_mega.middle; return;
    case MEGA_SHELL: *at = v3_add(g_mega.middle, v3_scale14(g_mega.up, MEGA_DOME)); return;
    case MEGA_CORE: *at = v3_add(g_mega.middle, v3_scale14(g_mega.up, MEGA_DOME + FX(120))); return;
    case MEGA_UPPER: *at = g_mega.hip[k]; *front = thigh; *up = v3_tangent14(shin, thigh, g_mega.up); return;
    case MEGA_LOWER: *at = g_mega.knee[k]; *up = shin; *front = v3_tangent14(thigh, shin, g_mega.out[k]); return;
    default: *at = g_mega.ankle[k]; *up = mega_from_planet(*at); *front = v3_tangent14(g_mega.out[k], *up, g_mega.front);
    }
}
static void megaleg_ridden(void){ g_mega.ridden = true; }

// The nearest part's middle line, and how far its surface is
static v3 mega_heart(void){ return v3_add(g_mega.middle, v3_scale14(g_mega.up, FX(500))); }      // the middle of the dome that is its head
static fx mega_nearest(v3 p, v3* line, bool* head){
    fx best = v3_length_exact(v3_sub(p, mega_heart())) - FX(2550) - MEGA_PULL;      // the head comes before a leg: that is how he gets over from the hip
    *head = true;
    *line = mega_heart();
    for(int k = 0; k < 3; k++) for(int limb = 0; limb < 2; limb++){
        v3 from = limb ? g_mega.knee[k] : g_mega.ankle[k], to = limb ? g_mega.hip[k] : g_mega.knee[k], way = v3_direction14(v3_sub(to, from), g_mega.up);
        fx along = fx_clamp(v3_dot14(v3_sub(p, from), way), 0, MEGA_LIMB), thick = FX(720);
        v3 q = v3_add(from, v3_scale14(way, along));
        if(!limb && along > FX(1250)){                         // the shin is a broad plate: flat in front and behind, round at its edges
            fx half = fx_min((along - FX(1250)) * 2, FX(350)) + fx_clamp((along - FX(3000)) * 2, 0, FX(600));
            q = v3_add(q, v3_scale14(g_mega.across[k], fx_clamp(v3_dot14(v3_sub(p, q), g_mega.across[k]), -half, half)));
            thick = FX(450);
        }
        fx away = v3_length_exact(v3_sub(p, q)) - thick;
        if(away < best){ best = away; *line = q; *head = false; }
    }
    return *head ? best + MEGA_PULL : best;
}
static void megaleg_gravity(v3 p, GravitySample* g){
    if(!g_mega.on) return;
    v3 line;
    bool head;
    mega_nearest(p, &line, &head);
    g->up = v3_direction14(v3_sub(p, line), g->up);
    if(g->index < 0) g->index = 0;
}
// Its head is hollow: who gets in comes out again
static void mega_push_out(void){
    v3 p = g_game.player.figure.position, line;
    bool head;
    if(!g_mega.on) return;
    fx away = mega_nearest(p, &line, &head);
    if(away < (head ? -FX(900) : -FX(330))) mario_nudge(v3_scale14(v3_direction14(v3_sub(p, line), g_mega.up), FX(40)));
}
static void mega_belongs(void){           // does Mario belong to it, or to the planet?
    const Player* p = &g_game.player;
    v3 line;
    bool head;
    fx away = mega_nearest(p->figure.position, &line, &head), high = v3_length_exact(v3_sub(p->figure.position, mega_planet)) - FX(2500);
    if(head && v3_dot14(v3_sub(p->figure.position, g_mega.middle), g_mega.up) < -FX(650)) g_mega.on = false;       // under the rim: he falls
    else if(g_mega.ridden) g_mega.on = true;
    else if(g_mega.on) g_mega.on = away < FX(1500) && !(p->on_ground && high < FX(250));
    else g_mega.on = !p->on_ground && away < FX(200) && high > FX(330);
    g_mega.ridden = false;
}

static void mega_begin_step(void){
    static const int32_t near = R14(0.88f);                    // no farther than 28 degrees from where the foot would be at rest
    v3 mario = mega_from_planet(g_game.player.figure.position);
    int best = -1;
    int32_t score = -4 * N14_ONE;
    bool chase = !(g_mega.last & 1) || g_mega.last < 0;
    for(int k = 0; k < 3; k++){
        if(k == g_mega.last) continue;
        v3 ideal = mega_ideal(k);
        int32_t s = chase ? v3_dot14(ideal, mario) : -v3_dot14(ideal, mega_from_planet(g_mega.ankle[k]));
        if(s > score){ score = s; best = k; }
    }
    v3 ideal = mega_ideal(best), to = mario;
    for(int i = 0; i < 12 && v3_dot14(to, ideal) < near; i++) to = v3_blend14(to, ideal, R14(0.25f));
    g_mega.foot = (int8_t)best;
    g_mega.from = mega_from_planet(g_mega.ankle[best]);
    g_mega.to = to;
    g_mega.step = 0;
    audio_play_effect(SFX_ICEKING_ANGRY1, 2);
}
static void mega_walk(const Actor* a){
    if(g_mega.foot < 0){
        if(g_mega.on){ g_mega.rest = fx_max(g_mega.rest, 60); return; }          // with Mario on it, it stands
        if(--g_mega.rest <= 0) mega_begin_step();
        return;
    }
    int t = ++g_mega.step, k = g_mega.foot;
    int32_t part = t * N14_ONE / MEGA_STEP_TICKS;
    v3 way = v3_blend14(g_mega.from, g_mega.to, fx_min(part * 5 / 4, N14_ONE));
    fx lift = (fx)((int64_t)FX(3600) * part / N14_ONE * (N14_ONE - part) / N14_ONE);
    g_mega.ankle[k] = v3_add(mega_planet, v3_scale14(way, MEGA_ANKLE + lift));
    if(t < MEGA_STEP_TICKS) return;
    g_mega.last = (int8_t)k;
    g_mega.foot = -1;
    g_mega.rest = (int16_t)(210 - 30 * a->health);
    camera_shake(1);
    audio_play_effect(SFX_ROCK_BREAK, 4);
    v3 sole = v3_add(mega_planet, v3_scale14(way, FX(2500)));
    if(!g_mega.on && hazard_near(sole, FX(900))) mario_damage(sole, 1);
}
static void mega_lean(void){              // the body follows the feet
    v3 n = v3_cross14(v3_direction14(v3_sub(g_mega.ankle[1], g_mega.ankle[0]), g_mega.up), v3_direction14(v3_sub(g_mega.ankle[2], g_mega.ankle[0]), g_mega.up));
    n = v3_direction14(n, g_mega.up);
    if(v3_dot14(n, g_mega.up) < 0) n = v3_neg(n);
    g_mega.up = v3_blend14(g_mega.up, n, R14(0.035f));
    v3 t[3];
    for(int k = 0; k < 3; k++) t[k] = v3_tangent14(v3_sub(g_mega.ankle[k], mega_planet), g_mega.up, mega_outward(k));
    v3 x = v3_tangent14(v3_sub(v3_add(t[1], t[2]), t[0]), g_mega.up, mega_side());
    g_mega.front = v3_tangent14(v3_blend14(g_mega.front, v3_cross14(x, g_mega.up), R14(0.035f)), g_mega.up, g_mega.front);
}

static v3 mega_cannon(int k){ return v3_add(v3_add(g_mega.middle, v3_scale14(g_mega.out[k], -FX(2450))), v3_scale14(g_mega.up, FX(500))); }
static void mega_burst(int i, fx reach){
    v3 at = g_mega.bill[i].at;
    g_mega.bill[i].age = 0;
    camera_shake(1);
    audio_play_effect(SFX_METBO_EXPLODE, 4);
    if(hazard_near(at, reach + C_BODY_RADIUS)) mario_damage(at, 1);
}
static void mega_hit(Actor* a, v3 at){
    a->health++;
    collectibles_pop_spread(OBJ_STARBIT, at, g_mega.up, 8, 60, 50);
    audio_play_effect(a->health == 1 ? SFX_ROCK_BREAK : SFX_ICEKING_DAMAGE, 5);
    memset(g_mega.bill, 0, sizeof g_mega.bill);
    g_mega.reload = 200;
    if(a->health >= MEGA_HITS) actor_set_state(a, MEGA_ENDS, -1);
    else if(a->health == 1) audio_play_music(MUSIC_BOSS_02_B);
}
static void mega_bills(Actor* a){
    v3 mario = g_game.player.figure.position;
    fx radius = v3_length_exact(v3_sub(mario, g_mega.middle));
    bool up_there = g_mega.on && radius < FX(3900);
    if(up_there && --g_mega.reload <= 0){
        int best = 0;
        fx far = INT32_MAX;
        for(int k = 0; k < 3; k++){                            // from the nearest cannon that is not right beside him
            fx d = v3_length_exact(v3_sub(mega_cannon(k), mario));
            if(d > FX(1300) && d < far){ far = d; best = k; }
        }
        for(int i = 0; i < MEGA_BILLS; i++) if(!g_mega.bill[i].age){
            g_mega.bill[i].at = mega_cannon(best);
            g_mega.bill[i].way = g_mega.up;
            g_mega.bill[i].age = 1;
            audio_play_effect(SFX_BUOY_EM_KILLER_FIRING, 3);
            break;
        }
        g_mega.reload = (int16_t)(200 - 35 * a->health);
    }
    v3 dome = v3_add(g_mega.middle, v3_scale14(g_mega.up, MEGA_DOME + FX(250)));
    for(int i = 0; i < MEGA_BILLS; i++){
        if(!g_mega.bill[i].age) continue;
        int t = g_mega.bill[i].age++;
        v3 p = g_mega.bill[i].at, up = v3_direction14(v3_sub(p, g_mega.middle), g_mega.up);
        v3 way = v3_blend14(g_mega.bill[i].way, v3_tangent14(v3_sub(mario, p), up, g_mega.bill[i].way), R14(0.045f));
        g_mega.bill[i].way = way = v3_tangent14(way, up, g_mega.bill[i].way);
        fx now = v3_length_exact(v3_sub(p, g_mega.middle)), want = fx_clamp(radius + FX(80), FX(2300), FX(3800));     // it keeps to the height Mario is at
        p = v3_add(v3_add(p, v3_scale14(way, FX(13 + 2 * a->health))), v3_scale14(up, fx_clamp(want - now, -FX(12), FX(12))));
        g_mega.bill[i].at = p;
        if(v3_length_exact(v3_sub(p, dome)) < FX(a->health ? 640 : 930)){
            mega_burst(i, FX(150));
            mega_hit(a, p);
            return;
        }
        if(t > 480 || hazard_near(p, FX(60) + C_BODY_RADIUS)) mega_burst(i, FX(110));
    }
}

static void megaleg_think(Actor* a){
    const Player* p = &g_game.player;
    if(a->state == MEGA_GONE || p->action == MA_DEATH) return;
    switch(a->state){
    case MEGA_AWAY: {
        if(!p->on_ground || v3_length_exact(v3_sub(p->figure.position, mega_planet)) > FX(2900)) return;
        audio_play_music(MUSIC_BOSS_02_A);
        boss_restart_here(10, 2);
        g_mega.foot = g_mega.last = -1;
        g_mega.up = V3(0, 0, N14_ONE);
        v3 mario = mega_from_planet(p->figure.position);       // it comes down with Mario between two of its feet
        g_mega.front = v3_cross14(v3_tangent14(mario, g_mega.up, V3(0, N14_ONE, 0)), g_mega.up);
        g_mega.look = p->front;
        g_mega.there = true;
        g_mega.rest = 200;
        g_mega.reload = 60;
        actor_set_state(a, MEGA_FALLS, -1);
        } // fallthrough
    case MEGA_FALLS: {
        int left = fx_max(130 - a->timer, 0);
        fx high = FX(left * left * 3 / 4);
        for(int k = 0; k < 3; k++) g_mega.ankle[k] = v3_add(v3_add(mega_planet, v3_scale14(mega_ideal(k), MEGA_ANKLE)), v3_scale14(g_mega.up, high));
        mega_pose(high);
        if(left) return;
        camera_shake(2);
        audio_play_effect(SFX_ROCK_BREAK, 5);
        actor_set_state(a, MEGA_WALKS, -1);
        return; }
    case MEGA_WALKS:
        mega_belongs();
        mega_push_out();
        mega_walk(a);
        mega_lean();
        mega_pose(FX(34) * fx_sin(FX_TAU * (g_game.tick % 170) / 170) / FX_ONE);
        mega_bills(a);
        return;
    case MEGA_ENDS:
        mega_belongs();
        mega_pose(FX(a->timer % 6 < 3 ? 14 : -14));
        if(a->timer % 24 == 12){ camera_shake(1); audio_play_effect(SFX_METBO_EXPLODE, 4); }
        if(a->timer < 160) return;
        camera_shake(2);
        audio_play_effect(SFX_BOSS_BUG_EXPLODE, 5);
        collectibles_pop_spread(OBJ_STARBIT, v3_add(p->figure.position, v3_scale14(p->up, FX(150))), p->up, 10, 60, 60);
        g_mega.there = g_mega.on = false;
        actor_set_state(a, MEGA_LANDS, -1);
        return;
    case MEGA_LANDS:                      // the star waits until Mario is down on the planet again: he does not move while it appears
        if(a->timer < 40 || (!p->on_ground && a->timer < 900)) return;
        if(!boss_power_star_appear(a, v3_add(mega_planet, v3_scale14(g_mega.up, FX(4200))), FX(9000), true, BOSS_AFTER_BGM)) power_stars_reveal_near(a, FX(9000));
        actor_set_switch_dead(a, FX(9000));
        a->state = MEGA_GONE;
        a->active = 0;
        return;
    }
}

// On the planet it looks at the nearest foot, on the machine along the leg and up to the dome
static bool megaleg_camera_on(void){
    const Actor* a = megaleg_here();
    return a && a->state >= MEGA_FALLS && a->state < MEGA_GONE && v3_length_exact(v3_sub(g_game.player.figure.position, mega_planet)) < FX(12000);
}
static bool megaleg_camera(void){
    if(!megaleg_camera_on()) return false;
    GalaxyCamera* c = &g_gcam;
    v3 at = g_game.player.figure.position, up = g_game.player.up, goal = v3_add(g_mega.middle, v3_scale14(g_mega.up, MEGA_DOME));
    int leg = 0;
    fx near = INT32_MAX;
    for(int k = 0; k < 3; k++) for(int limb = 0; limb < 2; limb++){
        v3 from = limb ? g_mega.knee[k] : g_mega.ankle[k], way = v3_direction14(v3_sub(limb ? g_mega.hip[k] : g_mega.knee[k], from), g_mega.up);
        fx d = v3_length_exact(v3_sub(at, v3_add(from, v3_scale14(way, fx_clamp(v3_dot14(v3_sub(at, from), way), 0, MEGA_LIMB)))));
        if(d < near){ near = d; leg = k * 2 + limb; }
    }
    v3 line;
    bool head;
    mega_nearest(at, &line, &head);
    if(!g_mega.on) goal = g_mega.ankle[leg / 2];
    else if(!head) goal = leg & 1 ? v3_add(g_mega.middle, v3_scale14(g_mega.up, FX(1200))) : g_mega.knee[leg / 2];
    v3 way = v3_tangent14(v3_sub(goal, at), up, g_mega.look);
    if(v3_length_exact(v3_reject14(v3_sub(goal, at), up)) < FX(500)) way = v3_tangent14(g_mega.look, up, way);
    g_mega.look = v3_tangent14(v3_blend14(g_mega.look, way, cam_ease(R14(0.035f), g_cam_ticks)), up, way);
    fx back = g_mega.on ? FX(1450) : FX(1500), high = g_mega.on ? FX(1500) : FX(620);
    v3 watch = v3_add(at, v3_add(v3_scale14(up, g_mega.on ? FX(130) : FX(420)), v3_scale14(g_mega.look, FX(300))));
    v3 eye = v3_add(at, v3_add(v3_scale14(up, high), v3_scale14(g_mega.look, -back)));
    int32_t ease = cam_ease(R14(0.12f), g_cam_ticks);
    c->watch = v3_add(c->watch, v3_scale14(v3_sub(watch, c->watch), ease));
    c->eye = v3_add(c->eye, v3_scale14(v3_sub(eye, c->eye), ease));
    c->up = v3_direction14(v3_blend14(c->up, up, ease), up);
    return true;
}

static void megaleg_figures(const CameraView* view){
    const Actor* a = megaleg_here();
    if(!a || !g_mega.there || a->state < MEGA_WALKS) return;
    for(int k = 0; k < 3; k++){
        v3 at = mega_cannon(k), way = v3_direction14(v3_sub(at, g_mega.middle), g_mega.up);
        if(!view_sphere_visible(view, at, FX(300))) continue;
        Figure* f = extra_figure(figure_mega_cannon, at, v3_tangent14(g_mega.up, way, g_mega.front), way);
        if(f) extra_figure_show(f);
    }
    for(int i = 0; i < MEGA_BILLS; i++){
        if(!g_mega.bill[i].age || !view_sphere_visible(view, g_mega.bill[i].at, FX(120))) continue;
        Figure* f = extra_figure(figure_homingkiller, g_mega.bill[i].at, v3_direction14(v3_sub(g_mega.bill[i].at, g_mega.middle), g_mega.up), g_mega.bill[i].way);
        if(f){ extra_figure_show(f); fire_at(FIRE_SMOKE, f->position, v3_scale14(g_mega.bill[i].way, V16(18)), f->basis_up, f->basis_front, 64); }
    }
}
