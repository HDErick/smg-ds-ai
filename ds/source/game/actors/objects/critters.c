// Enemies of the new galaxies that the engine did not have. What they do and their numbers are the original's, in one table:
// they wait, walk about at home, see Mario, go after him, lie there for a while when hit, or are gone.
enum { CR_WAIT = 64, CR_WALK, CR_FIND, CR_CHASE, CR_STUNNED, CR_RISE, CR_AWAY, CR_FLAT, CR_STRIKE, CR_HOP, CR_HOPPED, CR_TIRED, CR_GUARD, CR_HIDDEN };
enum {
    CF_STOMP_KILLS = 1, CF_SPIN_KILLS = 2, CF_STOMP_STUNS = 4, CF_SPIN_STUNS = 8, CF_SPIN_PUSHES = 16,
    CF_HARMLESS = 32,                    // pushes Mario away, but does not hurt
    CF_HOPS = 64, CF_FLOATS = 128, CF_FLEES = 256, CF_SPIKES = 512,     // SPIKES: a stomp hurts
    CF_ROLLS = 1024, CF_STUNNED_DIES = 2048, CF_FLAME = 4096, CF_SPRING = 8192, CF_THROWS = 16384, CF_SHOCKS = 32768,
    CF_SHY = 65536,                      // stands still and hides its face while Mario looks at it
};
#define BOO_ROW (OBJ_PUFFER - OBJ_KARON + 1)
typedef struct {
    uint8_t radius, height;              // of the body, and how high its middle is
    uint16_t sight, reach;               // sees Mario, and gives up
    uint8_t turn, walk, run, friction;   // degrees; hundredths of a unit per tick; hundredths kept
    int8_t c_wait, c_walk, c_find, c_chase, c_spin, c_stomp, c_rise, c_strike;       // clips, -1: none
    uint16_t lies;
    uint32_t flags;
    uint8_t bits, coins;                 // what it leaves
    int16_t s_find, s_spin, s_stomp, s_run;
} Critter;
#define C(m, a, b, c, d, e, f, g, h) ANIM_##m##_##a, ANIM_##m##_##b, ANIM_##m##_##c, ANIM_##m##_##d, ANIM_##m##_##e, ANIM_##m##_##f, ANIM_##m##_##g, ANIM_##m##_##h
static const Critter critters[] = {
    [OBJ_KARON - OBJ_KARON] = {90, 90, 700, 1200, 2, 12, 25, 95, C(KARON, WAIT, WALK, SEARCH, PURSUE, SPINBREAK, STEPBREAK, RECOVERY, ATTACK), 300, CF_STOMP_STUNS | CF_SPIN_STUNS, 3, 0, SE_EV_KARON_FIND, SE_EM_KARON_BROKEN, SE_EM_KARON_BROKEN, 0},
    [OBJ_KANINA - OBJ_KARON] = {90, 60, 1000, 2000, 6, 0, 75, 93, C(KANINA, WAIT, WALK, SEARCH, RUN, DOWN, FLAT, WAIT, ATTACK), 0, CF_STOMP_KILLS | CF_SPIN_KILLS | CF_FLEES, 5, 0, SE_EV_KANINA_FIND, 0, SE_EM_STOMPED_S, SE_EM_LV_KANINA_AWAY},
    [OBJ_KANINARED - OBJ_KARON] = {90, 60, 1000, 2000, 6, 0, 120, 93, C(KANINARED, WAIT, WALK, SEARCH, RUN, DOWN, FLAT, WAIT, ATTACK), 0, CF_STOMP_KILLS | CF_SPIN_KILLS | CF_FLEES, 0, 5, SE_EV_KANINA_FIND, 0, SE_EM_STOMPED_S, SE_EM_LV_KANINA_AWAY},
    [OBJ_JUMPSPIDER - OBJ_KARON] = {80, 60, 1000, 1000, 3, 0, 0, 98, C(JUMPSPIDER, WAIT, WAIT, READY, JUMP, OVER, PRESS, UP, HIT), 240, CF_STOMP_KILLS | CF_SPIN_STUNS | CF_STUNNED_DIES | CF_HOPS, 0, 1, SE_EV_JUMPSPIDER_FIND, SE_EM_JUMPSPIDER_STEP, SE_EM_STOMPED_S, 0},
    [OBJ_MECHAKOOPA - OBJ_KARON] = {85, 80, 900, 1300, 2, 40, 130, 80, C(MECHAKOOPA, WAIT, WALK, FIND, PURSUE, SPINHIT, TRAMPLE, JUMP, FIRE), 185, CF_STOMP_STUNS | CF_SPIN_STUNS | CF_STUNNED_DIES | CF_FLAME, 0, 1, SE_EM_MKOOPAMINI_JUMP, SE_EM_MKOOPAMINI_SPIN_HIT, SE_EM_MKOOPAMINI_TRAMPLE, 0},
    [OBJ_TOPSPIKE - OBJ_KARON] = {90, 70, 1100, 2000, 6, 0, 40, 97, C(TOPSPIKE, WAIT, WAIT, SIGN, PURSUE, DAMAGE, DAMAGE, WAIT, TIRED), 60, CF_SPIN_PUSHES | CF_HARMLESS | CF_SPIKES, 3, 0, SE_EM_BEGOMAN_PRE_PURSUE, SE_EM_BEGOMAN_COLLI, SE_EM_BEGOMAN_COLLI, SE_EM_LV_BEGOMAN_PURSUE},
    [OBJ_TOPSPRING - OBJ_KARON] = {90, 70, 1100, 2000, 6, 0, 40, 97, C(TOPSPRING, WAIT, WAIT, SIGN, PURSUE, DAMAGE, TRAMPLE, WAIT, TIRED), 60, CF_SPIN_PUSHES | CF_HARMLESS | CF_SPRING, 3, 0, SE_EM_BEGOMAN_PRE_PURSUE, SE_EM_BEGOMAN_COLLI, SE_EM_BEGOMAN_TRAMPLE, SE_EM_LV_BEGOMAN_PURSUE},
    [OBJ_FLAMEKIN - OBJ_KARON] = {70, 60, 1000, 3000, 4, 0, 45, 96, C(FLAMEKIN, WAIT, WAIT, START, DASH, DAMAGE, FLAT, WAIT, ATTACK), 0, CF_STOMP_KILLS | CF_SPIN_KILLS | CF_FLOATS, 0, 1, SE_EM_MERAMERA_FIND, SE_EM_MERAMERA_SMOKE, SE_EM_MERAMERA_STOMPED, SE_EM_LV_MERAMERA_CHASE},
    [OBJ_FROSTKIN - OBJ_KARON] = {70, 60, 1000, 3000, 4, 0, 45, 96, C(FROSTKIN, WAIT, WAIT, START, DASH, DAMAGE, FLAT, WAIT, ATTACK), 0, CF_STOMP_KILLS | CF_SPIN_KILLS | CF_FLOATS, 0, 1, SE_EM_ICEMERA_POWER_UP, SE_EM_MERAMERA_SMOKE, SE_EM_MERAMERA_STOMPED, SE_EM_LV_ICEMERA_CHASE},
    [OBJ_SAMBOHEAD - OBJ_KARON] = {65, 60, 1000, 1400, 4, 0, 60, 93, C(SAMBOHEAD, WAIT, WAIT, FIND, RUN, DOWN, FLAT, WAIT, WAIT), 0, CF_STOMP_KILLS | CF_SPIN_KILLS, 0, 1, SE_EM_SAMBOHEAD_ATTACK, 0, SE_EM_STOMPED_S, 0},
    [OBJ_SLEEPCAT - OBJ_KARON] = {125, 110, 800, 1100, 4, 25, 50, 95, C(SLEEPCAT, WAIT, WALK, SEARCH, RUN, SWOON, SWOON, RECOVER, THROW), 180, CF_SPIN_STUNS | CF_STOMP_STUNS | CF_HARMLESS, 5, 0, SE_EV_POIHANA_FIND, SE_EV_POIHANA_SWOON, SE_EV_POIHANA_TRAMPLE, 0},
    [OBJ_URCHIN - OBJ_KARON] = {110, 100, 1500, 2200, 8, 0, 14, 97, C(URCHIN, ROLL, ROLL, ROLL, ROLL, ROLL, ROLL, ROLL, ATTACK), 0, CF_SPIN_PUSHES | CF_SPIKES | CF_ROLLS, 6, 0, SE_EM_UNIZO_NEEDLE, SE_EM_LV_UNIZO_COLLISION, SE_EM_UNIZO_STICK, 0},
    [OBJ_WRENCHMOLE - OBJ_KARON] = {90, 70, 2000, 2200, 5, 0, 0, 90, C(WRENCHMOLE, WAIT, WAIT, APPEAR, WAIT, SWOON, FLAT, HIDE, THROW), 200, CF_STOMP_KILLS | CF_SPIN_KILLS | CF_THROWS, 0, 1, SE_EM_MOGU_APPEAR, 0, SE_EM_STOMPED_S, 0},
    [OBJ_JELLYFISH - OBJ_KARON] = {90, 0, 1000, 1500, 2, 0, 0, 95, C(JELLYFISH, WAIT, WAIT, WAIT, WAIT, DOWN, DOWN, WAIT, ATTACK), 0, CF_SPIN_KILLS | CF_FLOATS | CF_SPIKES | CF_SHOCKS, 3, 0, 0, SE_EM_JELLYFISH_HIT_PUNCH, 0, 0},
    [OBJ_JELLYSPARK - OBJ_KARON] = {110, 0, 1000, 1500, 2, 0, 0, 95, C(JELLYSPARK, WAIT, WAIT, WAIT, WAIT, DOWN, DOWN, WAIT, ATTACK), 0, CF_FLOATS | CF_SPIKES | CF_SHOCKS, 3, 0, 0, SE_EM_JELLYELEC_DEAD, 0, SE_EM_LV_JELLYELEC_ATTACK},
    [OBJ_WATERBOO - OBJ_KARON] = {80, 0, 800, 1200, 2, 0, 12, 90, C(WATERBOO, WAIT, WAIT, REACTION, WAIT, REACTION, REACTION, WAIT, HIT), 0, CF_FLOATS | CF_SPIKES, 3, 0, SE_EV_TERESA_LAUGH, 0, 0, SE_EM_LV_TERESA_MOVE},
    [BOO_ROW] = {80, 40, 900, 1500, 3, 0, 14, 93, C(BOO, WAIT, WAIT, LAUGH, CHASE, DRIFT, DRIFT, WAIT, ATTACK), 0, CF_FLOATS | CF_SPIKES | CF_SPIN_PUSHES | CF_SHY, 3, 0, SE_EV_TERESA_LAUGH, SE_EM_TERESA_TORNADE, 0, SE_EM_LV_TERESA_MOVE},
    [OBJ_PUFFER - OBJ_KARON] = {90, 0, 1200, 2200, 3, 0, 22, 96, C(PUFFER, ATTACK, ATTACK, APPEAR, ATTACK, END, END, END, ATTACK), 0, CF_FLOATS | CF_SPIN_KILLS | CF_SPIKES, 3, 0, 0, 0, 0, 0},
};
#undef C
static bool critter_is(const Actor* a){ return (a->type >= OBJ_KARON && a->type <= OBJ_PUFFER) || a->type == OBJ_BOO; }
static inline const Critter* critter(const Actor* a){ return &critters[a->type == OBJ_BOO ? BOO_ROW : a->type - OBJ_KARON]; }

// Flames and explosions of their own: each lasts a few ticks, flies and gets smaller
#define BURSTS 12
static struct { v3 at, velocity, up; uint8_t left, life; int16_t scale; } g_bursts[BURSTS] EWRAM_BSS;
static void burst_from(v3 at, v3 velocity, v3 up, int scale, int ticks){
    int k = 0;
    for(int i = 1; i < BURSTS; i++) if(g_bursts[i].left < g_bursts[k].left) k = i;
    g_bursts[k].at = at; g_bursts[k].velocity = velocity; g_bursts[k].up = up;
    g_bursts[k].scale = (int16_t)scale; g_bursts[k].left = g_bursts[k].life = (uint8_t)ticks;
}
static void puffs_tick(void);
static void puffs_reset(void);
static void bursts_tick(void){
    puffs_tick();
    for(int i = 0; i < BURSTS; i++) if(g_bursts[i].left){
        g_bursts[i].left--;
        g_bursts[i].at = v3_add(g_bursts[i].at, V3(g_bursts[i].velocity.x >> 8, g_bursts[i].velocity.y >> 8, g_bursts[i].velocity.z >> 8));
    }
}
static void bursts_show(void){                                 // from fires.c, with the other fires
    for(int i = 0; i < BURSTS; i++) if(g_bursts[i].left)
        fire_at(FIRE_BALL, g_bursts[i].at, g_bursts[i].velocity, g_bursts[i].up, v3_tangent14(g_bursts[i].velocity, g_bursts[i].up, g_game.player.front), g_bursts[i].scale * (g_bursts[i].left + 6) / (g_bursts[i].life + 6));
}

static void critter_state(Actor* a, int state, int clip){ actor_set_state(a, state, clip >= 0 ? clip : a->anim); }
static void critter_gone(Actor* a, bool coins){
    const Critter* c = critter(a);
    v3 at = v3_add(a->position, v3_scale14(a->up, FX(40)));
    int bits = c->bits + (coins || c->coins ? 0 : 1), money = c->coins + (coins && !c->coins ? 1 : 0);
    if(coins ? !money : bits) collectibles_pop(OBJ_STARBIT, at, a->up, bits);
    else if(money) collectibles_pop(OBJ_COIN, at, a->up, money > 1 ? 1 : money);
    sound_play(SE_EM_EXPLODE_S, a->position);
    actor_defeat(a, false);
}
static void critter_blown(Actor* a){                          // a spin sends it off
    const Critter* c = critter(a);
    v3 away = v3_tangent14(v3_neg(actor_to_mario(a)), a->up, v3_neg(a->front));
    a->velocity = v3_add(v3_scale14(away, V16(25)), v3_scale14(a->up, V16(25)));
    a->flags &= ~ACTOR_ON_GROUND;
    a->front = v3_neg(away);
    if(c->s_spin) sound_play(c->s_spin, a->position);
    audio_play_effect(SFX_ENEMY_HIT, 3);
    critter_state(a, CR_AWAY, c->c_spin);
}
static void critter_push_mario(Actor* a, fx strength){         // apart from each other, without harm
    Player* p = &g_game.player;
    v3 away = v3_tangent14(actor_to_mario(a), p->up, p->front);
    if(p->action != MA_DEATH && !g_mario_held) mario_take_off(JUMP_FORCED, v3_add(v3_scale14(away, strength), v3_scale14(p->up, V16(12))), true);
    a->velocity = v3_scale14(away, -strength);
}
static void critter_stun(Actor* a, int clip, int sound, bool pushed){
    if(sound) sound_play(sound, a->position);
    if(pushed){
        v3 away = v3_tangent14(v3_neg(actor_to_mario(a)), a->up, v3_neg(a->front));
        a->velocity = v3_add(v3_scale14(away, V16(14)), v3_scale14(a->up, V16(10)));
        a->flags &= ~ACTOR_ON_GROUND;
    }
    critter_state(a, CR_STUNNED, clip);
}

static void critter_init(Actor* a, const StageObject* o){
    const Critter* c = critter(a);
    a->radius = FX(c->radius) * (o ? o->scale[0] : 256) / 256;
    a->target = a->front;
    a->value = 0;
    a->health = 0;
    if(c->flags & (CF_THROWS | CF_ROLLS) || a->type == OBJ_SAMBOHEAD) a->args[2] = 0;
    actor_set_state(a, c->flags & CF_THROWS ? CR_HIDDEN : CR_WAIT, c->c_wait);
}
static bool critter_hidden(const Actor* a){ return a->state == CR_HIDDEN || (a->state == CR_STUNNED && critter(a)->lies && a->timer > critter(a)->lies - 60 && a->timer & 4 && a->type == OBJ_KARON); }

// What a touch does. Returns whether that was the end of what it was doing
static bool critter_touched(Actor* a){
    const Critter* c = critter(a);
    Player* p = &g_game.player;
    if(a->health){ a->health--; return false; }
    int contact = actor_mario_contact(a, FX(60));
    if(contact == CONTACT_NONE) return false;
    if(contact == CONTACT_STAR){ critter_blown(a); return true; }
    bool stunned = a->state == CR_STUNNED;
    if(stunned && !(c->flags & (CF_STUNNED_DIES | CF_SPRING))) return false;
    if(contact == CONTACT_TRAMPLE || contact == CONTACT_HIPDROP){
        if(c->flags & CF_SPRING){                              // its button throws Mario up
            mario_take_off(JUMP_FORCED, v3_scale14(p->up, V16(contact == CONTACT_HIPDROP ? 48 : 40)), true);
            a->health = 20;
            critter_stun(a, c->c_stomp, c->s_stomp, false);
            return true;
        }
        if(!(c->flags & CF_SPIKES)){
            if(contact == CONTACT_TRAMPLE) mario_stomp_bounce(g_game.keys.held & KEY_A);
            if(c->flags & CF_STOMP_KILLS || (stunned && c->flags & CF_STUNNED_DIES)){
                sound_play(c->s_stomp ? c->s_stomp : SE_EM_STOMPED_S, a->position);
                a->velocity = V3(0, 0, 0);
                critter_state(a, CR_FLAT, c->c_stomp);
            } else { a->health = 16; critter_stun(a, c->c_stomp, c->s_stomp, false); }
            return true;
        }
    }
    if(contact == CONTACT_SPIN){
        mario_spin_hop();
        if(c->flags & CF_SPIN_KILLS || (stunned && c->flags & CF_STUNNED_DIES)){
            // crabs keep their claws up: only from behind, or while they run
            if(c->flags & CF_FLEES && a->state != CR_CHASE && v3_dot14(v3_direction14(v3_reject14(actor_to_mario(a), a->up), a->front), a->front) > R14(0.5f)){
                sound_play(SE_EM_KANINA_GUARD, a->position);
                a->velocity = v3_scale14(a->front, V16(-12));
                a->health = 20;
                critter_state(a, CR_GUARD, a->type == OBJ_KANINA ? ANIM_KANINA_GUARD : ANIM_KANINARED_GUARD);
            } else critter_blown(a);
            return true;
        }
        if(c->flags & CF_SPIN_STUNS){ a->health = 24; critter_stun(a, c->c_spin, c->s_spin, true); return true; }
        if(c->flags & CF_SPIN_PUSHES){
            v3 away = v3_tangent14(v3_neg(actor_to_mario(a)), a->up, v3_neg(a->front));
            a->velocity = v3_scale14(away, V16(c->flags & CF_ROLLS ? 12 : 22));
            a->health = 20;
            sound_play(c->s_spin, a->position);
            critter_state(a, CR_TIRED, c->c_spin);
            if(c->flags & CF_ROLLS && ++a->value >= 3) critter_blown(a);
            return true;
        }
        if(!(c->flags & CF_SPIKES)) return false;
    }
    if(p->action == MA_HIPDROP && !(c->flags & CF_SPIKES)) return false;
    if(c->flags & CF_HARMLESS && !(contact == CONTACT_TRAMPLE && c->flags & CF_SPIKES)){
        critter_push_mario(a, V16(a->type == OBJ_SLEEPCAT ? 22 : 14));
        sound_play(a->type == OBJ_SLEEPCAT ? SE_PM_HELI_JUMP : SE_EM_BEGOMAN_KNOCK_SUCCESS, a->position);
        a->health = 40;
        critter_state(a, a->type == OBJ_SLEEPCAT ? CR_STRIKE : CR_TIRED, c->c_strike);
        return true;
    }
    if(stunned) return false;
    if(a->type == OBJ_FLAMEKIN) mario_receive_enemy_attack_fire(a->position); else actor_hurt_mario(a, 1);
    a->health = 60;
    if(!(c->flags & (CF_HOPS | CF_THROWS | CF_ROLLS))) critter_state(a, CR_STRIKE, c->c_strike);
    return true;
}

#define WRENCHES 4
static struct { v3 at, velocity, up; int left; const uint8_t* model; int clip; } g_thrown[WRENCHES] EWRAM_BSS;
static void critter_throw(v3 at, v3 velocity, v3 up, const uint8_t* model, int left){
    for(int i = 0; i < WRENCHES; i++) if(g_thrown[i].left <= 0){
        g_thrown[i].at = at; g_thrown[i].velocity = velocity; g_thrown[i].up = up; g_thrown[i].model = model; g_thrown[i].left = left;
        return;
    }
}
static void thrown_tick(void){
    bursts_tick();
    for(int i = 0; i < WRENCHES; i++){
        if(g_thrown[i].left <= 0) continue;
        g_thrown[i].left--;
        v3 next = v3_add(g_thrown[i].at, V3(g_thrown[i].velocity.x >> 8, g_thrown[i].velocity.y >> 8, g_thrown[i].velocity.z >> 8));
        RayHit hit;
        if(collision_ray(g_thrown[i].at, next, &hit, 0)){
            g_thrown[i].left = 0;
            sound_play(SE_EM_MOGU_SPANA_BREAK, next);
            continue;
        }
        g_thrown[i].at = next;
        sound_hold(SE_EM_LV_MOGU_SPANA_FLY, next, 256, 128);
        if(v3_length_squared64(v3_sub(mario_centre(), next)) < (uint64_t)FX(110) * FX(110)){
            g_thrown[i].left = 0;
            if(!g_mario.attack_timer) mario_damage(next, 1);
        }
    }
}

static void critter_think(Actor* a){
    const Critter* c = critter(a);
    Player* p = &g_game.player;
    bool floats = c->flags & CF_FLOATS;
    if(a->timer > 30000) a->timer = 30000;
    switch(a->state){
    case CR_WAIT: case CR_WALK: {
        if(c->sight && !(c->flags & CF_SHOCKS) && p->action != MA_DEATH && actor_mario_within(a, FX(c->sight)) &&
           (c->flags & (CF_FLOATS | CF_HOPS | CF_ROLLS) || actor_sees_mario(a, FX(c->sight), DEG(80), DEG(60)))){
            if(c->s_find) sound_play(c->s_find, a->position);
            critter_state(a, CR_FIND, c->c_find);
            break;
        }
        v3 from_home = v3_sub(a->home, a->position);
        if(a->state == CR_WALK){
            if(floats) break;
            actor_turn_toward(a, a->target, DEG(c->turn));
            if((a->timer & 7) != 0 || actor_floor_ahead(a, FX(110))) actor_push_forward(a, c->walk * 256 / 100);
            else a->target = v3_tangent14(from_home, a->up, v3_neg(a->front));
            if(a->timer >= 180) critter_state(a, CR_WAIT, c->c_wait);
        } else if(c->walk && a->timer >= 120){
            v3 way = v3_rotate_axis14(a->front, a->up, (fx)((g_game.tick * 7919u + (uint32_t)actor_index(a) * 331u) % (uint32_t)FX_TAU));
            a->target = v3_length_exact(from_home) > FX(500) ? v3_tangent14(from_home, a->up, a->front) : way;
            critter_state(a, CR_WALK, c->c_walk);
        }
        break; }
    case CR_FIND:
        actor_turn_toward(a, actor_to_mario(a), DEG(c->turn));
        if(c->flags & CF_HOPS ? actor_anim_done(a) : a->timer >= 40) critter_state(a, c->flags & CF_HOPS ? CR_HOP : CR_CHASE, c->c_chase);
        if(a->state == CR_HOP){
            a->velocity = v3_scale14(a->up, V16(22));
            a->flags &= ~ACTOR_ON_GROUND;
            sound_play(SE_EM_JUMPSPIDER_JUMP, a->position);
        }
        break;
    case CR_HOP:                                               // towards Mario, in the air
        actor_turn_toward(a, actor_to_mario(a), DEG(1));
        if(a->timer < 30) a->velocity = v3_add(a->velocity, v3_scale14(a->front, V16(0.45f)));
        if(a->timer > 4 && a->flags & ACTOR_ON_GROUND){
            sound_play(SE_EM_JUMPSPIDER_LAND, a->position);
            a->velocity = V3(0, 0, 0);
            critter_state(a, CR_HOPPED, ANIM_JUMPSPIDER_LAND);
        }
        break;
    case CR_HOPPED:
        if(actor_anim_done(a)) critter_state(a, actor_mario_within(a, FX(1000)) ? CR_FIND : CR_WAIT, actor_mario_within(a, FX(1000)) ? c->c_find : c->c_wait);
        break;
    case CR_CHASE: {
        v3 to = actor_to_mario(a);
        if(p->action == MA_DEATH || !actor_mario_within(a, FX(c->reach)) || v3_length_exact(v3_sub(a->position, a->home)) > FX(c->reach) + FX(800)){ critter_state(a, CR_WAIT, c->c_wait); break; }
        if(c->s_run) sound_hold(c->s_run, a->position, 256, 128);
        if(c->flags & CF_FLEES){                               // crabs run sideways, away from Mario
            v3 side = v3_cross14(a->up, a->front);
            if(v3_dot14(side, v3_direction14(to, side)) > 0) side = v3_neg(side);
            actor_turn_toward(a, v3_tangent14(v3_rotate_axis14(v3_direction14(to, a->front), a->up, DEG(70)), a->up, a->front), DEG(c->turn));
            if((a->timer & 7) || actor_floor_ahead(a, 0)) a->velocity = v3_add(a->velocity, v3_scale14(side, c->run * 256 / 100));
            actor_bounce_wall(a, FX(100), R14(0.8f));
            if(a->timer % 200 == 199) critter_state(a, CR_GUARD, c->c_wait);
            break;
        }
        if(c->flags & CF_SHY && v3_dot14(p->front, v3_direction14(v3_neg(to), p->front)) > R14(0.4f)){          // seen
            if(a->anim != ANIM_BOO_SHY){ sound_play(SE_EM_TERESA_STOP, a->position); actor_set_anim(a, ANIM_BOO_SHY); }
            a->velocity = v3_scale14(a->velocity, R14(0.8f));
            actor_turn_toward(a, to, DEG(c->turn));
            break;
        }
        if(c->flags & CF_SHY && a->anim != ANIM_BOO_CHASE) actor_set_anim(a, ANIM_BOO_CHASE);
        if(floats){
            v3 way = v3_direction14(v3_sub(mario_centre(), a->position), a->front);
            a->velocity = v3_add(a->velocity, v3_scale14(way, c->run * 256 / 100));
            actor_turn_toward(a, to, DEG(c->turn));
            break;
        }
        if(c->flags & CF_THROWS){
            actor_turn_toward(a, to, DEG(c->turn));
            if(a->timer >= 120) critter_state(a, CR_STRIKE, c->c_strike);
            break;
        }
        fx off = actor_turn_toward(a, to, DEG(c->turn));
        if(c->flags & CF_FLAME && a->timer > 100 && actor_mario_within(a, FX(600)) && off < DEG(25)){ critter_state(a, CR_STRIKE, c->c_strike); break; }
        if((a->timer & 7) || actor_floor_ahead(a, FX(130)) || c->flags & (CF_ROLLS | CF_SPIN_PUSHES)) actor_push_forward(a, c->run * 256 / 100);
        if(c->flags & CF_HARMLESS && c->flags & CF_SPIN_PUSHES && a->timer > 150){ sound_play(SE_EM_BEGOMAN_ROT_STOP, a->position); critter_state(a, CR_TIRED, c->c_strike); }
        break; }
    case CR_STRIKE:
        if(c->flags & CF_FLAME){                               // a breath of fire, like the bigger one's
            if(a->timer > 12 && a->timer < 80){
                sound_hold(SE_EM_LV_MKOOPAMINI_FIRE, a->position, 256, 128);
                v3 mouth = v3_add(a->position, v3_add(v3_scale14(a->front, FX(90)), v3_scale14(a->up, FX(85))));
                if(a->timer % 4 == 0) burst_from(mouth, v3_scale14(a->front, V16(14)), a->up, 40, 26);
                v3 to = v3_sub(mario_centre(), mouth);
                fx along = v3_dot14(to, a->front);
                if(along > 0 && along < FX(420) && v3_length_exact(v3_sub(to, v3_scale14(a->front, along))) < FX(110)) mario_receive_enemy_attack_fire(a->position);
            }
            if(a->timer >= 100) critter_state(a, CR_CHASE, c->c_chase);
            break;
        }
        if(c->flags & CF_THROWS){
            actor_turn_toward(a, actor_to_mario(a), DEG(3));
            if(a->timer == 47){
                v3 from = v3_add(a->position, v3_scale14(a->up, FX(110)));
                critter_throw(from, v3_scale14(v3_direction14(v3_sub(mario_centre(), from), a->front), V16(15)), a->up, figure_wrench, 160);
                sound_play(SE_EM_MOGU_THROW, a->position);
            }
            if(a->timer >= 80) critter_state(a, CR_CHASE, c->c_chase);
            break;
        }
        if(a->timer >= 70) critter_state(a, CR_WAIT, c->c_wait);
        break;
    case CR_TIRED:
        if(a->timer >= (c->flags & CF_ROLLS ? 40 : 110)) critter_state(a, CR_WAIT, c->c_wait);
        break;
    case CR_GUARD:
        if(a->timer >= 42) critter_state(a, CR_CHASE, c->c_chase);
        break;
    case CR_STUNNED:
        if(a->timer >= c->lies){
            if(c->flags & CF_SPRING || c->c_rise == c->c_wait){ critter_state(a, CR_WAIT, c->c_wait); break; }
            if(a->type == OBJ_KARON) sound_play(SE_EM_KARON_RECOVER, a->position);
            critter_state(a, CR_RISE, c->c_rise);
        }
        break;
    case CR_RISE:
        if(actor_anim_done(a) || a->timer > 100) critter_state(a, CR_WAIT, c->c_wait);
        break;
    case CR_HIDDEN:                                            // in its hole
        if(actor_mario_within(a, FX(c->sight)) && !actor_mario_within(a, FX(400)) && a->timer > 120){
            sound_play(c->s_find, a->position);
            critter_state(a, CR_FIND, c->c_find);
        }
        return;
    case CR_AWAY:
        a->position = v3_add(a->position, V3(a->velocity.x >> 8, a->velocity.y >> 8, a->velocity.z >> 8));
        a->velocity = v3_sub(a->velocity, v3_scale14(a->up, V16(1.5f)));
        if(a->timer >= 30) critter_gone(a, false);
        return;
    case CR_FLAT:
        if(a->timer >= 24) critter_gone(a, true);
        return;
    }
    if(floats){                                                // hangs in the air or the water
        a->position = v3_add(a->position, V3(a->velocity.x >> 8, a->velocity.y >> 8, a->velocity.z >> 8));
        a->velocity = v3_scale14(a->velocity, c->friction * N14_ONE / 100);
        if(a->state == CR_WAIT){
            int rail = actor_rail(a);
            if(rail >= 0){
                a->value++;
                a->position = rail_position_at(rail, (fx)((int)((uint32_t)a->value * 3u) % rail_length(rail)));
            } else a->position = v3_add(a->position, V3((a->home.x - a->position.x) / 64, (a->home.y - a->position.y) / 64, (a->home.z - a->position.z) / 64));
        }
        if(c->flags & CF_SHOCKS && c->s_run && actor_mario_within(a, FX(900))) sound_hold(c->s_run, a->position, 200, 128);
    } else if(!(c->flags & CF_THROWS)){
        actor_follow_gravity(a, R14(0.1f));
        actor_move(a, V16(c->flags & CF_HOPS ? 0.6f : 1.5f), c->friction * N14_ONE / 100, R14(0.98f));
        if(c->flags & CF_ROLLS){
            actor_bounce_wall(a, FX(120), R14(0.6f));
            fx speed = v3_length_exact(a->velocity) >> 8;
            if(speed > 1) a->anim_frame += FX(speed) / 8;
        }
        if(c->flags & CF_SPIN_PUSHES) actor_bounce_wall(a, FX(110), R14(0.7f));
        if(!(a->flags & ACTOR_ON_GROUND)){
            if(++a->args[1] > 200 || water_query(a->position, a->up, NULL)){                 // over the edge or into the water
                sound_play(SE_EM_FALL_INTO_WATER_S, a->position);
                critter_gone(a, false);
                return;
            }
        } else a->args[1] = 0;
    }
    if(c->flags & CF_THROWS && actor_mario_within(a, FX(250)) && a->state == CR_CHASE && !g_mario.attack_timer && p->on_ground){
        sound_play(SE_EM_MOGU_HIDE, a->position);
        critter_state(a, CR_HIDDEN, -1);
        return;
    }
    critter_touched(a);
}
static void critter_star_hit(Actor* a){                       // a star bit stuns it, or it runs off
    const Critter* c = critter(a);
    if(a->state >= CR_AWAY && a->state <= CR_FLAT) return;
    if(c->flags & (CF_SPIN_STUNS | CF_STOMP_STUNS) && a->state != CR_STUNNED) critter_stun(a, c->c_spin, c->s_spin, false);
}

// --- Bob-ombs: they come running with a burning fuse. Mario takes one up by walking into one that a spin has knocked over, and throws it
// with the next spin. What they blow up: cages, heaps of rubbish and each other. Launchers send out a new one for each that is gone.
enum { BO_WAIT = 64, BO_WALK, BO_CHASE, BO_DOWN, BO_HELD, BO_THROWN, BO_BANG };
#define BOMB_FUSE 480
static bool bomb_held(void){
    for(int i = 0; i < g_game.actor_count; i++) if(g_game.actors[i].active && g_game.actors[i].type == OBJ_BOMBHEI && g_game.actors[i].state == BO_HELD) return true;
    return false;
}
static void bomb_init(Actor* a, const StageObject* o){
    (void)o;
    a->value = 0;                                              // ticks the fuse has burnt
    a->target = a->front;
    a->radius = FX(55);
    actor_set_state(a, BO_WAIT, ANIM_BOMBHEI_WAIT);
}
static void trash_blown(v3 at);
static void breakcage_burst(Actor* a);
static bool chest_struck(Actor* by, v3 at);
static void bomb_bang(Actor* a){
    v3 at = v3_add(a->position, v3_scale14(a->up, FX(50)));
    sound_play(SE_EM_BOMB_EXPLOSION, a->position);
    for(int i = 0; i < 8; i++) burst_from(at, v3_scale14(v3_rotate_axis14(a->front, a->up, FX_TAU * i / 8), V16(9)), a->up, 90, 34);
    if(v3_length_exact(v3_sub(mario_centre(), at)) < FX(260)) mario_damage(a->position, 1);
    trash_blown(at);
    for(int i = 0; i < g_game.actor_count; i++){
        Actor* b = &g_game.actors[i];
        if(!b->active || b == a || v3_length_exact(v3_sub(b->position, at)) > FX(320)) continue;
        if(b->type == OBJ_BOMBHEI && b->state != BO_BANG) b->value = BOMB_FUSE - 8;
        else if(b->type == OBJ_KURIBO || b->type == OBJ_KURIBOMINI) kuribo_blown_away(b, a);
        else if(critter_is(b) && b->state != CR_AWAY) critter_blown(b);
    }
    actor_show_model(a, false);
    actor_set_state(a, BO_BANG, -1);
}
static void bomb_think(Actor* a){
    Player* p = &g_game.player;
    if(a->state == BO_BANG){ if(a->timer > 20) a->active = 0; return; }
    if(a->value){                                              // burning: ever faster
        a->value++;
        sound_hold(a->value > BOMB_FUSE - 90 ? SE_EM_LV_BOMB_ALARM_FAST : a->value > BOMB_FUSE / 2 ? SE_EM_LV_BOMB_ALARM_MIDDLE : SE_EM_LV_BOMB_FUSE, a->position, 256, 128);
        if(a->value >= BOMB_FUSE){ bomb_bang(a); return; }
    }
    switch(a->state){
    case BO_WAIT: case BO_WALK:
        if(actor_mario_within(a, FX(900))){ a->value = a->value ? a->value : 1; actor_set_state(a, BO_CHASE, ANIM_BOMBHEI_RUN); break; }
        if(a->state == BO_WALK){
            actor_turn_toward(a, a->target, DEG(3));
            if((a->timer & 7) || actor_floor_ahead(a, FX(100))) actor_push_forward(a, V16(0.5f));
            else a->target = v3_neg(a->front);
        }
        if(a->timer >= 100){
            a->target = v3_rotate_axis14(a->front, a->up, DEG(130));
            actor_set_state(a, a->state == BO_WAIT ? BO_WALK : BO_WAIT, a->state == BO_WAIT ? ANIM_BOMBHEI_WALK : ANIM_BOMBHEI_WAIT);
        }
        break;
    case BO_CHASE:
        actor_turn_toward(a, actor_to_mario(a), DEG(3));
        if((a->timer & 7) || actor_floor_ahead(a, FX(100))) actor_push_forward(a, V16(0.75f));
        break;
    case BO_DOWN:
        if(a->timer > 25 && !g_mario.attack_timer && !bomb_held() && !koopa_held() && p->action != MA_DEATH && actor_touches_mario(a, FX(25))){
            sound_play(SE_EM_BOMB_LIFT, a->position);
            actor_set_state(a, BO_HELD, ANIM_BOMBHEI_CARRY);
        }
        break;
    case BO_HELD:
        a->up = p->up; a->front = p->front; a->velocity = V3(0, 0, 0);
        a->position = v3_add(p->figure.position, v3_add(v3_scale14(p->up, FX(50)), v3_scale14(p->front, FX(72))));
        if(p->action == MA_DAMAGE || p->action == MA_DAMAGE_FALL || p->action == MA_DEATH) actor_set_state(a, BO_DOWN, ANIM_BOMBHEI_SPIN);
        else if(a->timer > 12 && g_mario.attack_timer > 0){
            g_mario.attack_timer = 0;
            sound_play(SE_EM_BOMB_THROW, a->position);
            sound_here(SE_PV_THROW);
            a->position = v3_add(p->figure.position, v3_scale14(p->up, FX(110)));
            a->velocity = v3_add(v3_scale14(p->front, V16(25)), v3_scale14(p->up, V16(18)));
            a->flags &= ~ACTOR_ON_GROUND;
            actor_set_state(a, BO_THROWN, ANIM_BOMBHEI_THROW);
        }
        return;
    case BO_THROWN:
        if(a->timer > 6 && (a->flags & ACTOR_ON_GROUND || actor_bounce_wall(a, FX(80), R14(0.4f)))) a->value = fx_max(a->value, BOMB_FUSE - 20);
        break;
    }
    actor_follow_gravity(a, R14(0.1f));
    actor_move(a, V16(a->state == BO_THROWN ? 0.75f : 1.0f), R14(0.8f), R14(0.98f));
    if(!(a->flags & ACTOR_ON_GROUND)){ if(++a->args[1] > 240){ a->active = 0; return; } } else a->args[1] = 0;
    if(a->state == BO_DOWN || a->state == BO_THROWN) return;
    switch(actor_mario_contact(a, FX(60))){
    case CONTACT_TRAMPLE: mario_stomp_bounce(g_game.keys.held & KEY_A); sound_play(SE_EM_BOMBHEI_TRAMPLE, a->position); a->value = a->value ? a->value : 1; actor_set_state(a, BO_DOWN, ANIM_BOMBHEI_PRESSED); break;
    case CONTACT_STAR: case CONTACT_HIPDROP: bomb_bang(a); break;
    case CONTACT_SPIN:
        mario_spin_hop();
        sound_play(SE_EM_BOMBHEI_HIT, a->position);
        a->value = a->value ? a->value : 1;
        a->velocity = v3_add(v3_scale14(v3_tangent14(v3_neg(actor_to_mario(a)), a->up, a->front), V16(5)), v3_scale14(a->up, V16(10)));
        a->flags &= ~ACTOR_ON_GROUND;
        actor_set_state(a, BO_DOWN, ANIM_BOMBHEI_SPIN);
        break;
    case CONTACT_TOUCH: critter_push_mario(a, V16(8)); break;
    }
}
static void bomb_launcher_think(Actor* a){
    if(actor_has_switch(a, SWITCH_A) && !actor_switch_on(a, SWITCH_A)) return;
    if(a->timer < 60 || !actor_mario_within(a, FX(2500))) return;
    a->timer = 0;
    for(int i = 0; i < g_game.actor_count; i++) if(g_game.actors[i].active && g_game.actors[i].type == OBJ_BOMBHEI && g_game.actors[i].args[3] == 900 + actor_index(a)) return;
    Actor* b = actor_spawn(OBJ_BOMBHEI, v3_add(a->position, v3_scale14(a->up, FX(120))), a->up, a->front);
    if(!b) return;
    bomb_init(b, NULL);
    b->args[3] = (int16_t)(900 + actor_index(a));
    b->velocity = v3_add(v3_scale14(a->up, V16(18)), v3_scale14(a->front, V16(8)));
    actor_set_anim(a, 0);
    actor_restart_anim(a, 0);
}

// Rubbish that only an explosion takes away
static void trash_blown(v3 at){
    for(int i = 0; i < g_game.actor_count; i++){
        Actor* a = &g_game.actors[i];
        if(!a->active || (a->type != OBJ_TRASH && a->type != OBJ_BREAKCAGE && a->type != OBJ_TURNCAGE) || (a->type == OBJ_TRASH && a->state)) continue;
        if(v3_length_exact(v3_sub(a->position, at)) > a->radius + FX(a->type == OBJ_TRASH ? 260 : 380)) continue;
        if(a->type != OBJ_TRASH){ breakcage_burst(a); continue; }
        sound_play(SE_OJ_IRON_CAGE_BREAK, a->position);
        collectibles_pop(OBJ_STARBIT, actor_centre(a), a->up, 1);
        switch_set(actor_switch_key(a, SWITCH_DEAD), true);
        actor_set_state(a, 1, ANIM_TRASH_BREAK);               // it flies apart
        actor_restart_anim(a, ANIM_TRASH_BREAK);
    }
    chest_struck(NULL, at);
}
static void trash_think(Actor* a){
    if(a->state){ if(a->timer >= anim_length_of(actor_model(a), ANIM_TRASH_BREAK)) a->active = 0; return; }
    a->anim_frame = 0;                                         // its only animation is the one of breaking
    actor_block_mario(a, FX(120), FX(150));
}
