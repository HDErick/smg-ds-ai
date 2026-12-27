// Three ways to travel, with rules and models of the DS version's own (tools/shapes.py).
//   Skimmer      a raft on a water course: left and right steer, up speeds up, down brakes, A hops. A full lap brings out the star
//   Rollglobe    Mario balances on a ball: the pad rolls it, A hops. It bursts where the star is
//   Driftpearl   a bubble that carries Mario: the stylus blows it away from where it points, or the pad pushes. A gets out
enum { RIDE_WAITS = 64, RIDE_ON, RIDE_REST };
#define RIDE_HALF 420                    // half the width of a water course (COURSE_HALF in shapes.py)
#define GLOBE_RADIUS FX(150)
#define PEARL_RADIUS FX(170)
static EWRAM_BSS struct {
    int16_t held;                        // the object's number + 1
    int16_t idle;                        // ticks without ground below
    v3 step, front, up;                  // speed in 1/256 units per tick; how the ball lies
    v3 fine;                             // position in 1/256 units
    int32_t along, across, speed, side, high, rise, done;       // on the water, all in 1/256 units
    int16_t anim;
    // the ball on its way through a hole, along a rail or up from the cup
    uint8_t way, way_count, rest, last;  // BALL_... , how many are known, ticks until the last one may take it again
    int16_t rail, step_count, steps;
    fx coord, pace, arch;
    v3 from, to;
    struct { v3 at; int16_t rail; uint8_t what; } ways[16];
    v3 eye, watch;                       // the camera behind the raft
    bool eye_valid;
} g_ride;
enum { BALL_FREE, BALL_RAIL, BALL_ARC, BALL_LIFT };
enum { WAY_RAIL, WAY_HOLE, WAY_CUP, WAY_DASH };                 // args[7] of a ballway, from tools/galaxy.py

static void rides_reset(void){ memset(&g_ride, 0, sizeof g_ride); }
static v3 ride_fine(v3 p){ return V3(p.x << 8, p.y << 8, p.z << 8); }
static v3 ride_whole(v3 p){ return V3(p.x >> 8, p.y >> 8, p.z >> 8); }
static int32_t ride_speed(v3 v){ return v3_length_exact(v); }
static v3 ride_limit(v3 v, int32_t most){ return ride_speed(v) > most ? v3_scale14(v3_direction14(v, V3(0, 0, N14_ONE)), most) : v; }

static bool ride_board(Actor* a, fx reach, int anim){
    Player* p = &g_game.player;
    if(g_ride.held || g_mario_held || p->action == MA_DEATH || p->action == MA_STAR_GET) return false;
    if(!hazard_near(a->position, reach + C_BODY_RADIUS)) return false;
    memset(&g_ride, 0, sizeof g_ride);
    g_ride.held = (int16_t)(actor_index(a) + 1);
    g_ride.fine = ride_fine(a->position);
    g_ride.front = a->front;
    g_ride.up = a->up;
    mario_hold_begin();
    p->on_ground = false;
    p->up = p->gravity_up = a->up;
    mario_set_action(MA_TALK);
    mario_restart_anim(anim);
    g_ride.anim = (int16_t)anim;
    audio_play_effect(SFX_CAPTURE_ON, 3);
    actor_set_state(a, RIDE_ON, -1);
    return true;
}
static void ride_leave(Actor* a, v3 velocity){              // the ride goes back to where it was found
    g_ride.held = 0;
    mario_hold_release(velocity);
    a->position = a->home;
    a->up = v3_direction14(gravity_up_at(a->home, a->up), a->up);
    a->front = v3_tangent14(a->front, a->up, V3(N14_ONE, 0, 0));
    actor_set_state(a, RIDE_REST, -1);
}
static bool ride_mine(Actor* a){
    if(g_ride.held != actor_index(a) + 1) return false;
    if(g_game.player.action != MA_DEATH && g_mario_held){
        if(g_game.player.action == MA_FALL){                  // the way he came by has let go of him only now
            mario_set_action(MA_TALK);
            mario_restart_anim(g_ride.anim);
        }
        return true;
    }
    g_ride.held = 0;                                          // something else has taken him
    a->position = a->home;
    actor_set_state(a, RIDE_REST, -1);
    return false;
}
static bool ride_at_star(v3 at, fx reach){
    for(int i = 0; i < g_game.actor_count; i++){
        const Actor* s = &g_game.actors[i];
        if(!s->active || s->type != OBJ_POWERSTAR || s->flags & ACTOR_HIDDEN || star_appear_busy(s)) continue;
        v3 d = v3_sub(s->position, at);
        if(fx_abs(d.x) < reach && fx_abs(d.y) < reach && fx_abs(d.z) < reach && v3_length_squared64(d) < (uint64_t)((int64_t)reach * reach)) return true;
    }
    return false;
}
static int ride_star(void){                                   // the star of this mission in the level, loaded or not
    uint8_t bit = g_game.scenario > 0 ? (uint8_t)(1 << (g_game.scenario - 1)) : 1;
    for(uint32_t i = 0; i < g_game.stage.header->object_count; i++)
        if(g_game.stage.objects[i].type == OBJ_POWERSTAR && g_game.stage.objects[i].scenarios & bit) return (int)i;
    return -1;
}
static void ride_init(Actor* a, const StageObject* o){
    a->home = a->position;
    a->up = v3_direction14(gravity_up_at(a->position, a->up), a->up);
    a->front = v3_tangent14(a->front, a->up, V3(N14_ONE, 0, 0));
    actor_set_state(a, RIDE_WAITS, -1);
}

// A ball against the level: pushes g_ride.fine out and takes the speed into the wall. bounce: 0 to 16384. Returns what it touched
// flat: what lies below or above does not count, for the bubble, which keeps its height
static uint16_t ride_collide(fx radius, int32_t bounce, v3 up, bool flat, bool* ground){
    uint16_t touched = 0;
    *ground = false;
    for(int pass = 0; pass < 3; pass++){
        v3 at = ride_whole(g_ride.fine);
        CollisionCandidates cand;
        SphereContact best = {.depth = 0}, c;
        collision_gather_around(at, at, radius, &cand);
        for(int i = 0; i < cand.count; i++) if(collision_sphere_triangle(cand.index[i], at, radius, &c) && c.depth > best.depth && !(flat && fx_abs(v3_dot14(c.normal, up)) > R14(0.75f))) best = c;
        if(best.depth <= 0) break;
        touched |= best.attr;
        if(v3_dot14(best.normal, up) > R14(0.5f)) *ground = true;
        g_ride.fine = v3_add(g_ride.fine, v3_scale14(best.normal, best.depth << 8));
        int32_t into = v3_dot14(g_ride.step, best.normal);
        if(into < 0) g_ride.step = v3_sub(g_ride.step, v3_scale14(best.normal, into + mul14(into, bounce)));
    }
    return touched;
}

// --- skimmer ------------------------------------------------------------------------------------------------------------------
static const RideCourse* skimmer_course(void){
    for(unsigned i = 0; i < sizeof ride_courses / sizeof ride_courses[0]; i++) if(ride_courses[i].stage == g_game.stage_index) return &ride_courses[i];
    return NULL;
}
static v3 course_point(const RideCourse* c, int i){
    const int16_t* p = ride_points[c->first + (i + RIDE_POINTS) % RIDE_POINTS];
    return V3(c->at[0] + p[0], c->at[1] + p[1], c->at[2] + p[2]);
}
static void skimmer_place(Actor* a, const RideCourse* c){   // along: 1/256 of a piece of the course, 256 pieces' parts each
    int i = g_ride.along >> 16, part = (g_ride.along & 0xFFFF) >> 2;
    v3 p0 = course_point(c, i), p1 = course_point(c, i + 1), p2 = course_point(c, i + 2), world_up = V3(0, 0, N14_ONE);
    v3 at = v3_add(p0, v3_scale14(v3_sub(p1, p0), part));
    v3 way0 = v3_direction14(v3_sub(p1, p0), a->front), way1 = v3_direction14(v3_sub(p2, p1), way0);
    v3 way = v3_direction14(v3_add(way0, v3_scale14(v3_sub(way1, way0), part)), way0);
    v3 side = v3_direction14(v3_cross14(way, world_up), a->front);          // to the right
    a->up = v3_direction14(v3_cross14(side, way), world_up);
    a->front = way;
    fx swell = 10 * fx_sin(DEG(4) * (g_game.tick % 90)) / FX_ONE;
    a->position = v3_add(at, v3_add(v3_scale14(side, g_ride.across >> 8), v3_scale14(a->up, FX(26) + swell + (g_ride.high >> 8))));
}
static void skimmer_think(Actor* a){
    const RideCourse* c = skimmer_course();
    if(!c) return;
    if(!ride_mine(a)){ if(a->state != RIDE_REST) ride_board(a, FX(190), ANIM_MARIO_BATTLEWAIT); return; }
    const KeyState* keys = &g_game.keys;
    if(a->timer < 30){                                        // a moment to look around before it sets off
        if(a->timer == 1){ g_ride.along = 0; skimmer_place(a, c); g_gcam.out_valid = false; }
    } else {
        int wanted = keys->held & KEY_UP ? 30 : keys->held & KEY_DOWN ? 11 : 21;
        g_ride.speed += (wanted * 256 - g_ride.speed) / 24;
        int turn = ((keys->held & KEY_RIGHT) != 0) - ((keys->held & KEY_LEFT) != 0);
        g_ride.side += (turn * 15 * 256 - g_ride.side) / 10;
        int i = g_ride.along >> 16;                           // a bend carries it outward
        v3 p0 = course_point(c, i), p1 = course_point(c, i + 1), p2 = course_point(c, i + 2);
        fx length = fx_max(v3_length_exact(v3_sub(p1, p0)), 1);
        v3 bend = v3_sub(v3_sub(p2, p1), v3_sub(p1, p0)), right = v3_direction14(v3_cross14(v3_sub(p1, p0), V3(0, 0, N14_ONE)), a->front);
        int32_t out = -v3_dot14(bend, right) * (g_ride.speed >> 8) / 9;
        g_ride.across += g_ride.side + out;
        int32_t edge = (RIDE_HALF - 130) << 8;
        if(fx_abs(g_ride.across) > edge){                     // the foam at the edge slows it down
            g_ride.across = g_ride.across > 0 ? edge : -edge;
            g_ride.speed -= g_ride.speed / 40;
            if(a->timer % 16 == 0) audio_play_effect(SFX_ENEMY_HIT, 1);
        }
        if((keys->pressed & KEY_A) && !g_ride.high){ g_ride.rise = 17 * 256; audio_play_effect(SFX_CAPTURE_RELEASE, 2); }
        if(g_ride.high || g_ride.rise){
            g_ride.high += g_ride.rise;
            g_ride.rise -= 190;
            if(g_ride.high <= 0) g_ride.high = g_ride.rise = 0;
        }
        g_ride.along += (int32_t)(((int64_t)g_ride.speed << 8) / length);
        if(g_ride.along >= RIDE_POINTS << 16){
            g_ride.along -= RIDE_POINTS << 16;
            g_ride.done++;
        }
        skimmer_place(a, c);
    }
    g_game.player.up = g_game.player.gravity_up = a->up;
    mario_hold_move(v3_add(a->position, v3_scale14(a->up, FX(18))), a->front);
    if(!g_ride.done) return;
    int star = notes_star();                                  // a lap: over to where the star comes down
    v3 at = star >= 0 ? V3(g_game.stage.objects[star].position[0], g_game.stage.objects[star].position[1], g_game.stage.objects[star].position[2]) : a->position;
    v3 up = gravity_up_at(at, a->up);
    g_game.player.up = g_game.player.gravity_up = up;
    mario_hold_move(v3_add(at, v3_scale14(up, star >= 0 ? -FX(120) : FX(60))), a->front);
    ride_leave(a, V3(0, 0, 0));
    a->active = 0;
    if(star >= 0) notes_star_come(a);
}

static bool ride_camera(void){                                // behind the raft: the level's own cameras look at its other places
    if(!g_ride.held || g_ride.held > g_game.actor_count) return false;
    const Actor* a = &g_game.actors[g_ride.held - 1];
    if(a->type != OBJ_SKIMMER || !a->active || !g_mario_held || !a->timer) return false;
    v3 up = V3(0, 0, N14_ONE), level = v3_tangent14(a->front, up, a->front);
    v3 watch = v3_add(a->position, v3_add(v3_scale14(level, FX(260)), v3_scale14(up, FX(130))));
    v3 eye = v3_add(a->position, v3_add(v3_scale14(level, -FX(820)), v3_scale14(up, FX(430))));
    if(!g_ride.eye_valid){ g_ride.eye = eye; g_ride.watch = watch; g_ride.eye_valid = true; }
    g_ride.eye = v3_add(g_ride.eye, v3_scale14(v3_sub(eye, g_ride.eye), R14(0.12f)));
    g_ride.watch = v3_add(g_ride.watch, v3_scale14(v3_sub(watch, g_ride.watch), R14(0.25f)));
    Camera* c = &g_game.camera;
    c->position = g_ride.eye;
    c->target = g_ride.watch;
    c->front = v3_direction14(v3_sub(c->target, c->position), level);
    c->up = c->smooth_up = v3_tangent14(up, c->front, up);
    c->heading = level;
    c->distance = FX(900);
    return true;
}

// --- rollglobe ----------------------------------------------------------------------------------------------------------------
static void globe_roll(const Actor* a, v3 moved){              // the ball turns as far as it has come
    fx rolled = v3_length_exact(moved);
    if(rolled <= 0) return;
    v3 axis = v3_direction14(v3_cross14(a->up, moved), a->front);
    fx angle = (fx)((int64_t)rolled * FX_ONE / GLOBE_RADIUS);
    g_ride.front = v3_direction14(v3_rotate_axis14(g_ride.front, axis, angle), g_ride.front);
    g_ride.up = v3_tangent14(v3_rotate_axis14(g_ride.up, axis, angle), g_ride.front, g_ride.up);
}
static void globe_ways(void){                                 // where this level can take the ball
    for(uint32_t i = 0; i < g_game.stage.header->object_count && g_ride.way_count < 16; i++){
        const StageObject* o = &g_game.stage.objects[i];
        if(o->type != OBJ_BALLWAY) continue;
        g_ride.ways[g_ride.way_count].what = (uint8_t)o->args[7];
        g_ride.ways[g_ride.way_count].rail = o->rail;
        g_ride.ways[g_ride.way_count].at = o->args[7] == WAY_CUP || o->rail < 0 ? V3(o->position[0], o->position[1], o->position[2])
                                           : o->args[7] == WAY_HOLE ? V3(o->position[0], o->position[1], o->position[2]) : rail_position_at(o->rail, 0);
        g_ride.way_count++;
    }
}
static void globe_arc(v3 from, v3 to, fx arch, int ticks){
    g_ride.way = BALL_ARC;
    g_ride.from = from;
    g_ride.to = to;
    g_ride.arch = arch;
    g_ride.step_count = 0;
    g_ride.steps = (int16_t)ticks;
}
static bool globe_enter(Actor* a, v3 at){                     // has the ball reached a hole, a rail or the cup?
    if(g_ride.rest) g_ride.rest--;
    for(int i = 0; i < g_ride.way_count; i++){
        if(g_ride.rest && i == g_ride.last) continue;
        v3 d = v3_sub(at, g_ride.ways[i].at);
        int what = g_ride.ways[i].what, rail = g_ride.ways[i].rail;
        fx reach = what == WAY_HOLE || what == WAY_CUP ? FX(300) : FX(340);
        if(fx_abs(d.x) > reach || fx_abs(d.y) > reach || fx_abs(d.z) > reach + GLOBE_RADIUS) continue;
        fx high = v3_dot14(d, a->up);
        if(v3_length_exact(v3_sub(d, v3_scale14(a->up, high))) > reach) continue;
        if(what == WAY_CUP){                                  // it drops in and bursts; Mario rises to the star
            g_ride.way = BALL_LIFT;
            g_ride.step_count = 0;
            g_ride.from = at;
            g_ride.to = v3_add(g_ride.ways[i].at, v3_scale14(a->up, FX(900)));
            int star = ride_star();
            if(star >= 0) g_ride.to = V3(g_game.stage.objects[star].position[0], g_game.stage.objects[star].position[1], g_game.stage.objects[star].position[2]);
            audio_play_effect(SFX_CRYSTAL_CAGE_S_BREAK, 3);
            g_ride.last = (uint8_t)i;
        } else if(rail < 0) continue;
        else if(what == WAY_HOLE){                            // thrown up: the rail holds the highest point and the end
            v3 top = rail_point(rail, 0), end = v3_add(rail_point(rail, rail_point_count(rail) - 1), v3_scale14(a->up, GLOBE_RADIUS));
            v3 middle = v3_scale14(v3_add(at, end), N14_ONE / 2);
            globe_arc(at, end, fx_max(v3_dot14(v3_sub(top, middle), a->up), FX(400)), 100);
            g_ride.last = (uint8_t)i;
            audio_play_effect(SFX_CAPTURE_RELEASE, 3);
        } else {
            g_ride.way = BALL_RAIL;
            g_ride.last = (uint8_t)i;
            g_ride.rail = rail;
            g_ride.coord = 0;
            g_ride.pace = what == WAY_DASH ? 4 : 0;           // a dash rail gets faster and faster
            g_ride.arch = what;
            g_ride.steps = 24;
            g_ride.step_count = 0;
            g_ride.from = at;
            audio_play_effect(SFX_CAPTURE_ON, 3);
        }
        return true;
    }
    return false;
}
static bool globe_next_dash(v3 at, v3 way, v3 up, v3* to){    // the place ahead and above that a dash rail throws the ball to
    fx best = FX(6000);
    way = v3_direction14(v3_reject14(way, up), way);          // the rails end steeply: only the way across counts
    for(int i = 0; i < g_ride.way_count; i++){
        if(g_ride.ways[i].what != WAY_DASH && g_ride.ways[i].what != WAY_RAIL) continue;
        v3 d = v3_sub(g_ride.ways[i].at, at);
        if(fx_abs(d.x) > best || fx_abs(d.y) > best || fx_abs(d.z) > best || v3_dot14(d, up) < FX(300)) continue;
        fx far = v3_length_exact(d);
        if(far >= best || v3_dot14(v3_reject14(d, up), way) < far / 2) continue;
        best = far;
        *to = v3_add(g_ride.ways[i].at, v3_scale14(up, GLOBE_RADIUS));
    }
    return best < FX(6000);
}
static bool globe_on_way(Actor* a, v3* at){                   // moves the ball along; true while it is not free
    v3 up = a->up, to = *at;
    g_ride.step_count++;
    if(g_ride.way == BALL_RAIL){
        fx length = rail_length(g_ride.rail);
        g_ride.coord += FX(26) + g_ride.pace * fx_min(g_ride.step_count, 10);
        to = v3_add(rail_position_at(g_ride.rail, g_ride.coord), v3_scale14(up, GLOBE_RADIUS));
        if(g_ride.step_count < g_ride.steps) to = v3_add(g_ride.from, v3_scale14(v3_sub(to, g_ride.from), g_ride.step_count * N14_ONE / g_ride.steps));
        if(g_ride.coord >= length){
            v3 way = v3_direction14(v3_sub(rail_position_at(g_ride.rail, length), rail_position_at(g_ride.rail, length - FX(60))), a->front), next;
            if(g_ride.arch == WAY_DASH && globe_next_dash(to, way, up, &next)){
                globe_arc(to, next, v3_length_exact(v3_sub(next, to)) / 4, fx_max(v3_length_exact(v3_sub(next, to)) / 42, 40));
                audio_play_effect(SFX_CAPTURE_RELEASE, 3);
            } else {
                g_ride.way = BALL_FREE;
                g_ride.step = v3_scale14(v3_reject14(way, up), 18 * 256);
                g_ride.rest = 60;
            }
        }
    } else {
        int steps = g_ride.way == BALL_LIFT ? 70 : g_ride.steps;
        int32_t t = fx_min(g_ride.step_count, steps) * N14_ONE / steps;
        to = v3_add(g_ride.from, v3_scale14(v3_sub(g_ride.to, g_ride.from), t));
        if(g_ride.way == BALL_ARC){
            to = v3_add(to, v3_scale14(up, (fx)((int64_t)g_ride.arch * 4 * mul14(t, N14_ONE - t) >> 14)));
            if(g_ride.step_count >= steps){
                g_ride.way = BALL_FREE;
                g_ride.step = v3_scale14(v3_direction14(v3_reject14(v3_sub(g_ride.to, g_ride.from), up), a->front), 6 * 256);
            }
        }
    }
    globe_roll(a, v3_sub(to, *at));
    *at = to;
    g_ride.fine = ride_fine(to);
    g_ride.idle = 0;
    return true;
}
static void globe_think(Actor* a){
    Player* p = &g_game.player;
    if(!ride_mine(a)){
        if(a->state == RIDE_REST && a->timer < 90) return;
        if(ride_at_star(a->home, FX(400))) return;
        if(ride_board(a, GLOBE_RADIUS, ANIM_MARIO_STAGGER)) globe_ways();
        return;
    }
    const KeyState* keys = &g_game.keys;
    v3 at = ride_whole(g_ride.fine);
    a->up = v3_direction14(v3_add(v3_scale14(a->up, R14(0.8f)), v3_scale14(gravity_up_at(at, a->up), R14(0.2f))), a->up);
    p->up = p->gravity_up = a->up;
    if(g_ride.way || globe_enter(a, at)){
        v3 old = at;
        globe_on_way(a, &at);
        a->position = at;
        v3 moved = v3_reject14(v3_sub(at, old), a->up);
        mario_hold_move(g_ride.way == BALL_LIFT ? v3_sub(at, v3_scale14(a->up, C_BODY_HEIGHT)) : v3_add(at, v3_scale14(a->up, GLOBE_RADIUS)), v3_length_exact(moved) > 3 ? v3_direction14(moved, p->front) : p->front);
        if(g_ride.way == BALL_LIFT && (g_ride.step_count > 90 || ride_at_star(at, FX(120)))){
            bool there = ride_at_star(at, FX(300));
            ride_leave(a, V3(0, 0, 0));
            if(there) a->active = 0;                          // otherwise the ball waits at its place again
        }
        return;
    }
    mario_read_stick(keys);
    if(g_mario.stick) g_ride.step = v3_add(g_ride.step, v3_scale14(g_mario.move_dir, g_ride.idle ? 40 : 95));
    fx climb = v3_dot14(g_ride.step, a->up);
    v3 flat = v3_reject14(g_ride.step, a->up);
    flat = ride_limit(v3_sub(flat, V3(flat.x / 90, flat.y / 90, flat.z / 90)), 24 * 256);
    climb = fx_max(climb - 230, -35 * 256);
    if((keys->pressed & KEY_A) && g_ride.idle < 6){ climb = 31 * 256; g_ride.idle = 6; audio_play_effect(SFX_CAPTURE_RELEASE, 2); }
    g_ride.step = v3_add(flat, v3_scale14(a->up, climb));
    g_ride.fine = v3_add(g_ride.fine, g_ride.step);
    bool ground;
    uint16_t touched = ride_collide(GLOBE_RADIUS, R14(0.25f), a->up, false, &ground);
    g_ride.idle = ground ? 0 : (int16_t)(g_ride.idle + 1);
    at = ride_whole(g_ride.fine);
    globe_roll(a, ride_whole(flat));
    fx rolled = ride_speed(flat) >> 8;
    a->position = at;
    mario_hold_move(v3_add(at, v3_scale14(a->up, GLOBE_RADIUS)), rolled > 1 ? v3_direction14(flat, p->front) : p->front);
    p->anim_speed = FX_ONE;
    if(ride_at_star(at, FX(420))){
        audio_play_effect(SFX_CRYSTAL_CAGE_S_BREAK, 3);
        ride_leave(a, v3_scale14(a->up, V16(14)));
        a->active = 0;
        return;
    }
    if((touched & COL_DEATH) || g_ride.idle > 150){           // over the edge: back to the start, with a bruise
        v3 back = v3_add(a->home, v3_scale14(gravity_up_at(a->home, a->up), GLOBE_RADIUS + FX(40)));
        p->up = p->gravity_up = gravity_up_at(a->home, a->up);
        mario_hold_move(back, a->front);
        ride_leave(a, V3(0, 0, 0));
        g_gcam.out_valid = false;
        camera_galaxy_snap();
        mario_damage(a->home, 1);
    }
}

// --- driftpearl ---------------------------------------------------------------------------------------------------------------
static bool pearl_stylus(const Actor* a, v3* at){             // where the stylus points, in the plane the bubble moves in
    v3 eye, way;
    pointer_world_ray(&eye, &way);
    int32_t down = v3_dot14(way, a->up);
    if(fx_abs(down) < R14(0.05f)) return false;
    int64_t far = (int64_t)v3_dot14(v3_sub(a->position, eye), a->up) * N14_ONE / down;
    if(far <= 0 || far > FX(12000)) return false;
    *at = v3_add(eye, v3_scale14(way, (fx)far));
    return true;
}
static void pearl_init(Actor* a, const StageObject* o){
    ride_init(a, o);
    v3 out = v3_reject14(v3_from_i16(o->up), a->up);          // most come sideways out of a rock: it waits in front of that
    if(v3_length_squared64(out) > (int64_t)R14(0.5f) * R14(0.5f))
        a->home = v3_add(a->position, v3_add(v3_scale14(v3_direction14(out, a->front), PEARL_RADIUS + FX(90)), v3_scale14(a->up, FX(60))));
    else a->home = v3_add(a->position, v3_scale14(a->up, PEARL_RADIUS));
    a->position = a->home;
    a->target = a->home;                                      // where it waits: home, or the ground below, found once that is loaded
}
static bool pearl_on_mine(v3 at){                             // the floating mines burst it
    for(int i = 0; i < g_game.actor_count; i++){
        const Actor* m = &g_game.actors[i];
        if(!m->active || m->type != OBJ_SPACEMINE || m->flags & ACTOR_HIDDEN) continue;
        v3 d = v3_sub(m->position, at);
        fx reach = PEARL_RADIUS + FX(90);
        if(fx_abs(d.x) < reach && fx_abs(d.y) < reach && fx_abs(d.z) < reach && v3_length_squared64(d) < (uint64_t)((int64_t)reach * reach)) return true;
    }
    return false;
}
static void pearl_think(Actor* a){
    Player* p = &g_game.player;
    if(!ride_mine(a)){
        RayHit floor;
        if(a->timer % 32 == 1 && collision_ray(a->home, v3_sub(a->home, v3_scale14(a->up, FX(900))), &floor, 0) && !(floor.attr & COL_DEATH))
            a->target = v3_add(floor.point, v3_scale14(a->up, PEARL_RADIUS));
        a->position = v3_add(a->target, v3_scale14(a->up, FX(20) + 14 * fx_sin(DEG(3) * (g_game.tick % 120)) / FX_ONE));
        if(a->state == RIDE_REST && a->timer < 120) return;
        if(ride_board(a, PEARL_RADIUS, ANIM_MARIO_SPACEWAIT)) g_ride.fine = ride_fine(a->position);
        return;
    }
    const KeyState* keys = &g_game.keys;
    v3 at;
    p->up = p->gravity_up = a->up;
    if(pointer_held() && pearl_stylus(a, &at)){               // the nearer the stylus, the stronger the wind
        v3 d = v3_reject14(v3_sub(a->position, at), a->up);
        fx far = v3_length_exact(d);
        if(far > FX(20) && far < FX(1500)) g_ride.step = v3_add(g_ride.step, v3_scale14(v3_direction14(d, a->front), 75 - 60 * far / FX(1500)));
        audio_level_effect(SFX_CAPTURE_PULL);
    } else {
        audio_stop_level_effect(SFX_CAPTURE_PULL);
        mario_read_stick(keys);
        if(g_mario.stick) g_ride.step = v3_add(g_ride.step, v3_scale14(g_mario.move_dir, 45));
    }
    g_ride.step = v3_reject14(v3_sub(g_ride.step, V3(g_ride.step.x / 64, g_ride.step.y / 64, g_ride.step.z / 64)), a->up);
    g_ride.step = ride_limit(g_ride.step, 13 * 256);
    g_ride.fine = v3_add(g_ride.fine, g_ride.step);
    bool ground;
    uint16_t touched = ride_collide(PEARL_RADIUS, R14(0.6f), a->up, true, &ground);
    a->position = ride_whole(g_ride.fine);
    fx off = v3_dot14(v3_sub(a->position, a->home), a->up);   // rises to its height, then stays there
    a->position = v3_sub(a->position, v3_scale14(a->up, fx_clamp(off, -FX(6), FX(6))));
    if(off) g_ride.fine = ride_fine(a->position);
    mario_hold_move(v3_sub(a->position, v3_scale14(a->up, C_BODY_HEIGHT)), ride_speed(g_ride.step) > 256 ? v3_direction14(g_ride.step, p->front) : p->front);
    bool star = ride_at_star(a->position, FX(330));
    bool mine = !star && pearl_on_mine(a->position);
    if(star || mine || touched & COL_DEATH || (a->timer > 30 && keys->pressed & KEY_A && !pointer_held())){
        audio_stop_level_effect(SFX_CAPTURE_PULL);
        audio_play_effect(SFX_CRYSTAL_CAGE_S_BREAK, 3);
        v3 from = a->position;
        if(star)                                              // onto the star: there may be nothing below it to stand on
            for(int i = 0; i < g_game.actor_count; i++){
                const Actor* s = &g_game.actors[i];
                if(s->active && s->type == OBJ_POWERSTAR && v3_length_exact(v3_sub(s->position, from)) < FX(400)) mario_hold_move(v3_sub(s->position, v3_scale14(a->up, C_BODY_HEIGHT)), p->front);
            }
        ride_leave(a, star ? v3_scale14(a->up, V16(6)) : v3_scale14(a->up, V16(18)));
        if(mine) mario_damage(from, 1);
    }
}

// --- drawing ------------------------------------------------------------------------------------------------------------------
static bool globe_hidden(const Actor* a){ return true; }     // drawn here, as it rolls about every axis
// The bubble's skin: a see-through disc that faces the camera, hardly visible in the middle, brighter towards the rim, with a shine.
// The parts must not overlap: the DS draws see-through polygons of one kind only once per dot.
#define PEARL_SIDES 16
static void pearl_skin(const Actor* a){
    const Camera* c = &g_game.camera;
    v3 right = v3_direction14(v3_cross14(c->front, c->up), a->front), up = v3_cross14(right, c->front);
    v3 middle = v3_sub(a->position, v3_scale14(c->front, FX(80)));        // in front of Mario, who is inside
    static const uint8_t band[4] = {0, 175, 226, 255};                    // of 255 parts of the radius
    int wobble = 6 * fx_sin(DEG(5) * (g_game.tick % 72)) / FX_ONE;
    int32_t p[4][PEARL_SIDES + 1][3];
    for(int r = 1; r < 4; r++)
        for(int k = 0; k <= PEARL_SIDES; k++){
            int turn = DEG(360) * (k % PEARL_SIDES) / PEARL_SIDES;
            fx x = PEARL_RADIUS * band[r] / 255 * fx_cos(turn) / FX_ONE * (128 + wobble) / 128, y = PEARL_RADIUS * band[r] / 255 * fx_sin(turn) / FX_ONE * (128 - wobble) / 128;
            v3 at = v3_add(middle, v3_add(v3_scale14(right, x), v3_scale14(up, y)));
            p[r][k][0] = at.x; p[r][k][1] = at.y; p[r][k][2] = at.z;
        }
    gx_fan((const int32_t(*)[3])p[1], PEARL_SIDES, 20 | 27 << 5 | 31 << 10, 5, true);
    for(int r = 1; r < 3; r++)
        for(int k = 0; k < PEARL_SIDES; k++){
            int32_t q[4][3];
            memcpy(q[0], p[r][k], sizeof q[0]); memcpy(q[1], p[r + 1][k], sizeof q[0]); memcpy(q[2], p[r + 1][k + 1], sizeof q[0]); memcpy(q[3], p[r][k + 1], sizeof q[0]);
            bool shine = r == 1 && (k == 5 || k == 6 || k == 13);         // upper left, and a small one across from it
            static const uint16_t tint[4] = {18 | 28 << 5 | 31 << 10, 24 | 25 << 5 | 31 << 10, 29 | 24 << 5 | 31 << 10, 20 | 31 << 5 | 29 << 10};
            gx_fan((const int32_t(*)[3])q, 4, shine ? 0x7FFF : tint[k * 4 / PEARL_SIDES], shine ? (k == 13 ? 16 : 25) : r == 1 ? 9 : 18, true);
        }
}
static void rides_skins(const CameraView* view){              // after the level, once the DS knows the camera
    for(int i = 0; i < g_game.actor_count; i++)
        if(g_game.actors[i].active && g_game.actors[i].type == OBJ_DRIFTPEARL && view_sphere_visible(view, g_game.actors[i].position, PEARL_RADIUS)) pearl_skin(&g_game.actors[i]);
}
static void rides_figures(const CameraView* view){
    for(int i = 0; i < g_game.actor_count; i++){
        const Actor* a = &g_game.actors[i];
        if(!a->active || a->type != OBJ_ROLLGLOBE || (g_ride.held == i + 1 && g_ride.way == BALL_LIFT) || !view_sphere_visible(view, a->position, FX(200))) continue;
        bool mine = g_ride.held == i + 1;
        Figure* f = extra_figure(figure_rollglobe, a->position, mine ? g_ride.up : a->up, mine ? g_ride.front : a->front);
        if(f) extra_figure_show(f);
    }
}
