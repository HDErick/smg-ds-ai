// Ways to travel: what they have in common, and two of them. Surfing is in surf.c. Models, pictures, sounds and rules are the original's.
//   The star ball    a glass ball with a star inside, on which Mario runs: the pad rolls it, A hops. It bursts in the cup at the end,
//                    and the star comes out of it
//   The big bubble   carries Mario: the stylus blows it away from where it points, or the pad pushes. A gets out
enum { RIDE_WAITS = 64, RIDE_ON, RIDE_REST, BALL_BURST };
#define GLOBE_RADIUS FX(150)
#define PEARL_RADIUS FX(150)              // of one whose volume is 1
static EWRAM_BSS struct {
    int16_t held;                        // the object's number + 1
    int16_t idle;                        // ticks without ground below
    v3 step, front, up;                  // speed in 1/256 units per tick; how the ball lies
    v3 fine;                             // position in 1/256 units
    int16_t anim;
    // the ball on its way through a hole, along a rail or up from the cup
    uint8_t way, way_count, rest, last;  // BALL_... , how many are known, ticks until the last one may take it again
    int16_t rail, step_count, steps;
    fx coord, pace, arch;
    v3 from, to;
    struct { v3 at; int16_t rail; uint8_t what; } ways[16];
} g_ride;
static EWRAM_BSS struct {                // the star ball; what is counted in 1/256 units is marked with 256
    v3 out, ring, push, from;            // out: from its middle to Mario; ring: how its ring lies; push: where the pad leads; from: where Mario got on
    int32_t above, above_speed, turned;  // 256: Mario above the ball; turned: how far it rolled in this tick
    int16_t boards, lands, hits, clip;   // ticks: since he got on, that he bends his knees, that he is shaken; what he is doing
    int16_t music;                       // ticks of its music
    uint8_t share;                       // of 255, how far the pad is pushed
    bool jumps, fast;
} g_ball;
enum { BALL_FREE, BALL_RAIL, BALL_ARC, BALL_LIFT };
enum { WAY_RAIL, WAY_HOLE, WAY_CUP, WAY_DASH };                 // args[7] of a ballway, from tools/galaxy.py

static void rides_reset(void){ memset(&g_ride, 0, sizeof g_ride); surf_reset(); }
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

// A ball against the level: pushes g_ride.fine out and takes the speed into the wall. bounce: 0 to 16384, off walls. Returns what it touched
// flat: what lies below or above does not count, for the bubble, which keeps its height
typedef struct { int32_t wall, ground; } RideHit;             // how hard, 1/256 units per tick
static uint16_t ride_collide(fx radius, int32_t bounce, v3 up, bool flat, bool* ground, RideHit* hit){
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
        bool wall = v3_dot14(best.normal, up) < R14(0.5f);
        if(into < 0){
            g_ride.step = v3_sub(g_ride.step, v3_scale14(best.normal, into + (wall ? mul14(into, bounce) : 0)));
            if(hit){ int32_t* most = wall ? &hit->wall : &hit->ground; if(-into > *most) *most = -into; }
        }
    }
    return touched;
}

// --- the star ball ------------------------------------------------------------------------------------------------------------
static void globe_roll(const Actor* a, v3 moved){              // the ball turns as far as it has come
    fx rolled = v3_length_exact(moved);
    g_ball.turned = rolled;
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
        if(what == WAY_CUP){                                  // it rolls into the middle and bursts there
            g_ride.way = BALL_LIFT;
            g_ride.step_count = 0;
            g_ride.from = at;
            g_ride.to = v3_add(g_ride.ways[i].at, v3_scale14(a->up, fx_clamp(high, FX(40), GLOBE_RADIUS)));
            g_ride.last = (uint8_t)i;
        } else if(rail < 0) continue;
        else if(what == WAY_HOLE){                            // thrown up: the rail holds the highest point and the end
            v3 top = rail_point(rail, 0), end = v3_add(rail_point(rail, rail_point_count(rail) - 1), v3_scale14(a->up, GLOBE_RADIUS));
            v3 middle = v3_scale14(v3_add(at, end), N14_ONE / 2);
            globe_arc(at, end, fx_max(v3_dot14(v3_sub(top, middle), a->up), FX(400)), 100);
            g_ride.last = (uint8_t)i;
            sound_play(SE_OJ_JUMP_HOLE_FLIP, at);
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
            if(what == WAY_DASH){ sound_play(SE_SM_IRONSPH_RAILDASH, at); sound_play(SE_PV_JUMP_JOY, at); }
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
                sound_play(SE_SM_IRONSPH_RAILDASH, to);
            } else {
                g_ride.way = BALL_FREE;
                g_ride.step = v3_scale14(v3_reject14(way, up), 18 * 256);
                g_ride.rest = 60;
            }
        }
    } else {
        int steps = g_ride.way == BALL_LIFT ? 40 : g_ride.steps;
        int32_t t = fx_min(g_ride.step_count, steps) * N14_ONE / steps;
        if(g_ride.way == BALL_LIFT) t = N14_ONE - mul14(N14_ONE - t, N14_ONE - t);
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
static int ball_star(void){                                   // the star at the goal is the one inside the ball: its number, or -1
    int star = ride_star();
    if(star < 0) return -1;
    const StageObject* s = &g_game.stage.objects[star];
    for(uint32_t i = 0; i < g_game.stage.header->object_count; i++){
        const StageObject* o = &g_game.stage.objects[i];
        if(o->type == OBJ_BALLWAY && o->args[7] == WAY_CUP && v3_length_exact(v3_sub(V3(o->position[0], o->position[1], o->position[2]), V3(s->position[0], s->position[1], s->position[2]))) < FX(4000)) return star;
    }
    return -1;
}
static void ball_clip(int clip, int blend, bool again){       // what Mario does on it
    if(g_ball.clip == clip && !again) return;
    g_ball.clip = (int16_t)clip;
    g_mario_clips = (const FigureHeader*)figure_marioball;
    if(again) mario_restart_anim(clip);
    mario_start_anim(ANIM_GROUP_SINGLE, clip, -1, blend);
}
static void ball_steps(int32_t rolled){                       // he walks as fast as it rolls. rolled: 1/256 units per tick
    Player* p = &g_game.player;
    int clip = rolled < 64 ? ANIM_MARIOBALL_IDLE : rolled < 3 * 256 ? ANIM_MARIOBALL_SOFT : rolled < 11 * 256 ? ANIM_MARIOBALL_WALK : ANIM_MARIOBALL_RUN;
    ball_clip(clip, 10, false);
    p->anim_speed = rolled < 3 * 256 ? FX_ONE : fx_min(rolled < 6 * 256 ? FX_ONE + (rolled - 3 * 256) * FX_ONE / (3 * 256) : rolled < 18 * 256 ? 2 * FX_ONE + (rolled - 6 * 256) * FX_ONE / (12 * 256) : 3 * FX_ONE * (rolled >> 4) / (18 * 16), 4 * FX_ONE);
}
static void ball_music(void){                                 // the faster it rolls, the faster its music; not until the first bar is over
    if(++g_ball.music < 107) return;
    g_ball.music = 107;
    int32_t speed = fx_clamp(ride_speed(g_ride.step), 2 * 256, 22 * 256);
    snd_speed(SND_MUSIC, g_ball.fast ? MUSIC_PERIOD * 100 / 119 : MUSIC_PERIOD * 100 / (82 + 34 * (speed - 2 * 256) / (20 * 256)));     // here its pitch goes along, so it changes less than the original's 55 to 122
}
static void ball_mario(Actor* a, bool steers){                // Mario on top of it, and how its ring lies
    Player* p = &g_game.player;
    v3 up = a->up;
    int share = steers ? g_ball.share : 0;
    v3 out = up, ring = up;
    if(share){
        out = v3_direction14(v3_add(up, v3_scale14(g_ball.push, R14(0.7f) * share / 255)), up);
        ring = v3_direction14(v3_add(up, v3_scale14(g_ball.push, N14_ONE * share / 255)), up);
    }
    g_ball.out = v3_direction14(v3_add(v3_scale14(g_ball.out, R14(0.94f)), v3_scale14(out, R14(0.06f))), up);
    g_ball.ring = v3_direction14(v3_add(v3_scale14(g_ball.ring, R14(0.92f)), v3_scale14(ring, R14(0.08f))), up);
    if(g_ball.jumps) g_ball.above = fx_min(g_ball.above + 4 * 256, 150 * 256);
    else {
        g_ball.above_speed = (g_ball.above_speed - 256) * 253 / 256;
        g_ball.above += g_ball.above_speed;
        if(g_ball.above <= 0) g_ball.above = g_ball.above_speed = 0;
        g_ball.above = fx_min(g_ball.above, 150 * 256);
    }
    v3 flat = v3_reject14(g_ride.step, up), front = p->front;
    if(ride_speed(flat) > 128) front = v3_direction14(flat, front); else if(share) front = g_ball.push;
    front = v3_direction14(v3_add(v3_scale14(p->front, R14(0.8f)), v3_scale14(front, R14(0.2f))), front);
    p->up = v3_direction14(v3_add(up, v3_scale14(g_ball.out, N14_ONE)), up);
    p->gravity_up = up;
    mario_hold_move(v3_add(a->position, v3_add(v3_scale14(g_ball.out, GLOBE_RADIUS), v3_scale14(up, g_ball.above >> 8))), front);
}
static void ball_bursts(Actor* a){                            // Mario jumps off, and what is left is the star
    Player* p = &g_game.player;
    v3 at = a->position;
    camera_shake(2);
    sound_play(SE_SM_RIDE_END, at); sound_play(SE_OJ_BALL_OPN_OPEN, at); sound_here(SE_SY_TAMAKORO_GOAL); sound_play(SE_PV_JUMP_S, at);
    p->up = a->up;
    v3 off = v3_add(v3_scale14(a->up, V16(35)), v3_scale14(p->front, V16(-5)));
    ride_leave(a, off);
    a->position = at;
    audio_music_fade(0, 10);
    actor_set_state(a, BALL_BURST, -1);
}
static void globe_think(Actor* a){
    Player* p = &g_game.player;
    if(a->state == BALL_BURST){                               // the star appears when he stands again, at the latest after a second and a half
        int star = ball_star();
        if(star >= 0 && a->timer < 2) switch_set(stage_object_switch(&g_game.stage.objects[star], SWITCH_APPEAR), true);      // as the cup does in the original
        if(!((a->timer > 12 && p->on_ground) || a->timer > 90)) return;
        if(!boss_power_star_appear(a, a->position, FX(4000), true, BOSS_AFTER_BGM)) power_stars_reveal_near(a, FX(4000));
        a->active = 0;
        return;
    }
    if(!ride_mine(a)){
        if(a->state == RIDE_REST && a->timer < 90) return;
        v3 to_him = v3_direction14(v3_sub(p->figure.position, a->position), a->up);
        if(v3_dot14(to_him, a->up) < R14(0.5f) && p->on_ground){                    // from above; else it is in the way
            fx far = v3_length_exact(v3_sub(p->figure.position, a->position)), most = GLOBE_RADIUS + C_BODY_RADIUS;
            if(far < most && !g_mario_held && !g_ride.held) mario_nudge(v3_scale14(v3_tangent14(to_him, a->up, a->front), fx_min(most - far, FX(20))));
            if(far > GLOBE_RADIUS + FX(170)) return;
            if(!(g_game.keys.pressed & KEY_A)) return;         // a jump next to it leads onto it
        }
        v3 was = p->figure.position;
        if(!ride_board(a, GLOBE_RADIUS + FX(60), ANIM_MARIO_FALL)) return;
        memset(&g_ball, 0, sizeof g_ball);
        g_ball.from = was; g_ball.out = g_ball.ring = a->up; g_ball.clip = -1;
        ball_clip(ANIM_MARIOBALL_GETSON, 4, true);
        sound_play(SE_PV_JUMP_S, a->position);
        audio_music_fade(0, 40);
        globe_ways();
        return;
    }
    const KeyState* keys = &g_game.keys;
    v3 at = ride_whole(g_ride.fine);
    a->up = v3_direction14(v3_add(v3_scale14(a->up, R14(0.8f)), v3_scale14(gravity_up_at(at, a->up), R14(0.2f))), a->up);
    if(g_ball.boards < 40){                                   // in a high arc onto the top of it
        int t = ++g_ball.boards * 256 / 40, high = 256 - (2 * t - 256) * (2 * t - 256) / 256;
        v3 top = v3_add(at, v3_scale14(a->up, GLOBE_RADIUS));
        p->up = p->gravity_up = a->up;
        mario_hold_move(v3_add(v3_add(g_ball.from, v3_scale14(v3_sub(top, g_ball.from), t * 64)), v3_scale14(a->up, FX(150) * high / 256)), p->front);
        if(g_ball.boards == 40){
            ball_clip(ANIM_MARIOBALL_LAND, 4, true);
            g_ball.lands = 14;
            sound_play(SE_PV_CATCH, at); sound_play(SE_SM_RIDE_START, at);
            audio_play_music(g_game.stage_index == STAGE_MELTYMOLTEN ? MUSIC_TAMAKORO_2 : MUSIC_TAMAKORO);
        }
        return;
    }
    if(g_ball.lands) g_ball.lands--;
    if(g_ball.hits) g_ball.hits--;
    g_ball.fast = g_ride.way == BALL_ARC || (g_ride.way == BALL_RAIL && g_ride.arch == WAY_DASH);
    ball_music();
    if(g_ride.way || globe_enter(a, at)){
        v3 old = at;
        g_ball.share = 0;
        globe_on_way(a, &at);
        a->position = at;
        if(g_ride.way != BALL_FREE) g_ride.step = ride_fine(v3_sub(at, old));
        g_ball.jumps = g_ride.way == BALL_ARC;
        if(g_ride.way == BALL_LIFT) ball_clip(ANIM_MARIOBALL_SQUAT, 8, false);
        else if(g_ball.fast){ ball_clip(ANIM_MARIOBALL_ROLL, 10, false); p->anim_speed = fx_clamp(ride_speed(g_ride.step) / 60, FX_ONE / 2, 2 * FX_ONE); }
        else ball_steps(g_ball.turned << 8);
        sound_hold(SE_SM_LV_IRONSPH_ROLL_RAIL, at, g_ride.way == BALL_RAIL ? 256 : 0, 128);
        ball_mario(a, false);
        if(g_ride.way == BALL_LIFT && g_ride.step_count >= 40 + 65) ball_bursts(a);
        return;
    }
    mario_read_stick(keys);
    g_ball.share = g_mario.stick ? 255 : 0;
    if(g_mario.stick){ g_ball.push = g_mario.move_dir; g_ride.step = v3_add(g_ride.step, v3_scale14(g_mario.move_dir, g_ride.idle ? 51 : 102)); }
    g_ride.step = v3_sub(g_ride.step, v3_scale14(a->up, 2 * 256));                  // its weight
    int keep = g_ride.idle ? R14(0.995f) : g_ball.lands ? R14(0.88f) : R14(0.99f);
    g_ride.step = ride_limit(v3_scale14(g_ride.step, keep), 60 * 256);
    if((keys->pressed & KEY_A) && g_ride.idle < 6 && !g_ball.jumps){
        g_ride.step = v3_add(v3_reject14(g_ride.step, a->up), v3_scale14(a->up, 40 * 256));
        if(g_mario.stick) g_ride.step = v3_add(g_ride.step, v3_scale14(g_mario.move_dir, 7 * 256));
        g_ride.idle = 6;
        g_ball.jumps = true;
        ball_clip(ANIM_MARIOBALL_JUMP, 4, true);
        p->anim_speed = FX_ONE;
        sound_play(SE_PV_JUMP_M, at); sound_play(SE_SM_BALLOONSPH_JUMP, at);
    }
    g_ride.fine = v3_add(g_ride.fine, g_ride.step);
    bool ground;
    RideHit hit = {0, 0};
    uint16_t touched = ride_collide(GLOBE_RADIUS, g_ball.jumps ? R14(0.6f) : 0, a->up, false, &ground, &hit);
    if(hit.wall > 5 * 256){ sound_play(SE_SM_IRONSPH_HIT, at); sound_play(SE_PV_GUARD, at); }
    if(hit.wall > 25 * 256 || hit.ground > 25 * 256) camera_shake(1);
    if(hit.wall > 10 * 256 && g_ball.jumps){ g_ball.jumps = false; g_ball.above_speed = 2 * 256; g_ball.hits = 15; ball_clip(ANIM_MARIOBALL_HIT, 4, true); p->anim_speed = FX_ONE; }
    if(ground && g_ride.idle > 5){
        g_ball.jumps = false;
        g_ball.above_speed = -hit.ground;
        if(hit.ground > 20 * 256){ g_ball.lands = 15; ball_clip(ANIM_MARIOBALL_LAND, 4, true); p->anim_speed = FX_ONE; sound_play(SE_SM_IRONSPH_LAND, at); }
    }
    g_ride.idle = ground ? 0 : (int16_t)(g_ride.idle + 1);
    if(g_ride.idle == 6 && !g_ball.jumps){ g_ball.jumps = true; ball_clip(ANIM_MARIOBALL_FALL, 8, false); p->anim_speed = FX_ONE; }
    at = ride_whole(g_ride.fine);
    v3 flat = v3_reject14(g_ride.step, a->up);
    int32_t rolls = ride_speed(flat);
    globe_roll(a, ride_whole(flat));
    a->position = at;
    if(!g_ride.idle && !g_ball.hits && !g_ball.lands) ball_steps(rolls);
    if(!g_ride.idle && rolls > 256) sound_hold(SE_SM_LV_IRONSPH_ROLL1, at, 64 + fx_min(rolls / 24, 192), 96 + fx_min(rolls / 128, 64));
    ball_mario(a, true);
    if((touched & COL_DEATH) || g_ride.idle > 150){           // over the edge: back to the start, with a bruise
        v3 back = v3_add(a->home, v3_scale14(gravity_up_at(a->home, a->up), GLOBE_RADIUS + FX(40)));
        p->up = p->gravity_up = gravity_up_at(a->home, a->up);
        mario_hold_move(back, a->front);
        ride_leave(a, V3(0, 0, 0));
        audio_play_stage_music(game_stage_music());
        g_gcam.out_valid = false;
        camera_galaxy_snap();
        mario_damage(a->home, 1);
    }
}

// --- the big bubble -----------------------------------------------------------------------------------------------------------
static fx pearl_radius(const Actor* a){ return PEARL_RADIUS * a->figure.scale.x / 64; }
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
        a->home = v3_add(a->position, v3_add(v3_scale14(v3_direction14(out, a->front), PEARL_RADIUS + FX(110)), v3_scale14(a->up, FX(60))));
    else a->home = v3_add(a->position, v3_scale14(a->up, PEARL_RADIUS));
    int volume = o->args[1] > 0 ? (o->args[1] + fx_max(o->args[2], o->args[1])) / 2 : 100, wide = 64;
    while(wide < 128 && wide * wide / 64 * wide / 64 < volume * 64 / 100) wide++;
    a->figure.scale = V3(wide, wide, wide);                   // the edge of a cube of that volume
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
            a->target = v3_add(floor.point, v3_scale14(a->up, pearl_radius(a)));
        a->position = v3_add(a->target, v3_scale14(a->up, FX(20) + 14 * fx_sin(DEG(3) * (g_game.tick % 120)) / FX_ONE));
        if(a->state == RIDE_REST && a->timer < 120) return;
        if(ride_board(a, pearl_radius(a), ANIM_MARIO_SPACEWAIT)){ g_ride.fine = ride_fine(a->position); sound_play(SE_OJ_BIG_BUBBLE_MARIO_IN, a->position); }
        return;
    }
    const KeyState* keys = &g_game.keys;
    v3 at;
    p->up = p->gravity_up = a->up;
    if(pointer_held() && pearl_stylus(a, &at)){               // the nearer the stylus, the stronger the wind
        v3 d = v3_reject14(v3_sub(a->position, at), a->up);
        fx far = v3_length_exact(d);
        if(far > pearl_radius(a) * 3 / 4 && far < FX(1000)){
            int blows = 256 * (FX(1000) - far) / FX(950);
            g_ride.step = v3_add(g_ride.step, v3_scale14(v3_direction14(d, a->front), blows));
            sound_hold(SE_SY_LV_BIG_BUBBLE_WIND, a->position, 64 + blows * 3 / 4, 112 + blows / 8);
        }
    } else {
        mario_read_stick(keys);
        if(g_mario.stick) g_ride.step = v3_add(g_ride.step, v3_scale14(g_mario.move_dir, 100));
    }
    v3 wind = fan_wind(a->position);                          // the fans
    int32_t blown = v3_length_exact(wind);
    if(blown) g_ride.step = v3_add(g_ride.step, v3_scale14(v3_direction14(wind, a->up), 64 * fx_min(blown, N14_ONE / 2) / (N14_ONE / 2)));
    g_ride.step = v3_reject14(v3_scale14(g_ride.step, R14(0.992f)), a->up);
    g_ride.step = ride_limit(g_ride.step, 40 * 256);
    g_ride.fine = v3_add(g_ride.fine, g_ride.step);
    bool ground;
    uint16_t touched = ride_collide(pearl_radius(a), R14(0.1f), a->up, true, &ground, NULL);
    a->position = ride_whole(g_ride.fine);
    fx off = v3_dot14(v3_sub(a->position, a->home), a->up);   // rises to its height, then stays there
    a->position = v3_sub(a->position, v3_scale14(a->up, fx_clamp(off, -FX(6), FX(6))));
    if(off) g_ride.fine = ride_fine(a->position);
    mario_hold_move(v3_sub(a->position, v3_scale14(a->up, C_BODY_HEIGHT)), ride_speed(g_ride.step) > 256 ? v3_direction14(g_ride.step, p->front) : p->front);
    bool star = ride_at_star(a->position, FX(330));
    bool mine = !star && pearl_on_mine(a->position);
    if(star || mine || touched & COL_DEATH || (a->timer > 30 && keys->pressed & KEY_A && !pointer_held())){
        sound_play(SE_OJ_BIG_BUBBLE_BREAK, a->position);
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
static void rides_skins(const CameraView* view){ ocean_rings_draw(view); bowl_sea_draw(); ball_sea_draw(); garden_skins(view); }              // after the level, once the DS knows the camera
static void rides_figures(const CameraView* view){
    surf_figures(view);
    for(int i = 0; i < g_game.actor_count; i++){
        const Actor* a = &g_game.actors[i];
        if(!a->active) continue;
        bool mine = g_ride.held == i + 1;
        if(a->type == OBJ_DRIFTPEARL && view_sphere_visible(view, a->position, FX(260))){       // its skin faces the camera, before Mario, who is inside. It breathes
            fx wide = pearl_radius(a);
            card_at(CARD_BUBBLE, a->position, a->figure.scale.x * (128 + 4 * fx_sin(DEG(5) * (g_game.tick % 72)) / FX_ONE) / 128, 0, wide * 3 / 4);
        }
        if(a->type != OBJ_ROLLGLOBE || a->state == BALL_BURST || !view_sphere_visible(view, a->position, FX(200))) continue;
        Figure* f = extra_figure(figure_starball, a->position, mine ? g_ride.up : a->up, mine ? g_ride.front : a->front);
        if(f) extra_figure_show(f);
        v3 ring = mine ? g_ball.ring : a->up;                 // it stays level, and tilts with the pad
        f = extra_figure(figure_starball_ring, a->position, ring, v3_tangent14(a->front, ring, V3(N14_ONE, 0, 0)));
        if(f) extra_figure_show(f);
        card_at(CARD_GLASS, a->position, 64, 0, FX(80));
    }
}
