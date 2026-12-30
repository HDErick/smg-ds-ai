// Platforms of the new levels that move along a path, turn, or appear with a switch. tools/galaxy.py finds them on the disc.
// Their paths are the level's rails; numbers at a path's points: speed, ticks to speed up, turn there (hundredths of a degree
// per tick, degrees, axis), ticks to stay, 1 = turns on the way
#include <stdlib.h>
#define PART_KEY 0x14000
#define PART_OF_BOSS 100
#define PART_SINKS 90                    // goes down while Mario stands on it, until its switch is on
#define PART_DEEPEST FX(260)
#define PART_FALLS 91                    // knocked out by a meteor, so many ticks after its switch went on
#define PART_LAND 92                     // a land of sand that two switches send up and down
#define LAND_SIGN 119                    // ticks that it shakes before
#define PART_METEOR 70                   // ticks that the meteor is seen
#define PART_LOST 100                    // ticks of falling until it is gone
typedef struct {
    fx along;                            // where it is on its path
    int32_t turned;                      // hundredths of a degree
    int32_t left;                        // of a turn that a point of the path asked for
    int16_t stay, speed;
    int16_t far;                         // ticks until it can be near Mario at the earliest
    int8_t way;
    uint8_t axis;
    bool on, solid, over;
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

static void moving_parts_reset(void){
    g_parts_ready = false;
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
    bool along_the_way = false;
    if(s->left > 0){
        int step = fx_min(fx_abs(s->speed), s->left);
        s->turned = (s->turned + (s->speed < 0 ? -step : step)) % 36000;
        s->left -= step;
        along_the_way = s->on;
        if(!along_the_way) return false;
    }
    int parts = r->closed ? n : n - 1, at = 0;                // the points before and after it
    if(parts <= 0) return false;
    while(at + 1 < parts && rail_point_coord(rail, at + 1) <= s->along) at++;
    if(s->way < 0 && at > 0 && rail_point_coord(rail, at) == s->along) at--;
    const int16_t* from = rail_point_args(rail, s->way > 0 ? at : (at + 1) % n);
    fx lo = rail_point_coord(rail, at), hi = at + 1 >= parts ? r->length : rail_point_coord(rail, at + 1), goal = s->way > 0 ? hi : lo;
    fx speed = from[0] > 0 ? (from[7] == 1 ? fx_max((hi - lo) / from[0], 1) : FX(from[0])) : 0;
    if(!speed) return false;
    if(fx_abs(goal - s->along) > speed){ s->along += s->way * speed; return false; }
    s->along = goal;
    int point = s->way > 0 ? (at + 1) % n : at;
    const int16_t* here = rail_point_args(rail, point);
    if(here[5] > 0) s->stay = here[5];
    if(here[2] != 0 && here[2] != -1 && here[3] > 0){
        s->speed = here[2];
        s->left = here[3] * 100;
        s->axis = (uint8_t)fx_clamp(here[4], 0, 2);
        s->on = here[6] == 1;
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
    if(!g_parts_ready) parts_start(first, count);
    v3 mario = g_game.player.figure.position;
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
            if(there && g_game.scene == SCENE_PLAY && switch_on(p->start)){
                int fallen = ++s->left - p->stop;
                if(!fallen && s->solid){ audio_play_effect(SFX_ROCK_BREAK, 3); camera_shake(1); }
                if(fallen > 12) s->along += FX(1) * (fallen - 12) / 3;
                s->over = fallen > PART_LOST;
            }
        } else if(there && g_game.scene == SCENE_PLAY && (p->start < 0 || switch_on(p->start))){
            int set = p->wait == 1 && !s->over && s->solid ? part_set(i) : -1;
            bool moves = p->wait != 1 || (set >= 0 && mover_carries_mario(set)) || (p->rail >= 0 && s->along > 0);
            if(moves && p->turn) part_turn(p, s);
            if(moves && p->rail >= 0) jumped = part_travel(p, s);
        }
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
        if(left >= 0 && left < PART_METEOR){                  // comes from where Mario is climbing to, a little from the side
            v3 top = v3_from_i16(p->up), ahead = v3_from_i16(p->front), side = v3_cross14(top, ahead);
            if(fx_abs(v3_dot14(side, g_game.camera.front)) > fx_abs(v3_dot14(ahead, g_game.camera.front))){ v3 swap = ahead; ahead = side; side = swap; }
            if(v3_dot14(ahead, g_game.camera.front) < 0) ahead = v3_neg(ahead);
            v3 from = v3_direction14(v3_add(v3_add(ahead, v3_scale14(side, 12000)), v3_scale14(top, 6000)), top);
            v3 spot = v3_add(at, v3_scale14(from, FX(70) * left));
            Figure* m = view_sphere_visible(view, spot, FX(150)) ? extra_figure(figure_meteor, spot, top, v3_neg(from)) : NULL;
            if(m){ extra_figure_show(m); fire_at(FIRE_METEOR, spot, v3_scale14(from, -V16(70)), top, v3_neg(from), 64); }
        }
        fx away = fx_max(fx_max(fx_abs(d.x), fx_abs(d.y)), fx_abs(d.z)) - FX(shape->reach);
        if((away < FX(4000)) != (pass == 0) || away > FX(14000) || !view_sphere_visible(view, at, FX(shape->reach))) continue;
        part_now(p, s, &at, &up, &front);
        if(p->axis == PART_LAND && (s->axis == LAND_SIGN_DOWN || s->axis == LAND_SIGN_UP)) at = v3_add(at, v3_scale14(up, s->left & 2 ? FX(7) : -FX(7)));
        Figure* f = extra_figure(shape->figure, at, up, front);
        if(!f) return;
        f->scale = V3(64 * shape->size, 64 * shape->size, 64 * shape->size);
        extra_figure_show(f);
    }
}
