// Bowser, in domes 2 and 4 and in the Galaxy Reactor. His model, animations, sounds and music come from the disc (tools/bosses.py, sounds.py,
// music.py); how he fights follows the original state by state, with its speeds and times. The first time (dome 2) they meet in the original's scene
// (scenes.c), after which both fall to his planet; in dome 4 he roars and leaps there, and Mario is flung after him. There he makes waves, breathes fire, spins (dome 4) and drops onto Mario. When he comes down on one of the six blue lenses,
// which lie where the metal straps cross, it breaks and he burns in the lava below; the lens closes again after three seconds. He flees with a burnt
// tail: a spin at the tail sends him sliding on his back, another one is a hit. Three hits. The glass between the straps bears him. The round lids in
// it hold a coin or star bits for whoever lures him there. What is fire sets Mario alight, as lava does.
// The last fight goes over three planets, two hits on each; after them he leaps to the next one, and Mario is drawn along. On the first he
// rolls in a boulder: a spin at the head that sticks out stops him. On the second the rubbery bulbs that Mario punches at him do. The third
// has glass and lava again. Whoever loses starts at the foot of the stairs, but keeps the planets behind him.
enum { BOWSER_AWAY = 64, BOWSER_MEET, BOWSER_ROAR, BOWSER_LEAPSTART, BOWSER_LEAP, BOWSER_FALLS, BOWSER_LANDS,
       BOWSER_WANDER, BOWSER_SEARCH, BOWSER_FIND, BOWSER_CHASE, BOWSER_GUARD,
       BOWSER_AWAYSTART, BOWSER_AWAYJUMP, BOWSER_AWAYLAND,
       BOWSER_WAVESTART, BOWSER_WAVEJUMP, BOWSER_WAVELAND,
       BOWSER_DROPRUN, BOWSER_DROPSTART, BOWSER_DROPRISE, BOWSER_DROPWAIT, BOWSER_DROP, BOWSER_DROPLAND,
       BOWSER_FIRESTART, BOWSER_FIRE, BOWSER_LONGFIRE,
       BOWSER_SPINWAIT, BOWSER_SPINSTART, BOWSER_SPIN, BOWSER_SPINEND, BOWSER_SPINEVEN,
       BOWSER_ROLLWAIT, BOWSER_ROLLSTART, BOWSER_ROLL, BOWSER_ROLLEND, BOWSER_ROLLLAND,
       BOWSER_ESCAPESTART, BOWSER_ESCAPEFLY, BOWSER_ESCAPELAND, BOWSER_ESCAPE, BOWSER_ESCAPETURN, BOWSER_ESCAPEEND,
       BOWSER_TAILSTART, BOWSER_TAILRUN, BOWSER_TAILEND, BOWSER_DOWN, BOWSER_DOWNLAND, BOWSER_RECOVER, BOWSER_POWERUP, BOWSER_ENDS, BOWSER_GONE };
#define BOWSER_HITS 3
#define BOWSER_ROUND 2                    // hits on each planet of the last fight
#define BOWSER_ROCK_BALL FX(270)          // middle of the boulder above the ground, and of the shell
#define BOWSER_SHELL_BALL FX(235)
#define BOWSER_GROUND FX(1250)            // radius of the planet
#define BOWSER_MEETS FX(5000)              // so far below its middle is the platform of the first fight
#define BOWSER_PLATES 6                    // blue lenses, at the ends of the three axes of the planet
#define BOWSER_LIDS 8                      // at the corners of a cube, in the middle of the glass
#define BOWSER_LENS_TICKS 180
#define BOWSER_WAVES 5
#define BOWSER_WAVE_TICKS 360              // for half the way round, to the far side
#define BOWSER_BOLTS 48                    // ticks that the lightning of a landing lasts
#define BOWSER_FLAMES 20
#define V8(x) ((int)((x) * 256))
typedef struct { int16_t speeds_up, falls, keeps, turns; } BowserMove;          // 1/256 per tick; keeps: of 4096; turns: angle per tick
#define MOVE(a, g, k, t) {(int16_t)((a) * 256), (int16_t)((g) * 256), (int16_t)((k) * 4096), DEG(t)}
static EWRAM_BSS struct {
    v3 middle, way, run, aim;             // of the planet; where he wanders; his speed over the ground in 1/256; where he dives to
    fx lift, turn;
    int high, rise;                       // 1/256 above the ground, and how fast that changes
    int16_t broken[BOWSER_PLATES];        // ticks until the lens is whole again
    uint8_t lids;                         // a bit for each that is gone
    int16_t escape, last_tick, last_anim; // ticks that he has fled; what sounds have been heard up to
    uint8_t planet, count, steps, floor;  // planet: of the last fight, counted from 0; count: of jumps, shots and the like; floor: how low his middle comes
    bool enters;                          // he falls from the platform to the planet
    bool begun, hurt_him, finish;         // begun: the first great attack is over; hurt_him: with this attack; finish: his last dash
    struct { v3 from; int16_t age; } wave[BOWSER_WAVES];       // age: ticks, 0 = none
    struct { v3 up, way; int16_t left, age, speed, bends; } flame[BOWSER_FLAMES];
} g_bowser;
static uint8_t g_bowser_reached;          // planet of the last fight that Mario came to, kept when he has to start again
static EWRAM_BSS struct { bool on; int16_t t, around, ticks; v3 from, start, bend0, bend1, end, away, land, up; } g_carry;      // Mario on his way from planet to planet

static bool bowser_second(void){ return g_game.stage_index == STAGE_DARKMATTER; }
static bool bowser_last(void){ return g_game.stage_index == STAGE_GALAXYREACTOR; }
static bool bowser_stage(void){ return g_game.stage_index == STAGE_STARREACTOR || bowser_second() || bowser_last(); }
static bool bowser_first(void){ return !bowser_second() && !bowser_last(); }
static v3 bowser_middle(int planet);
static void bowser_reset(void){
    memset(&g_bowser, 0, sizeof g_bowser);
    g_carry.on = false;
    if(g_game.restart_id < 0) g_bowser_reached = 0;
    if(bowser_stage()) g_bowser.middle = bowser_middle(0);
}
static int bowser_planet(void){ return g_bowser.planet; }                                    // where he is
static int bowser_next(const Actor* a){ return bowser_last() ? fx_min(a->health / BOWSER_ROUND, 2) : 0; }      // where he belongs, by the hits he took
static bool bowser_boulder(void){ return bowser_last() && bowser_planet() == 0; }
static bool bowser_bulbs(void){ return bowser_last() && bowser_planet() == 1; }
static bool bowser_glassy(void){ return !bowser_last() || bowser_planet() == 2; }
static int bowser_level(const Actor* a){ return bowser_last() ? bowser_planet() + 1 : fx_min(a->health + 1, BOWSER_HITS); }       // 1 to 3, as the original counts
static bool bowser_angry(const Actor* a){ return bowser_last() && a->health % BOWSER_ROUND; }
static v3 bowser_middle(int planet){      // the planets are placed by "places" in galaxies.json
    if(bowser_last()) return planet == 0 ? V3(-FX(73109), FX(124450), FX(41897)) : planet == 1 ? V3(-FX(90609), FX(137150), FX(35397)) : V3(-FX(140609), FX(129950), FX(35397));
    return bowser_second() ? V3(FX(39508), FX(8107), FX(19732)) : V3(-FX(2295), -FX(5913), FX(5589));
}
static v3 bowser_plate(int i){ int32_t k = i & 1 ? N14_ONE : -N14_ONE; return V3(i < 2 ? k : 0, i >> 1 == 1 ? k : 0, i > 3 ? k : 0); }
static bool bowser_lid_coin(int i){ return __builtin_parity(i); }                             // the green ones; the brown ones hold star bits
static v3 bowser_lid(int i){
    const int32_t k = R14(0.57735f);
    return V3(i & 1 ? k : -k, i & 2 ? k : -k, i & 4 ? k : -k);
}
static v3 bowser_mario_up(void){ return v3_direction14(v3_sub(g_game.player.figure.position, g_bowser.middle), g_game.player.up); }
static v3 bowser_to_mario(const Actor* a){ return v3_tangent14(v3_sub(g_game.player.figure.position, a->position), a->up, a->front); }
static bool bowser_mario_here(void){
    v3 d = v3_sub(g_game.player.figure.position, g_bowser.middle);
    return fx_abs(d.x) < FX(2600) && fx_abs(d.y) < FX(2600) && fx_abs(d.z) < FX(2600);
}

static int bowser_random(int most){ static uint32_t seed; seed = (seed + g_game.tick) * 1103515245u + 12345; return (int)((seed >> 16) % (uint32_t)most); }
static void bowser_init(Actor* a, const StageObject* o){
    (void)o;
    a->health = bowser_last() ? BOWSER_ROUND * g_bowser_reached : 0;
    a->home = a->position;
    g_bowser.planet = (uint8_t)bowser_next(a);
    g_bowser.middle = bowser_middle(g_bowser.planet);
    actor_set_state(a, BOWSER_AWAY, ANIM_BOWSER_WAIT);
}

// He moves on the ball itself: no ground to look for
static void bowser_place(Actor* a){ a->position = v3_add(g_bowser.middle, v3_scale14(a->up, BOWSER_GROUND + g_bowser.lift)); }
static void bowser_slide(Actor* a, v3 run){                    // 1/256
    v3 up = v3_direction14(v3_add(v3_scale14(a->up, BOWSER_GROUND * 16), V3(run.x >> 4, run.y >> 4, run.z >> 4)), a->up);
    g_bowser.run = v3_reject14(g_bowser.run, up);
    a->front = v3_tangent14(a->front, up, a->front);
    a->up = up;
}
static bool bowser_go(Actor* a, const BowserMove* m, v3 to){   // true when he is on the ground
    if(m->turns) actor_turn_toward(a, to, m->turns);
    g_bowser.run = v3_scale14(v3_add(g_bowser.run, v3_scale14(a->front, m->speeds_up)), m->keeps * 4);
    bowser_slide(a, g_bowser.run);
    int floor = g_bowser.floor << 8;
    g_bowser.rise -= m->falls;
    g_bowser.high += g_bowser.rise;
    if(g_bowser.high <= floor){ g_bowser.high = floor; g_bowser.rise = 0; }
    g_bowser.lift = g_bowser.high >> 8;
    return g_bowser.high == floor;
}
static void bowser_stand(void){ g_bowser.run = V3(0, 0, 0); g_bowser.high = g_bowser.rise = 0; g_bowser.lift = 0; g_bowser.floor = 0; }
static fx bowser_far(const Actor* a){ return v3_length_exact(v3_sub(g_game.player.figure.position, a->position)); }
static bool bowser_sees(const Actor* a, fx far, int32_t cosine){ return bowser_far(a) < far && v3_dot14(bowser_to_mario(a), a->front) > cosine; }
static bool bowser_mario_hurt(void){ int now = g_game.player.action; return now == MA_DAMAGE || now == MA_DAMAGE_FALL || now == MA_FIRE_DANCE || now == MA_FIRE_RUN; }

static void bowser_blow(v3 at){           // touching him, or being too close when he comes down
    mario_damage(at, 1);
    if(bowser_mario_hurt()) g_bowser.hurt_him = true;
}
static void bowser_burn(v3 at){           // his fire, and the lava under a lens
    mario_receive_enemy_attack_fire(at);
    if(bowser_mario_hurt()) g_bowser.hurt_him = true;
}
static void bowser_wave(v3 from){
    int at = 0;
    for(int i = 0; i < BOWSER_WAVES; i++){
        if(!g_bowser.wave[i].age){ at = i; break; }
        if(g_bowser.wave[i].age > g_bowser.wave[at].age) at = i;
    }
    g_bowser.wave[at].from = from;
    g_bowser.wave[at].age = 1;
}
static void bowser_flame(const Actor* a, int speed, int ticks, int bends){
    int at = 0;
    for(int i = 0; i < BOWSER_FLAMES; i++){
        if(g_bowser.flame[i].left <= 0){ at = i; break; }
        if(g_bowser.flame[i].left < g_bowser.flame[at].left) at = i;
    }
    v3 up = v3_direction14(v3_add(v3_scale14(a->up, BOWSER_GROUND), v3_scale14(a->front, FX(270))), a->up);
    g_bowser.flame[at].up = up;
    g_bowser.flame[at].way = v3_tangent14(a->front, up, a->front);
    g_bowser.flame[at].left = (int16_t)ticks; g_bowser.flame[at].age = 0;
    g_bowser.flame[at].speed = (int16_t)speed; g_bowser.flame[at].bends = (int16_t)bends;
    sound_play(SE_OJ_KOOPA_FIRE_SHOT, a->position);
}
static fx bowser_flame_high(int i){ return FX(60) + fx_max(FX(200) - FX(4) * g_bowser.flame[i].age, 0); }      // from his tongue down to the ground
static void bowser_hazards_tick(void){
    v3 mario = g_game.player.figure.position, from_middle = v3_sub(mario, g_bowser.middle);
    for(int i = 0; i < BOWSER_PLATES; i++){
        if(g_bowser.broken[i] <= 0) continue;
        v3 at = v3_add(g_bowser.middle, v3_scale14(bowser_plate(i), BOWSER_GROUND));
        if(!--g_bowser.broken[i]) sound_play(SE_OJ_KOOPA_PLATE_CLOSE, at);
        if(g_bowser.broken[i] < BOWSER_LENS_TICKS - 30 && hazard_near(v3_sub(at, v3_scale14(bowser_plate(i), FX(220))), FX(250) + C_BODY_RADIUS)) bowser_burn(at);
    }
    for(int i = 0; i < BOWSER_WAVES; i++){                     // runs around the ball to the far side; only who stands on the ground is hit
        if(!g_bowser.wave[i].age) continue;
        int age = ++g_bowser.wave[i].age;
        if(age > BOWSER_WAVE_TICKS){ g_bowser.wave[i].age = 0; continue; }
        fx angle = DEG(0.5f) * age;
        fx along = v3_dot14(from_middle, g_bowser.wave[i].from);
        fx side = v3_length_exact(v3_reject14(from_middle, g_bowser.wave[i].from));
        fx out = side - fx_mul(BOWSER_GROUND, fx_sin(angle)), high = along - fx_mul(BOWSER_GROUND, fx_cos(angle)), off = fx_max(fx_abs(out), fx_abs(high));
        if(age < BOWSER_WAVE_TICKS - 10) sound_hold(SE_BM_LV_KOOPA_SWAVE_MOVE, mario, fx_clamp(256 - off / 5, 0, 256), 128);
        if(age > 14 && age < BOWSER_WAVE_TICKS - 10 && g_game.player.on_ground && off < FX(42)) bowser_blow(v3_sub(mario, v3_scale14(g_game.player.front, FX(50))));
    }
    for(int i = 0; i < BOWSER_FLAMES; i++){
        if(g_bowser.flame[i].left <= 0) continue;
        g_bowser.flame[i].left--; g_bowser.flame[i].age++;
        v3 up = v3_direction14(v3_add(v3_scale14(g_bowser.flame[i].up, BOWSER_GROUND), v3_scale14(g_bowser.flame[i].way, g_bowser.flame[i].speed)), g_bowser.flame[i].up);
        v3 way = v3_tangent14(g_bowser.flame[i].way, up, g_bowser.flame[i].way);
        if(g_bowser.flame[i].bends){                           // these follow Mario a little
            fx side = v3_dot14(v3_cross14(up, way), v3_sub(mario, v3_add(g_bowser.middle, v3_scale14(up, BOWSER_GROUND))));
            way = v3_rotate_axis14(way, up, side > 0 ? g_bowser.flame[i].bends : -g_bowser.flame[i].bends);
        }
        g_bowser.flame[i].way = way;
        g_bowser.flame[i].up = up;
        v3 at = v3_add(g_bowser.middle, v3_scale14(up, BOWSER_GROUND + bowser_flame_high(i)));
        if(g_bowser.flame[i].age >= 30 && hazard_near(at, FX(80) + C_BODY_RADIUS)){ bowser_burn(at); sound_play(SE_OJ_KOOPA_FIRE_EXPLODE, at); g_bowser.flame[i].left = 0; }
    }
}

static v3 bowser_chest(const Actor* a, fx high){ return v3_add(a->position, v3_scale14(a->up, high)); }
static bool bowser_spun(const Actor* a, fx reach){ return g_mario.attack_timer > 0 && hazard_near(bowser_chest(a, FX(180)), reach + C_BODY_RADIUS); }
static bool bowser_tail_spun(const Actor* a){                  // from behind
    v3 tail = v3_sub(bowser_chest(a, FX(130)), v3_scale14(a->front, FX(210)));
    return g_mario.attack_timer > 0 && v3_dot14(bowser_to_mario(a), a->front) < R14(0.35f) && hazard_near(tail, FX(230) + C_BODY_RADIUS);
}
static void bowser_throw_mario(const Actor* a, int up, int away){                                    // off him, without being hurt
    g_mario.attack_timer = 0;
    mario_take_off(JUMP_FORCED, v3_add(v3_scale14(g_game.player.up, V16(up)), v3_scale14(bowser_to_mario(a), V16(away))), true);
    camera_shake(1);
}
static void bowser_push(const Actor* a, fx reach){             // he is only in the way
    fx far = bowser_far(a), most = reach + C_BODY_RADIUS;
    if(far < most && g_bowser.lift < FX(120)) mario_nudge(v3_scale14(bowser_to_mario(a), fx_min(most - far, FX(24))));
}
// Mario at his body: a spin meets his guard, and at the tail a swing of it that throws Mario far; who only touches him is hurt
static bool bowser_body(Actor* a, bool guards){
    if(!hazard_near(bowser_chest(a, FX(200)), FX(190) + C_BODY_RADIUS)) return false;
    if(g_mario.attack_timer <= 0){ bowser_blow(bowser_chest(a, FX(100))); return false; }
    int32_t ahead = v3_dot14(bowser_to_mario(a), a->front);
    bool tail = ahead < R14(-0.55f);
    audio_play_effect(SFX_ENEMY_HIT, 3);
    bowser_throw_mario(a, tail ? 20 : 14, tail ? 22 : 10);
    if(!guards || g_bowser.lift) return false;
    bowser_stand();
    if(!tail) sound_play(SE_BV_KOOPA_GUARD, a->position);
    actor_set_state(a, BOWSER_GUARD, tail ? ANIM_BOWSER_TAIL : ahead > R14(0.4f) ? ANIM_BOWSER_GUARDFACE : ANIM_BOWSER_GUARDBODY);
    return true;
}

// To the planet: along the sling star next to him, without a spin
static void bowser_fling_mario(void){
    Actor* star = NULL;
    int64_t best = INT64_MAX;
    for(int i = 0; i < g_game.actor_count; i++){
        Actor* b = &g_game.actors[i];
        if(!b->active || b->type != OBJ_SLINGSTAR) continue;
        int64_t d = (int64_t)v3_length_squared64(v3_sub(b->position, g_game.player.figure.position));
        if(d < best){ best = d; star = b; }
    }
    if(star && best < (int64_t)FX(4000) * FX(4000)) flight_bind(star, false);
}

// In the last fight there is no star: he draws Mario along, up and around to the side of the planet that faces the next one, and across
static v3 bowser_lean(v3 v, v3 to, fx most, v3 other){          // turns a direction toward another one, by so much at the most
    if(v3_dot14(v, to) >= fx_mul(N14_ONE, fx_cos(most))) return to;
    v2 sc = fx_sin_cos(most);
    v3 side = v3_tangent14(to, v, other);
    return v3_direction14(V3(fx_mul(v.x, sc.y) + fx_mul(side.x, sc.x), fx_mul(v.y, sc.y) + fx_mul(side.y, sc.x), fx_mul(v.z, sc.y) + fx_mul(side.z, sc.x)), to);
}
#define CARRY_AROUND 70
#define CARRY_HIGH FX(2700)
static void bowser_carry_start(Actor* a){
    const Player* p = &g_game.player;
    v3 at = p->figure.position;
    bool planet = bowser_mario_here();
    g_carry.from = g_bowser.middle;
    g_bowser.planet = (uint8_t)bowser_next(a);
    g_bowser.middle = bowser_middle(g_bowser.planet);
    g_carry.away = p->up;
    g_carry.up = planet ? v3_direction14(v3_sub(at, g_carry.from), p->up) : p->up;
    if(planet){
        g_carry.away = v3_direction14(v3_sub(g_bowser.middle, g_carry.from), p->up);
        at = v3_add(g_carry.from, v3_scale14(g_carry.away, CARRY_HIGH));
    }
    g_carry.around = planet ? CARRY_AROUND : 0;
    g_carry.land = v3_direction14(v3_sub(at, g_bowser.middle), p->up);
    g_carry.start = at;
    g_carry.end = v3_add(g_bowser.middle, v3_scale14(g_carry.land, BOWSER_GROUND + FX(450)));
    g_carry.bend0 = v3_sub(v3_add(at, v3_scale14(g_carry.away, FX(3000))), at);
    g_carry.bend1 = v3_sub(v3_add(g_carry.end, v3_scale14(g_carry.land, FX(3000))), at);
    g_carry.ticks = (int16_t)fx_clamp(v3_length_exact(v3_sub(g_carry.end, at)) / FX(150), 110, 240);
    g_carry.t = 0;
    g_carry.on = true;
    mario_hold_begin();
    audio_play_effect(SFX_LAUNCH, 5);
}
static void bowser_carry(void){
    Player* p = &g_game.player;
    int t = g_carry.t++;
    v3 at, was = p->figure.position;
    if(t < g_carry.around){
        int32_t r = (t << 14) / CARRY_AROUND, ease = mul14(mul14(r, r), 3 * N14_ONE - 2 * r);
        g_carry.up = bowser_lean(g_carry.up, g_carry.away, DEG(3.2f), p->front);
        at = v3_add(g_carry.from, v3_scale14(g_carry.up, BOWSER_GROUND + mul14(CARRY_HIGH - BOWSER_GROUND, ease)));
    } else {
        int32_t r = fx_min(((t - g_carry.around) << 14) / g_carry.ticks, N14_ONE);
        r = mul14(mul14(r, r), 3 * N14_ONE - 2 * r);
        int32_t u = N14_ONE - r;
        at = v3_add(g_carry.start, v3_add(v3_scale14(g_carry.bend0, 3 * mul14(mul14(u, u), r)),
             v3_add(v3_scale14(g_carry.bend1, 3 * mul14(mul14(r, r), u)), v3_scale14(v3_sub(g_carry.end, g_carry.start), mul14(mul14(r, r), r)))));
        g_carry.up = bowser_lean(g_carry.up, g_carry.land, DEG(2.2f), p->front);
    }
    p->up = p->gravity_up = g_carry.up;
    p->on_ground = false;
    g_mario.air_frames = 0;
    mario_hold_move(at, v3_direction14(v3_sub(at, was), p->front));
    if(t < g_carry.around + g_carry.ticks) return;
    g_carry.on = false;
    mario_hold_release(v3_scale14(g_carry.land, -V16(6)));
}
static bool bowser_carry_on(void){ return g_carry.on; }
static bool bowser_carry_camera(void){    // behind him, looking where he flies
    if(!g_carry.on) return false;
    GalaxyCamera* c = &g_gcam;
    v3 at = g_game.player.figure.position, way = v3_direction14(v3_sub(g_carry.end, at), g_carry.away);
    v3 up = v3_tangent14(g_carry.up, way, c->up), eye = v3_add(at, v3_sub(v3_scale14(up, FX(330)), v3_scale14(way, FX(1100))));
    int32_t ease = fx_min(R14(0.06f) + g_carry.t * R14(0.004f), N14_ONE);
    c->eye = v3_add(c->eye, v3_scale14(v3_sub(eye, c->eye), ease));
    c->watch = v3_add(c->watch, v3_scale14(v3_sub(v3_add(at, v3_scale14(way, FX(300))), c->watch), ease));
    c->up = v3_direction14(v3_blend14(c->up, up, R14(0.05f)), up);
    return true;
}

// What he comes down on or rolls over
static void bowser_crush(const Actor* a, fx reach){
    for(int i = 0; i < g_game.actor_count; i++){
        Actor* b = &g_game.actors[i];
        if(b->active && b->type == OBJ_NEEDLEPLANT && b->state != AS_DEFEATED && v3_length_squared64(v3_sub(b->position, a->position)) < (uint64_t)((int64_t)reach * reach)) needleplant_kill(b);
    }
}
// A bulb that Mario has punched, on its way
static bool bowser_bulb_hits(const Actor* a, fx high){
    v3 chest = v3_add(a->position, v3_scale14(a->up, high));
    fx reach = FX(310);
    for(int i = 0; i < g_game.actor_count; i++){
        Actor* b = &g_game.actors[i];
        if(!b->active || b->type != OBJ_PUNCHINGKINOKO || b->state < PUNCHING_KINOKO_PUNCHED || b->state > PUNCHING_KINOKO_SWING) continue;
        v3 off = v3_sub(v3_add(v3_add(b->position, v3_scale14(b->up, FX(200))), b->target), chest);
        if(v3_length_squared64(off) > (uint64_t)((int64_t)reach * reach) || (v3_length_exact(b->velocity) >> 8) < 12) continue;
        b->velocity = v3_scale14(v3_neg(b->velocity), R14(0.5f));
        return true;
    }
    return false;
}

static int bowser_plate_below(const Actor* a){
    if(!bowser_glassy()) return -1;
    for(int i = 0; i < BOWSER_PLATES; i++)
        if(!g_bowser.broken[i] && v3_dot14(a->up, bowser_plate(i)) > R14(0.948f)) return i;                // 18.5 degrees: the frame ends at 17.6
    return -1;
}
static void bowser_lids_break(const Actor* a){                 // once each. The last planet has none
    if(bowser_last()) return;
    for(int i = 0; i < BOWSER_LIDS; i++){
        if(g_bowser.lids >> i & 1 || v3_dot14(a->up, bowser_lid(i)) < R14(0.956f)) continue;                 // 17 degrees
        v3 at = v3_add(g_bowser.middle, v3_scale14(bowser_lid(i), BOWSER_GROUND + FX(60)));
        g_bowser.lids |= 1 << i;
        sound_play(bowser_lid_coin(i) ? SE_OJ_KOOPA_PLATE_COIN_BRK : SE_OJ_KOOPA_PLATE_PLN_BRK, at);
        collectibles_pop(bowser_lid_coin(i) ? OBJ_COIN : OBJ_STARBIT, at, bowser_lid(i), bowser_lid_coin(i) ? 1 : 5);
    }
}

// --- which attack follows, as in the original: three fights with an order of their own ---
static void bowser_waves(Actor* a){
    int level = bowser_level(a);
    g_bowser.steps = (uint8_t)(bowser_first() ? level : level == 3 && (bowser_second() || bowser_angry(a)) ? 5 : 3);
    g_bowser.count = 0;
    bowser_stand();
    actor_set_state(a, BOWSER_WAVESTART, ANIM_BOWSER_WAVESTART);
}
static void bowser_fires(Actor* a, bool longer){
    int level = bowser_level(a);
    g_bowser.steps = (uint8_t)(longer ? 16 : bowser_first() ? (level == 3 ? 5 : 3) : bowser_second() ? 5 : bowser_angry(a) ? (level == 3 ? 10 : 5) : 3);
    g_bowser.count = longer;
    bowser_stand();
    actor_set_state(a, BOWSER_FIRESTART, ANIM_BOWSER_FIRESTART);
}
static void bowser_drops(Actor* a){
    g_bowser.count = 0;
    g_bowser.steps = (uint8_t)(bowser_second() ? 2 : bowser_angry(a) ? 2 : 3);
    bool runs = bowser_first() || (bowser_last() && bowser_far(a) > FX(2000));
    actor_set_state(a, runs ? BOWSER_DROPRUN : BOWSER_DROPSTART, runs ? ANIM_BOWSER_RUN : ANIM_BOWSER_DROPSTART);
}
static void bowser_spins(Actor* a){
    g_bowser.steps = (uint8_t)bowser_level(a);
    g_bowser.count = 0;
    bowser_stand();
    actor_set_state(a, BOWSER_SPINWAIT, ANIM_BOWSER_WAIT);
}
static void bowser_rolls(Actor* a, bool at_once){
    g_bowser.steps = (uint8_t)(at_once ? 1 : bowser_boulder() ? 60 : bowser_bulbs() ? 30 : bowser_angry(a) ? 75 : 90);
    bowser_stand();
    actor_set_state(a, BOWSER_ROLLWAIT, ANIM_BOWSER_WAIT);
}
static void bowser_main_attack(Actor* a){
    int level = bowser_level(a);
    g_bowser.hurt_him = false;
    if(bowser_boulder()){ bowser_waves(a); return; }
    if(bowser_bulbs()){ bowser_fires(a, false); return; }
    if(!g_bowser.begun){                                       // the first time on this planet
        g_bowser.begun = true;
        if(bowser_second()) bowser_spins(a); else if(bowser_last()) bowser_rolls(a, false); else bowser_waves(a);
    } else if(bowser_first()){ if(level == 1) bowser_waves(a); else bowser_fires(a, false); }
    else if(bowser_second()) bowser_fires(a, level > 1);
    else if(bowser_angry(a)) bowser_fires(a, true);
    else bowser_waves(a);
}
static void bowser_battle(Actor* a){                           // the first attack, and that after each hit
    int level = bowser_level(a);
    g_bowser.begun = g_bowser.hurt_him = g_bowser.finish = false;
    if(!bowser_glassy()) bowser_main_attack(a);
    else if(bowser_first()){ if(level == 1) bowser_waves(a); else bowser_fires(a, false); }
    else if(bowser_second()){ if(level == 1) bowser_waves(a); else bowser_fires(a, true); }
    else if(bowser_angry(a)) bowser_fires(a, true);
    else bowser_waves(a);
}
// After the scene on the platform: both fall to the planet above it, from the places that the original gives them
static void bowser_enter(Actor* a){
    v3 middle = g_bowser.middle, at = V3(middle.x, middle.y, middle.z - BOWSER_MEETS);
    v3 mario = v3_add(at, V3(0, FX(1000), FX(500)));
    v3 from = v3_sub(v3_add(at, V3(0, -FX(1400), FX(1400))), middle);
    scene_fall(a, mario, V3(0, -N14_ONE, 0), v3_add(at, V3(-FX(100), FX(1500), FX(300))), middle, BOWSER_GROUND + FX(60));
    audio_play_music(MUSIC_BOSS_KOOPA);
    audio_music_state(1, 0);
    a->up = v3_direction14(from, V3(0, 0, -N14_ONE));
    a->front = v3_tangent14(v3_sub(mario, middle), a->up, V3(0, N14_ONE, 0));
    bowser_stand();
    g_bowser.lift = v3_length_exact(from) - BOWSER_GROUND;
    g_bowser.high = g_bowser.lift << 8;
    g_bowser.rise = 0;
    g_bowser.enters = true;
    actor_set_state(a, BOWSER_FALLS, ANIM_BOWSER_LEAP);
    bowser_place(a);
}

static void bowser_away(Actor* a){                             // Mario is hurt: he gives him room
    g_bowser.hurt_him = false;
    if(bowser_glassy() && bowser_far(a) > FX(1500)){ actor_set_state(a, BOWSER_CHASE, ANIM_BOWSER_RUN); return; }
    bowser_stand();
    actor_set_state(a, BOWSER_AWAYSTART, ANIM_BOWSER_LEAPSTART);
}
enum { AFTER_WAVES, AFTER_FIRE, AFTER_LONGFIRE, AFTER_DROP, AFTER_SPIN, AFTER_ROLL, AFTER_GUARD };
static void bowser_after(Actor* a, int what){
    bool hurt = g_bowser.hurt_him || bowser_mario_hurt();
    bowser_stand();
    g_bowser.hurt_him = false;
    if(bowser_boulder()){                                      // waves and the boulder in turn
        if(hurt) bowser_away(a); else if(what == AFTER_WAVES) bowser_rolls(a, false); else bowser_waves(a);
    } else if(bowser_bulbs()){                                 // fire and his shell in turn
        if(hurt) bowser_away(a); else if(what == AFTER_FIRE) bowser_rolls(a, false); else bowser_fires(a, false);
    } else switch(what){
    case AFTER_WAVES:
        if(bowser_first()){
            g_bowser.steps = (uint8_t)(60 + bowser_random(60));
            g_bowser.way = v3_rotate_axis14(a->front, a->up, DEG(1) * (bowser_random(180) - 90));
            actor_set_state(a, BOWSER_WANDER, ANIM_BOWSER_WALK);
        } else if(bowser_second()) bowser_spins(a); else bowser_rolls(a, false);
        break;
    case AFTER_FIRE: if(bowser_second()) bowser_spins(a); else bowser_waves(a); break;
    case AFTER_LONGFIRE: bowser_waves(a); break;
    case AFTER_DROP: if(hurt) bowser_away(a); else bowser_main_attack(a); break;
    case AFTER_SPIN: case AFTER_ROLL: if(hurt) bowser_away(a); else bowser_drops(a); break;
    case AFTER_GUARD: if(bowser_first()) bowser_drops(a); else if(bowser_second()) bowser_spins(a); else bowser_rolls(a, false); break;
    }
}

// A spin that works: he slides off on his back; the next one is the hit
static void bowser_tail_start(Actor* a, bool finish){
    int start = bowser_level(a) == 1 && !finish ? 0 : V8(40);
    a->front = v3_neg(bowser_to_mario(a));
    bowser_stand();
    g_bowser.run = v3_scale14(a->front, start);
    g_bowser.finish = finish;
    g_bowser.hurt_him = false;
    audio_play_effect(SFX_ENEMY_HIT, 4);
    sound_play(finish ? SE_BM_KOOPA_DAMAGE_L : SE_BM_KOOPA_DAMAGE_S, a->position);
    sound_play(finish ? SE_BV_KOOPA_FLIP_DAMAGE_M : SE_BV_KOOPA_TAIL_RUN_START, a->position);
    sound_here(finish ? SE_SY_VS_BOSS_DAMAGE_2 : SE_SY_VS_BOSS_DAMAGE_1);
    audio_music_state(3, 30);
    memset(g_bowser.flame, 0, sizeof g_bowser.flame);
    bowser_throw_mario(a, 14, 6);
    actor_set_state(a, BOWSER_TAILSTART, finish ? ANIM_BOWSER_BURNSTART : ANIM_BOWSER_TAILSTART);
}
static bool bowser_last_hit(const Actor* a){ return a->health + 1 >= (bowser_last() ? 3 * BOWSER_ROUND : BOWSER_HITS); }
static void bowser_hit(Actor* a){
    bool strong = bowser_last() ? bowser_angry(a) : bowser_level(a) == 3;                            // here he dashes off once more
    if(strong && !g_bowser.finish){ bowser_tail_start(a, true); return; }
    bool over = bowser_last_hit(a);
    audio_play_effect(SFX_ENEMY_DEFEAT, 4);
    sound_play(SE_BM_KOOPA_DAMAGE_L, a->position);
    sound_play(over ? SE_BV_KOOPA_FLIP_DAMAGE_L : SE_BV_KOOPA_FLIP_DAMAGE_M, a->position);
    if(over){ sound_here(SE_SY_VS_BOSS_LAST_HIT); sound_here(SE_SY_VS_KOOPA_LAST_HIT); } else sound_here(SE_SY_VS_BOSS_DAMAGE_3);
    audio_music_state(4, 30);
    v3 away = v3_neg(bowser_to_mario(a));
    bowser_stand();
    g_bowser.run = v3_scale14(away, V8(35));
    g_bowser.rise = bowser_level(a) == 3 ? V8(60) : V8(40);
    a->front = v3_neg(away);
    a->health++;
    memset(g_bowser.wave, 0, sizeof g_bowser.wave);
    bowser_throw_mario(a, 16, 7);
    actor_set_state(a, BOWSER_DOWN, ANIM_BOWSER_DOWN);
}

static void bowser_ends(Actor* a){
    if(a->timer == 1) sound_play(SE_BV_KOOPA_BATTLE_END_FALL, a->position);
    if(a->timer == 70) sound_play(SE_BM_KOOPA_DOWN_LAST_IMPACT, a->position);
    if(a->timer % 24 == 12) camera_shake(1);
    if(a->timer < 150) return;
    audio_play_effect(SFX_BOSS_BUG_EXPLODE, 5);
    v3 up = a->up;                                             // the star rises straight up at its own place: on the far side it and the camera would go through the planet
    for(int i = 0; i < g_game.actor_count; i++){
        const Actor* s = &g_game.actors[i];
        if(s->type != OBJ_POWERSTAR || s->active || s->stage_index < 0 || v3_length_exact(v3_sub(s->home, a->position)) >= FX(9000)) continue;
        up = v3_direction14(v3_sub(s->home, g_bowser.middle), up);
        break;
    }
    if(!boss_power_star_appear(a, v3_add(g_bowser.middle, v3_scale14(up, BOWSER_GROUND + FX(150))), FX(9000), true, BOSS_AFTER_BGM)) power_stars_reveal_near(a, FX(9000));
    actor_set_switch_dead(a, FX(9000));
    g_bowser_reached = 0;
    a->flags |= ACTOR_HIDDEN;
    a->state = BOWSER_GONE;
    a->active = 0;
}

static void bowser_think(Actor* a){
    static const BowserMove still = MOVE(0, 1, 0.9f, 0), wander = MOVE(0.5f, 1, 0.9f, 1.3f), search = MOVE(0, 1, 0.9f, 2.4f), chase = MOVE(1.5f, 1, 0.9f, 3), runs = MOVE(3, 1, 0.9f, 3), brakes = MOVE(0, 1, 0.95f, 0),
        rises = MOVE(0, 1, 1, 3), waits = MOVE(0, 0, 0.9f, 2), jump = MOVE(0, 1.5f, 1, 0), jump_last = MOVE(0, 2, 1, 0), fires = MOVE(0, 1, 0.9f, 2), away = MOVE(0, 1, 1, 0),
        spin1 = MOVE(2, 1, 0.9f, 0), spin2 = MOVE(3, 1, 0.9f, 0.5f), spin_ends = MOVE(1, 1, 0.9f, 0), spin_start = MOVE(0, 1, 0.9f, 5), even = MOVE(0, 1, 0.95f, 0.5f),
        curls = MOVE(0, 0.5f, 1, 3), uncurls = MOVE(0, 1, 0.95f, 1),
        rock = MOVE(1.1f, 2, 0.95f, 1.5f), rock_fast = MOVE(1.5f, 2, 0.95f, 1.5f), shell2 = MOVE(3, 2, 0.9f, 1), shell2_fast = MOVE(4.5f, 2, 0.9f, 1), shell3 = MOVE(8, 2, 0.8f, 0.5f), shell3_fast = MOVE(10, 2, 0.8f, 1),
        burnt = MOVE(1.8f, 1.5f, 0.95f, 3), slows = MOVE(0, 1, 0.9f, 0), stops = MOVE(0, 1, 0.98f, 0), falls = MOVE(0, 2, 1, 0);
    static const BowserMove flees[3] = {MOVE(7, 1.5f, 0.8f, 0), MOVE(7, 1.5f, 0.8f, 0.2f), MOVE(7, 1.5f, 0.8f, 0.4f)};
    static const BowserMove slides_slow = MOVE(0.8f, 1.5f, 0.8f, 0), slides = MOVE(6, 1.5f, 0.8f, 0), slides_fast = MOVE(8, 1.5f, 0.8f, 0), slides_last = MOVE(13, 3, 0.8f, 0);
    const Player* p = &g_game.player;
    if(a->state == BOWSER_GONE || p->action == MA_DEATH) return;
    bool on_planet = bowser_mario_here();
    int tick = a->anim_frame >> 8;                             // the sounds that belong to his animation
    if(a->anim != g_bowser.last_anim || tick < g_bowser.last_tick) g_bowser.last_tick = a->state == BOWSER_MEET ? (int16_t)(tick - 1) : -1;
    if(!(a->flags & ACTOR_HIDDEN)) sound_cues(bowser_cues, a->anim, g_bowser.last_tick, tick, a->position);
    g_bowser.last_anim = (int16_t)a->anim; g_bowser.last_tick = (int16_t)tick;

    switch(a->state){                                          // on the platform
    case BOWSER_AWAY:
        actor_turn_toward(a, actor_to_mario(a), DEG(3));
        if(on_planet && p->on_ground) goto falls;
        if(bowser_first() && g_game.restart_id == 0 && g_game.restart_zone == 1){                  // he has lost a life there: straight to the planet
            if(a->timer > 30) bowser_enter(a);
            return;
        }
        if(!p->on_ground || v3_length_squared64(v3_sub(p->figure.position, a->position)) > (uint64_t)FX(1500) * FX(1500)) return;
        if(bowser_first()){
            boss_restart_here(0, 1);
            v3 middle = g_bowser.middle;
            scene_start(a, SCENE_BOWSER1_MEET, V3(middle.x, middle.y, middle.z - BOWSER_MEETS));
            actor_set_state(a, BOWSER_MEET, ANIM_BOWSER_MEET);
            return;
        }
        audio_play_music(MUSIC_MEET_KOOPA);
        boss_restart_here(0, 1);
        actor_set_state(a, BOWSER_ROAR, ANIM_BOWSER_ROAR);
        return;
    case BOWSER_MEET:
        if(scene_tick(a)) bowser_enter(a);
        return;
    case BOWSER_ROAR:
        if(a->timer > 90 && a->timer < 170 && a->timer % 10 == 0) camera_shake(1);
        if(a->timer >= 217) actor_set_state(a, BOWSER_LEAPSTART, ANIM_BOWSER_LEAPSTART);
        return;
    case BOWSER_LEAPSTART:
        if(a->timer < 30) return;
        sound_play(SE_BM_KOOPA_JUMP, a->position); sound_play(SE_BV_KOOPA_JUMP, a->position);
        actor_set_state(a, BOWSER_LEAP, ANIM_BOWSER_LEAP);
        return;
    case BOWSER_LEAP:
        if(a->timer < 60) a->position = v3_add(a->position, v3_scale14(a->up, FX(60)));
        else a->flags |= ACTOR_HIDDEN;
        if(a->timer == 45){ if(bowser_last()) bowser_carry_start(a); else bowser_fling_mario(); }
        if(g_carry.on){ bowser_carry(); return; }
        if(bowser_last() && a->timer < 60) return;
        if(!on_planet || !p->on_ground) return;
    falls:
        audio_play_music(bowser_last() && bowser_planet() == 2 ? MUSIC_BOSS_KOOPA_FINAL : MUSIC_BOSS_KOOPA);
        audio_music_state(1, 0);
        if(bowser_last()) g_bowser_reached = g_bowser.planet;
        a->flags &= ~ACTOR_HIDDEN;                             // comes down in front of Mario, a third of the way around
        a->up = v3_rotate_axis14(bowser_mario_up(), v3_cross14(p->front, bowser_mario_up()), -DEG(55));
        a->up = v3_direction14(a->up, p->up);
        a->front = v3_neg(v3_tangent14(p->front, a->up, p->front));
        bowser_stand();
        g_bowser.lift = FX(1500);
        actor_set_state(a, BOWSER_FALLS, ANIM_BOWSER_DROP);
        break;
    }

    if(g_bowser.enters) scene_fall_tick();
    else if(!on_planet && a->state < BOWSER_ENDS) return;
    bowser_hazards_tick();
    v3 to = bowser_to_mario(a), from = v3_neg(to);
    int level = bowser_level(a);
    bool angry = bowser_angry(a);
    if(bowser_bulbs() && ((a->state >= BOWSER_FIRESTART && a->state <= BOWSER_LONGFIRE) || a->state == BOWSER_ROLL) && bowser_bulb_hits(a, a->state == BOWSER_ROLL ? 0 : FX(210))){ bowser_tail_start(a, false); bowser_place(a); return; }
    if(a->state >= BOWSER_WANDER && a->state <= BOWSER_CHASE && bowser_mario_hurt()) bowser_away(a);
    switch(a->state){
    case BOWSER_FALLS:
        sound_hold(SE_BM_LV_KOOPA_FALL_TO_PLANET, a->position, 256, 128);
        if(g_bowser.enters){                                   // faster and faster, as everything falls in the original
            g_bowser.rise = (g_bowser.rise + 256) * 251 / 256;
            g_bowser.lift = fx_max(g_bowser.lift - (g_bowser.rise >> 8), 0);
        } else g_bowser.lift = fx_max(g_bowser.lift - FX(30), 0);
        if(g_bowser.lift) break;
        camera_shake(1);
        sound_play(SE_BM_KOOPA_LAND, a->position); sound_play(SE_BV_KOOPA_LAND_HEAVY, a->position);
        actor_set_state(a, BOWSER_LANDS, ANIM_BOWSER_LAND);
        break;
    case BOWSER_LANDS:
        if(a->timer < 50) break;
        if(g_bowser.enters && scene_falling()) break;          // not before Mario is there too
        g_bowser.enters = false;
        bowser_battle(a);
        break;

    // --- looking for Mario ---
    case BOWSER_WANDER:
        g_bowser.way = v3_tangent14(g_bowser.way, a->up, a->front);
        bowser_go(a, &wander, g_bowser.way);
        if(bowser_body(a, true)) break;
        if(bowser_sees(a, FX(1800), R14(-0.5f))) actor_set_state(a, BOWSER_FIND, ANIM_BOWSER_JUMPSTART);
        else if(a->timer >= g_bowser.steps) actor_set_state(a, BOWSER_SEARCH, ANIM_BOWSER_SEARCH);
        break;
    case BOWSER_SEARCH:
        bowser_go(a, &search, to);
        if(bowser_body(a, true)) break;
        if(a->timer >= 60){
            if(bowser_first() && bowser_sees(a, FX(1000), 0)){ bowser_drops(a); break; }
            if(bowser_sees(a, FX(1800), R14(-0.5f))){ bowser_main_attack(a); break; }
        }
        if(a->timer >= 120) bowser_waves(a);
        break;
    case BOWSER_FIND:
        if(a->timer == 1) g_bowser.rise = V8(10);
        if(bowser_go(a, &chase, to) && a->timer >= 29) actor_set_state(a, BOWSER_CHASE, ANIM_BOWSER_RUN);
        break;
    case BOWSER_CHASE:
        bowser_go(a, &chase, to);
        if(bowser_body(a, true)) break;
        if(bowser_first() && (bowser_far(a) < FX(500) || (a->timer >= 60 && bowser_sees(a, FX(1000), 0)))) bowser_drops(a);
        else if(a->timer >= 90) bowser_main_attack(a);
        else if(!bowser_sees(a, FX(2200), R14(-0.574f))){ g_bowser.steps = 60; g_bowser.way = to; actor_set_state(a, BOWSER_WANDER, ANIM_BOWSER_WALK); }
        break;
    case BOWSER_GUARD:
        bowser_go(a, &stops, to);
        if(a->timer >= (a->anim == ANIM_BOWSER_TAIL ? 79 : a->anim == ANIM_BOWSER_GUARDFACE ? 44 : 55)) bowser_after(a, AFTER_GUARD);
        break;

    case BOWSER_AWAYSTART:
        if(a->timer < 31) break;
        sound_play(SE_BM_KOOPA_JUMP, a->position); sound_play(SE_BV_KOOPA_JUMP, a->position);
        g_bowser.run = v3_scale14(a->front, -V8(20));
        g_bowser.rise = V8(35);
        actor_set_state(a, BOWSER_AWAYJUMP, ANIM_BOWSER_LEAP);
        break;
    case BOWSER_AWAYJUMP:
        if(!bowser_go(a, &away, to)) break;
        sound_play(SE_BM_KOOPA_LAND, a->position);
        camera_shake(1);
        bowser_stand();
        actor_set_state(a, BOWSER_AWAYLAND, ANIM_BOWSER_LEAPLAND);
        break;
    case BOWSER_AWAYLAND:
        if(a->timer < 49) break;
        if(bowser_last() && level == 3){ g_bowser.begun = true; bowser_rolls(a, true); } else bowser_main_attack(a);
        break;

    // --- waves ---
    case BOWSER_WAVESTART:
        bowser_go(a, &still, to);
        if(bowser_body(a, true)) break;
        if(a->timer < (a->anim == ANIM_BOWSER_WAVESTART ? 29 : 14)) break;
        g_bowser.rise = g_bowser.count ? V8(40) : V8(50);
        g_bowser.count++;
        sound_play(SE_BM_KOOPA_JUMP, a->position);
        actor_set_state(a, BOWSER_WAVEJUMP, g_bowser.count >= g_bowser.steps ? ANIM_BOWSER_WAVELAST : g_bowser.count == 1 ? ANIM_BOWSER_WAVEJUMP : ANIM_BOWSER_JUMPFAST);
        break;
    case BOWSER_WAVEJUMP:
        if(!bowser_go(a, bowser_last() ? &jump_last : &jump, to)) break;
        camera_shake(1);
        sound_play(SE_BM_KOOPA_LAND, a->position); sound_play(SE_BM_KOOPA_SWAVE_SHOOT, a->position);
        bowser_crush(a, FX(420));
        if(hazard_near(a->position, FX(300) + C_BODY_RADIUS)) bowser_blow(a->position);
        bowser_wave(a->up);
        actor_set_state(a, BOWSER_WAVELAND, g_bowser.count >= g_bowser.steps ? ANIM_BOWSER_WAVELAND : ANIM_BOWSER_LANDFAST);
        break;
    case BOWSER_WAVELAND:
        if(bowser_body(a, true)) break;
        if(g_bowser.count >= g_bowser.steps){ if(a->timer >= 50) bowser_after(a, AFTER_WAVES); }
        else if(a->timer >= (bowser_first() ? 15 : angry ? 5 : 10)) actor_set_state(a, BOWSER_WAVESTART, ANIM_BOWSER_JUMPSTARTFAST);
        break;

    // --- drops onto Mario ---
    case BOWSER_DROPRUN:
        bowser_go(a, &runs, to);
        if(bowser_body(a, true)) break;
        if(bowser_far(a) < FX(1000) || a->timer >= 180) actor_set_state(a, BOWSER_DROPSTART, ANIM_BOWSER_DROPSTART);
        break;
    case BOWSER_DROPSTART:
        bowser_go(a, &brakes, to);
        if(bowser_body(a, true)) break;
        if(a->timer < 29) break;
        sound_play(SE_BM_KOOPA_JUMP, a->position); sound_play(SE_BV_KOOPA_JUMP, a->position);
        g_bowser.rise = V8(50);
        actor_set_state(a, BOWSER_DROPRISE, ANIM_BOWSER_DROPRISE);
        break;
    case BOWSER_DROPRISE: {
        fx far = v3_dot14(bowser_mario_up(), a->up) < 0 ? BOWSER_GROUND : v3_length_exact(v3_reject14(v3_sub(p->figure.position, g_bowser.middle), a->up));
        g_bowser.run = v3_scale14(a->front, fx_min(far * 256 / fx_max(51 - a->timer, 1), V8(20)));
        bowser_go(a, &rises, to);
        if(g_bowser.rise <= 0) actor_set_state(a, BOWSER_DROPWAIT, -1);
        break; }
    case BOWSER_DROPWAIT:                                      // hangs in the air, and remembers where Mario was then
        if(a->timer == 1){ g_bowser.aim = bowser_mario_up(); g_bowser.rise = 0; }
        bowser_go(a, &waits, to);
        if(a->timer < (bowser_first() ? 30 : 15)) break;
        g_bowser.run = V3(0, 0, 0);
        g_bowser.floor = 0;
        sound_play(SE_BV_KOOPA_HIPDROP, a->position);
        g_bowser.turn = fx_clamp(v3_length_exact(v3_sub(v3_add(g_bowser.middle, v3_scale14(g_bowser.aim, BOWSER_GROUND)), a->position)) / FX(35) + 10, 12, 90);       // ticks of the dive
        actor_set_state(a, BOWSER_DROP, ANIM_BOWSER_DROP);
        break;
    case BOWSER_DROP: {
        int left = g_bowser.turn - a->timer;
        if(left > 0){
            v3 way = v3_sub(g_bowser.aim, v3_scale14(a->up, v3_dot14(g_bowser.aim, a->up)));
            fx far = (v3_length_exact(way) * BOWSER_GROUND >> 6) / left;                             // 1/256
            if(far) bowser_slide(a, v3_scale14(v3_tangent14(way, a->up, a->front), far));
            g_bowser.high -= g_bowser.high / left;
            g_bowser.lift = g_bowser.high >> 8;
            break;
        }
        bowser_stand();
        camera_shake(1);
        bowser_crush(a, FX(420));
        if(hazard_near(a->position, FX(300) + C_BODY_RADIUS)) bowser_blow(a->position);
        sound_play(SE_BM_KOOPA_LAND, a->position);
        int plate = bowser_plate_below(a);
        if(plate >= 0){                                        // into the lava
            g_bowser.broken[plate] = BOWSER_LENS_TICKS;
            sound_play(SE_OJ_KOOPA_PLATE_LAVA_ST, a->position);
            sound_play(SE_BM_KOOPA_BURN, a->position); sound_play(SE_BV_KOOPA_BURN_START, a->position);
            audio_music_state(2, 90);
            g_bowser.rise = V8(80);
            g_bowser.escape = 0;
            g_bowser.finish = false;
            actor_set_state(a, BOWSER_ESCAPESTART, ANIM_BOWSER_ESCAPESTART);
            break;
        }
        bowser_lids_break(a);
        bowser_wave(a->up);
        g_bowser.count++;
        actor_set_state(a, BOWSER_DROPLAND, ANIM_BOWSER_DROPLAND);
        break; }
    case BOWSER_DROPLAND:
        if(a->timer > 10 && bowser_body(a, true)) break;
        if(a->timer < 54) break;
        if(g_bowser.count >= g_bowser.steps || g_bowser.hurt_him || bowser_mario_hurt()) bowser_after(a, AFTER_DROP);
        else actor_set_state(a, BOWSER_DROPRUN, ANIM_BOWSER_RUN);
        break;

    // --- fire ---
    case BOWSER_FIRESTART:
        bowser_go(a, &fires, to);
        if(bowser_body(a, true) || a->timer < 75) break;
        if(g_bowser.count){ g_bowser.count = 0; actor_set_state(a, BOWSER_LONGFIRE, ANIM_BOWSER_FIRE); }
        else actor_set_state(a, BOWSER_FIRE, -1);
        break;
    case BOWSER_FIRE: {                                        // one after the other
        int wait = bowser_first() ? (level == 3 ? 30 : 45) : angry && level > 1 ? 15 : 30;
        bowser_go(a, &fires, to);
        if(bowser_body(a, true)) break;
        if(bowser_mario_hurt() && bowser_glassy()){ bowser_away(a); break; }
        if(a->timer % wait == 1){
            if(g_bowser.count >= g_bowser.steps){ bowser_after(a, AFTER_FIRE); break; }
            g_bowser.count++;
            actor_restart_anim(a, ANIM_BOWSER_FIREMINI);
            if(bowser_second()) bowser_flame(a, FX(15), 300, DEG(0.4f));
            else bowser_flame(a, bowser_first() && level < 3 ? FX(15) : FX(30), 180, 0);
        }
        break; }
    case BOWSER_LONGFIRE:                                      // all around him
        a->front = v3_rotate_axis14(a->front, a->up, DEG(3));
        bowser_go(a, &still, to);
        if(bowser_body(a, true)) break;
        if(bowser_mario_hurt()){ bowser_away(a); break; }
        if(a->timer % 15 != 1) break;
        if(g_bowser.count++ >= g_bowser.steps) bowser_after(a, AFTER_LONGFIRE);
        else bowser_flame(a, FX(15), 900, 0);
        break;

    // --- spins in his shell ---
    case BOWSER_SPINWAIT:
        bowser_go(a, &still, to);
        if(a->timer >= 30) actor_set_state(a, BOWSER_SPINSTART, ANIM_BOWSER_SPINSTART);
        break;
    case BOWSER_SPINSTART:
        bowser_go(a, &spin_start, to);
        if(a->timer < 35) break;
        g_bowser.finish = false;
        actor_set_state(a, BOWSER_SPIN, ANIM_BOWSER_SPIN);
        break;
    case BOWSER_SPIN:
        bowser_go(a, a->timer > 60 ? &spin_ends : g_bowser.finish ? &spin2 : &spin1, to);
        if(a->timer >= 5 && a->timer <= 65 && hazard_near(bowser_chest(a, FX(150)), FX(250) + C_BODY_RADIUS)){
            if(g_mario.attack_timer > 0){                      // spin against spin: both fly back
                sound_play(SE_BM_KOOPA_SPIN_EVEN, a->position); sound_play(SE_BV_KOOPA_GUARD, a->position);
                bowser_throw_mario(a, 14, 12);
                g_bowser.run = v3_scale14(from, V8(30));
                actor_set_state(a, BOWSER_SPINEVEN, ANIM_BOWSER_SPINSTART);
                break;
            }
            bowser_blow(a->position);
        }
        if(a->timer < 77) break;
        if(g_bowser.hurt_him) actor_set_state(a, BOWSER_SPINEND, ANIM_BOWSER_SPINEND);
        else if(++g_bowser.count >= g_bowser.steps) actor_set_state(a, BOWSER_SPINEND, ANIM_BOWSER_SPINEND);
        else { g_bowser.finish = true; actor_set_state(a, BOWSER_SPINSTART, ANIM_BOWSER_SPINSTART); }
        break;
    case BOWSER_SPINEVEN:
        bowser_go(a, &even, to);
        if(a->timer < 40) break;
        if(++g_bowser.count >= g_bowser.steps) bowser_after(a, AFTER_SPIN);
        else { g_bowser.finish = true; actor_set_state(a, BOWSER_SPIN, ANIM_BOWSER_SPIN); }
        break;
    case BOWSER_SPINEND:
        bowser_go(a, &still, to);
        if(a->timer >= 26){ g_bowser.finish = false; bowser_after(a, AFTER_SPIN); }
        break;

    // --- rolls: in a boulder on the first planet of the last fight, else in his shell ---
    case BOWSER_ROLLWAIT:
        bowser_go(a, &still, to);
        if(bowser_body(a, true)) break;
        if(a->timer >= g_bowser.steps) actor_set_state(a, BOWSER_ROLLSTART, ANIM_BOWSER_ROLLSTART);
        break;
    case BOWSER_ROLLSTART:
        if(bowser_boulder()) sound_hold(SE_BM_LV_KOOPA_ROCK_GATHER, a->position, 256, 128);
        if(a->timer < 24){ actor_turn_toward(a, to, DEG(3)); if(bowser_body(a, true)) break; }
        if(a->timer == 24) g_bowser.rise = V8(20);
        if(a->timer >= 24) bowser_go(a, &curls, to);
        if(a->timer < 74) break;
        g_bowser.floor = (uint8_t)0;
        g_bowser.turn = 0;
        g_bowser.run = V3(0, 0, 0);
        actor_set_state(a, BOWSER_ROLL, bowser_boulder() ? ANIM_BOWSER_ROLL : -1);
        break;
    case BOWSER_ROLL: {                                        // never turning quickly
        bool rocky = bowser_boulder();
        const BowserMove* m = rocky ? (angry ? &rock_fast : &rock) : bowser_bulbs() ? (angry ? &shell2_fast : &shell2) : angry ? &shell3_fast : &shell3;
        int ball = rocky ? BOWSER_ROCK_BALL : BOWSER_SHELL_BALL, most = rocky ? 900 : bowser_bulbs() ? (angry ? 300 : 600) : angry ? 320 : 280;
        bowser_go(a, m, to);
        bool lies = g_bowser.high <= ball << 8;
        if(lies){ g_bowser.high = ball << 8; g_bowser.rise = 0; g_bowser.lift = ball; }
        fx speed = v3_length_exact(g_bowser.run) >> 8;
        g_bowser.turn = (g_bowser.turn + fx_max(speed, 8) * FX_TAU / (6 * ball)) % FX_TAU;
        if(lies) sound_hold(rocky ? SE_BM_LV_KOOPA_CHACE_ROLL : SE_BM_LV_KOOPA_ATTACK_ROLL, a->position, 256, 128);
        if(a->timer % 4 == 0) bowser_crush(a, ball + FX(100));
        if(rocky && g_mario.attack_timer > 0 && hazard_near(a->position, FX(330) + C_BODY_RADIUS) && v3_dot14(to, a->front) > R14(0.45f)){      // a spin at the head that sticks out
            sound_play(SE_BM_KOOPA_ROCK_BREAK, a->position);
            bowser_tail_start(a, false);
            break;
        }
        if(hazard_near(a->position, ball - FX(20) + C_BODY_RADIUS)) bowser_blow(a->position);
        if(a->timer < most && !g_bowser.hurt_him) break;
        if(rocky) sound_play(SE_BM_KOOPA_ROCK_BREAK, a->position);
        g_bowser.rise = V8(30);
        actor_set_state(a, BOWSER_ROLLEND, ANIM_BOWSER_ROLLEND);
        break; }
    case BOWSER_ROLLEND:
        if(!bowser_go(a, &uncurls, to)) break;
        sound_play(SE_BM_KOOPA_LAND, a->position);
        g_bowser.run = V3(0, 0, 0);
        actor_set_state(a, BOWSER_ROLLLAND, ANIM_BOWSER_ROLLLAND);
        break;
    case BOWSER_ROLLLAND:
        if(!bowser_body(a, true) && a->timer >= 23) bowser_after(a, AFTER_ROLL);
        break;

    // --- flees with his tail on fire ---
    case BOWSER_ESCAPESTART:
        bowser_go(a, &burnt, from);
        if(a->timer >= 19) actor_set_state(a, BOWSER_ESCAPEFLY, ANIM_BOWSER_ESCAPEFLY);
        break;
    case BOWSER_ESCAPEFLY:
        if(!bowser_go(a, &burnt, from)) break;
        sound_play(SE_BM_KOOPA_LAND, a->position);
        camera_shake(1);
        actor_set_state(a, BOWSER_ESCAPELAND, ANIM_BOWSER_ESCAPELAND);
        break;
    case BOWSER_ESCAPELAND:
        bowser_go(a, &burnt, from);
        if(bowser_tail_spun(a)){ bowser_tail_start(a, false); break; }
        if(a->timer >= 18) actor_set_state(a, BOWSER_ESCAPE, ANIM_BOWSER_ESCAPE);
        break;
    case BOWSER_ESCAPE:
        bowser_go(a, &flees[level - 1], from);
        if(bowser_tail_spun(a)){ bowser_tail_start(a, false); break; }
        bowser_push(a, FX(190));
        if(++g_bowser.escape >= (bowser_first() && level == 1 ? 900 : 600)) actor_set_state(a, BOWSER_ESCAPEEND, ANIM_BOWSER_ESCAPEEND);
        else if(a->timer > 20 && bowser_sees(a, FX(1500), R14(0.5f))) actor_set_state(a, BOWSER_ESCAPETURN, ANIM_BOWSER_ESCAPETURN);      // he sees Mario ahead and turns back
        break;
    case BOWSER_ESCAPETURN:
        bowser_go(a, &slows, from);
        if(bowser_tail_spun(a)){ bowser_tail_start(a, false); break; }
        bowser_push(a, FX(190));
        g_bowser.escape++;
        if(a->timer < 95) break;
        a->front = v3_neg(a->front);
        actor_set_state(a, BOWSER_ESCAPE, ANIM_BOWSER_ESCAPE);
        break;
    case BOWSER_ESCAPEEND:
        bowser_go(a, &brakes, from);
        if(bowser_tail_spun(a)){ bowser_tail_start(a, false); break; }
        if(a->timer < 134) break;
        audio_music_state(1, 120);
        actor_set_state(a, BOWSER_SEARCH, ANIM_BOWSER_SEARCH);
        break;

    case BOWSER_TAILSTART: case BOWSER_TAILRUN: {              // on his back, until the next spin
        const BowserMove* m = g_bowser.finish ? &slides_last : level == 2 ? &slides : bowser_first() && level == 1 ? &slides_slow : &slides_fast;
        bool starts = a->state == BOWSER_TAILSTART;
        if(!starts) a->front = v3_rotate_axis14(a->front, a->up, g_bowser.turn);
        bowser_go(a, m, from);
        sound_hold(SE_BM_LV_KOOPA_SWOON, a->position, 256, 128);
        sound_hold(g_bowser.finish ? SE_BM_LV_KOOPA_TAIL_RUN_FAST : SE_BM_LV_KOOPA_TAIL_RUN, a->position, 256, 128);
        if((!starts || a->timer > 40) && bowser_spun(a, FX(270))){ bowser_hit(a); break; }
        if((!starts || a->timer > 40) && !(bowser_first() && level == 1) && hazard_near(bowser_chest(a, FX(150)), FX(170) + C_BODY_RADIUS)) bowser_blow(a->position);
        if(starts && a->timer >= 59){
            g_bowser.turn = bowser_random(2) ? DEG(0.1f) : -DEG(0.1f);
            actor_set_state(a, BOWSER_TAILRUN, g_bowser.finish ? ANIM_BOWSER_BURN : ANIM_BOWSER_TAILRUN);
        } else if(!starts && a->timer >= (g_bowser.finish ? 480 : 600)) actor_set_state(a, BOWSER_TAILEND, ANIM_BOWSER_BURNEND);
        break; }
    case BOWSER_TAILEND:
        bowser_go(a, &stops, from);
        if(a->timer < 119) break;
        audio_music_state(1, 120);
        g_bowser.finish = false;
        if(bowser_glassy()) actor_set_state(a, BOWSER_SEARCH, ANIM_BOWSER_SEARCH); else bowser_main_attack(a);
        break;
    case BOWSER_DOWN:                                          // the hit: he flies off
        if(!bowser_go(a, &falls, to)) break;
        sound_play(SE_BM_KOOPA_LAND, a->position);
        camera_shake(1);
        bowser_stand();
        if(a->health >= (bowser_last() ? 3 * BOWSER_ROUND : BOWSER_HITS)){ actor_set_state(a, BOWSER_ENDS, ANIM_BOWSER_DOWNLAND); break; }
        audio_music_state(1, 120);
        collectibles_pop_spread(OBJ_STARBIT, bowser_chest(a, FX(250)), a->up, 10, 60, 50);
        actor_set_state(a, BOWSER_DOWNLAND, ANIM_BOWSER_DOWNLAND);
        break;
    case BOWSER_DOWNLAND:
        if(a->timer >= 84) actor_set_state(a, BOWSER_RECOVER, ANIM_BOWSER_RECOVER);
        break;
    case BOWSER_RECOVER:
        if(a->timer < 72) break;
        if(bowser_next(a) != bowser_planet()){                 // enough of this planet
            if(bowser_planet() == 1) audio_music_fade(0, 120);
            actor_set_state(a, BOWSER_LEAPSTART, ANIM_BOWSER_LEAPSTART);
            return;
        }
        if(bowser_last()) bowser_battle(a);
        else actor_set_state(a, BOWSER_POWERUP, ANIM_BOWSER_ROAR);
        break;
    case BOWSER_POWERUP:                                       // angrier than before
        if(a->timer > 90 && a->timer < 170 && a->timer % 10 == 0) camera_shake(1);
        if(a->timer >= 219) bowser_battle(a);
        break;
    case BOWSER_ENDS:
        bowser_ends(a);
        if(a->state == BOWSER_GONE) return;
        break;
    }
    bowser_place(a);
}

// The planet's own camera: behind Mario, high up, with Bowser ahead of him
static const Actor* bowser_here(void){
    for(int i = 0; i < g_game.actor_count; i++) if(g_game.actors[i].active && g_game.actors[i].type == OBJ_BOWSER) return &g_game.actors[i];
    return NULL;
}
static int bowser_out_there(void){         // the last fight: 1 on its planets, 2 on the way there
    const Actor* a = bowser_last() ? bowser_here() : NULL;
    return g_carry.on ? 2 : a && a->state > BOWSER_LEAP;
}
static const v3* bowser_arena(void){       // the middle of the planet they fight on, NULL: no fight. Nothing else of the level is drawn then
    const Actor* a = bowser_stage() && !g_carry.on ? bowser_here() : NULL;
    if(!a || a->state >= BOWSER_GONE || !bowser_mario_here()) return NULL;
    return a->state >= BOWSER_FALLS || (bowser_last() && a->state > BOWSER_ROAR) ? &g_bowser.middle : NULL;
}
static bool bowser_camera(const StageCamera* cp, const CamTarget* t){
    static fx far, ahead;
    static v3 back;
    const Actor* a = bowser_here();
    if(!a || a->state >= BOWSER_GONE || (a->state < BOWSER_FALLS && !(bowser_last() && a->state > BOWSER_ROAR && bowser_mario_here()))) return false;
    GalaxyCamera* c = &g_gcam;
    v3 d = v3_sub(a->position, t->pos), side = v3_reject14(d, t->up);
    fx apart = v3_length_exact(d), across = v3_length_exact(side);
    fx want_far = fx_clamp(cp->axis[0] * 3 / 4 + apart / 3, cp->axis[0] * 3 / 4, cp->axis[1]), want_ahead = fx_min(across, FX(900)) * 3 / 10;
    if(c->reset || !far){
        far = want_far;
        ahead = 0;
        back = v3_neg(t->front);
    }
    back = v3_tangent14(back, t->up, v3_neg(t->front));
    // straight above, or on the far side, any direction is as good: then it stays as it is
    if(across > FX(250)) back = v3_tangent14(v3_blend14(back, v3_neg(v3_tangent14(side, t->up, t->front)), cam_ease(R14(0.035f), g_cam_ticks)), t->up, back);
    int32_t ease = cam_ease(R14(0.04f), g_cam_ticks);
    far += mul14(want_far - far, ease);
    ahead += mul14(want_ahead - ahead, ease);
    v3 watch = v3_add(gcam_watch(cp, t, false), v3_sub(v3_scale14(t->up, FX(80)), v3_scale14(back, ahead)));
    v2 sc = fx_sin_cos(DEG(48));
    c->watch = watch;
    c->eye = v3_add(watch, v3_add(v3_scale14(back, fx_mul(far, sc.y)), v3_scale14(t->up, fx_mul(far, sc.x))));
    c->up = t->up;
    return true;
}

// Lenses and lids stand out of the ground, and Mario on them: a middle and rings of eight, close to the heights of the original's
#define PLATE_LIFT FX(8)                   // the planet has fewer triangles than the original's: it would show through the frames
#define RING8(r, y, h) {0, y, r}, {h, y, h}, {r, y, 0}, {h, y, -h}, {0, y, -r}, {-h, y, -h}, {-r, y, 0}, {-h, y, h}
static const int16_t plate_lens_vertices[9][3] = {{0, 101, 0}, RING8(280, 30, 198)};
static const int16_t plate_bits_vertices[9][3] = {{0, 56, 0}, RING8(250, 0, 177)};
static const int16_t plate_coin_vertices[17][3] = {{0, 140, 0}, RING8(250, 122, 177), RING8(255, 0, 180)};
#define CAP(k, n) {0, 1 + (k), 1 + (n), 0}
#define WALL(k, n) {1 + (k), 9 + (k), 9 + (n), 0}, {1 + (k), 9 + (n), 1 + (n), 0}
static const uint16_t plate_triangles[24][4] = {CAP(0, 1), CAP(1, 2), CAP(2, 3), CAP(3, 4), CAP(4, 5), CAP(5, 6), CAP(6, 7), CAP(7, 0),
    WALL(0, 1), WALL(1, 2), WALL(2, 3), WALL(3, 4), WALL(4, 5), WALL(5, 6), WALL(6, 7), WALL(7, 0)};
static const HoneyColGroup plate_groups[3] = {{{-280, 30, -280}, {280, 101, 280}, 0, 8}, {{-250, 0, -250}, {250, 56, 250}, 0, 8}, {{-255, 0, -255}, {255, 140, 255}, 0, 24}};
static const HoneyColMesh plate_meshes[3] = {{plate_lens_vertices, plate_triangles, &plate_groups[0], 1}, {plate_bits_vertices, plate_triangles, &plate_groups[1], 1}, {plate_coin_vertices, plate_triangles, &plate_groups[2], 1}};
static bool bowser_plate_at(int i, v3* at, v3* up){            // 0 to 5: a lens, from 6 on a lid. false: it is not there
    int lid = i - BOWSER_PLATES;
    if(!bowser_glassy() || (lid >= 0 && (bowser_last() || g_bowser.lids >> lid & 1))) return false;
    *up = lid < 0 ? bowser_plate(i) : bowser_lid(lid);
    *at = v3_add(g_bowser.middle, v3_scale14(*up, PLATE_LIFT + (lid < 0 ? FX(1180) : bowser_lid_coin(lid) ? FX(1200) : FX(1230))));
    return true;
}
static void bowser_solid(v3 mario){
    static const int16_t whole[3] = {256, 256, 256};
    if(!bowser_stage() || !bowser_mario_here()) return;
    v3 above = bowser_mario_up();
    for(int i = 0; i < BOWSER_PLATES + BOWSER_LIDS; i++){
        v3 at, up;
        if(v3_dot14(above, i < BOWSER_PLATES ? bowser_plate(i) : bowser_lid(i - BOWSER_PLATES)) < R14(0.93f)) continue;       // 21 degrees: only the one he is at
        if(!bowser_plate_at(i, &at, &up) || (i < BOWSER_PLATES && g_bowser.broken[i])) continue;
        dyncol_add(&plate_meshes[i < BOWSER_PLATES ? 0 : 1 + bowser_lid_coin(i - BOWSER_PLATES)], at, up, v3_tangent14(V3(N14_ONE, 0, 0), up, V3(0, 0, N14_ONE)), whole, -1, 0, mario, FX(300));          // nobody's: Mario would move along with Bowser
    }
}

// The eight windows of the planet: see-through, drawn after the level. Measured from the original's planet: they reach a little under
// the metal on all sides. A lid lies in the middle of each,
// and as long as it is there the glass has a hole under it
#define PANE_SIDES 24
static void bowser_glass(const CameraView* view){
    static const int16_t reaches[8] = {DEG(35.5), DEG(38.5), DEG(36.5), DEG(34), DEG(33), DEG(34), DEG(36.5), DEG(38.5)};       // from the middle to the metal, every 15 degrees from where an axis is
    if(!bowser_stage() || !bowser_glassy()) return;             // also before he comes, and when he is gone
    v3 eye = v3_sub(g_game.camera.position, g_bowser.middle);
    if(v3_length_exact(eye) > FX(9000)) return;
    uint16_t colour = bowser_second() ? (30 | 24 << 5 | 10 << 10) : (17 | 31 << 5 | 26 << 10);
    const fx high = FX(1242);
    v3 off = g_bowser.middle;
    for(int i = 0; i < BOWSER_LIDS; i++){
        v3 up = bowser_lid(i);
        if(v3_dot14(v3_sub(eye, v3_scale14(up, BOWSER_GROUND)), up) < -FX(700) || !view_sphere_visible(view, v3_add(off, v3_scale14(up, BOWSER_GROUND)), FX(800))) continue;
        v3 x = v3_tangent14(V3(up.x > 0 ? N14_ONE : -N14_ONE, 0, 0), up, V3(0, N14_ONE, 0)), y = v3_cross14(up, x);
        int32_t ring[2][PANE_SIDES][3], inner[8][3];
        bool lid = !bowser_last() && !(g_bowser.lids >> i & 1);
        for(int k = 0; k < PANE_SIDES; k++){
            v2 round = fx_sin_cos(DEG(15) * k);
            for(int r = 0; r < 2; r++){
                if(r == 0 && k % 3) continue;
                v2 out = fx_sin_cos(r ? reaches[k & 7] : lid ? DEG(10.5) : DEG(20));
                v3 way = v3_add(v3_scale14(x, fx_mul(high, round.y)), v3_scale14(y, fx_mul(high, round.x)));
                v3 p = v3_add(off, v3_add(v3_scale14(up, fx_mul(high, out.y)), V3(fx_mul(way.x, out.x), fx_mul(way.y, out.x), fx_mul(way.z, out.x))));
                int32_t* to = r ? ring[1][k] : inner[k / 3];
                to[0] = p.x; to[1] = p.y; to[2] = p.z;
            }
        }
        v3 top = v3_add(off, v3_scale14(up, high));
        for(int k = 0; k < 8; k++){
            int32_t p[5][3];
            const int32_t* q[5] = {inner[k], ring[1][3 * k], ring[1][3 * k + 1], ring[1][3 * k + 2], ring[1][(3 * k + 3) % PANE_SIDES]};
            for(int j = 0; j < 5; j++) memcpy(p[j], q[j], sizeof p[j]);
            gx_fan((const int32_t (*)[3])p, 5, colour, 9, true);
            memcpy(p[1], q[4], sizeof p[1]); memcpy(p[2], inner[(k + 1) & 7], sizeof p[2]);
            gx_fan((const int32_t (*)[3])p, 3, colour, 9, true);
            if(lid) continue;
            p[1][0] = top.x; p[1][1] = top.y; p[1][2] = top.z;
            memcpy(p[0], inner[(k + 1) & 7], sizeof p[0]); memcpy(p[2], inner[k], sizeof p[2]);
            gx_fan((const int32_t (*)[3])p, 3, colour, 9, true);
        }
    }
}

static bool bowser_hidden(const Actor* a){ return (a->state == BOWSER_ROLL && !bowser_boulder()) || a->state == BOWSER_GONE; }

static void bowser_plates_figures(const CameraView* view){
    if(!bowser_stage() || !hazard_near(g_bowser.middle, FX(9000))) return;
    for(int i = 0; i < BOWSER_PLATES + BOWSER_LIDS; i++){
        int lid = i - BOWSER_PLATES;
        v3 at, up;
        if(!bowser_plate_at(i, &at, &up)) continue;
        if(!view_sphere_visible(view, at, FX(400)) || v3_dot14(v3_sub(g_game.camera.position, at), up) < 0) continue;
        Figure* f = extra_figure(lid < 0 ? (g_bowser.broken[i] ? figure_lava_plate : figure_lens_plate) : bowser_lid_coin(lid) ? figure_coin_plate : figure_bit_plate, at, up, v3_tangent14(V3(N14_ONE, 0, 0), up, V3(0, 0, N14_ONE)));
        if(f) extra_figure_show(f);
    }
}

// The shell he rolls in, his waves and his fire; and the plates of the planet
static void bowser_figures(const CameraView* view){
    bowser_plates_figures(view);
    const Actor* a = bowser_here();
    if(!a || a->state < BOWSER_FALLS || a->state >= BOWSER_GONE) return;
    Figure* f;
    if(bowser_boulder() && (a->state == BOWSER_ROLL || (a->state == BOWSER_ROLLSTART && a->timer > 44))){
        fx turn = a->state == BOWSER_ROLL ? g_bowser.turn : 0;
        v3 side = v3_cross14(a->up, a->front), up = v3_rotate_axis14(a->up, side, turn), front = v3_rotate_axis14(a->front, side, turn);
        int size = a->state == BOWSER_ROLL ? 64 : fx_min(64, 4 + (a->timer - 44) * 2);                      // its middle is not where its numbers start
        f = extra_figure(figure_bowser_rock, v3_add(a->position, v3_add(v3_scale14(up, FX(110) * size / 64), v3_scale14(front, FX(11)))), up, front);
        if(f){ f->scale = V3(size, size, size); extra_figure_show(f); }
    } else if(a->state == BOWSER_ROLL){
        v3 side = v3_cross14(a->up, a->front);
        f = extra_figure(figure_bowser_shell, a->position, v3_rotate_axis14(a->up, side, g_bowser.turn), v3_rotate_axis14(a->front, side, g_bowser.turn));
        if(f) extra_figure_show(f);
    }
    int waves = 0, flames = 0;                                 // many of them are made simpler, to leave room for all else
    for(int i = 0; i < BOWSER_WAVES; i++) waves += g_bowser.wave[i].age != 0;
    for(int i = 0; i < BOWSER_FLAMES; i++) flames += g_bowser.flame[i].left > 0;
    for(int i = 0; i < BOWSER_WAVES; i++){
        int age = g_bowser.wave[i].age;
        if(!age) continue;
        fx angle = DEG(0.5f) * age;
        v3 up = g_bowser.wave[i].from;
        f = extra_figure(waves > 1 ? figure_shock_wave_low : figure_shock_wave, v3_add(g_bowser.middle, v3_scale14(up, fx_mul(BOWSER_GROUND, fx_cos(angle)))), up, v3_tangent14(V3(N14_ONE, 0, 0), up, V3(0, N14_ONE, 0)));
        if(!f) continue;
        fx wide = fx_max(64 * fx_mul(BOWSER_GROUND, fx_sin(angle)) / 1290, 1);    // 1290: the model's own radius
        f->scale = V3(wide, wide, 64 * 3 * fx_min(BOWSER_WAVE_TICKS - age + 1, 10) / 10);                      // it rises to three times the model's height, as in the original
        extra_figure_show(f);
        if(age < BOWSER_BOLTS && age % 3){                      // lightning over the ground where he landed: another turn every three ticks
            int size = 64 * (24 + fx_min(age, 24)) / 48;
            v3 way = v3_rotate_axis14(v3_tangent14(V3(N14_ONE, 0, 0), up, V3(0, N14_ONE, 0)), up, DEG(47) * (age / 3 * 5 % 23) % DEG(360));
            f = extra_figure(figure_shock_bolts, v3_add(g_bowser.middle, v3_scale14(up, BOWSER_GROUND + FX(12))), up, way);
            if(f){ f->scale = V3(size, size, fx_max(size * size / 64, 1)); extra_figure_show(f); }
        }
    }
    for(int i = 0; i < BOWSER_FLAMES; i++){
        if(g_bowser.flame[i].left <= 0) continue;
        v3 at = v3_add(g_bowser.middle, v3_scale14(g_bowser.flame[i].up, BOWSER_GROUND + bowser_flame_high(i)));
        if(!view_sphere_visible(view, at, FX(120)) || !(f = extra_figure(flames > 5 ? figure_bowser_flame_low : figure_bowser_flame, at, v3_rotate_axis14(g_bowser.flame[i].up, g_bowser.flame[i].way, DEG(47) * ((g_game.tick / 3 + 5 * i) % 90) % DEG(360)), g_bowser.flame[i].way))) continue;
        int size = 72 + (g_game.tick + i & 4 ? 6 : 0);         // it turns and flickers
        f->scale = V3(size, size, size);
        extra_figure_show(f);
    }
}
