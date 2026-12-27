// Bowser, in domes 2 and 4 and in the Galaxy Reactor. His model and animations come from the disc (tools/bosses.py); how he fights is written anew, to play like the
// original: on the platform he roars and leaps to his planet, and Mario is flung after him. There he drops onto Mario. When he comes down
// on one of the eight glass plates he goes through to the lava and runs about with a burnt tail: a spin tips him onto his shell, another
// one hits him. Three hits. From the first on he makes waves, breathes fire and rolls in his shell; in dome 4 he does so from the start.
// The last fight goes over three planets, two hits on each; after them he leaps to the next one, and Mario is drawn along. On the first he
// rolls in a boulder: a spin at the head that sticks out stops him. On the second the rubbery bulbs that Mario punches at him do. The third
// has glass and lava again. Whoever loses starts at the foot of the stairs, but keeps the planets behind him.
enum { BOWSER_AWAY = 64, BOWSER_ROAR, BOWSER_LEAPSTART, BOWSER_LEAP, BOWSER_FALLS, BOWSER_LANDS, BOWSER_WALK, BOWSER_JUMPSTART, BOWSER_JUMP, BOWSER_DROP, BOWSER_DROPLAND,
       BOWSER_FIRESTART, BOWSER_FIRE, BOWSER_ROLLSTART, BOWSER_ROLL, BOWSER_ROLLEND, BOWSER_BURNSTART, BOWSER_BURN, BOWSER_BURNEND,
       BOWSER_SHELL, BOWSER_HURT, BOWSER_RECOVER, BOWSER_ENDS, BOWSER_GONE };
#define BOWSER_HITS 3
#define BOWSER_ROUND 2                    // hits on each planet of the last fight
#define BOWSER_BALL FX(270)               // middle of the boulder above the ground
#define BOWSER_GROUND FX(1250)            // radius of the planet
#define BOWSER_PLATES 8
#define BOWSER_WAVES 3
#define BOWSER_FLAMES 10
#define BOWSER_HIGH FX(850)               // of his jump
#define BOWSER_JUMP_TICKS 78
static const uint8_t bowser_attacks[][4] = {      // what he does in turn, by the hits he took
    {BOWSER_JUMPSTART, BOWSER_JUMPSTART, BOWSER_FIRESTART, BOWSER_JUMPSTART}, {BOWSER_JUMPSTART, BOWSER_FIRESTART, BOWSER_JUMPSTART, BOWSER_JUMPSTART}, {BOWSER_JUMPSTART, BOWSER_ROLLSTART, BOWSER_JUMPSTART, BOWSER_FIRESTART},
    {BOWSER_JUMPSTART, BOWSER_FIRESTART, BOWSER_JUMPSTART, BOWSER_ROLLSTART}, {BOWSER_ROLLSTART, BOWSER_JUMPSTART, BOWSER_JUMPSTART, BOWSER_FIRESTART}, {BOWSER_ROLLSTART, BOWSER_JUMPSTART, BOWSER_FIRESTART, BOWSER_JUMPSTART},
    {BOWSER_JUMPSTART, BOWSER_ROLLSTART, BOWSER_JUMPSTART, BOWSER_ROLLSTART}, {BOWSER_ROLLSTART, BOWSER_JUMPSTART, BOWSER_ROLLSTART, BOWSER_JUMPSTART},          // the last fight, two for each planet
    {BOWSER_FIRESTART, BOWSER_JUMPSTART, BOWSER_ROLLSTART, BOWSER_JUMPSTART}, {BOWSER_FIRESTART, BOWSER_JUMPSTART, BOWSER_ROLLSTART, BOWSER_ROLLSTART},
    {BOWSER_JUMPSTART, BOWSER_FIRESTART, BOWSER_ROLLSTART, BOWSER_JUMPSTART}, {BOWSER_JUMPSTART, BOWSER_ROLLSTART, BOWSER_JUMPSTART, BOWSER_FIRESTART}};
static EWRAM_BSS struct {
    v3 middle, way;                       // of the planet; where he runs, slides or rolls to
    fx lift, turn;
    int16_t broken[BOWSER_PLATES];        // ticks until the glass is whole again
    uint8_t step, jumps, waves_left, planet;                   // planet: of the last fight, counted from 0
    bool waves;                           // this jump sends out waves instead of breaking glass
    struct { v3 from; int16_t age; } wave[BOWSER_WAVES];       // age: ticks, 0 = none
    struct { v3 up, way; int16_t left; } flame[BOWSER_FLAMES];
} g_bowser;
static uint8_t g_bowser_reached;          // planet of the last fight that Mario came to, kept when he has to start again
static EWRAM_BSS struct { bool on; int16_t t, around, ticks; v3 from, start, bend0, bend1, end, away, land, up; } g_carry;      // Mario on his way from planet to planet

static bool bowser_second(void){ return g_game.stage_index == STAGE_DARKMATTER; }
static bool bowser_last(void){ return g_game.stage_index == STAGE_GALAXYREACTOR; }
static void bowser_reset(void){
    memset(&g_bowser, 0, sizeof g_bowser);
    g_carry.on = false;
    if(g_game.restart_id < 0) g_bowser_reached = 0;
}
static int bowser_planet(void){ return g_bowser.planet; }                                    // where he is
static int bowser_next(const Actor* a){ return bowser_last() ? fx_min(a->health / BOWSER_ROUND, 2) : 0; }      // where he belongs, by the hits he took
static bool bowser_boulder(void){ return bowser_last() && bowser_planet() == 0; }
static bool bowser_bulbs(void){ return bowser_last() && bowser_planet() == 1; }
static bool bowser_glassy(void){ return !bowser_last() || bowser_planet() == 2; }
static int bowser_hurry(const Actor* a){ return bowser_last() ? fx_min(bowser_planet() + a->health % BOWSER_ROUND, 2) : a->health + bowser_second(); }
static v3 bowser_middle(int planet){      // the planets are placed by "places" in galaxies.json
    if(bowser_last()) return planet == 0 ? V3(-FX(73109), FX(124450), FX(41897)) : planet == 1 ? V3(-FX(90609), FX(137150), FX(35397)) : V3(-FX(140609), FX(129950), FX(35397));
    return bowser_second() ? V3(FX(39508), FX(8107), FX(19732)) : V3(-FX(2295), -FX(5913), FX(5589));
}
static v3 bowser_plate(int i){            // the plates lie at the corners of a cube
    const int32_t k = R14(0.57735f);
    return V3(i & 1 ? k : -k, i & 2 ? k : -k, i & 4 ? k : -k);
}
static v3 bowser_mario_up(void){ return v3_direction14(v3_sub(g_game.player.figure.position, g_bowser.middle), g_game.player.up); }
static v3 bowser_to_mario(const Actor* a){ return v3_tangent14(v3_sub(g_game.player.figure.position, a->position), a->up, a->front); }
static bool bowser_mario_here(void){
    v3 d = v3_sub(g_game.player.figure.position, g_bowser.middle);
    return fx_abs(d.x) < FX(2600) && fx_abs(d.y) < FX(2600) && fx_abs(d.z) < FX(2600);
}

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
static void bowser_move(Actor* a, v3 way, fx far){
    v3 up = v3_direction14(v3_add(v3_scale14(a->up, BOWSER_GROUND), v3_scale14(way, far)), a->up);
    g_bowser.way = v3_tangent14(way, up, a->front);
    a->front = v3_tangent14(a->front, up, a->front);
    a->up = up;
}
static bool bowser_anim_over(const Actor* a, int ticks){ return a->timer >= ticks; }
static void bowser_blow(v3 at){           // touching him, or being too close when he comes down
    mario_damage(at, 1);
}
static void bowser_wave(v3 from){
    for(int i = 0; i < BOWSER_WAVES; i++){
        if(g_bowser.wave[i].age) continue;
        g_bowser.wave[i].from = from;
        g_bowser.wave[i].age = 1;
        return;
    }
}
static void bowser_flame(const Actor* a, v3 way){
    for(int i = 0; i < BOWSER_FLAMES; i++){
        if(g_bowser.flame[i].left > 0) continue;
        v3 up = v3_direction14(v3_add(v3_scale14(a->up, BOWSER_GROUND), v3_scale14(way, FX(330))), a->up);
        g_bowser.flame[i].up = up;
        g_bowser.flame[i].way = v3_tangent14(way, up, a->front);
        g_bowser.flame[i].left = 150;
        return;
    }
}
static void bowser_hazards_tick(void){
    v3 from_middle = v3_sub(g_game.player.figure.position, g_bowser.middle);
    for(int i = 0; i < BOWSER_PLATES; i++){
        if(g_bowser.broken[i] <= 0) continue;
        g_bowser.broken[i]--;
        if(g_game.player.on_ground && v3_dot14(bowser_mario_up(), bowser_plate(i)) > R14(0.960f)) bowser_blow(v3_add(g_bowser.middle, v3_scale14(bowser_plate(i), BOWSER_GROUND)));
    }
    for(int i = 0; i < BOWSER_WAVES; i++){                     // runs around the ball to the far side
        if(!g_bowser.wave[i].age) continue;
        int age = ++g_bowser.wave[i].age;
        if(age > 270){ g_bowser.wave[i].age = 0; continue; }
        fx angle = DEG(0.62f) * age;
        fx along = v3_dot14(from_middle, g_bowser.wave[i].from);
        fx side = v3_length_exact(v3_reject14(from_middle, g_bowser.wave[i].from));
        fx out = side - fx_mul(BOWSER_GROUND, fx_sin(angle)), high = along - fx_mul(BOWSER_GROUND, fx_cos(angle));
        if(age > 14 && fx_abs(out) < FX(42) && fx_abs(high) < FX(42)) bowser_blow(v3_sub(g_game.player.figure.position, v3_scale14(g_game.player.front, FX(50))));
    }
    for(int i = 0; i < BOWSER_FLAMES; i++){
        if(g_bowser.flame[i].left <= 0) continue;
        g_bowser.flame[i].left--;
        v3 up = v3_direction14(v3_add(v3_scale14(g_bowser.flame[i].up, BOWSER_GROUND), v3_scale14(g_bowser.flame[i].way, FX(13))), g_bowser.flame[i].up);
        g_bowser.flame[i].way = v3_tangent14(g_bowser.flame[i].way, up, g_bowser.flame[i].way);
        g_bowser.flame[i].up = up;
        v3 at = v3_add(g_bowser.middle, v3_scale14(up, BOWSER_GROUND + FX(60)));
        if(hazard_near(at, FX(60) + C_BODY_RADIUS)){ bowser_blow(at); g_bowser.flame[i].left = 0; }
    }
}

static v3 bowser_chest(const Actor* a, fx high){ return v3_add(a->position, v3_scale14(a->up, high)); }
static bool bowser_spun(const Actor* a, fx reach){ return g_mario.attack_timer > 0 && hazard_near(bowser_chest(a, FX(180)), reach + C_BODY_RADIUS); }
static void bowser_body(Actor* a, fx reach){
    if(!hazard_near(bowser_chest(a, FX(200)), reach + C_BODY_RADIUS)) return;
    if(g_mario.attack_timer > 0){         // a spin does nothing to him here, but it pushes Mario off
        mario_take_off(JUMP_FORCED, v3_add(v3_scale14(g_game.player.up, V16(14)), v3_scale14(bowser_to_mario(a), V16(9))), true);
        g_mario.attack_timer = 0;
        audio_play_effect(SFX_ENEMY_HIT, 3);
    } else bowser_blow(bowser_chest(a, FX(100)));
}
static void bowser_push_mario(const Actor* a){                 // away from him after a spin that worked
    g_mario.attack_timer = 0;
    mario_take_off(JUMP_FORCED, v3_add(v3_scale14(g_game.player.up, V16(16)), v3_scale14(bowser_to_mario(a), V16(7))), true);
    camera_shake(1);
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

static void bowser_attack(Actor* a){
    static const int16_t anims[] = {[BOWSER_JUMPSTART] = ANIM_BOWSER_JUMPSTART, [BOWSER_FIRESTART] = ANIM_BOWSER_FIRESTART, [BOWSER_ROLLSTART] = ANIM_BOWSER_ROLLSTART};
    int next = bowser_attacks[a->health + (bowser_last() ? 2 : bowser_second()) * BOWSER_HITS][g_bowser.step++ & 3];
    g_bowser.waves = false;
    if(next == BOWSER_JUMPSTART && (a->health || bowser_second() || bowser_last())) g_bowser.waves = !(g_bowser.jumps++ & 1);     // every other jump, so there is always one to use
    g_bowser.waves_left = g_bowser.waves && bowser_hurry(a) > 1;
    actor_set_state(a, next, g_bowser.waves ? ANIM_BOWSER_WAVESTART : anims[next]);
    hazard_sound(a->position, SFX_ICEKING_PRE_ATTACK);
}
static int bowser_plate_below(const Actor* a){
    if(!bowser_glassy()) return -1;
    for(int i = 0; i < BOWSER_PLATES; i++)
        if(!g_bowser.broken[i] && v3_dot14(a->up, bowser_plate(i)) > R14(0.921f)) return i;                // 23 degrees; the glass ends at 31
    return -1;
}

static void bowser_ends(Actor* a){
    if(a->timer == 1) audio_play_effect(SFX_ICEKING_DEAD, 5);
    if(a->timer % 24 == 12){ camera_shake(1); hazard_sound(a->position, SFX_ROCK_BREAK); }
    if(a->timer < 150) return;
    audio_play_effect(SFX_BOSS_BUG_EXPLODE, 5);
    v3 up = a->up;
    if(!boss_power_star_appear(a, v3_add(g_bowser.middle, v3_scale14(up, BOWSER_GROUND + FX(150))), FX(9000), true, BOSS_AFTER_BGM)) power_stars_reveal_near(a, FX(9000));
    actor_set_switch_dead(a, FX(9000));
    g_bowser_reached = 0;
    a->flags |= ACTOR_HIDDEN;
    a->state = BOWSER_GONE;
    a->active = 0;
}

static void bowser_think(Actor* a){
    const Player* p = &g_game.player;
    if(a->state == BOWSER_GONE || p->action == MA_DEATH) return;
    int hurry = bowser_hurry(a);
    bool on_planet = bowser_mario_here();

    switch(a->state){                                          // on the platform
    case BOWSER_AWAY:
        actor_turn_toward(a, actor_to_mario(a), DEG(3));
        if(on_planet && p->on_ground) goto falls;
        if(!p->on_ground || v3_length_squared64(v3_sub(p->figure.position, a->position)) > (uint64_t)FX(1500) * FX(1500)) return;
        audio_play_music(MUSIC_MBGM_BOSS_04);
        audio_play_effect(SFX_ICEKING_MEET, 4);
        boss_restart_here(0, 1);
        actor_set_state(a, BOWSER_ROAR, ANIM_BOWSER_ROAR);
        return;
    case BOWSER_ROAR:
        if(a->timer > 90 && a->timer < 170 && a->timer % 10 == 0) camera_shake(1);
        if(a->timer >= 217) actor_set_state(a, BOWSER_LEAPSTART, ANIM_BOWSER_LEAPSTART);
        return;
    case BOWSER_LEAPSTART:
        if(a->timer < 30) return;
        audio_play_effect(SFX_ICEKING_JUMP, 4);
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
        audio_play_music(MUSIC_MBGM_BOSS_04);
        if(bowser_last()) g_bowser_reached = g_bowser.planet;
        a->flags &= ~ACTOR_HIDDEN;                             // comes down in front of Mario, a third of the way around
        a->up = v3_rotate_axis14(bowser_mario_up(), v3_cross14(p->front, bowser_mario_up()), -DEG(55));
        a->up = v3_direction14(a->up, p->up);
        a->front = v3_neg(v3_tangent14(p->front, a->up, p->front));
        g_bowser.lift = FX(1500);
        actor_set_state(a, BOWSER_FALLS, ANIM_BOWSER_DROP);
        break;
    }

    if(!on_planet && a->state < BOWSER_ENDS) return;
    bowser_hazards_tick();
    v3 to = bowser_to_mario(a);
    if(bowser_bulbs() && a->state >= BOWSER_LANDS && a->state <= BOWSER_ROLLEND && a->state != BOWSER_JUMP && a->state != BOWSER_DROP && bowser_bulb_hits(a, FX(210))) goto tipped;
    switch(a->state){
    case BOWSER_FALLS:
        g_bowser.lift = fx_max(g_bowser.lift - FX(30), 0);
        if(g_bowser.lift) break;
        camera_shake(1);
        audio_play_effect(SFX_ICEKING_LAND, 4);
        actor_set_state(a, BOWSER_LANDS, ANIM_BOWSER_LAND);
        break;
    case BOWSER_LANDS:
        if(bowser_anim_over(a, 50)) actor_set_state(a, BOWSER_WALK, ANIM_BOWSER_WALK);
        break;
    case BOWSER_WALK: {
        actor_turn_toward(a, to, DEG(3));
        if(hurry > 1 && a->anim != ANIM_BOWSER_RUN) actor_set_anim(a, ANIM_BOWSER_RUN);
        bowser_move(a, a->front, FX(hurry > 1 ? 8 : 5));
        bowser_body(a, FX(190));
        if(a->timer % (hurry > 1 ? 28 : 40) == 10) hazard_sound(a->position, SFX_BOSS_BUG_CLOSE_FEET);
        if(a->state == BOWSER_WALK && a->timer >= 150 - 25 * hurry && p->on_ground) bowser_attack(a);
        break; }

    case BOWSER_JUMPSTART:
        actor_turn_toward(a, to, DEG(5));
        if(!bowser_anim_over(a, 30)) break;
        audio_play_effect(SFX_ICEKING_JUMP, 3);
        actor_set_state(a, BOWSER_JUMP, g_bowser.waves ? ANIM_BOWSER_WAVEJUMP : ANIM_BOWSER_DROPRISE);
        break;
    case BOWSER_JUMP: {                                        // up and over to where Mario is; waves go off where he stands
        int t = fx_min(a->timer, 40);
        g_bowser.lift = BOWSER_HIGH * t * (80 - t) / 1600;
        if(!g_bowser.waves){
            actor_turn_toward(a, to, DEG(8));
            fx far = v3_length_exact(v3_reject14(v3_sub(p->figure.position, g_bowser.middle), a->up));
            if(a->timer < BOWSER_JUMP_TICKS - 14 && (far > FX(20) || v3_dot14(bowser_mario_up(), a->up) < 0)) bowser_move(a, to, fx_min(far / 8 + FX(2), FX(34 + 3 * hurry)));
        }
        if(a->timer >= (g_bowser.waves ? 50 : BOWSER_JUMP_TICKS)) actor_set_state(a, BOWSER_DROP, ANIM_BOWSER_DROP);
        break; }
    case BOWSER_DROP: {
        g_bowser.lift = fx_max(g_bowser.lift - FX(55), 0);
        if(g_bowser.lift) break;
        camera_shake(1);
        audio_play_effect(SFX_ICEKING_HIP_DROP, 4);
        bowser_crush(a, FX(420));
        if(hazard_near(a->position, FX(300) + C_BODY_RADIUS)) bowser_blow(a->position);
        int plate = g_bowser.waves ? -1 : bowser_plate_below(a);
        if(plate >= 0){                                        // through the glass
            g_bowser.broken[plate] = 1500;
            audio_play_effect(SFX_CRYSTAL_CAGE_S_BREAK, 4);
            actor_set_state(a, BOWSER_BURNSTART, ANIM_BOWSER_BURNSTART);
            break;
        }
        bowser_wave(a->up);
        actor_set_state(a, BOWSER_DROPLAND, g_bowser.waves ? ANIM_BOWSER_WAVELAND : ANIM_BOWSER_DROPLAND);
        break; }
    case BOWSER_DROPLAND:
        if(a->timer > 10) bowser_body(a, FX(190));
        if(a->state != BOWSER_DROPLAND || !bowser_anim_over(a, 55)) break;
        if(g_bowser.waves && g_bowser.waves_left){             // and once more
            g_bowser.waves_left--;
            actor_set_state(a, BOWSER_JUMP, ANIM_BOWSER_WAVEJUMP);
            audio_play_effect(SFX_ICEKING_JUMP, 3);
        } else actor_set_state(a, BOWSER_WALK, ANIM_BOWSER_WALK);
        break;

    case BOWSER_FIRESTART:
        actor_turn_toward(a, to, DEG(4));
        bowser_body(a, FX(190));
        if(bowser_anim_over(a, 72)) actor_set_state(a, BOWSER_FIRE, ANIM_BOWSER_FIRE);
        break;
    case BOWSER_FIRE:
        actor_turn_toward(a, to, DEG(1) + DEG(0.5f) * hurry);
        bowser_body(a, FX(190));
        if(a->timer % (26 - 4 * hurry) == 1){
            bowser_flame(a, a->front);
            hazard_sound(a->position, SFX_PLAYER_FIRE_SHOOT);
        }
        if(bowser_anim_over(a, 130)) actor_set_state(a, BOWSER_WALK, ANIM_BOWSER_WALK);
        break;

    case BOWSER_ROLLSTART:
        actor_turn_toward(a, to, DEG(4));
        g_bowser.lift = FX(245) * fx_clamp(a->timer - 24, 0, 16) / 16;        // curled up he lies around his own middle
        if(!bowser_anim_over(a, 75)) break;
        g_bowser.way = to;
        g_bowser.turn = 0;
        g_bowser.lift = bowser_boulder() ? BOWSER_BALL : 0;
        actor_set_state(a, BOWSER_ROLL, bowser_boulder() ? ANIM_BOWSER_ROLL : -1);
        break;
    case BOWSER_ROLL: {                                        // in his shell, never turning quickly
        a->front = v3_tangent14(g_bowser.way, a->up, a->front);
        actor_turn_toward(a, to, DEG(1.1f));
        fx speed = FX(17 + 2 * hurry);
        bowser_move(a, a->front, speed);
        g_bowser.turn = (g_bowser.turn + DEG(4) + DEG(0.4f) * hurry) % DEG(360);
        if(a->timer % 16 == 0) hazard_sound(a->position, SFX_BOSS_BUG_CLOSE_FEET);
        if(a->timer % 4 == 0) bowser_crush(a, bowser_boulder() ? FX(420) : FX(320));
        if(bowser_boulder()){                                 // a spin at the head stops him, anywhere else it only throws Mario back
            if(hazard_near(a->position, FX(330) + C_BODY_RADIUS) && g_mario.attack_timer > 0 && v3_dot14(to, a->front) > R14(0.45f)){ audio_play_effect(SFX_ROCK_BREAK, 4); goto tipped; }
            if(hazard_near(a->position, FX(255) + C_BODY_RADIUS)) bowser_blow(a->position);
        } else if(hazard_near(bowser_chest(a, FX(220)), FX(200) + C_BODY_RADIUS)) bowser_blow(a->position);
        if(a->timer < (bowser_boulder() ? 420 : 300)) break;
        if(bowser_boulder()) audio_play_effect(SFX_ROCK_BREAK, 4);
        g_bowser.lift = FX(245);
        actor_set_state(a, BOWSER_ROLLEND, ANIM_BOWSER_ROLLEND);
        break; }
    case BOWSER_ROLLEND:                                       // dizzy: in dome 4 that is a chance
        g_bowser.lift = FX(245) * fx_max(40 - a->timer, 0) / 40;
        if(bowser_second() && a->timer > 20 && bowser_spun(a, FX(290))) goto tipped;
        if(bowser_anim_over(a, 120)) actor_set_state(a, BOWSER_WALK, ANIM_BOWSER_WALK);
        break;

    case BOWSER_BURNSTART:
        if(a->timer == 1) audio_play_effect(SFX_ICEKING_DAMAGE, 4);
        g_bowser.lift = FX(4) * fx_max(30 - fx_abs(a->timer - 30), 0);
        if(!bowser_anim_over(a, 60)) break;
        g_bowser.lift = 0;
        a->front = v3_neg(to);
        actor_set_state(a, BOWSER_BURN, ANIM_BOWSER_BURN);
        break;
    case BOWSER_BURN:                                          // runs from Mario at first, then in curves
        if(a->timer % 90 == 1) g_bowser.turn = g_game.tick & 1 ? DEG(1.3f) : -DEG(1.3f);
        a->front = v3_rotate_axis14(a->front, a->up, g_bowser.turn);
        bowser_move(a, a->front, FX(12 + 2 * hurry));
        if(a->timer % 22 == 0) hazard_sound(a->position, SFX_BOSS_BUG_CLOSE_FEET);
        if(bowser_spun(a, FX(290))) goto tipped;
        if(hazard_near(bowser_chest(a, FX(180)), FX(190) + C_BODY_RADIUS)) bowser_blow(a->position);
        if(a->timer >= 600) actor_set_state(a, BOWSER_BURNEND, ANIM_BOWSER_BURNEND);
        break;
    case BOWSER_BURNEND:
        if(bowser_anim_over(a, 120)) actor_set_state(a, BOWSER_WALK, ANIM_BOWSER_WALK);
        break;
    tipped:
        audio_play_effect(SFX_ENEMY_HIT, 4);
        g_bowser.way = v3_neg(to);
        bowser_push_mario(a);
        actor_set_state(a, BOWSER_SHELL, ANIM_BOWSER_DOWN);
        break;
    case BOWSER_SHELL: {                                       // on his back, turning, until the second spin
        int t = a->timer;
        g_bowser.lift = fx_max(g_bowser.lift - FX(12), 0);
        bowser_move(a, g_bowser.way, FX(fx_max(12 - t / 25, 3)));
        a->front = v3_rotate_axis14(a->front, a->up, t < 200 ? DEG(9) : DEG(9) * fx_max(300 - t, 0) / 100);
        if(t == 55) actor_set_anim(a, ANIM_BOWSER_DOWNLAND);
        if(t > 30 && bowser_spun(a, FX(300))){
            a->health++;
            g_bowser.step = g_bowser.jumps = 0;
            audio_play_effect(SFX_ENEMY_DEFEAT, 5);
            audio_play_effect(SFX_ICEKING_DAMAGE, 4);
            collectibles_pop_spread(OBJ_STARBIT, bowser_chest(a, FX(250)), a->up, 8, 60, 50);
            g_bowser.way = v3_neg(to);
            bowser_push_mario(a);
            memset(g_bowser.flame, 0, sizeof g_bowser.flame);
            memset(g_bowser.wave, 0, sizeof g_bowser.wave);
            bool over = a->health >= (bowser_last() ? 3 * BOWSER_ROUND : BOWSER_HITS);
            actor_set_state(a, over ? BOWSER_ENDS : BOWSER_HURT, over ? ANIM_BOWSER_DOWN : -1);
            break;
        }
        if(t >= 320) actor_set_state(a, BOWSER_RECOVER, ANIM_BOWSER_RECOVER);
        break; }
    case BOWSER_HURT:                                          // sent spinning across the planet
        bowser_move(a, g_bowser.way, FX(fx_max(34 - a->timer / 2, 0)));
        a->front = v3_rotate_axis14(a->front, a->up, DEG(16) * fx_max(80 - a->timer, 0) / 80);
        if(a->timer >= 90) actor_set_state(a, BOWSER_RECOVER, ANIM_BOWSER_RECOVER);
        break;
    case BOWSER_RECOVER:
        if(!bowser_anim_over(a, 72)) break;
        audio_play_effect(SFX_ICEKING_ANGRY1, 4);
        if(bowser_next(a) != bowser_planet()){         // enough of this planet
            actor_set_state(a, BOWSER_LEAPSTART, ANIM_BOWSER_LEAPSTART);
            return;
        }
        actor_set_state(a, BOWSER_LANDS, ANIM_BOWSER_LAND);
        break;
    case BOWSER_ENDS:
        if(a->timer == 55) actor_set_anim(a, ANIM_BOWSER_DOWNLAND);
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

// The eight windows of the planet: see-through, drawn after the level
static void bowser_glass(const CameraView* view){
    const Actor* a = bowser_here();
    if(!a || !bowser_glassy()) return;
    v3 eye = v3_sub(g_game.camera.position, g_bowser.middle);
    if(v3_length_exact(eye) > FX(9000)) return;
    uint16_t colour = bowser_second() ? (30 | 24 << 5 | 10 << 10) : (17 | 31 << 5 | 26 << 10);
    for(int i = 0; i < BOWSER_PLATES; i++){
        v3 up = bowser_plate(i), ring[2][9];
        if(g_bowser.broken[i] || v3_dot14(v3_sub(eye, v3_scale14(up, BOWSER_GROUND)), up) < -FX(600) || !view_sphere_visible(view, v3_add(g_bowser.middle, v3_scale14(up, BOWSER_GROUND)), FX(700))) continue;
        v3 x = v3_tangent14(V3(N14_ONE, 0, 0), up, V3(0, N14_ONE, 0)), y = v3_cross14(up, x), top = v3_add(g_bowser.middle, v3_scale14(up, FX(1246)));
        for(int r = 0; r < 2; r++){
            v2 out = fx_sin_cos(r ? DEG(32) : DEG(17));
            for(int k = 0; k <= 8; k++){
                v2 round = fx_sin_cos(DEG(45) * (k & 7));
                v3 way = v3_add(v3_scale14(x, fx_mul(FX(1246), round.y)), v3_scale14(y, fx_mul(FX(1246), round.x)));
                ring[r][k] = v3_add(g_bowser.middle, v3_add(v3_scale14(up, fx_mul(FX(1246), out.y)), V3(fx_mul(way.x, out.x), fx_mul(way.y, out.x), fx_mul(way.z, out.x))));
            }
        }
        for(int k = 0; k < 8; k++){
            int32_t p[4][3];
            const v3* q[4] = {&ring[0][k], &ring[1][k], &ring[1][k + 1], &ring[0][k + 1]};
            for(int j = 0; j < 4; j++){ p[j][0] = q[j]->x; p[j][1] = q[j]->y; p[j][2] = q[j]->z; }
            gx_fan((const int32_t (*)[3])p, 4, colour, 9, true);
            p[1][0] = p[3][0]; p[1][1] = p[3][1]; p[1][2] = p[3][2];
            p[2][0] = top.x; p[2][1] = top.y; p[2][2] = top.z;
            gx_fan((const int32_t (*)[3])p, 3, colour, 9, true);
        }
    }
}

static bool bowser_hidden(const Actor* a){ return (a->state == BOWSER_ROLL && !bowser_boulder()) || a->state == BOWSER_GONE || (a->state == BOWSER_HURT && a->timer & 4); }

// The shell he rolls in, the broken plates, his waves and his fire
static void bowser_figures(const CameraView* view){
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
        f = extra_figure(figure_bowser_shell, bowser_chest(a, FX(235)), v3_rotate_axis14(a->up, side, g_bowser.turn), v3_rotate_axis14(a->front, side, g_bowser.turn));
        if(f) extra_figure_show(f);
    }
    for(int i = 0; i < BOWSER_PLATES; i++){
        if(!g_bowser.broken[i]) continue;
        v3 up = bowser_plate(i), at = v3_add(g_bowser.middle, v3_scale14(up, BOWSER_GROUND - FX(20)));
        if(!view_sphere_visible(view, at, FX(400)) || v3_dot14(v3_sub(g_game.camera.position, at), up) < 0) continue;
        f = extra_figure(figure_lava_plate, at, up, v3_tangent14(V3(N14_ONE, 0, 0), up, V3(0, N14_ONE, 0)));
        if(f) extra_figure_show(f);
    }
    for(int i = 0; i < BOWSER_WAVES; i++){
        int age = g_bowser.wave[i].age;
        if(!age) continue;
        fx angle = DEG(0.62f) * age;
        v3 up = g_bowser.wave[i].from;
        f = extra_figure(figure_shock_wave, v3_add(g_bowser.middle, v3_scale14(up, fx_mul(BOWSER_GROUND, fx_cos(angle)))), up, v3_tangent14(V3(N14_ONE, 0, 0), up, V3(0, N14_ONE, 0)));
        if(!f) continue;
        fx wide = fx_max(64 * fx_mul(FX(0.985f), fx_sin(angle)) >> 8, 1);
        f->scale = V3(wide, wide, 96);
        extra_figure_show(f);
    }
    for(int i = 0; i < BOWSER_FLAMES; i++){
        if(g_bowser.flame[i].left <= 0) continue;
        v3 at = v3_add(g_bowser.middle, v3_scale14(g_bowser.flame[i].up, BOWSER_GROUND + FX(60)));
        if(!view_sphere_visible(view, at, FX(120)) || !(f = extra_figure(figure_bowser_flame, at, v3_rotate_axis14(g_bowser.flame[i].up, g_bowser.flame[i].way, DEG(47) * ((g_game.tick / 3 + 5 * i) % 90) % DEG(360)), g_bowser.flame[i].way))) continue;
        int size = 72 + (g_game.tick + i & 4 ? 6 : 0);         // it turns and flickers
        f->scale = V3(size, size, size);
        extra_figure_show(f);
    }
}
