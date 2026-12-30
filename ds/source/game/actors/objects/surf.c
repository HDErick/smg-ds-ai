// Surfing on the manta ray, after the original: A swims faster, left and right lean over (up as well: sharper bends), B jumps.
// A practice stretch or the coach leads to the start of the race; once around the ring brings out the star.
// Speeds are in 1/256 units per tick, angles in 1/256 degrees, shares in 1/256.
enum { SURF_OFF, SURF_SHAKY, SURF_RIDE, SURF_LEAVE, SURF_READY, SURF_GOAL, SURF_TIME_UP, SURF_AFTER, SURF_STAR };
enum { RAY_WAITS = RIDE_WAITS };
#define RAY_FAST (40 * 256)
#define RAY_BALL FX(200)                 // what of it runs into things: a ball
#define RAY_BALL_UP FX(50)
static EWRAM_BSS struct {
    uint8_t state;
    bool in_water, ground, wall, racing, brought, again, asks;        // asks: Mario is next to the coach
    int16_t step, air, clip;             // step: ticks in this state; clip: what ray and rider are doing
    v3 front, up;                        // without the lean
    v3 velocity, across;                 // across: the part of it that does not go forward
    v3 ground_up, wall_out, water_up, down_up;
    int32_t speed, lean, steer, turn, stick, sway;      // lean: degrees; stick: where the pad stands; sway: how far Mario leans
    int16_t row, done;                   // on the ring: the row it was next to, how many it has come
    int32_t time;
    int16_t rider[3];                    // the points of its model that he stands on
    bool rider_known, camera_there;
    v3 eye, watch, camera_up, aside;     // aside: out of the water with the camera
} g_surf;

static int g_surf_again;                 // stage + 1: Mario was lost in the race there, so he goes straight back to its start
static const SurfPlaces* surf_places_here(void){
    for(unsigned i = 0; i < sizeof surf_places / sizeof surf_places[0]; i++) if(surf_places[i].stage == g_game.stage_index) return &surf_places[i];
    return NULL;
}
static const RingRace* surf_race(void){
    for(unsigned i = 0; i < sizeof ring_races / sizeof ring_races[0]; i++) if(ring_courses[ring_races[i].course].stage == g_game.stage_index) return &ring_races[i];
    return NULL;
}
static Actor* surf_actor(int type){
    for(int i = 0; i < g_game.actor_count; i++) if(g_game.actors[i].active && g_game.actors[i].type == type) return &g_game.actors[i];
    return NULL;
}
static void surf_go(int state){ g_surf.state = (uint8_t)state; g_surf.step = 0; }
static void surf_reset(void){                                 // a level begins
    memset(&g_surf, 0, sizeof g_surf);
    g_surf.again = g_surf_again == g_game.stage_index + 1;
    if(g_surf.again) surf_go(SURF_LEAVE);
    g_surf_again = 0;
}
static int32_t surf_near(int32_t from, int32_t to, int share){ return from + (to - from) * share / 256; }

// --- how ray and rider move ---------------------------------------------------------------------------------------------------
static void surf_clip(Actor* a, int mario, int ray){
    if(g_surf.clip == mario) return;
    g_surf.clip = (int16_t)mario;
    if(ray >= 0 && a->anim != ray){ a->anim = ray; a->anim_frame = 0; }
    g_mario_clips = (const FigureHeader*)figure_mariosurf;
    mario_start_anim(ANIM_GROUP_SINGLE, mario, -1, 8);
}
static void surf_clip_leaning(void){                          // he leans with it: part of the way over to the animation for that side
    Player* p = &g_game.player;
    bool dash = p->anim == ANIM_MARIOSURF_DASH;
    int over = fx_clamp(fx_abs(g_surf.sway) * 6 / 5, 0, 255);
    if(!dash && p->anim != ANIM_MARIOSURF_FREE){ p->anim2 = -1; p->anim2_weight = 0; return; }
    p->anim2 = g_surf.sway < 0 ? (dash ? ANIM_MARIOSURF_DASHL : ANIM_MARIOSURF_FREEL) : (dash ? ANIM_MARIOSURF_DASHR : ANIM_MARIOSURF_FREER);
    p->anim2_frame = p->anim_frame;
    p->anim2_weight = over;
}
// Mario stands where the middle of the ray's back is in this moment of its animation
static v3 surf_back(Actor* a, v3 up, v3 front){
    const FigureHeader* f = a->figure.model;
    if(!g_surf.rider_known){
        const int16_t (*rest)[3] = model_rest_pose(f);
        int32_t least[3] = {INT32_MAX, INT32_MAX, INT32_MAX};
        for(int i = 0; i < f->point_count; i++){
            int32_t x = rest[i][0], y = rest[i][1] - 4 * 12, z = rest[i][2] - 4 * 60, d = x * x + y * y + z * z;
            for(int k = 0; k < 3; k++)
                if(d < least[k]){
                    for(int j = 2; j > k; j--){ least[j] = least[j - 1]; g_surf.rider[j] = g_surf.rider[j - 1]; }
                    least[k] = d;
                    g_surf.rider[k] = (int16_t)i;
                    break;
                }
        }
        g_surf.rider_known = true;
    }
    const int16_t (*pose)[3] = model_resolve_pose(figure_clip_pose(f, a->anim, a->anim_frame), 4);
    int y = 0, z = 0;
    for(int k = 0; k < 3; k++){ y += pose[g_surf.rider[k]][1]; z += pose[g_surf.rider[k]][2]; }
    return v3_add(v3_scale14(front, y / 12), v3_scale14(up, z / 12));
}
static void surf_place(Actor* a){
    Player* p = &g_game.player;
    v3 right = v3_direction14(v3_cross14(g_surf.front, g_surf.up), a->front);
    fx lean = g_surf.lean * 1144 / 65536;                     // degrees to radians
    a->front = g_surf.front;
    a->up = v3_direction14(v3_add(v3_scale14(g_surf.up, fx_cos(lean) * 64), v3_scale14(right, fx_sin(lean) * 64)), g_surf.up);
    a->position = ride_whole(g_ride.fine);
    p->up = p->gravity_up = a->up;
    mario_hold_move(v3_add(a->position, surf_back(a, a->up, a->front)), a->front);
}
static void surf_put(v3 at, v3 front){                        // still, at a place; afloat if there is water
    RingSpot s;
    ring_spot(at, &s, NULL);
    if(s.ring >= 0 && fx_abs(s.depth) < FX(600) && fx_abs(s.across) < s.half) at = s.surface;
    g_ride.fine = ride_fine(at);
    g_surf.down_up = g_surf.up = g_surf.ground_up = g_surf.water_up = gravity_up_at(at, V3(0, 0, N14_ONE));
    g_surf.front = v3_tangent14(front, g_surf.up, front);
    g_surf.velocity = g_surf.across = V3(0, 0, 0);
    g_surf.speed = g_surf.lean = g_surf.steer = g_surf.turn = g_surf.stick = g_surf.sway = 0;
    g_surf.in_water = g_surf.ground = g_surf.wall = false;
    g_surf.air = 0;
    g_surf.camera_there = false;
}

static uint16_t surf_collide(void){                           // a ball around it against the level
    uint16_t touched = 0;
    g_surf.ground = g_surf.wall = false;
    for(int pass = 0; pass < 3; pass++){
        v3 at = v3_add(ride_whole(g_ride.fine), v3_scale14(g_surf.up, RAY_BALL_UP));
        CollisionCandidates cand;
        SphereContact best = {.depth = 0}, c;
        collision_gather_around(at, at, RAY_BALL, &cand);
        for(int i = 0; i < cand.count; i++) if(collision_sphere_triangle(cand.index[i], at, RAY_BALL, &c) && c.depth > best.depth) best = c;
        if(best.depth <= 0) break;
        touched |= best.attr;
        bool ground = v3_dot14(best.normal, g_surf.down_up) > R14(0.5f);
        if(ground){ g_surf.ground = true; g_surf.ground_up = best.normal; } else { g_surf.wall = true; g_surf.wall_out = best.normal; }
        g_ride.fine = v3_add(g_ride.fine, v3_scale14(best.normal, best.depth << 8));
        int32_t into = v3_dot14(g_surf.velocity, best.normal);
        if(into >= 0) continue;
        if(into < -10 * 256){                                 // it bounces off
            if(!ground) audio_play_effect(SFX_ENEMY_HIT, 3);
            into += into * (ground ? 3 : 8) / 10;
        }
        g_surf.velocity = v3_sub(g_surf.velocity, v3_scale14(best.normal, into));
    }
    return touched;
}

static bool surf_water(v3 at, RingSpot* here){                // is any part of it in the water?
    if(ring_spot(at, here, NULL)) return true;
    if(here->ring < 0) return false;
    v3 right = v3_direction14(v3_cross14(g_surf.front, g_surf.up), g_surf.front), up = g_surf.up;
    v3 part[4] = {v3_scale14(g_surf.front, FX(100)), v3_scale14(right, FX(150)), v3_scale14(right, -FX(150)), v3_scale14(up, FX(150))};
    RingSpot s;
    for(int i = 0; i < 4; i++) if(ring_spot(v3_add(at, part[i]), &s, here)) return true;
    return false;
}

// One tick of the ray's own motion. ride: with the pad, else it only floats. Returns what it touched
static uint16_t surf_move(const KeyState* keys, bool ride){
    v3 at = ride_whole(g_ride.fine);
    v3 up = g_surf.down_up = gravity_up_at(at, g_surf.down_up);
    RingSpot spot;
    if(surf_water(at, &spot)){
        int32_t falls = -v3_dot14(g_surf.velocity, up);
        if(!g_surf.in_water && g_surf.air > 5) audio_play_effect(SFX_SWIM_JUMP, falls > 10 * 256 ? 3 : 2);
        g_surf.in_water = true;
        g_surf.air = 0;
        g_surf.water_up = spot.normal;
        if(falls > 0 && spot.depth * 256 < falls) g_surf.velocity = v3_add(g_surf.velocity, v3_scale14(up, falls * 3 / 2));
        else g_surf.velocity = v3_add(g_surf.velocity, v3_scale14(up, (spot.depth + spot.wave) * 256 / 100));       // the deeper and the higher the wave, the more it lifts
    } else {
        g_surf.in_water = false;
        if(g_surf.air < 30000) g_surf.air++;
    }
    if(spot.ring >= 0){                                       // how far around the ring
        const RingRace* race = surf_race();
        const Ring* r = &g_ring[spot.ring];
        if(race && r->course == &ring_courses[race->course]){
            int moved = (spot.row - g_surf.row) * race->way;
            moved = ((moved % r->count) + r->count) % r->count;
            if(moved > r->count / 2) moved -= r->count;
            if(fx_abs(moved) * RING_STEP <= 10000){ g_surf.done += (int16_t)moved; g_surf.row = (int16_t)spot.row; }    // over to another bend does not count
        }
    }

    g_surf.speed = v3_dot14(g_surf.front, g_surf.velocity);
    v3 across = v3_sub(g_surf.velocity, v3_scale14(g_surf.front, g_surf.speed));
    across = v3_sub(across, v3_scale14(up, g_surf.in_water ? 26 : 205));
    v3 right = v3_direction14(v3_cross14(g_surf.front, g_surf.up), g_surf.front);
    if(g_surf.ground || g_surf.wall){
        if(g_surf.ground) g_surf.up = v3_direction14(v3_blend14(g_surf.up, g_surf.ground_up, R14(0.1f)), up);
        if(g_surf.wall){                                      // it turns along the wall
            v3 way = v3_reject14(v3_reject14(v3_direction14(g_surf.velocity, g_surf.front), g_surf.wall_out), up);
            right = v3_direction14(v3_cross14(v3_add(g_surf.front, v3_scale14(v3_sub(way, g_surf.front), R14(0.1f))), g_surf.up), right);
        }
    } else g_surf.up = v3_direction14(v3_blend14(g_surf.up, g_surf.in_water ? g_surf.water_up : up, g_surf.in_water ? R14(0.1f) : R14(0.02f)), up);
    g_surf.front = v3_direction14(v3_cross14(g_surf.up, right), g_surf.front);
    bool jumps = g_surf.clip == ANIM_MARIOSURF_JUMP || g_surf.clip == ANIM_MARIOSURF_JUMPHIGH;

    if(ride){
        bool fast = keys->held & KEY_A;
        g_surf.speed = fx_clamp(fast ? g_surf.speed + 128 : g_surf.speed * 99 / 100, 0, RAY_FAST);
        int pad = ((keys->held & KEY_RIGHT) != 0) - ((keys->held & KEY_LEFT) != 0);
        g_surf.stick += fx_clamp(pad * 256 - g_surf.stick, -32, 32);                   // the pad is all or nothing, the original's remote was not
        if(fast || g_surf.speed > 3 * 256){
            if(pad){
                g_surf.steer = fx_clamp(g_surf.stick + pad * (keys->held & KEY_UP ? 128 : 0), -384, 384);
                g_surf.sway = surf_near(g_surf.sway, g_surf.stick, 77);
            } else {
                g_surf.steer = g_surf.steer * 243 / 256;
                g_surf.sway = surf_near(g_surf.sway, 0, 77);
                if(!g_surf.stick) g_surf.steer = 0;
            }
            g_surf.turn = fx_clamp(g_surf.turn + g_surf.steer, -30 * 256, 30 * 256);
        } else {
            g_surf.sway = surf_near(g_surf.sway, 0, 77);
            g_surf.steer = 0;
        }
        g_surf.turn = g_surf.turn * 243 / 256;
        g_surf.lean = fx_clamp(g_surf.lean * 7 / 10 + g_surf.turn, -70 * 256, 70 * 256);
        right = v3_direction14(v3_cross14(g_surf.front, g_surf.up), right);
        g_surf.front = v3_direction14(v3_add(g_surf.front, v3_scale14(right, g_surf.lean * 1174 / 65536)), g_surf.front);
    } else {
        g_surf.speed = 0;
        g_surf.lean = g_surf.lean * 7 / 8;
        g_surf.sway = surf_near(g_surf.sway, 0, 77);
        across = v3_scale14(across, N14_ONE / 2);
        if(g_surf.in_water && fx_abs(spot.depth) < FX(600)) g_ride.fine = v3_add(g_ride.fine, v3_scale14(up, (spot.depth - 10) * 40));       // it floats on the waves
    }
    across = v3_scale14(across, g_surf.ground || g_surf.wall ? R14(0.9f) : R14(0.995f));
    if(g_surf.in_water && !jumps) across = v3_scale14(across, R14(0.95f));

    if(ride && (keys->pressed & KEY_B) && (g_surf.ground || g_surf.wall || g_surf.in_water || g_surf.air < 15)){
        int32_t leap = 15 * 256 + (int32_t)((int64_t)g_surf.speed * (70 * 256 - fx_abs(g_surf.lean)) * 5 / (40 * 256 * 70));
        int32_t sinks = v3_dot14(across, up);
        if(sinks < 0) across = v3_sub(across, v3_scale14(up, sinks));
        across = ride_limit(v3_add(across, v3_scale14(g_surf.in_water ? g_surf.water_up : g_surf.ground_up, leap)), 25 * 256);
        bool high = ride_speed(across) > 23 * 256;
        g_surf.clip = -1;
        g_surf.air = 15;
        surf_clip(surf_actor(OBJ_SURFRAY), high ? ANIM_MARIOSURF_JUMPHIGH : ANIM_MARIOSURF_JUMP, ANIM_SURFRAY_JUMP);
        surf_actor(OBJ_SURFRAY)->anim_frame = 0;
        audio_play_effect(high ? SFX_JUMP_FLIP : SFX_JUMP, 3);
    }
    g_surf.across = across;
    g_surf.velocity = v3_add(v3_scale14(g_surf.front, g_surf.speed), across);
    g_ride.fine = v3_add(g_ride.fine, g_surf.velocity);
    return surf_collide();
}

static void surf_clips(Actor* a, const KeyState* keys){       // which animation follows which
    bool sinks = v3_dot14(g_surf.velocity, g_surf.down_up) < 0;
    int swims = keys->held & KEY_A ? ANIM_MARIOSURF_DASH : ANIM_MARIOSURF_FREE, ray = keys->held & KEY_A ? ANIM_SURFRAY_DASH : ANIM_SURFRAY_RUN;
    switch(g_surf.clip){
    case ANIM_MARIOSURF_JUMP:
    case ANIM_MARIOSURF_JUMPHIGH:
        if(sinks) surf_clip(a, ANIM_MARIOSURF_FALL, ANIM_SURFRAY_FALL);
        break;
    case ANIM_MARIOSURF_FALL:
        if((sinks && g_surf.in_water) || g_surf.ground) surf_clip(a, ANIM_MARIOSURF_LAND, ANIM_SURFRAY_LAND);
        break;
    case ANIM_MARIOSURF_LAND:
        if(actor_anim_done(a)) surf_clip(a, swims, ray);
        else if(g_surf.air > 45) surf_clip(a, ANIM_MARIOSURF_FALL, ANIM_SURFRAY_FALL);
        break;
    default:
        surf_clip(a, g_surf.air > 45 ? ANIM_MARIOSURF_FALL : swims, g_surf.air > 45 ? ANIM_SURFRAY_FALL : ray);
    }
    surf_clip_leaning();
}

// --- the ray as an object, and the coach -----------------------------------------------------------------------------------
static void surfray_think(Actor* a){
    if(g_ride.held == actor_index(a) + 1 || g_surf.state != SURF_OFF) return;                      // surf_tick has it
    v3 d = v3_sub(g_game.player.figure.position, a->position);
    if(a->state == RAY_WAITS){                                // asleep, until he comes
        if(a->anim != ANIM_SURFRAY_SLEEP && a->anim != ANIM_SURFRAY_WAKE && a->anim != ANIM_SURFRAY_WAIT){ a->anim = ANIM_SURFRAY_SLEEP; a->anim_frame = 0; }
        if(a->anim == ANIM_SURFRAY_SLEEP && fx_abs(d.x) < FX(1300) && fx_abs(d.y) < FX(1300) && fx_abs(d.z) < FX(1300)){ a->anim = ANIM_SURFRAY_WAKE; a->anim_frame = 0; }
        else if(a->anim == ANIM_SURFRAY_WAKE && actor_anim_done(a)){ a->anim = ANIM_SURFRAY_WAIT; a->anim_frame = 0; }
    }
    RingSpot s;
    ring_spot(a->home, &s, NULL);                             // it floats on the waves
    if(s.ring >= 0 && fx_abs(s.depth) < FX(400)){
        a->position = v3_add(a->home, v3_scale14(a->up, s.depth - FX(10)));
        a->up = v3_direction14(v3_blend14(a->up, s.normal, R14(0.05f)), a->up);
        a->front = v3_tangent14(a->front, a->up, a->front);
    }
    if(!ride_board(a, FX(150), ANIM_MARIO_BATTLEWAIT)) return;
    g_surf.clip = -1;
    surf_put(a->position, a->front);
    const SurfPlaces* places = surf_places_here();
    bool at_start = places && v3_length_exact(v3_sub(V3(places->start.at[0], places->start.at[1], places->start.at[2]), a->home)) < FX(1500);
    surf_go(at_start ? SURF_READY : SURF_SHAKY);
}

static bool coach_asks(void){                                 // where there is no practice stretch he takes Mario to the start
    const SurfPlaces* places = surf_places_here();
    return places && places->warp.at[1] > FX(65000);
}
static void coach_init(Actor* a, const StageObject* o){
    (void)o;
    a->home = a->position;
    a->up = v3_direction14(gravity_up_at(a->position, a->up), a->up);
    a->front = v3_tangent14(a->front, a->up, V3(0, N14_ONE, 0));
    a->anim = ANIM_PENGUINCOACH_WAIT;
}
static void coach_think(Actor* a){
    Player* p = &g_game.player;
    g_surf.asks = false;
    if(g_surf.state == SURF_STAR) return;
    v3 d = v3_reject14(v3_sub(p->figure.position, a->position), a->up);
    fx far = v3_length_exact(d);
    bool near = far < FX(500) && g_surf.state == SURF_OFF && !g_mario_held;
    if(near) a->front = v3_tangent14(v3_blend14(a->front, v3_direction14(d, a->front), R14(0.12f)), a->up, a->front);
    int wanted = near ? (coach_asks() ? ANIM_PENGUINCOACH_TALK : ANIM_PENGUINCOACH_POINT) : ANIM_PENGUINCOACH_WAIT;
    if(a->anim != wanted && (a->anim != ANIM_PENGUINCOACH_POINT || actor_anim_done(a))){ a->anim = wanted; a->anim_frame = 0; }
    if(far < FX(170) && fx_abs(v3_dot14(v3_sub(p->figure.position, a->position), a->up)) < FX(200) && !g_mario_held)          // nobody walks through him
        mario_nudge(v3_scale14(v3_direction14(d, a->front), FX(170) - far));
    if(!near || !coach_asks() || far > FX(330) || !p->on_ground || p->action == MA_DEATH || g_surf.brought) return;
    g_game.hint = HINT_TALK;
    g_surf.asks = true;                                       // the button is looked at in surf_tick, or he would jump
}

// --- from the beach to the star ---------------------------------------------------------------------------------------------
static v3 surf_at(const SurfSpot* s){ return V3(s->at[0], s->at[1], s->at[2]); }
static void surf_let_go(void){ g_mario_clips = NULL; g_ride.held = 0; }

static void surf_tick(const KeyState* keys){
    const SurfPlaces* places = surf_places_here();
    const RingRace* race = surf_race();
    Player* p = &g_game.player;
    Actor* a = surf_actor(OBJ_SURFRAY);
    if(!places || !race) return;
    if(g_surf.state == SURF_OFF && g_surf.asks && keys->pressed & KEY_A && p->on_ground){
        g_surf.asks = false;
        audio_play_effect(SFX_MENU_SELECT, 3);
        mario_set_action(MA_TALK);
        surf_go(SURF_LEAVE);
    }
    if(g_surf.state == SURF_OFF) return;
    bool riding = a && g_ride.held == actor_index(a) + 1;
    if(riding && (p->action == MA_DEATH || !g_mario_held)){
        if(g_surf.racing) g_surf_again = g_game.stage_index + 1;
        surf_let_go();
        surf_go(SURF_OFF);
        return;
    }
    if(g_surf.again) scenario_intro_end();
    int step = g_surf.step++;
    uint16_t touched = 0;
    switch(g_surf.state){
    case SURF_SHAKY:                                          // the first moments on it
        if(!riding) return;
        surf_clip(a, step < 30 ? ANIM_MARIOSURF_LAND : step < 130 ? ANIM_MARIOSURF_SHAKY : ANIM_MARIOSURF_ANSWER, step < 30 ? ANIM_SURFRAY_LAND : step < 130 ? ANIM_SURFRAY_SHAKY : ANIM_SURFRAY_ANSWER);
        touched = surf_move(keys, false);
        surf_place(a);
        if(step > 180 || (step > 40 && keys->pressed & KEY_A)) surf_go(SURF_RIDE);
        break;
    case SURF_RIDE:
        if(!riding) return;
        touched = surf_move(keys, true);
        surf_clips(a, keys);
        surf_place(a);
        if(g_surf.racing){
            if(p->action != MA_DEATH) g_surf.time++;
            hud_time_limit_tick(places->limit ? places->limit * 60 - g_surf.time : 36000, places->limit ? places->limit * 60 : 36000);
            if(places->limit && g_surf.time >= places->limit * 60){
                audio_play_music(MUSIC_RACE_LOSE);
                surf_go(SURF_TIME_UP);
            } else if(g_surf.done >= race->rows){
                audio_play_effect(SFX_RACE_GO, 4);
                surf_go(SURF_GOAL);
            }
        } else if(a->position.y > places->warp.at[1]) surf_go(SURF_LEAVE);
        break;
    case SURF_LEAVE:                                          // to the start of the race, behind a closing circle
        if(step == 0) surf_wipe(true, g_surf.again ? 1 : 40);
        g_surf.again = false;
        if(riding && !surf_wipe_shut()){ touched = surf_move(keys, true); surf_clips(a, keys); surf_place(a); }
        if(!surf_wipe_shut()) break;
        if(!riding){                                          // the ray there may only just be coming into being
            if(!g_mario_held) mario_hold_begin();
            mario_set_action(MA_TALK);
            if(!a){                                           // it only comes into being with Mario close to where it sleeps
                for(uint32_t i = 0; i < g_game.stage.header->object_count; i++){
                    const StageObject* o = &g_game.stage.objects[i];
                    if(o->type == OBJ_SURFRAY) mario_hold_move(V3(o->position[0], o->position[1], o->position[2] + 400), v3_from_i16(o->front));
                }
                break;
            }
            g_ride.held = (int16_t)(actor_index(a) + 1);
        }
        g_surf.clip = -1;
        surf_put(surf_at(&places->start), v3_from_i16(places->start.front));
        surf_wipe(false, 40);
        surf_go(SURF_READY);
        break;
    case SURF_READY:                                          // three, two, one
        if(!riding) return;
        if(step == 0){
            v3 front = v3_from_i16(places->start.front);
            surf_put(surf_at(&places->start), front);
            g_surf.row = race->start;
            g_surf.done = 0;
            g_surf.time = 0;
            g_surf.racing = false;
        }
        surf_clip(a, ANIM_MARIOSURF_READY, ANIM_SURFRAY_READY);
        surf_move(keys, false);
        surf_place(a);
        if(step >= 110 && step < 290 && (step - 110) % 60 == 0) audio_play_effect(SFX_RACE_COUNT, 4);
        if(step < 290) break;
        audio_play_effect(SFX_RACE_GO, 4);
        g_surf.racing = true;
        g_surf.row = race->start;
        g_surf.done = 0;
        surf_go(SURF_RIDE);
        break;
    case SURF_GOAL:
    case SURF_TIME_UP: {
        static const KeyState none;
        if(!riding) return;
        surf_move(&none, true);
        surf_clips(a, &none);
        surf_place(a);
        if(step == 130) surf_wipe(true, 40);
        if(step < 131 || !surf_wipe_shut()) break;
        bool won = g_surf.state == SURF_GOAL;
        surf_let_go();
        g_surf.racing = false;
        mario_reset(surf_at(&places->after), V3(0, 0, N14_ONE), v3_from_i16(places->after.front));
        camera_snap_behind(&g_game.camera, p);
        g_gcam.out_valid = false;
        camera_galaxy_snap();
        a->position = a->home;
        a->up = V3(0, 0, N14_ONE);
        a->state = RAY_WAITS;
        if(!won) audio_play_stage_music(game_stage_music());
        surf_wipe(false, 40);
        surf_go(won ? SURF_AFTER : SURF_OFF);
        break;
    }
    case SURF_AFTER:                                          // the coach brings out the star
        mario_set_action(MA_TALK);
        mario_set_anim(ANIM_MARIO_WAIT);
        if(step < 60) break;
        Actor* coach = surf_actor(OBJ_PENGUINCOACH);
        if(!coach && !places->coach.at[0]){ surf_go(SURF_OFF); break; }
        if(coach){ coach->anim = ANIM_PENGUINCOACH_BRING; coach->anim_frame = 0; }
        surf_go(SURF_STAR);
        break;
    case SURF_STAR:
        if(step < 150) mario_set_action(MA_TALK);
        if(step == 150){
            Actor from = {0};
            Actor* by = surf_actor(OBJ_PENGUINCOACH);
            from.position = v3_add(places->coach.at[0] ? surf_at(&places->coach) : by ? by->position : p->figure.position, V3(0, 0, FX(250)));
            mario_set_action(MA_WAIT);
            notes_star_come(&from);
            g_surf.brought = true;
        }
        if(step == 280){
            Actor* by = surf_actor(OBJ_PENGUINCOACH);
            if(by){ by->anim = ANIM_PENGUINCOACH_WAIT; by->anim_frame = 0; }
        }
        break;
    }
    if(touched & COL_DEATH || (riding && g_surf.air > 240 && g_surf.state != SURF_READY)){          // down into the depths
        if(g_surf.racing) g_surf_again = g_game.stage_index + 1;
        surf_let_go();
        surf_go(SURF_OFF);
        missions_kill_mario();
    }
}

static void surf_figures(const CameraView* view){            // the coach is at the finish before Mario is
    const SurfPlaces* places = surf_places_here();
    if(!places || !places->coach.at[0] || (g_surf.state != SURF_AFTER && g_surf.state != SURF_STAR)) return;
    v3 at = surf_at(&places->coach);
    if(!view_sphere_visible(view, at, FX(400))) return;
    Figure* f = extra_figure(figure_penguincoach, at, V3(0, 0, N14_ONE), v3_from_i16(places->coach.front));
    if(!f) return;
    bool brings = g_surf.state == SURF_STAR && g_surf.step < 280;
    f->pose = figure_clip_pose(f->model, brings ? ANIM_PENGUINCOACH_BRING : ANIM_PENGUINCOACH_WAIT, g_surf.step * FX_ONE);
    extra_figure_show(f);
}

static void surf_draw_hud(void){
    const SurfPlaces* places = surf_places_here();
    if(!places || g_game.scene != SCENE_PLAY) return;
    int art = -1, step = g_surf.step;
    if(g_surf.state == SURF_READY && step >= 110) art = HUD_ART_RACE3 + fx_min((step - 110) / 60, 2);
    else if(g_surf.state == SURF_RIDE && g_surf.racing && step < 60) art = HUD_ART_RACEGO;
    else if(g_surf.state == SURF_GOAL && step < 130) art = HUD_ART_RACEGOAL;
    else if(g_surf.state == SURF_TIME_UP && step < 130) art = HUD_ART_RACETIMEUP;
    if(art >= 0){
        hud_load_text(SLOT_BANNER, art);
        hud_art_centred(art, HUD_RACE_CY, SLOT_BANNER);
    }
    if(g_surf.racing) hud_draw_time_limit(places->limit ? places->limit * 60 - g_surf.time : g_surf.time - 59);
}

// Behind the ray, low above the water; it follows its bends with a little delay and backs off when it gets fast
static bool surf_camera(void){
    if(!g_ride.held || g_surf.state == SURF_OFF || !g_mario_held) return false;
    const Actor* a = surf_actor(OBJ_SURFRAY);
    if(!a) return false;
    v3 at = ride_whole(g_ride.fine), up = g_surf.down_up, back = v3_neg(v3_tangent14(g_surf.front, up, g_surf.front));
    v3 watch = v3_add(at, v3_scale14(up, FX(150)));
    if(!g_surf.camera_there){
        g_surf.watch = watch;
        g_surf.eye = v3_add(watch, v3_scale14(back, FX(900)));
        g_surf.camera_up = up;
        g_surf.camera_there = true;
    }
    g_surf.watch = watch;
    v3 d = v3_sub(g_surf.eye, watch);
    fx far = fx_clamp(v3_length_exact(d), FX(800), FX(1300));
    v3 level = v3_tangent14(d, up, back);
    level = v3_tangent14(v3_blend14(level, back, cam_ease(R14(0.1f), g_cam_ticks)), up, back);
    v3 way = v3_direction14(v3_add(v3_scale14(level, R14(0.97f)), v3_scale14(up, R14(0.24f))), back);
    g_surf.eye = v3_add(watch, v3_scale14(way, far));
    g_surf.camera_up = v3_direction14(v3_blend14(g_surf.camera_up, up, cam_ease(R14(0.05f), g_cam_ticks)), up);
    RingSpot s;                                               // where the ring falls steeply, the way behind the ray is through the water
    v3 out = V3(0, 0, 0);
    ring_spot(g_surf.eye, &s, NULL);
    if(s.ring >= 0 && fx_abs(s.across) < s.half && s.depth > -FX(150) && s.depth < FX(2000)) out = v3_scale14(s.normal, s.depth + FX(150));
    g_surf.aside = v3_add(g_surf.aside, v3_scale14(v3_sub(out, g_surf.aside), cam_ease(R14(0.15f), g_cam_ticks)));
    v3 eye = v3_add(g_surf.eye, g_surf.aside);
    way = v3_direction14(v3_sub(eye, watch), way);
    level = v3_tangent14(way, up, level);
    Camera* c = &g_game.camera;
    c->position = eye;
    c->target = watch;
    c->front = v3_neg(way);
    c->up = c->smooth_up = v3_tangent14(g_surf.camera_up, c->front, up);
    c->heading = v3_neg(level);
    c->distance = far;
    return true;
}
