// Tarantox, in the middle of the web at the end of Space Junk's third mission. Models, animations, cameras and sounds come from the disc
// (tools/bosses.py, tools/tarantox.py); what he does, when and how fast follows the original. He lies in an upright plane and turns in it;
// Mario walks around him on the inside of a ring, and shoots himself at him with the sticky balls that hang in the web.
typedef enum { TS_AWAY = 64, TS_GATE, TS_COCOON, TS_BREAKS, TS_APPEARS, TS_JUMPS, TS_WAITS, TS_SPITS, TS_SPRAYS, TS_STOPS, TS_HURT, TS_HIP, TS_DIZZY, TS_DIZZIER, TS_RECOVERS,
               TS_TURNS, TS_OPEN, TS_HIT, TS_LAST, TS_FIRST_END, TS_SECOND, TS_DIES, TS_TURNS_BACK, TS_GONE } TombState;
#include "tarantox_gen.h"
#define TOMB_RING FX(1800)                // how far in Mario walks
#define TOMB_TURN 360000                  // his angle: 1/1000 degrees
#define TOMB_LID_TICKS 240
#define TOMB_START 100
#define TOMB_BACK_TICKS 189
#define WEB_LINES 8
#define WEB_POINTS 8
#define WEB_EVERY 175
static EWRAM_BSS struct {
    int16_t actor;                        // + 1; 0: none
    int32_t angle, speed;
    v3 at;
    uint8_t gland[4], spot[3];            // broken
    int16_t gland_ticks[4], spot_ticks[3];     // since they broke
    int16_t spot_heals;
    int16_t health, lasts, hit, lid, back, cocoon, still;     // lid, back, cocoon: ticks since they began to move, 0: not yet; still: of his own time
    bool second, seen_chance, acid;
    int16_t acid_ticks;
    bool scene;                           // the camera below counts
    v3 eye, watch, up;
    int32_t roll, lens;
    v3 mario, mario_from;
    int16_t cut;                          // ticks since the web was cut
    struct { int32_t off[3], speed[3]; } web[1 + WEB_LINES * WEB_POINTS];      // how far from its place, 1/256 units, in the disc's axes
    int16_t wind[1 + WEB_LINES * WEB_POINTS];
    int16_t pod, pod_wait;                // + 1: the ball that Mario hangs on; ticks in which none takes him
    v3 pod_way, pod_eye;
} g_tomb;

static Actor* tomb_actor(void){
    Actor* a = g_tomb.actor ? &g_game.actors[g_tomb.actor - 1] : NULL;
    return a && a->active && a->type == OBJ_TARANTOX ? a : NULL;
}
static int32_t tomb_sin(int32_t angle){   // 1/1000 degrees, 14 bits
    angle = ((angle % TOMB_TURN) + TOMB_TURN) % TOMB_TURN;
    int64_t t = (int64_t)angle * 1024 * 256 / TOMB_TURN;
    int i = (int)(t >> 8), part = (int)(t & 255);
    return sin14_table[i & 1023] + (sin14_table[(i + 1) & 1023] - sin14_table[i & 1023]) * part / 256;
}
static v3 tomb_turned(v3 p){              // from his own axes to the level's: he turns around the axis that points at the camera
    int32_t s = tomb_sin(g_tomb.angle), c = tomb_sin(g_tomb.angle + 90000);
    return V3((fx)(((int64_t)p.x * c + (int64_t)p.z * s) >> 14), p.y, (fx)(((int64_t)p.z * c - (int64_t)p.x * s) >> 14));
}
static int tomb_clip_ticks(int anim){ return tomb_clips[anim].ticks; }
// Where a part on one of his joints is now
static void tomb_part(const Actor* a, int part, v3* at, v3* up, v3* front){
    int ticks = tomb_clips[a->anim].ticks, t = fx_clamp(a->anim_frame, 0, ticks << 8), k = t / (TOMB_EVERY << 8), f = t - k * (TOMB_EVERY << 8);
    if(k * TOMB_EVERY >= ticks){ k = (ticks - 1) / TOMB_EVERY; f = TOMB_EVERY << 8; }
    const TombPart *p = &tomb_parts[tomb_clips[a->anim].first + k][part], *q = &tomb_parts[tomb_clips[a->anim].first + k + 1][part];
#define TOMB_MIX(field) V3(p->field[0] + (q->field[0] - p->field[0]) * f / (TOMB_EVERY << 8), p->field[1] + (q->field[1] - p->field[1]) * f / (TOMB_EVERY << 8), p->field[2] + (q->field[2] - p->field[2]) * f / (TOMB_EVERY << 8))
    if(at){ v3 v = TOMB_MIX(at); *at = v3_add(a->position, tomb_turned(V3(FX(v.x), FX(v.y), FX(v.z)))); }
    if(up) *up = v3_direction14(tomb_turned(TOMB_MIX(up)), V3(0, 0, N14_ONE));
    if(front) *front = v3_direction14(tomb_turned(TOMB_MIX(front)), V3(0, N14_ONE, 0));
#undef TOMB_MIX
}
static v3 tomb_flat(v3 v){ return V3(v.x, 0, v.z); }          // in the plane that he lies in
static bool tomb_close(v3 a, v3 b, int reach){ return v3_length_squared64(tomb_flat(v3_sub(a, b))) < (uint64_t)FX(reach) * FX(reach); }

static void tomb_play(Actor* a, TombState state, int anim){ actor_set_state(a, state, anim); g_tomb.still = 0; }

// --- the web: 8 lines of 8 points and the middle; each swings around its place and pulls at those next to it -----------------------------
static int web_index(int line, int point){ return point < 0 ? 0 : 1 + (line & (WEB_LINES - 1)) * WEB_POINTS + point; }
static void web_place(int line, int point, int32_t at[2]){     // without its swing, from the middle, in the disc's axes: across and up
    static const int16_t s[8] = {0, 11585, 16384, 11585, 0, -11585, -16384, -11585};
    int far = point < 0 ? 0 : point < WEB_POINTS ? WEB_EVERY * (point + 1) : 1800;
    at[0] = far * s[line & 7] >> 14;
    at[1] = -far * s[(line + 2) & 7] >> 14;
}
static v3 web_at(int line, int point){
    int32_t p[2];
    web_place(line, point, p);
    v3 v = V3(-FX(p[0]), 0, FX(p[1]));
    if(point < WEB_POINTS){ const int32_t* off = g_tomb.web[web_index(line, point)].off; v = v3_add(v, V3(-off[0] >> 8, off[2] >> 8, off[1] >> 8)); }
    return v;
}
static void web_tick(const Actor* a){
    v3 feet[7];
    int pushes = 0;
    bool there = a->state >= TS_BREAKS && a->state < TS_GONE && (a->state < TS_TURNS || a->state > TS_LAST);
    for(int k = 0; there && k < 7; k++) tomb_part(a, TOMB_FOOT + k, &feet[pushes++], NULL, NULL);
    for(int k = 0; k < pushes; k++) feet[k] = v3_sub(feet[k], g_tomb.at);
    for(int i = 0; i < 1 + WEB_LINES * WEB_POINTS; i++){
        int line = i ? (i - 1) / WEB_POINTS : 0, point = i ? (i - 1) % WEB_POINTS : -1;
        int32_t *off = g_tomb.web[i].off, *speed = g_tomb.web[i].speed, place[2];
        int next[4] = {0, 0, 0, 0}, n = 0;
        if(i){ next[n++] = web_index(line, point - 1); next[n++] = web_index(line + 1, point); next[n++] = web_index(line + 7, point); if(point + 1 < WEB_POINTS) next[n++] = web_index(line, point + 1); }
        else for(; n < 4; n++) next[n] = web_index(n * 2, 0);
        if(--g_tomb.wind[i] < -60) g_tomb.wind[i] = (int16_t)(30 + fire_chance(i * 77 + g_game.tick) % 90);
        for(int k = 0; k < 3; k++){
            int32_t pull = 0;
            for(int m = 0; m < n; m++) pull += g_tomb.web[next[m]].off[k] - off[k];
            speed[k] = speed[k] * 210 / 256 + (pull / (i && point == WEB_POINTS - 1 ? 4 : n)) / 10 + fx_clamp(-off[k] / 8, -77, 77);
        }
        if(g_tomb.wind[i] < 0) speed[2] += a->state >= TS_TURNS && a->state <= TS_LAST ? 200 : 100;
        web_place(line, point, place);
        for(int k = 0; k < pushes; k++){                       // his feet press it back
            int reach = k == 6 ? 500 : 300;
            int32_t dx = -(feet[k].x / FX(1)) - place[0], dy = feet[k].z / FX(1) - place[1], down = (feet[k].y / FX(1) - 100) * 256;
            if(fx_abs(dx) > reach || fx_abs(dy) > reach || dx * dx + dy * dy > reach * reach || off[2] < down) continue;
            speed[2] += fx_max(down - off[2], -40 * 256) / 4;
        }
        for(int k = 0; k < 3; k++) off[k] = fx_clamp(off[k] + speed[k], -300 * 256, 300 * 256);
    }
}
static bool web_is_cut(int line, int point){
    static const int8_t cuts[][2] = {{0, 3}, {1, 1}, {2, 0}, {4, 3}, {6, 1}, {6, 4}};
    if(point < 0) return true;
    for(unsigned k = 0; k < sizeof cuts / sizeof *cuts; k++) if(cuts[k][0] == (line & 7) && cuts[k][1] == point) return true;
    return false;
}
// The ball that hangs on that piece of thread, if one does
static const Actor* g_web_balls[8];
static int g_web_ball_n;
static const Actor* web_ball_on(v3 a, v3 b){
    for(int k = 0; k < g_web_ball_n; k++){
        v3 at = v3_sub(g_web_balls[k]->home, g_tomb.at), d = tomb_flat(v3_sub(b, a)), to = tomb_flat(v3_sub(at, a));
        int64_t whole = (int64_t)v3_length_squared64(d), part = (int64_t)d.x * to.x + (int64_t)d.z * to.z;
        if(part <= 0 || part >= whole) continue;
        int f = (int)(part * 1024 / whole);
        v3 off = V3(to.x - (fx)((int64_t)d.x * f >> 10), 0, to.z - (fx)((int64_t)d.z * f >> 10));
        if(v3_length_squared64(off) < (uint64_t)FX(120) * FX(120)) return g_web_balls[k];
    }
    return NULL;
}
static void web_strip(const v3* points, const v3* wide, int count){
    int16_t at[2 * 18][3];
    uint8_t light[2 * 18];
    for(int k = 0; k < count; k++) for(int side = 0; side < 2; side++){
        v3 p = side ? v3_add(points[k], wide[k]) : v3_sub(points[k], wide[k]);
        at[side * count + k][0] = (int16_t)p.x; at[side * count + k][1] = (int16_t)p.y; at[side * count + k][2] = (int16_t)p.z;
        light[side * count + k] = 31;
    }
    gx_cloth(cloth_picture_thread, cloth_colours_thread, &g_tomb.at.x, (const int16_t (*)[3])at, light, count, 2);
}
#define WEB_HALF 11                       // half of a thread's width
static v3 web_cut_end(int line, int point, int to_line, int to_point){          // a cut thread draws back
    v3 a = web_at(line, point), b = web_at(to_line, to_point);
    if(!g_tomb.cut || !web_is_cut(line, point)) return a;
    int part = fx_min(g_tomb.cut * 10, 820);
    return v3_add(a, V3((fx)((int64_t)(b.x - a.x) * part >> 10), (fx)((int64_t)(b.y - a.y) * part >> 10) - FX(fx_min(g_tomb.cut, 150)), (fx)((int64_t)(b.z - a.z) * part >> 10)));
}
static void tomb_web_show(const CameraView* view){
    const Actor* him = tomb_actor();
    if(!him || him->state < TS_GATE || !view_sphere_visible(view, g_tomb.at, FX(1900))) return;
    g_web_ball_n = 0;
    for(int i = 0; i < g_game.actor_count; i++) if(g_game.actors[i].active && g_game.actors[i].type == OBJ_SPIDERBALL && g_web_ball_n < 8) g_web_balls[g_web_ball_n++] = &g_game.actors[i];
    v3 p[18], w[18];
    bool afar = v3_length_squared64(v3_sub(g_game.camera.position, g_tomb.at)) > (uint64_t)FX(2600) * FX(2600);      // then without the sag between two lines
    for(int line = 0; line < WEB_LINES; line++){
        int32_t out[2];
        web_place(line + 2, 0, out);
        v3 wide = V3(-out[0] * WEB_HALF / WEB_EVERY * FX(1), 0, out[1] * WEB_HALF / WEB_EVERY * FX(1));
        for(int k = 0; k < 18; k++) w[k] = wide;
        if(!g_tomb.cut){ for(int k = -1; k <= WEB_POINTS; k++) p[k + 1] = web_at(line, k); web_strip(p, w, WEB_POINTS + 2); }
        else for(int k = -1; k < WEB_POINTS; k++){ p[0] = web_cut_end(line, k, line, k + 1); p[1] = k + 1 < WEB_POINTS ? web_cut_end(line, k + 1, line, k) : web_at(line, k + 1); web_strip(p, w, 2); }
    }
    for(int ring = 0; ring < WEB_POINTS; ring++){
        int n = 0;
        for(int line = 0; line <= WEB_LINES; line++){
            int32_t out[2];
            web_place(line, 0, out);
            v3 wide = V3(-out[0] * WEB_HALF / WEB_EVERY * FX(1), 0, out[1] * WEB_HALF / WEB_EVERY * FX(1)), a = web_at(line, ring), b = web_at(line + 1, ring);
            if(g_tomb.cut){
                if(line == WEB_LINES) break;
                p[0] = web_cut_end(line, ring, line + 1, ring); p[1] = web_cut_end(line + 1, ring, line, ring); w[0] = w[1] = wide;
                web_strip(p, w, 2);
                continue;
            }
            p[n] = a; w[n++] = wide;
            if(line == WEB_LINES) break;
            const Actor* ball = ring > 1 ? web_ball_on(a, b) : NULL;
            if(!ball && afar) continue;
            p[n] = ball ? v3_sub(ball->position, g_tomb.at) : V3((a.x + b.x) / 2, (a.y + b.y) / 2 - FX(6 * ring), (a.z + b.z) / 2 - FX(3 * ring));
            w[n++] = wide;
        }
        if(n) web_strip(p, w, n);
    }
}

// --- what he does ------------------------------------------------------------------------------------------------------------------------
static void tomb_start(Actor* a){
    memset(&g_tomb, 0, sizeof g_tomb);
    g_tomb.actor = (int16_t)(actor_index(a) + 1);
    g_tomb.at = a->position;
    g_tomb.health = 3;
}
static void tarantox_reset(void){ memset(&g_tomb, 0, sizeof g_tomb); }
static void tarantox_init(Actor* a, const StageObject* o){
    (void)o;
    a->up = V3(0, 0, N14_ONE);
    a->front = V3(0, N14_ONE, 0);
    if(!tomb_actor()) tomb_start(a);
    actor_set_state(a, TS_AWAY, ANIM_TARANTOX_WAIT);
}
static bool tarantox_hidden(const Actor* a){ return a->state < TS_BREAKS || a->state == TS_GONE; }
static fx tarantox_extent(const Actor* a){ return FX(1600); }
static void tomb_acid_end(void){ g_tomb.acid = false; g_tomb.acid_ticks = 0; }
static bool tomb_gland_sprays(int k){ return g_tomb.second && !g_tomb.gland[k]; }

static void tomb_scene(bool on){
    Player* p = &g_game.player;
    if(on == g_tomb.scene) return;
    g_tomb.scene = on;
    if(on){
        camera_event_cancel();
        g_tomb.pod = 0;
        g_pod.held = -1;
        if(!g_mario_held) mario_hold_begin();
        mario_set_action(MA_TALK);
        g_tomb.mario = p->figure.position;
        return;
    }
    scene_bars_away();
    g_tomb.pod_wait = 30;
    mario_hold_release(V3(0, 0, 0));
    camera_galaxy_snap();
}
// He stands on the ring, as far round as he is
static void tomb_stand(bool here){
    Player* p = &g_game.player;
    v3 out = here ? tomb_flat(v3_sub(p->figure.position, g_tomb.at)) : V3(0, 0, -N14_ONE);
    out = v3_direction14(out, V3(0, 0, -N14_ONE));
    p->up = p->gravity_up = v3_neg(out);
    mario_restart_anim(ANIM_MARIO_WAIT);
    p->anim_speed = FX_ONE;
    v3 at = v3_add(g_tomb.at, v3_scale14(out, TOMB_RING));
    RayHit hit;
    if(collision_ray(v3_add(at, v3_scale14(p->up, FX(300))), v3_sub(at, v3_scale14(p->up, FX(100))), &hit, 0)) at = hit.point;
    g_tomb.mario = at;
    mario_hold_move(at, V3(0, N14_ONE, 0));
}
// A camera that looks at a place from so far away: the angles are the original's, 1/1000 degrees
static void tomb_look(v3 at, int32_t around, int32_t above, int far){
    int32_t level = tomb_sin(above + 90000);
    v3 way = V3(-(fx)((int64_t)tomb_sin(around + 90000) * level >> 14), (fx)((int64_t)tomb_sin(around) * level >> 14), tomb_sin(above));
    g_tomb.watch = at;
    g_tomb.eye = v3_add(at, v3_scale14(way, FX(far)));
    g_tomb.up = V3(0, 0, N14_ONE);
    g_tomb.roll = 0;
    g_tomb.lens = GX_LENS;
}
static void tomb_view(const TombView* views, int ticks, int t){
    t = fx_clamp(t, 0, ticks - 1);
    const TombView *a = &views[t / TOMB_EVERY], *b = a + 1;
    int f = t % TOMB_EVERY;
#define TOMB_MIX(x) (a->x + (b->x - a->x) * f / TOMB_EVERY)
    g_tomb.eye = v3_add(g_tomb.at, V3(FX(TOMB_MIX(eye[0])), FX(TOMB_MIX(eye[1])), FX(TOMB_MIX(eye[2]))));
    g_tomb.watch = v3_add(g_tomb.at, V3(FX(TOMB_MIX(watch[0])), FX(TOMB_MIX(watch[1])), FX(TOMB_MIX(watch[2]))));
    g_tomb.up = V3(0, 0, N14_ONE);
    g_tomb.roll = TOMB_MIX(roll);
    g_tomb.lens = TOMB_MIX(lens);
#undef TOMB_MIX
}
static bool tomb_scene_on(void){ return g_tomb.scene; }
static Actor* tomb_scene_actor(void){ return !g_tomb.scene ? NULL : tomb_actor() ? tomb_actor() : fin_actor(); }
static bool tomb_scene_camera(Camera* cam){
    if(!g_tomb.scene) return false;
    cam->position = g_tomb.eye;
    cam->target = g_tomb.watch;
    cam->front = v3_direction14(v3_sub(g_tomb.watch, g_tomb.eye), cam->front);
    cam->up = v3_tangent14(g_tomb.up, cam->front, cam->up);
    cam->up = v3_direction14(v3_add(cam->up, v3_scale14(v3_cross14(cam->front, cam->up), g_tomb.roll)), cam->up);
    cam->smooth_up = cam->up;
    cam->heading = v3_tangent14(cam->front, cam->smooth_up, cam->heading);
    return true;
}
static const v3* tomb_arena(void){         // the middle of his planet while nothing else of the level can be seen from inside
    const Actor* a = tomb_actor();
    return a && a->state >= TS_COCOON && a->state < TS_DIES && v3_length_exact(v3_sub(g_game.player.figure.position, g_tomb.at)) < FX(2600) ? &g_tomb.at : NULL;
}
static bool pod_held(void){ return g_tomb.pod > 0 || g_pod.held >= 0; }      // Mario hangs on a ball, here or in the web: the stylus is for him
static int tomb_lens(void){ return g_tomb.scene ? g_tomb.lens : 0; }

// How far it is to turn until he faces Mario, the short way
static int32_t tomb_to_mario(void){
    v3 d = tomb_flat(v3_sub(g_game.player.figure.position, g_tomb.at));
    int32_t best = 0, most = -N14_ONE * 2;
    v3 way = v3_direction14(d, V3(0, 0, -N14_ONE));
    int32_t across = -way.x, up = way.z;                      // in the disc's axes; he faces down when his angle is 0
    for(int k = 0; k < 360; k += 2){
        int32_t dot = (int32_t)(((int64_t)across * tomb_sin(k * 1000) - (int64_t)up * tomb_sin(k * 1000 + 90000)) >> 14);
        if(dot > most){ most = dot; best = k * 1000; }
    }
    int32_t turn = (best - g_tomb.angle) % TOMB_TURN;
    return turn > TOMB_TURN / 2 ? turn - TOMB_TURN : turn < -TOMB_TURN / 2 ? turn + TOMB_TURN : turn;
}
static void tomb_choose(Actor* a){
    tomb_play(a, TS_WAITS, ANIM_TARANTOX_WAIT);
    g_tomb.lasts = (int16_t)(g_tomb.second ? 30 + fire_chance(g_game.tick) % 31 : 60 + fire_chance(g_game.tick) % 31);
}
static void tomb_hurt(Actor* a, TombState state, int anim, int sound){
    tomb_acid_end();
    camera_shake(1);
    sound_play(sound, a->position);
    tomb_play(a, state, anim);
}
static void tomb_burst(int kind, v3 at){ puff_at(kind, at, V3(0, 0, N14_ONE), V3(0, N14_ONE, 0), 64); }

// Mario flies into him. What comes of it: nothing, he goes on through him, he hits something, or only bounces off
enum { TOMB_MISSED, TOMB_THROUGH, TOMB_STRUCK, TOMB_BOUNCED };
static int tomb_struck(v3 mario, v3 way){
    Actor* a = tomb_actor();
    if(!a || a->state < TS_COCOON || a->state >= TS_FIRST_END) return TOMB_MISSED;
    v3 at;
    if(a->state == TS_COCOON){
        if(!tomb_close(mario, v3_add(a->position, V3(0, 0, -FX(50))), 750 + 60)) return TOMB_MISSED;
        g_tomb.hit = 1;
        sound_play(SE_OJ_TSPIDER_COCOON_BREAK, a->position);
        tomb_burst(FIRE_COCOON, mario);
        return TOMB_STRUCK;
    }
    if(a->state < TS_WAITS) return TOMB_MISSED;
    if(a->state == TS_HIT) return TOMB_THROUGH;
#define TOMB_MEETS(part, reach) (tomb_part(a, part, &at, NULL, NULL), tomb_close(mario, at, (reach) + 60) && v3_dot14(tomb_flat(v3_sub(at, mario)), way) > 0)
    if(a->state == TS_OPEN){
        for(int k = 0; k < 3; k++){
            if(g_tomb.spot[k] || !TOMB_MEETS(TOMB_SPOT + k, 200)) continue;
            g_tomb.spot[k] = 1;
            g_tomb.spot_ticks[k] = 0;
            camera_shake(1);
            sound_play(SE_BM_TSPIDER_DAMAGE_VITAL, at);
            tomb_burst(FIRE_SPOT, at);
            bool last = --g_tomb.health <= 0;
            tomb_play(a, last ? TS_LAST : TS_HIT, last ? ANIM_TARANTOX_CHANCELAST : ANIM_TARANTOX_CHANCEDAMAGE);
            if(last) switch_set(actor_switch_key(a, SWITCH_A), false);
            return last ? TOMB_STRUCK : TOMB_THROUGH;
        }
        return TOMB_MISSED;
    }
    if(a->state == TS_LAST) return TOMB_MISSED;
    if(a->state != TS_HIP && a->state != TS_TURNS && a->state != TS_TURNS_BACK){
        bool dizzy = a->state >= TS_DIZZY && a->state <= TS_RECOVERS;
        if(!dizzy && a->state != TS_HURT && TOMB_MEETS(TOMB_EYE, 280)){ tomb_hurt(a, TS_HURT, ANIM_TARANTOX_EYEDAMAGE, SE_BM_TSPIDER_DAMAGE_EYE); return TOMB_STRUCK; }
        for(int k = 0; k < 4; k++){
            if(g_tomb.gland[k] || !TOMB_MEETS(TOMB_GLAND + k, 200)) continue;
            g_tomb.gland[k] = 1;
            g_tomb.gland_ticks[k] = 0;
            tomb_burst(FIRE_GLAND, at);
            tomb_hurt(a, TS_HURT, ANIM_TARANTOX_GLANDDAMAGE, SE_BM_TSPIDER_DAMAGE_GLAND);
            return TOMB_STRUCK;
        }
        if(TOMB_MEETS(TOMB_HIP, 600)){ tomb_hurt(a, TS_HIP, ANIM_TARANTOX_HIPDAMAGE, SE_BM_TSPIDER_DAMAGE_HIP); return TOMB_STRUCK; }
    }
#undef TOMB_MEETS
    at = v3_add(a->position, tomb_turned(V3(0, 0, -FX(100))));
    if(!tomb_close(mario, at, 600 + 60) || v3_dot14(tomb_flat(v3_sub(at, mario)), way) <= 0) return TOMB_MISSED;
    sound_play(SE_BM_TSPIDER_BOUND, mario);
    return TOMB_BOUNCED;
}

// The ball lets go of him
static void spider_ball_drop(v3 velocity){
    if(!g_tomb.pod) return;
    Actor* ball = &g_game.actors[g_tomb.pod - 1];
    audio_stop_level_effect(SFX_CAPTURE_PULL);
    g_tomb.pod = 0;
    g_tomb.pod_wait = 30;
    if(ball->type == OBJ_SPIDERBALL) actor_set_state(ball, POD_FREE, -1);
    mario_hold_release(velocity);
}
// What his acid gets hold of, as far out as Mario is: straight ahead of his mouth and, in the second half, of every gland that is left
static void tomb_spray_hits(Actor* a, int step){
    const Player* p = &g_game.player;
    if(step < 20 || p->action == MA_DEATH) return;
    v3 mario = p->figure.position, ahead = tomb_turned(V3(0, 0, -N14_ONE));
    for(int k = -1; k < 4; k++){
        if(k >= 0 && !tomb_gland_sprays(k)) continue;
        v3 from = a->position, way = ahead;
        if(k >= 0){ tomb_part(a, TOMB_GLAND + k, &from, NULL, &way); way = v3_direction14(tomb_flat(way), ahead); }
        fx far = v3_length_exact(tomb_flat(v3_sub(mario, from))) - FX(100);
        if(!tomb_close(mario, v3_add(from, v3_scale14(way, far)), 100 + 70)) continue;
        if(g_tomb.pod) spider_ball_drop(v3_scale14(p->up, V16(4)));
        if(g_mario_held || p->invincible_timer > 0) return;
        mario_damage(from, 1);
        if(g_tomb.hit < 0) g_tomb.hit = (int16_t)step;
        return;
    }
}
static void tomb_spray(Actor* a, int step){
    if(step == 1){
        g_tomb.speed = 0;
        g_tomb.acid = true;
        g_tomb.acid_ticks = 0;
        g_tomb.hit = -1;
        g_tomb.lasts = (int16_t)(g_tomb.second ? 240 + fire_chance(g_game.tick) % 121 : 180 + fire_chance(g_game.tick) % 121);
    }
    int32_t push = g_tomb.second ? 5 : 10, most = g_tomb.second ? 400 : 350;
    g_tomb.speed = fx_clamp(g_tomb.speed + (a->anim == ANIM_TARANTOX_ATTACKL ? push : -push), -most, most);
    g_tomb.angle = (g_tomb.angle + g_tomb.speed + TOMB_TURN) % TOMB_TURN;
    sound_hold(SE_BM_LV_TSPIDER_ACID, a->position, 256, 128);
    tomb_spray_hits(a, step);
    if(step <= g_tomb.lasts && !(g_tomb.hit >= 0 && step >= g_tomb.hit + 30)) return;
    tomb_acid_end();
    sound_play(SE_BM_TSPIDER_ACID_END, a->position);
    tomb_play(a, TS_STOPS, ANIM_TARANTOX_ATTACKEND);
}
static void tomb_heals(void){
    for(int k = 0; k < 3; k++) g_tomb.spot[k] = 0;
    g_tomb.spot_heals = 120;
}

// One tick of the scene in which Mario breaks into the planet
static bool tomb_gate(Actor* a, int t){
    Player* p = &g_game.player;
    enum { BREAKS = 75, CAMERA = 120, ENDS = 180 };
    if(t == 1){ p->up = p->gravity_up = V3(0, 0, N14_ONE); mario_restart_anim(ANIM_MARIO_SPACEFLY); }
    v3 at;
    if(t <= BREAKS) at = v3_add(a->position, V3(0, FX(7000 - 60 * t), 0));
    else {
        int k = fx_max(t - BREAKS - 3, 0) * 1024 / (ENDS - BREAKS - 3);
        at = v3_add(a->position, V3(0, FX(2500 * (1024 - k) / 1024), -FX(1800 * (k * k / 1024) / 1024)));
    }
    if(t == BREAKS - 1) camera_shake(1);
    if(t == BREAKS){
        mario_restart_anim(ANIM_MARIO_FALL);
        g_tomb.lid = g_tomb.cocoon = 1;
        sound_play(SE_OJ_TSPIDER_PLANET_BREAK1, a->position);
        puff_at(FIRE_PLANET, v3_add(a->position, V3(0, FX(2000), 0)), V3(0, 0, N14_ONE), V3(0, N14_ONE, 0), 64);
    }
    g_tomb.mario = at;
    mario_hold_move(at, t <= BREAKS ? V3(0, -N14_ONE, 0) : V3(0, N14_ONE, 0));
    p->anim_speed = FX_ONE;
    if(t < CAMERA) tomb_look(v3_add(a->position, V3(FX(2051), 0, FX(391))), 118652, -5823, 6899);
    else tomb_look(v3_add(a->position, V3(FX(44), 0, -FX(479))), 117158, -23728, 3931);
    if(t < ENDS) return false;
    tomb_stand(false);
    audio_play_effect(SFX_LAND, 3);
    return true;
}

// The zone of the start place beside his planet, from which the original lets Mario try again
static int tomb_zone(void){
    for(uint32_t i = 0; i < g_game.stage.header->start_count; i++){
        const StageStart* s = &g_game.stage.starts[i];
        if(s->id == TOMB_START && v3_length_exact(v3_sub(V3(s->position[0], s->position[1], s->position[2]), g_tomb.at)) < FX(12000)) return s->zone;
    }
    return 0;
}

static void tarantox_think(Actor* a){
    Player* p = &g_game.player;
    int step = a->timer;
    if(!tomb_actor()) tomb_start(a);
    if(a->state == TS_AWAY){
        bool again = g_game.restart_id == TOMB_START && g_game.restart_zone == tomb_zone();                 // he starts over here: straight on his way in
        if(p->action == MA_DEATH || p->action == MA_STAR_GET || (!again && v3_length_exact(v3_sub(p->figure.position, a->position)) >= FX(6000))) return;
        boss_restart_here(TOMB_START, tomb_zone());
        tomb_scene(true);
        tomb_play(a, TS_GATE, ANIM_TARANTOX_WAIT);
        tomb_gate(a, 0);
        return;
    }
    if(a->state == TS_GONE) return;
    web_tick(a);
    if(g_tomb.lid && g_tomb.lid < 1000) g_tomb.lid++;
    if(g_tomb.back && g_tomb.back < 1000) g_tomb.back++;
    if(g_tomb.cocoon && a->state == TS_COCOON) g_tomb.cocoon = 1;
    else if(g_tomb.cocoon && a->state > TS_COCOON && g_tomb.cocoon < 1000) g_tomb.cocoon++;
    if(g_tomb.cut && g_tomb.cut < 1000) g_tomb.cut++;
    if(g_tomb.spot_heals) g_tomb.spot_heals--;
    for(int k = 0; k < 4; k++) if(g_tomb.gland[k] && g_tomb.gland_ticks[k] < 1000) g_tomb.gland_ticks[k]++;
    for(int k = 0; k < 3; k++) if(g_tomb.spot[k] && g_tomb.spot_ticks[k] < 1000) g_tomb.spot_ticks[k]++;
    if(g_tomb.acid) g_tomb.acid_ticks++;
    if(g_tomb.scene) g_scene.bars = (int16_t)fx_min(g_scene.bars + 1, SCENE_BARS * 2);
    if(p->action == MA_DEATH) return;
    if(g_tomb.scene && a->state != TS_GATE){ if(p->action != MA_TALK) mario_set_action(MA_TALK); mario_hold_move(g_tomb.mario, p->front); }

    // he plays his animations himself: one that ends stands still, one that goes round does
    int ticks = a->anim >= 0 ? tomb_clip_ticks(a->anim) : 1, at = g_tomb.still++;
    bool round = a->anim == ANIM_TARANTOX_WAIT || a->anim == ANIM_TARANTOX_SWOON || a->anim == ANIM_TARANTOX_CHANCEWAIT || a->anim == ANIM_TARANTOX_ATTACKL || a->anim == ANIM_TARANTOX_ATTACKR;
    bool over = !round && at >= ticks - 1;
    int now = round ? at % ticks : fx_min(at, ticks - 1);
    if(a->state >= TS_APPEARS && a->anim >= 0 && at < ticks) sound_cues(tarantox_cues, a->anim, at - 1, at, a->position);
    a->anim_frame = now << 8;

    switch((TombState)a->state){
    case TS_GATE:
        if(!tomb_gate(a, step)) break;
        tomb_scene(false);
        g_tomb.hit = 0;
        tomb_play(a, TS_COCOON, ANIM_TARANTOX_WAIT);
        break;
    case TS_COCOON:
        if(!g_tomb.hit || ++g_tomb.hit < 4) break;
        tomb_scene(true);
        tomb_stand(true);
        tomb_play(a, TS_BREAKS, ANIM_TARANTOX_APPEAR);
        g_tomb.cocoon = 2;
        a->anim_frame = 0;
        tomb_view(tomb_appear, TOMB_APPEAR_TICKS, 0);
        break;
    case TS_BREAKS:
        a->anim_frame = 0;
        tomb_view(tomb_appear, TOMB_APPEAR_TICKS, step);
        if(step < 60) break;
        audio_play_music(MUSIC_BOSS_03_A);
        sound_play(SE_BV_TSPIDER_APPEAR, a->position);
        tomb_play(a, TS_APPEARS, ANIM_TARANTOX_APPEAR);
        break;
    case TS_APPEARS:
        tomb_view(tomb_appear, TOMB_APPEAR_TICKS, 60 + step);
        if(!over) break;
        sound_play(SE_BM_TSPIDER_JUMP, a->position);
        g_tomb.speed = tomb_to_mario() / 50;
        tomb_play(a, TS_JUMPS, ANIM_TARANTOX_JUMP);
        break;
    case TS_JUMPS:
        tomb_view(tomb_appear, TOMB_APPEAR_TICKS, 60 + tomb_clip_ticks(ANIM_TARANTOX_APPEAR) + step);
        if(step >= 20 && step < 70) g_tomb.angle = (g_tomb.angle + g_tomb.speed + TOMB_TURN) % TOMB_TURN;
        if(!over) break;
        tomb_scene(false);
        tomb_choose(a);
        break;
    case TS_WAITS:
        if(step < g_tomb.lasts) break;
        sound_play(SE_BM_TSPIDER_PRE_ACID, a->position);
        tomb_play(a, TS_SPITS, ANIM_TARANTOX_ATTACKSTART);
        break;
    case TS_SPITS:
        sound_hold(SE_BM_LV_TSPIDER_PRE_ACID, a->position, 256, 128);
        if(over) tomb_play(a, TS_SPRAYS, tomb_to_mario() > 0 ? ANIM_TARANTOX_ATTACKL : ANIM_TARANTOX_ATTACKR);
        break;
    case TS_SPRAYS: tomb_spray(a, step); break;
    case TS_STOPS: if(over) tomb_choose(a); break;
    case TS_HURT: if(over) tomb_play(a, TS_DIZZY, ANIM_TARANTOX_SWOONSTART); break;
    case TS_DIZZY: if(over) tomb_play(a, TS_DIZZIER, ANIM_TARANTOX_SWOON); break;
    case TS_DIZZIER: if(step >= 180) tomb_play(a, TS_RECOVERS, ANIM_TARANTOX_SWOONEND); break;
    case TS_RECOVERS: if(over) tomb_choose(a); break;
    case TS_HIP:
        if(!over) break;
        if(!g_tomb.seen_chance){ tomb_scene(true); tomb_stand(true); tomb_look(a->position, 91933, -25248, 3274); }
        tomb_play(a, TS_TURNS, ANIM_TARANTOX_CHANCESTART);
        break;
    case TS_TURNS:                                             // on his back: the first time it is shown
        if(!over) break;
        if(g_tomb.scene) tomb_scene(false);
        switch_set(actor_switch_key(a, SWITCH_A), true);
        g_tomb.lasts = g_tomb.second ? 600 : 900;
        tomb_play(a, TS_OPEN, ANIM_TARANTOX_CHANCEWAIT);
        break;
    case TS_OPEN: {
        int left = g_tomb.lasts - step;
        if(left <= 480){                                      // he struggles before he gets up, later twice as fast
            if(a->anim != ANIM_TARANTOX_ENDSIGN){ a->anim = ANIM_TARANTOX_ENDSIGN; g_tomb.still = 0; }
            else a->anim_frame = (left > 240 ? at % tomb_clip_ticks(ANIM_TARANTOX_ENDSIGN) : at * 2 % tomb_clip_ticks(ANIM_TARANTOX_ENDSIGN)) << 8;
        }
        if(left > 0) break;
        switch_set(actor_switch_key(a, SWITCH_A), false);
        if(!g_tomb.seen_chance){ tomb_scene(true); tomb_stand(true); tomb_look(a->position, 91933, -25248, 3274); }
        tomb_play(a, TS_TURNS_BACK, g_tomb.scene ? ANIM_TARANTOX_CHANCEWAIT : ANIM_TARANTOX_CHANCEEND);
        break; }
    case TS_TURNS_BACK:
        if(a->anim == ANIM_TARANTOX_CHANCEWAIT){ if(step >= 30){ a->anim = ANIM_TARANTOX_CHANCEEND; g_tomb.still = 0; } break; }
        if(!over) break;
        g_tomb.seen_chance = true;
        if(g_tomb.scene) tomb_scene(false);
        tomb_choose(a);
        break;
    case TS_HIT:
        if(!over) break;
        g_tomb.lasts = g_tomb.second ? 600 : 900;
        tomb_play(a, TS_OPEN, ANIM_TARANTOX_CHANCEWAIT);
        break;
    case TS_LAST:
        if(step < 5) break;
        g_tomb.seen_chance = true;
        tomb_scene(true);
        tomb_stand(true);
        if(!g_tomb.second){ tomb_play(a, TS_FIRST_END, ANIM_TARANTOX_CHANCELAST); tomb_view(tomb_second, TOMB_SECOND_TICKS, 0); break; }
        audio_music_fade(0, 60);
        sound_play(SE_BV_TSPIDER_DEATH, a->position);
        g_tomb.cut = 1;
        tomb_play(a, TS_DIES, ANIM_TARANTOX_DEATH);
        tomb_view(tomb_death, TOMB_DEATH_TICKS, 0);
        break;
    case TS_FIRST_END:
        tomb_view(tomb_second, TOMB_SECOND_TICKS, step);
        if(step == 30){ sound_play(SE_OJ_TSPI_PLANET_BREAK_M, a->position); camera_shake(1); }
        if(!over) break;
        audio_music_fade(0, 30);
        g_tomb.second = true;
        g_tomb.health = 3;
        tomb_heals();
        memset(g_tomb.gland, 0, sizeof g_tomb.gland);
        g_tomb.speed = tomb_to_mario() / 40;
        tomb_play(a, TS_SECOND, ANIM_TARANTOX_SECOND);
        break;
    case TS_SECOND:
        tomb_view(tomb_second, TOMB_SECOND_TICKS, tomb_clip_ticks(ANIM_TARANTOX_CHANCELAST) + step);
        if(step == 180) audio_play_music(MUSIC_BOSS_03_B);
        if(step >= 150 && step < 190) g_tomb.angle = (g_tomb.angle + g_tomb.speed + TOMB_TURN) % TOMB_TURN;
        if(!over) break;
        collectibles_pop_spread(OBJ_STARBIT, a->position, V3(0, N14_ONE, 0), 25, 90, 0);
        audio_play_effect(SFX_KAMELLA_STAR_PIECE_BURST, 3);
        tomb_scene(false);
        tomb_choose(a);
        break;
    case TS_DIES:
        tomb_view(tomb_death, TOMB_DEATH_TICKS, step);
        if(step == 15){
            g_tomb.back = 1;
            sound_play(SE_OJ_TSPIDER_PLANET_BREAK2, a->position);
            puff_at(FIRE_PLANET, v3_add(a->position, V3(0, -FX(1500), 0)), V3(0, 0, N14_ONE), V3(0, N14_ONE, 0), 64);
            switch_set(actor_switch_key(a, SWITCH_B), true);
        }
        if(!over) break;
        {
            v3 body;
            tomb_part(a, TOMB_SPOT, &body, NULL, NULL);
            tomb_burst(FIRE_SPIDER, body);
            sound_play(SE_BM_TSPIDER_EXPLOSION, body);
            camera_shake(2);
            tomb_scene(false);
            switch_set(actor_switch_key(a, SWITCH_A), true);
            if(!boss_power_star_appear(a, a->position, FX(9000), true, BOSS_AFTER_BGM)) power_stars_reveal_near(a, FX(9000));
            actor_set_switch_dead(a, FX(9000));
            a->state = TS_GONE;
        }
        break;
    default: break;
    }
}

// Mario stays in the plane of the web: the original only lets him go around in it
static void tomb_keep_mario(void){
    Player* p = &g_game.player;
    const Actor* a = tomb_actor();
    if(g_tomb.pod_wait > 0) g_tomb.pod_wait--;
    if(!a || a->state < TS_COCOON || g_mario_held || p->action == MA_DEATH || p->action == MA_STAR_LAUNCH || v3_length_exact(v3_sub(p->figure.position, g_tomb.at)) > FX(2300)) return;
    fx off = g_tomb.at.y - p->figure.position.y;
    if(off) mario_nudge(V3(0, fx_clamp(off, -FX(20), FX(20)), 0));
}

// The cameras of the fight: on the ring it turns with Mario, on a ball it stands upright
static bool tomb_camera_on(void){
    const Actor* a = tomb_actor();
    return a && a->state >= TS_COCOON && !g_tomb.scene && v3_length_exact(v3_sub(g_game.player.figure.position, g_tomb.at)) < FX(2600);
}
static bool tomb_camera(void){
    if(!tomb_camera_on()) return false;
    GalaxyCamera* c = &g_gcam;
    const Player* p = &g_game.player;
    const Actor* a = tomb_actor();
    v3 at = p->figure.position, watch, eye, up = V3(0, 0, N14_ONE);
    int state = g_tomb.pod ? g_game.actors[g_tomb.pod - 1].state : 0;
    if(state == POD_SHOOTS){ watch = v3_add(at, V3(0, 0, FX(100))); eye = g_tomb.pod_eye; }
    else if(state){
        bool aims = state == POD_DRAGGED;
        watch = v3_add(at, V3(0, 0, aims ? 0 : FX(500)));
        eye = v3_add(watch, V3(-FX(200), FX(aims ? 3000 : 2800), 0));
        g_tomb.pod_eye = c->eye;
    } else {
        bool open = a->state >= TS_TURNS && a->state <= TS_LAST;
        up = p->up;
        watch = v3_add(at, v3_scale14(up, FX(open ? 800 : 600)));
        eye = v3_add(watch, V3(0, FX(open ? 2500 : 1700), 0));
    }
    int32_t ease = cam_ease(R14(0.06f), g_cam_ticks);
    c->watch = v3_add(c->watch, v3_scale14(v3_sub(watch, c->watch), ease));
    c->eye = v3_add(c->eye, v3_scale14(v3_sub(eye, c->eye), ease));
    c->up = v3_direction14(v3_blend14(c->up, up, ease), up);
    return true;
}

// --- what hangs in the web -----------------------------------------------------------------------------------------------------------------
// A ball: Mario sticks to it, the stylus drags it back, and it shoots him the other way, in the plane of the web. args 3: 1 = the one under which a Toad stands
static void spider_ball_init(Actor* a, const StageObject* o){
    (void)o;
    a->home = a->position;
    a->velocity = V3(0, 0, 0);
    a->up = V3(0, 0, N14_ONE);
    a->front = V3(0, N14_ONE, 0);
    actor_set_state(a, POD_FREE, -1);
}
static bool spider_ball_hidden(const Actor* a){ (void)a; const Actor* him = tomb_actor(); return !him || him->state < TS_GATE || (him->state == TS_GATE && !g_tomb.lid) || g_tomb.cut > 40; }
static bool spider_ball_stylus(const Actor* a, v3* at){       // where the stylus points, in the plane of the web
    v3 eye, way;
    pointer_world_ray(&eye, &way);
    if(fx_abs(way.y) < R14(0.05f)) return false;
    int64_t far = (int64_t)(a->home.y - eye.y) * N14_ONE / way.y;
    if(far <= 0 || far > FX(12000)) return false;
    *at = v3_add(eye, v3_scale14(way, (fx)far));
    return true;
}
static void spider_ball_swing(Actor* a){
    v3 off = v3_sub(a->home, a->position);
    a->velocity = V3(a->velocity.x * 15 / 16 + off.x * 6, 0, a->velocity.z * 15 / 16 + off.z * 6);
    a->position = v3_add(a->position, V3(a->velocity.x >> 8, 0, a->velocity.z >> 8));
}
static void spider_ball_mario(const Actor* a, v3 front){ mario_hold_move(v3_sub(a->position, v3_scale14(g_game.player.up, C_BODY_HEIGHT)), front); }
static void spider_ball_think(Actor* a){
    Player* p = &g_game.player;
    Actor* him = tomb_actor();
    bool mine = g_tomb.pod == actor_index(a) + 1;
    if(!him || him->state < TS_COCOON || g_tomb.scene){ if(a->state != POD_FREE) actor_set_state(a, POD_FREE, -1); spider_ball_swing(a); return; }
    if(mine && (p->action == MA_DEATH || !g_mario_held)){ g_tomb.pod = 0; mine = false; actor_set_state(a, POD_FREE, -1); }
    if(!mine){
        spider_ball_swing(a);
        v3 middle = v3_add(p->figure.position, v3_scale14(p->up, C_BODY_HEIGHT));
        if(g_tomb.cut || p->action == MA_DEATH || p->action == MA_STAR_GET || g_tomb.pod_wait > 0 || a->timer < 20 || !tomb_close(a->position, middle, 80 + 60)) return;
        if(g_tomb.pod){                                        // he flies in from another one
            Actor* from = &g_game.actors[g_tomb.pod - 1];
            if(from->state != POD_SHOOTS || from->timer < 10) return;
            actor_set_state(from, POD_FREE, -1);
        } else if(g_mario_held) return;
        else mario_hold_begin();
        g_tomb.pod = (int16_t)(actor_index(a) + 1);
        p->on_ground = false;
        p->up = p->gravity_up = V3(0, 0, N14_ONE);
        mario_set_action(MA_TALK);
        mario_restart_anim(ANIM_MARIO_SPACEWAIT);
        sound_play(SE_OJ_SPACE_COCOON_ATTACH, a->position);
        a->velocity = V3(0, 0, 0);
        a->health = 0;
        actor_set_state(a, POD_HOLDS, -1);
        spider_ball_mario(a, p->front);
        return;
    }
    v3 back = v3_sub(a->position, a->home), at;
    switch(a->state){
    case POD_HOLDS:
        spider_ball_swing(a);
        spider_ball_mario(a, V3(0, N14_ONE, 0));
        if(a->timer > 10 && (g_game.keys.pressed & KEY_A) && !pointer_by_stylus()){ spider_ball_drop(V3(0, 0, 0)); break; }       // he jumps off
        if(pointer_is_pointing(a, FX(200))){
            pointer_set_hand(pointer_held() ? 1 : 0);
            if(a->timer > 10 && pointer_grabs()){ actor_set_state(a, POD_DRAGGED, -1); sound_play(SE_OJ_SPIDER_THREAD_TOUCH, a->position); }
        }
        break;
    case POD_DRAGGED:
        pointer_set_hand(1);
        if(pointer_held()){
            if(spider_ball_stylus(a, &at)){
                v3 to = tomb_flat(v3_sub(at, a->home));
                if(v3_length_exact(to) > FX(300)) to = v3_scale14(v3_direction14(to, a->up), FX(300));
                v3 more = v3_sub(v3_add(a->home, to), a->position);
                a->position = v3_add(a->position, V3(more.x / 10, 0, more.z / 10));
            }
            sound_hold(SE_OJ_LV_SPACE_COCOON_DRAG, a->position, 256, 128);
            spider_ball_mario(a, v3_direction14(v3_add(v3_neg(v3_direction14(back, a->up)), V3(0, N14_ONE / 2, 0)), a->front));
            break;
        }
        pointer_let_go();
        if(v3_length_exact(back) < FX(100)){ actor_set_state(a, POD_HOLDS, -1); break; }
        g_tomb.pod_way = v3_neg(v3_direction14(tomb_flat(back), a->up));
        if(actor_stage_arg(a, 3) > 0) switch_set(actor_switch_key(a, SWITCH_A), true);
        mario_restart_anim(ANIM_MARIO_SPACEFLY);
        sound_play(SE_OJ_SPACE_COCOON_LAUNCH, a->position);
        actor_set_state(a, POD_SHOOTS, -1);
        break;
    case POD_SHOOTS: {
        spider_ball_swing(a);
        v3 from = v3_add(p->figure.position, v3_scale14(p->up, C_BODY_HEIGHT));
        if(a->health > 0){                                    // the blow: everything stands still for a moment
            if(--a->health == 0) spider_ball_drop(v3_scale14(g_tomb.pod_way, -V16(6.0f)));
            break;
        }
        int struck = tomb_struck(from, g_tomb.pod_way);
        if(struck == TOMB_STRUCK){ a->health = him->state == TS_LAST ? 1 : 15; break; }
        if(struck == TOMB_BOUNCED){ spider_ball_drop(v3_scale14(g_tomb.pod_way, -V16(10.0f))); break; }
        RayHit hit;
        if(a->timer >= 10 && collision_ray(from, v3_add(from, v3_scale14(g_tomb.pod_way, FX(95))), &hit, 0)){ spider_ball_drop(v3_scale14(hit.normal, V16(8.0f))); break; }
        mario_hold_move(v3_add(p->figure.position, v3_scale14(g_tomb.pod_way, FX(45))), g_tomb.pod_way);
        if(a->timer >= 120) spider_ball_drop(v3_scale14(g_tomb.pod_way, V16(6.0f)));
        break; }
    }
}

// A coin in a small cocoon: the stylus rubs it open
static void spider_coin_init(Actor* a, const StageObject* o){ (void)o; a->up = V3(0, 0, N14_ONE); a->front = V3(0, N14_ONE, 0); actor_set_state(a, 64, -1); }
static void spider_coin_think(Actor* a){
    if(spider_ball_hidden(a) || g_tomb.scene) return;
    if(!pointer_is_pointing(a, FX(150)) || !pointer_held() || g_tomb.pod){ a->health = 0; return; }
    if(++a->health < 6) return;
    sound_play(SE_OJ_SPIDER_THREAD_TOUCH, a->position);
    collectibles_pop(OBJ_COIN, a->position, v3_direction14(tomb_flat(v3_sub(g_tomb.at, a->position)), V3(0, 0, N14_ONE)), 1);
    a->active = 0;
}

// A lump of rock on the ring: the ground pound breaks it, and so do his acid and Mario in flight
static void spider_block_init(Actor* a, const StageObject* o){ (void)o; a->value = -1; actor_set_state(a, 64, -1); }
static void spider_block_think(Actor* a){
    Player* p = &g_game.player;
    const Actor* him = tomb_actor();
    bool by = tomb_close(a->position, p->figure.position, 1500);                    // solid while Mario is about
    if(by) mappart_place_kcl(a, spider_block_solid, sizeof spider_block_solid / sizeof *spider_block_solid);
    if(a->value >= 0) movers_enable(a->value, by);
    if(!him || him->state < TS_COCOON || g_tomb.scene) return;
    v3 inward = v3_direction14(tomb_flat(v3_sub(g_tomb.at, a->position)), V3(0, 0, N14_ONE));
    bool breaks = by && p->action == MA_HIPDROP_LAND && a->value >= 0 && mover_carries_mario(a->value);       // as in the original: a ground pound on it, or his acid
    if(g_tomb.acid && g_tomb.acid_ticks > 30){
        v3 from, way;
        tomb_part(him, TOMB_MOUTH, &from, NULL, &way);
        v3 to = tomb_flat(v3_sub(a->position, from));
        breaks |= v3_dot14(to, way) > 0 && v3_length_exact(v3_reject14(to, v3_direction14(tomb_flat(way), way))) < FX(150);
    }
    if(!breaks) return;
    audio_play_effect(SFX_ROCK_BREAK, 3);
    tomb_burst(FIRE_COCOON, a->position);
    collectibles_pop(OBJ_COIN, v3_add(a->position, v3_scale14(inward, FX(100))), inward, 1);
    if(a->value >= 0) movers_enable(a->value, false);
    a->active = 0;
}

// --- what belongs to no object of its own ---------------------------------------------------------------------------------------------------
static void tomb_extra(const uint8_t* model, v3 at, v3 up, v3 front, int scale, int anim, int frame){
    Figure* f = extra_figure(model, at, up, front);
    if(!f) return;
    f->scale = V3(scale, scale, scale);
    if(anim >= 0) figure_play(f, (const FigureHeader*)model, anim, frame << 8);
    if(scale > 64 || v3_length_squared64(v3_sub(at, g_game.camera.position)) < (uint64_t)FX(1500) * FX(1500)) scene_keep(f);      // the small ones from afar would cost him his own polygons
    extra_figure_show(f);
}
static void tomb_figures(const CameraView* view){
    const Actor* a = NULL;
    for(int i = 0; !a && i < g_game.actor_count; i++) if(g_game.actors[i].active && g_game.actors[i].type == OBJ_TARANTOX) a = &g_game.actors[i];
    if(!a) return;
    v3 up = V3(0, 0, N14_ONE), front = V3(0, N14_ONE, 0);
    if(view_sphere_visible(view, a->position, FX(3400))){
        if(g_tomb.lid < TOMB_LID_TICKS) tomb_extra(figure_spiderlid, a->position, up, front, 256, ANIM_SPIDERLID_OPEN, g_tomb.lid);
        if(g_tomb.back < TOMB_BACK_TICKS) tomb_extra(figure_spiderback, a->position, up, front, 256, g_tomb.back ? ANIM_SPIDERBACK_END : ANIM_SPIDERBACK_REST, g_tomb.back);
    }
    if(a->state < TS_GATE || a->state == TS_GONE || !view_sphere_visible(view, a->position, FX(1500))) return;
    scene_keep(&a->figure);                                     // however far away the camera is
    if(g_tomb.cocoon && g_tomb.cocoon < 119) tomb_extra(figure_spidercocoon, a->position, up, front, 128, ANIM_SPIDERCOCOON_OPEN, g_tomb.cocoon - 1);
    if(a->state < TS_BREAKS) return;
    for(int k = 0; k < 4; k++){
        v3 at, u, f;
        tomb_part(a, TOMB_GLAND + k, &at, &u, &f);
        int t = g_tomb.gland_ticks[k];
        if(g_tomb.gland[k]) tomb_extra(figure_spidergland, at, u, f, 64, t < 40 ? ANIM_SPIDERGLAND_DAMAGE : ANIM_SPIDERGLAND_FLAT, t < 40 ? t : (t - 40) % 61);
        else if(tomb_gland_sprays(k) && (a->state == TS_SPITS || a->state == TS_SPRAYS)) tomb_extra(figure_spidergland, at, u, f, 64, ANIM_SPIDERGLAND_ATTACK, a->timer % 9);
        else tomb_extra(figure_spidergland, at, u, f, 64, ANIM_SPIDERGLAND_WAIT, (g_game.tick + k * 15) % 59);
    }
    for(int k = 0; k < 3; k++){
        v3 at, u, f;
        tomb_part(a, TOMB_SPOT + k, &at, &u, &f);
        if(v3_dot14(f, v3_sub(g_game.camera.position, at)) < 0 && a->state < TS_TURNS) continue;       // under him, out of sight
        int t = g_tomb.spot_ticks[k];
        if(g_tomb.spot[k]) tomb_extra(figure_spiderspot, at, u, f, 64, t < 40 ? ANIM_SPIDERSPOT_DAMAGE : ANIM_SPIDERSPOT_FLAT, t < 40 ? t : (t - 40) % 61);
        else if(g_tomb.spot_heals) tomb_extra(figure_spiderspot, at, u, f, 64, ANIM_SPIDERSPOT_RECOVER, 119 - g_tomb.spot_heals);
        else tomb_extra(figure_spiderspot, at, u, f, 64, a->state == TS_OPEN || a->state == TS_HIT ? ANIM_SPIDERSPOT_CHANCE : ANIM_SPIDERSPOT_WAIT, (g_game.tick + k * 20) % 60);
    }
    for(int i = 0; i < g_game.actor_count; i++){
        const Actor* c = &g_game.actors[i];
        if(!c->active || c->type != OBJ_SPIDERCOINBALL || spider_ball_hidden(c) || !view_sphere_visible(view, c->position, FX(100))) continue;
        tomb_extra(figure_coin, v3_add(c->position, V3(0, -FX(10), -FX(50))), up, v3_rotate_axis14(front, up, c->health ? DEG(30) * (c->health % 12) : 0), 64, -1, 0);
    }
}
static void tomb_fires(void){
    const Actor* a = tomb_actor();
    if(!a || !g_tomb.acid) return;
    for(int k = -1; k < 4; k++){
        if(k >= 0 && !tomb_gland_sprays(k)) continue;
        v3 at, up, way;
        tomb_part(a, k < 0 ? TOMB_MOUTH : TOMB_GLAND + k, &at, &up, &way);
        fire_at(FIRE_ACID, at, V3(0, 0, 0), up, way, 64);
        if(g_tomb.acid_ticks < 30) continue;
        v3 flat = v3_direction14(tomb_flat(way), V3(0, 0, -N14_ONE)), from = tomb_flat(v3_sub(at, g_tomb.at));
        fx along = v3_dot14(from, flat), off = v3_length_exact(v3_sub(from, v3_scale14(flat, along)));
        int64_t rest = (int64_t)TOMB_RING * TOMB_RING - (int64_t)off * off;
        if(rest <= 0) continue;
        fx reach = TOMB_RING - (fx)((int64_t)off * off / (2 * TOMB_RING));       // near enough to the root
        fire_at(FIRE_ACIDS, v3_add(g_tomb.at, v3_add(from, v3_scale14(flat, reach - along))), V3(0, 0, 0), v3_neg(flat), V3(0, N14_ONE, 0), 64);
    }
}
