// Platforms of the new levels that move along a path, turn, or appear with a switch. tools/galaxy.py finds them on the disc.
// Their paths are the level's rails; numbers at a path's points: speed, ticks to speed up, turn there (hundredths of a degree
// per tick, degrees, axis), ticks to stay, 1 = turns on the way: from this point to the next, whatever its speed, only the sign counts
#include <stdlib.h>
#define PART_KEY 0x14000
#define PART_OF_BOSS 100
#define PART_SINKS 90                    // goes down while Mario stands on it, until its switch is on
#define PART_DEEPEST FX(260)
#define PART_FALLS 91                    // knocked out by a meteor, so many ticks after its switch went on
#define PART_LAND 92                     // a land of sand that two switches send up and down
#define LAND_SIGN 119                    // ticks that it shakes before
#define METEOR_SPEED(p) ((p)->wait == SHOT_FROM_SHIP ? 30 : 20)
#define METEOR_RADIUS 90
#define METEOR_ARC 1500                  // how high the airship shoots
#define SHOT_FROM_SHIP 3                 // MovingPart.wait of a step: 0 to 2 are Bowser's places above the stairs of his Star Reactor
#define SHOT_NONE 1                      // MovingPart.again of a step: no meteor comes, it only falls; SHOT_FAR and SHOT_NEAR: hit in Bowser's scene
#define SHOT_FAR 2
#define SHOT_NEAR 3
#define SHOT_LEADS 15                    // ticks from the start of his animation until the meteor leaves his mouth
#define FALL_FADES 116                   // ticks until a step that has sunk far enough is gone (Disappear, a quarter as fast)
typedef struct {
    fx along;                            // where it is on its path
    int32_t turned;                      // hundredths of a degree
    int32_t left;                        // of a turn that a point of the path asked for
    int16_t stay, speed;
    int8_t turns;                        // on the way to the next point: 1 or -1
    int16_t far;                         // ticks until it can be near Mario at the earliest
    int8_t way;
    uint8_t axis;
    bool on, solid, over, leaves, runs;  // leaves: it has left the last point of its path; runs: it is heard
} PartState;
static PartState g_parts[PARTS_MOST] EWRAM_BSS;
static bool g_parts_ready;
// Only the triangles near Mario take part, and only of the platforms near him: moving them all takes longer than a frame
#define PART_SLOTS 14
#define PART_NEAR 48
#define PART_AROUND FX(220)
#define PART_FASTEST 150                 // units per tick that Mario and a platform can come closer to each other
static EWRAM_BSS struct { int16_t part, count; uint32_t what; int16_t solid[PART_NEAR][9], facing[PART_NEAR][4]; } g_part_slots[PART_SLOTS];     // part: 0 none, or its number + 1

// The tables of this level, copied out of the cartridge: going back and forth between pages of it costs more than all the rest
#define PART_SHAPES 24
typedef struct { int16_t corner[9], facing[4]; } PartFace;
static EWRAM_BSS MovingPart g_part_rows[PARTS_MOST];
static EWRAM_BSS PartShape g_part_shapes[PART_SHAPES];
static PartFace* g_part_faces;            // of all its shapes; NULL: no room
static int g_part_shape_first, g_part_face_first;

// Gravity that goes along with a platform (MapParts_ID of the areas on the disc). The level's own record of it is switched off
static EWRAM_BSS struct { Gravity was, now; int16_t part, index; } g_riders[RIDERS_MOST];
static int g_rider_count;
static bool part_is_there(const MovingPart* p, const PartState* s);
static v3 part_at(const MovingPart* p, const PartState* s);
static void part_now(const MovingPart* p, const PartState* s, v3* at, v3* up, v3* front);

static void moving_parts_reset(void){
    g_parts_ready = false;
    g_rider_count = 0;
    free(g_part_faces);
    g_part_faces = NULL;
    for(int k = 0; k < PART_SLOTS; k++) g_part_slots[k].part = 0;
}
static int parts_here(int* first){
    int level = g_game.stage_index - PART_STAGE_FIRST;
    if(level < 0 || level + 1 >= (int)(sizeof part_first / sizeof *part_first)) return 0;
    *first = part_first[level];
    return part_first[level + 1] - *first;
}
enum { LAND_TOP, LAND_SIGN_DOWN, LAND_DOWN, LAND_BOTTOM, LAND_SIGN_UP, LAND_UP };
static void riders_start(int level){
    const StageHeader* h = g_game.stage.header;
    Gravity* volumes = (Gravity*)((uint8_t*)h + h->gravities);               // stage_pin has put them in RAM
    uint8_t mission = gravity_scenario_bit();
    for(unsigned r = 0; r < sizeof part_riders / sizeof *part_riders && g_rider_count < RIDERS_MOST; r++){
        PartRider row = part_riders[r];
        if(row.level != level || !(moving_parts[part_first[level] + row.part].missions & mission)) continue;
        for(unsigned i = 0; i < h->gravity_count; i++){
            Gravity* g = &volumes[i];
            if(!(g->scenarios & mission) || g->kind == GRAV_WIRE || fx_abs(g->centre[0] - FX(row.at[0])) > FX(3) || fx_abs(g->centre[1] - FX(row.at[1])) > FX(3) || fx_abs(g->centre[2] - FX(row.at[2])) > FX(3)) continue;
            g_riders[g_rider_count].was = g_riders[g_rider_count].now = *g;
            g_riders[g_rider_count].part = row.part;
            g_riders[g_rider_count++].index = (int16_t)i;
            g->scenarios = 0;
            break;
        }
    }
}
static void riders_gravity(v3 p, GravitySample* s){             // after gravity_sample has asked the gravities that stay where they are
    const StageHeader* h = g_game.stage.header;
    const Gravity* volumes = (const Gravity*)((const uint8_t*)h + h->gravities);
    int priority = s->index >= 0 ? volumes[s->index].priority : INT16_MIN;
    for(int r = 0; r < g_rider_count; r++){
        const Gravity* g = &g_riders[r].now;
        if(g->priority < priority || !part_is_there(&g_part_rows[g_riders[r].part], &g_parts[g_riders[r].part])) continue;
        if((g->switch_a >= 0 && !switch_on(g->switch_a)) || (g->switch_b >= 0 && switch_on(g->switch_b)) ||
           (g->switch_appear >= 0 && !switch_on(g->switch_appear)) || (g->switch_sleep >= 0 && !switch_on(g->switch_sleep))) continue;
        v3 up;
        fx d;
        if(!gravity_volume_eval(h, g, p, &up, &d) || (g->priority == priority && d - g->distant >= s->distance)) continue;
        priority = g->priority;
        *s = (GravitySample){up, d - g->distant, g_riders[r].index};
    }
}
static v3 rider_turned(const MoverFrame* was, const MoverFrame* now, const int16_t* n){
    v3 v = v3_from_i16(n);
    return v3_add(v3_add(v3_scale14(now->x, v3_dot14(v, was->x)), v3_scale14(now->y, v3_dot14(v, was->y))), v3_scale14(now->z, v3_dot14(v, was->z)));
}
static void riders_tick(int part){
    for(int r = 0; r < g_rider_count; r++){
        if(g_riders[r].part != part) continue;
        const MovingPart* p = &g_part_rows[part];
        const Gravity* was = &g_riders[r].was;
        Gravity* now = &g_riders[r].now;
        v3 at, up, front;
        part_now(p, &g_parts[part], &at, &up, &front);
        MoverFrame a = mover_frame_of(V3(p->pos[0], p->pos[1], p->pos[2]), v3_from_i16(p->up), v3_from_i16(p->front), N14_ONE), b = mover_frame_of(at, up, front, N14_ONE);
        v3 c = mover_offset_world(&b, mover_offset_local(&a, V3(was->centre[0], was->centre[1], was->centre[2])));
        now->centre[0] = c.x; now->centre[1] = c.y; now->centre[2] = c.z;
        now->bound = -1;                                       // belongs to how it lay before
        for(int k = 0; k < 4; k++){
            v3 n = rider_turned(&a, &b, k < 3 ? was->axis[k] : was->ref_side);
            int16_t* to = k < 3 ? now->axis[k] : now->ref_side;
            to[0] = (int16_t)n.x; to[1] = (int16_t)n.y; to[2] = (int16_t)n.z;
        }
    }
}
// What is heard of a platform on its path (StageEffectDataTable in Petari): it sets off, goes, stops
static const int16_t part_sounds[][3] = {
    {SE_OJ_KOOPA_F_LIFT_ST, SE_OJ_LV_KOOPA_F_LIFT_MV, SE_OJ_KOOPA_F_LIFT_ED}, {SE_OJ_KOOPA_F_R_LIFT_ST, SE_OJ_LV_KOOPA_F_R_LIFT_MV, SE_OJ_KOOPA_F_R_LIFT_ED},
};
static void part_heard(const MovingPart* p, PartState* s, bool runs){
    const int16_t* sound = part_sounds[p->sound - 1];
    v3 at = part_at(p, s);
    if(runs) sound_hold(sound[1], at, 256, 128);
    if(runs != s->runs) sound_play(sound[runs ? 0 : 2], at);
    s->runs = runs;
}
static void parts_start(int first, int count){
    memset(g_parts, 0, sizeof g_parts);
    g_parts_ready = true;
    memcpy(g_part_rows, &moving_parts[first], count * sizeof *g_part_rows);
    int least = INT16_MAX, most = 0;
    for(int i = 0; i < count; i++){ least = fx_min(least, g_part_rows[i].shape); most = fx_max(most, g_part_rows[i].shape); }
    if(most - least >= PART_SHAPES) most = least + PART_SHAPES - 1;          // tables.py checks that this does not happen
    memcpy(g_part_shapes, &part_shapes[least], (most - least + 1) * sizeof *g_part_shapes);
    g_part_shape_first = least;
    g_part_face_first = g_part_shapes[0].first;
    int faces = g_part_shapes[most - least].first + g_part_shapes[most - least].count - g_part_face_first;
    g_part_faces = faces ? malloc(faces * sizeof *g_part_faces) : NULL;
    if(g_part_faces) for(int t = 0; t < faces; t++) memcpy(g_part_faces[t].corner, part_solid[g_part_face_first + t], sizeof part_solid[0]);
    if(g_part_faces) for(int t = 0; t < faces; t++) memcpy(g_part_faces[t].facing, part_facing[g_part_face_first + t], sizeof part_facing[0]);
    for(int i = 0; i < count; i++){
        const MovingPart* p = &g_part_rows[i];
        PartState* s = &g_parts[i];
        s->way = 1;
        s->axis = p->axis;
        s->speed = p->turn;
        if(p->axis == PART_FALLS) s->speed = 0;
        if(p->axis == PART_LAND){ s->axis = p->second >= 0 ? LAND_TOP : LAND_BOTTOM; continue; }
        if(p->rail < 0) continue;
        v3 at = V3(p->pos[0], p->pos[1], p->pos[2]);
        int from = rail_get(p->rail)->args[4];
        if(from <= 0) s->along = rail_nearest_coord(p->rail, at, fx_max(rail_length(p->rail) / 200, FX(20)));
        else if(from == 1){
            uint64_t best = UINT64_MAX;
            for(int k = 0; k < rail_point_count(p->rail); k++){
                uint64_t away = v3_length_squared64(v3_sub(rail_point(p->rail, k), at));
                if(away < best){ best = away; s->along = rail_point_coord(p->rail, k); }
            }
        }
    }
}
// Parts of a boss (axis 100 and more) are where he says
static v3 part_at(const MovingPart* p, const PartState* s){
    if(p->axis >= PART_OF_BOSS){ v3 at, up, front; megaleg_part(p->axis - PART_OF_BOSS, &at, &up, &front); return at; }
    v3 at = V3(p->pos[0], p->pos[1], p->pos[2]);
    if(p->axis == PART_SINKS || p->axis == PART_FALLS || p->axis == PART_LAND) return v3_sub(at, v3_scale14(v3_from_i16(p->up), s->along));
    return p->rail >= 0 ? rail_position_at(p->rail, s->along) : at;
}
// Where the meteors come from ("GeneralPos" on the disc): Bowser's mouth at his three places, the airship, and his mouth at two moments of his scene
static const v3 meteor_starts[] = {{-2295, -7576, 859}, {-1029, -7014, 859}, {-736, -5353, 859}, {-61922, 130020, 36189}, {-2333, -7507, 835}, {-2234, -7522, 774}};
static v3 meteor_start(const MovingPart* p){ return meteor_starts[p->wait == 0 && p->again >= SHOT_FAR ? p->again + 2 : p->wait & 3]; }
static int meteor_flight(const MovingPart* p){                // ticks to this step of the stairs, all of which it is on its way
    if(p->again == SHOT_NONE) return 0;
    return fx_clamp((v3_length_exact(v3_sub(meteor_start(p), V3(p->pos[0], p->pos[1], p->pos[2]))) - METEOR_RADIUS) / METEOR_SPEED(p), 1, fx_max(p->stop - 1, 1));
}
// A step that was hit (KoopaBattleMapStair in Petari): it shakes for p->turn ticks, sinks for p->angle ticks, 0.03 faster in each until it does 1.5, then fades.
// Mario can stand on it all the time
static fx fall_sunk(int ticks){ return ticks <= 0 ? 0 : ticks <= 50 ? FX(3) * ticks * (ticks + 1) / 200 : FX(38) + FX(3) * (ticks - 50) / 2; }
static bool fall_by_bowser(const MovingPart* p){ return p->wait != SHOT_FROM_SHIP; }
static void fall_shoot(const MovingPart* p, PartState* s){     // s->speed: the tick in which the meteor left, 0 = none did
    if(s->left >= p->stop - 1) return;                         // too late: it breaks without one
    s->speed = (int16_t)fx_max(s->left, 1);
    sound_play(SE_OJ_KOOPA_FIRE_SHOT, part_at(p, s));
}
static void fall_tick(const MovingPart* p, PartState* s){
    int hit = ++s->left - p->stop, sinks = hit - p->turn, fades = sinks - p->angle, flight = s->speed;
    v3 here = part_at(p, s);
    if(!fall_by_bowser(p) && p->again != SHOT_NONE && hit == -meteor_flight(p)) fall_shoot(p, s);
    if(!hit){
        sound_play(SE_OJ_STAIR_BREAK_START, here);
        if(flight){ sound_play(SE_OJ_KOOPA_FIRE_EXPLODE, here); if(s->solid) camera_shake(1); }
    }
    if(!fades) sound_play(SE_OJ_STAIR_BREAK_END, here);
    s->along = fall_sunk(sinks);
    s->over = fades > FALL_FADES;
}
static v3 fall_shake(const MovingPart* p, const PartState* s, v3 up, v3 front){       // from side to side and up and down, 10 units in 6 ticks and back (WaitFall)
    int hit = s->left - p->stop, t = hit % 12;
    if(hit < 0 || hit >= p->turn) return V3(0, 0, 0);
    return v3_scale14(v3_add(v3_cross14(up, front), up), FX(10) * (t < 6 ? t : 12 - t) / 6);
}
static bool part_is_there(const MovingPart* p, const PartState* s){
    if(p->axis >= PART_OF_BOSS) return megaleg_part_there(p->axis - PART_OF_BOSS);
    if(s->over || !(p->missions >> (fx_max(g_game.scenario, 1) - 1) & 1)) return false;
    return p->appear < 0 || switch_on(p->appear);
}
static int part_slot(int i){
    for(int k = 0; k < PART_SLOTS; k++) if(g_part_slots[k].part == i + 1) return k;
    return -1;
}
static int part_set(int i){                                   // its solid triangles in the engine's list, or -1
    int slot = part_slot(i);
    if(slot < 0) return -1;
    for(int k = 0; k < g_col_dyn_sets_used; k++) if(g_movers[k].key == PART_KEY + slot) return k;
    return -1;
}
// The triangles near a place, given in the platform's own directions. True: not the same ones as before
static bool part_choose(int slot, const PartShape* shape, v3 at){
    int n = 0;
    uint32_t what = 0;
    int lo[3] = {at.x - PART_AROUND, at.y - PART_AROUND, at.z - PART_AROUND}, hi[3] = {at.x + PART_AROUND, at.y + PART_AROUND, at.z + PART_AROUND};
    int count = shape->count;
    for(int a = 0; a < 3; a++) if(shape->lo[a] > hi[a] || shape->hi[a] < lo[a]) count = 0;
    for(int t = 0; t < count && n < PART_NEAR; t++){
        const PartFace* face = g_part_faces ? &g_part_faces[shape->first - g_part_face_first + t] : NULL;
        const int16_t* c = face ? face->corner : part_solid[shape->first + t];
        bool out = false;
        for(int a = 0; a < 3 && !out; a++)
            out = (c[a] < lo[a] && c[a + 3] < lo[a] && c[a + 6] < lo[a]) || (c[a] > hi[a] && c[a + 3] > hi[a] && c[a + 6] > hi[a]);
        if(out) continue;
        what = what * 31 + t + 1;
        memcpy(g_part_slots[slot].facing[n], face ? face->facing : part_facing[shape->first + t], sizeof part_facing[0]);
        memcpy(g_part_slots[slot].solid[n++], c, 9 * sizeof *c);
    }
    bool other = what != g_part_slots[slot].what || n != g_part_slots[slot].count;
    g_part_slots[slot].what = what;
    g_part_slots[slot].count = (int16_t)n;
    return other;
}
static void part_turn(const MovingPart* p, PartState* s){
    if(p->angle <= 0){ s->turned = (s->turned + p->turn) % 36000; return; }
    if(s->stay > 0){ s->stay--; return; }
    int goal = p->angle * 100;
    if(s->left <= 0 && s->on){                                // the next part of the turn
        if(p->again == 0) return;
        if(p->again == 1) s->speed = -s->speed;
    }
    if(s->left <= 0) s->left = goal;
    s->on = true;
    int step = fx_min(fx_abs(s->speed), s->left);
    s->turned = (s->turned + (s->speed < 0 ? -step : step)) % 36000;
    s->left -= step;
    if(s->left <= 0) s->stay = p->stop;
}
static bool part_travel(const MovingPart* p, PartState* s){   // true: it went back to the start of its path at once
    int rail = p->rail, n = rail_point_count(rail);
    const StageRail* r = rail_get(rail);
    if(s->stay > 0){ s->stay--; return false; }
    if(s->left > 0 && !s->turns){                             // it stays at a point and turns there
        int step = fx_min(fx_abs(s->speed), s->left);
        s->turned = (s->turned + (s->speed < 0 ? -step : step)) % 36000;
        s->left -= step;
        return false;
    }
    int parts = r->closed ? n : n - 1, at = 0;                // the points before and after it
    if(parts <= 0) return false;
    while(at + 1 < parts && rail_point_coord(rail, at + 1) <= s->along) at++;
    if(s->way < 0 && at > 0 && rail_point_coord(rail, at) == s->along) at--;
    const int16_t* from = rail_point_args(rail, s->way > 0 ? at : (at + 1) % n);
    fx lo = rail_point_coord(rail, at), hi = at + 1 >= parts ? r->length : rail_point_coord(rail, at + 1), goal = s->way > 0 ? hi : lo;
    fx speed = from[0] > 0 ? (from[7] == 1 ? fx_max((hi - lo) / from[0], 1) : FX(from[0])) : 0;
    if(!speed) return false;
    if(!s->leaves){                                           // off to the next point, from the start of its path too
        s->leaves = true;
        s->turns = from[6] == 1 && from[2] && from[3] > 0 ? from[2] < 0 ? -1 : 1 : 0;
        if(s->turns){ s->left = from[3] * 100; s->axis = (uint8_t)fx_clamp(from[4], 0, 2); }
    }
    if(s->turns && s->left > 0){                              // it has turned when it is there (rotateBetweenPoints)
        int step = s->left / fx_max((fx_abs(goal - s->along) + speed - 1) / speed, 1);
        s->turned = (s->turned + s->turns * step) % 36000;
        s->left -= step;
    }
    if(fx_abs(goal - s->along) > speed){ s->along += s->way * speed; return false; }
    s->along = goal;
    s->leaves = false;
    s->turns = 0;
    s->left = 0;
    int point = s->way > 0 ? (at + 1) % n : at;
    const int16_t* here = rail_point_args(rail, point);
    if(here[5] > 0) s->stay = here[5];
    if(here[6] != 1 && here[2] != 0 && here[2] != -1 && here[3] > 0){
        s->speed = here[2];
        s->left = here[3] * 100;
        s->axis = (uint8_t)fx_clamp(here[4], 0, 2);
    }
    if(s->way > 0 ? goal >= r->length : goal <= 0){
        int then = r->args[1] < 0 ? 1 : r->args[1];
        if(r->closed && then == 1) then = 2;
        if(then == 1) s->way = -s->way;
        else if(then == 2){ s->along = 0; return !r->closed; }
        else if(then == 3) s->over = true;
        else s->stay = INT16_MAX;
    }
    return false;
}
static void part_now(const MovingPart* p, const PartState* s, v3* at, v3* up, v3* front){
    if(p->axis >= PART_OF_BOSS){ megaleg_part(p->axis - PART_OF_BOSS, at, up, front); return; }
    *at = V3(p->pos[0], p->pos[1], p->pos[2]);
    *up = v3_from_i16(p->up);
    *front = v3_from_i16(p->front);
    if(p->axis == PART_SINKS || p->axis == PART_FALLS || p->axis == PART_LAND){ *at = part_at(p, s); return; }
    if(p->rail >= 0){
        *at = rail_position_at(p->rail, s->along);
        int how = rail_get(p->rail)->args[0];
        if(how > 0){
            v3 ahead = rail_tangent(p->rail, s->along, *front);
            *up = gravity_up_at(*at, *up);
            *front = v3_tangent14(ahead, *up, *front);
            if(how == 2){ *front = ahead; *up = v3_tangent14(*up, ahead, *up); }
        }
    }
    if(s->turned){
        fx turn = (fx)((int64_t)FX_TAU * s->turned / 36000);
        v3 axis = s->axis == 1 ? *up : s->axis == 2 ? *front : v3_cross14(*up, *front);
        if(s->axis != 1) *up = v3_direction14(v3_rotate_axis14(*up, axis, turn), *up);
        if(s->axis != 2) *front = v3_direction14(v3_rotate_axis14(*front, axis, turn), *front);
    }
}
// Its place on the disc is the top one if it has a switch to go down, the lower one if not. The switch that sent it is off again when it is there
static void land_tick(const MovingPart* p, PartState* s){
    fx top = p->second >= 0 ? 0 : -FX(p->angle);
    v3 at = part_at(p, s);
    s->left++;
    switch(s->axis){
    case LAND_TOP: if(p->second >= 0 && switch_on(p->second)){ s->axis = LAND_SIGN_DOWN; s->left = 0; } break;
    case LAND_BOTTOM: if(p->start >= 0 && switch_on(p->start)){ s->axis = LAND_SIGN_UP; s->left = 0; } break;
    case LAND_SIGN_DOWN: case LAND_SIGN_UP:
        sound_hold(SE_OJ_LV_DESERT_LAND_SIGN, at, 256, 128);
        if(s->left % 40 == 1) camera_shake(0);
        if(s->left >= LAND_SIGN){ s->axis++; s->left = 0; sound_play(SE_OJ_DESERT_LAND_MOVE_ST, at); camera_shake(1); }
        break;
    default: {
        bool down = s->axis == LAND_DOWN;
        int ticks = fx_max(down ? p->turn : p->stop, 1), gone = (int)((int64_t)FX(p->angle) * fx_min(s->left, ticks) / ticks);
        s->along = down ? top + gone : top + FX(p->angle) - gone;
        sound_hold(SE_OJ_LV_DESERT_LAND_MOVE, at, 256, 128);
        if(s->left < ticks) break;
        if(down ? p->start >= 0 : p->second >= 0) switch_set(down ? p->start : p->second, false);
        sound_play(SE_OJ_DESERT_LAND_MOVE_ED, at);
        s->axis = down ? LAND_BOTTOM : LAND_TOP;
    }
    }
}
static v3 land_moved(v3 at){                                  // how far the land under this place has gone from where the disc has it
    int first = 0, count = parts_here(&first);
    for(int i = 0; g_parts_ready && i < count; i++){
        const MovingPart* p = &g_part_rows[i];
        if(p->axis != PART_LAND || !part_is_there(p, &g_parts[i])) continue;
        v3 base = V3(p->pos[0], p->pos[1], p->pos[2]);
        if(v3_length_squared64(v3_sub(at, base)) < (uint64_t)FX(6000) * FX(6000)) return v3_sub(part_at(p, &g_parts[i]), base);
    }
    return V3(0, 0, 0);
}
static void moving_parts_tick(void){
    int first = 0, count = parts_here(&first);
    if(!count) return;
    if(!g_parts_ready){ parts_start(first, count); riders_start(g_game.stage_index - PART_STAGE_FIRST); }
    v3 mario = g_game.player.figure.position, breaks_at = mario;
    bool breaks = false;
    uint64_t breaks_far = 0;
    for(int i = 0; i < count; i++){
        const MovingPart* p = &g_part_rows[i];
        PartState* s = &g_parts[i];
        const PartShape* shape = &g_part_shapes[p->shape - g_part_shape_first];
        bool there = part_is_there(p, s), jumped = false;
        if(p->axis == PART_SINKS){
            int set = s->solid && !switch_on(p->start) ? part_set(i) : -1;
            if(set >= 0 && mover_carries_mario(set)) s->along = fx_min(s->along + (g_game.tick & 1), PART_DEEPEST);
            else s->along = fx_max(s->along - 1, 0);
        } else if(p->axis == PART_LAND){
            if(there && g_game.scene == SCENE_PLAY) land_tick(p, s);
        } else if(p->axis == PART_FALLS){
            if(there && g_game.scene == SCENE_PLAY && switch_on(p->start) && (scene_on() ? fall_by_bowser(p) && s->speed : !fall_by_bowser(p) || bowser_shoots())){
                fall_tick(p, s);
                if(s->left >= p->stop && s->left < p->stop + p->turn + p->angle){          // of all that break only the nearest is heard
                    v3 here = part_at(p, s);
                    uint64_t far = v3_length_squared64(v3_sub(here, mario));
                    if(!breaks || far < breaks_far){ breaks = true; breaks_far = far; breaks_at = here; }
                }
            }
        } else if(there && g_game.scene == SCENE_PLAY && (p->start < 0 || switch_on(p->start))){
            int set = p->wait == 1 && !s->over && s->solid ? part_set(i) : -1;
            bool moves = p->wait != 1 || (set >= 0 && mover_carries_mario(set)) || (p->rail >= 0 && s->along > 0);
            if(moves && p->turn) part_turn(p, s);
            fx was = s->along;
            if(moves && p->rail >= 0) jumped = part_travel(p, s);
            if(p->sound) part_heard(p, s, s->along != was);
        }
        if(g_rider_count) riders_tick(i);
        if(!shape->count) continue;
        if(jumped) s->far = 0;
        if(s->far > 0){ s->far--; continue; }
        v3 at, up, front;
        bool close = false;
        if(there){
            at = part_at(p, s);
            fx reach = FX(shape->reach) + PART_AROUND;
            fx away = fx_max(fx_max(fx_abs(at.x - mario.x), fx_abs(at.y - mario.y)), fx_abs(at.z - mario.z)) - reach;
            close = away < 0;
            if(!close) s->far = (int16_t)fx_min(away / FX(PART_FASTEST), 20);
        }
        int slot = part_slot(i);
        if(!close){
            if(slot >= 0){ movers_enable(part_set(i), false); g_part_slots[slot].part = 0; }
            s->solid = false;
            continue;
        }
        if(slot < 0){
            for(int k = 0; k < PART_SLOTS && slot < 0; k++) if(!g_part_slots[k].part) slot = k;
            if(slot < 0) continue;
            g_part_slots[slot].part = (int16_t)(i + 1);
            g_part_slots[slot].count = -1;
            jumped = true;
        }
        int set = movers_alloc(PART_KEY + slot, g_part_slots[slot].solid, PART_NEAR);
        if(set < 0){ g_part_slots[slot].part = 0; continue; }
        part_now(p, s, &at, &up, &front);
        MoverFrame f = mover_frame_of(at, up, front, N14_ONE);
        bool other = part_choose(slot, shape, mover_offset_local(&f, mario));
        if(!g_part_slots[slot].count){                        // near, but nothing of it close enough
            movers_enable(set, false);
            g_movers[set].placed = false;
            s->solid = false;
            continue;
        }
        MoverSet* m = &g_movers[set];
        m->attribute = shape->attribute;
        m->facing = g_part_slots[slot].facing;
        if(jumped || !s->solid) m->placed = false;            // Mario does not come along
        bool rides = other && m->placed && mover_carries_mario(set);
        v3 was = rides ? mover_offset_local(&m->frame, mario) : mario;
        if(other){                                            // the old triangles are gone: move him here, then place the new ones afresh
            if(rides) mario_nudge(v3_sub(mover_offset_world(&f, was), mover_offset_world(&m->frame, was)));
            m->placed = false;
        }
        m->count = g_part_slots[slot].count;
        g_col_dyn_sets[set].count = (uint16_t)m->count;
        movers_place(set, &f);
        movers_enable(set, true);
        s->solid = true;
        if(p->axis >= PART_OF_BOSS && mover_carries_mario(set)) megaleg_ridden();
    }
    if(breaks) sound_hold(SE_OJ_LV_STAIR_BREAK, breaks_at, 256, 128);
}
static bool parts_attacked(void){         // the first shot at the stairs is due
    int first = 0, count = parts_here(&first);
    for(int i = 0; g_parts_ready && i < count; i++) if(g_part_rows[i].axis == PART_FALLS && switch_on(g_part_rows[i].start)) return true;
    return false;
}
// Bowser's shots. The step that he has to aim at in this tick, -1: none. left: whether his place there has more to do
static int fall_aims(const MovingPart* p){ return fx_max(p->stop - meteor_flight(p) - SHOT_LEADS, 1); }
static int parts_aimed(int place, bool* left){
    int first = 0, count = parts_here(&first), aimed = -1;
    *left = false;
    for(int i = 0; g_parts_ready && i < count; i++){
        const MovingPart* p = &g_part_rows[i];
        if(p->axis != PART_FALLS || !fall_by_bowser(p) || p->again == SHOT_NONE || g_parts[i].speed || !part_is_there(p, &g_parts[i])) continue;
        int aims = fall_aims(p), now = g_parts[i].left;
        if(now == aims) aimed = i;
        if(p->again == 0 && p->wait == place && now < aims) *left = true;
    }
    return aimed;
}
static int part_place(int i){ return g_part_rows[i].wait; }
static void part_shoot(int i){ fall_shoot(&g_part_rows[i], &g_parts[i]); }
static void parts_shoot_scene(int which){                      // SHOT_FAR or SHOT_NEAR
    int first = 0, count = parts_here(&first);
    for(int i = 0; g_parts_ready && i < count; i++) if(g_part_rows[i].axis == PART_FALLS && g_part_rows[i].again == which && !g_parts[i].speed) part_shoot(i);
}
static void moving_parts_figures(const CameraView* view){
    int first = 0, count = parts_here(&first);
    if(!count || !g_parts_ready) return;
    for(int pass = 0; pass < 2; pass++) for(int i = 0; i < count; i++){                 // what is near comes first: there is not room for all
        const MovingPart* p = &g_part_rows[i];
        const PartState* s = &g_parts[i];
        const PartShape* shape = &g_part_shapes[p->shape - g_part_shape_first];
        if(!shape->figure || !part_is_there(p, s)) continue;
        v3 at = part_at(p, s), up, front;
        v3 d = v3_sub(at, g_game.camera.position);
        int left = p->axis == PART_FALLS && s->left > 0 && !pass ? p->stop - s->left : -1;
        int flight = left > 0 && s->speed ? p->stop - s->speed : 0;
        if(flight && left < flight){                       // shot in an arc from the airship above the stairs, or straight by Bowser
            v3 top = v3_from_i16(p->up), way = v3_sub(meteor_start(p), at);
            int32_t rest = (left << 14) / flight;
            v3 spot = v3_add(v3_add(at, v3_scale14(way, rest)), v3_scale14(top, p->wait == SHOT_FROM_SHIP ? mul14(mul14(rest, N14_ONE - rest), FX(4 * METEOR_ARC)) : 0));
            v3 from = v3_direction14(way, top);
            Figure* m = view_sphere_visible(view, spot, FX(150)) ? extra_figure(figure_meteor, spot, top, v3_neg(from)) : NULL;
            if(m){ extra_figure_show(m); fire_at(FIRE_METEOR, spot, v3_scale14(from, -V16(METEOR_SPEED(p))), top, v3_neg(from), 64); }
        }
        fx away = fx_max(fx_max(fx_abs(d.x), fx_abs(d.y)), fx_abs(d.z)) - FX(shape->reach);
        if((away < FX(4000)) != (pass == 0) || away > FX(14000) || !view_sphere_visible(view, at, FX(shape->reach))) continue;
        part_now(p, s, &at, &up, &front);
        if(p->axis == PART_LAND && (s->axis == LAND_SIGN_DOWN || s->axis == LAND_SIGN_UP)) at = v3_add(at, v3_scale14(up, s->left & 2 ? FX(7) : -FX(7)));
        int fades = p->axis == PART_FALLS ? s->left - p->stop - p->turn - p->angle : 0;
        if(p->axis == PART_FALLS) at = v3_add(at, fall_shake(p, s, up, front));
        Figure* f = extra_figure(shape->figure, at, up, front);
        if(!f) return;
        if(fades > 0) g_extras_faded[f - g_extras] = (uint8_t)fx_clamp(30 - 30 * fades / FALL_FADES, 1, 30);
        f->scale = V3(64 * shape->size, 64 * shape->size, 64 * shape->size);
        extra_figure_show(f);
    }
}
