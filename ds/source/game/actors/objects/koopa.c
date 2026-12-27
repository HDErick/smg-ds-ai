// Koopas: they walk about near where they stand. A spin or a stomp sends one into its shell; Mario picks the shell up by walking
// into it and throws it with a spin. A shell that is left alone opens again. On the airship they come out of
// the doors, along the original's paths, and a new one for every shell used up.
enum { KOOPA_WALK = 64, KOOPA_SHELL, KOOPA_HELD, KOOPA_FLY, KOOPA_LEAVE, KOOPA_AWAY, KOOPA_COMES };
#define KOOPA_FAR FX(260)                 // how far it goes from home
#define KOOPA_SPEED FX(46)                // of a shell that was thrown

static bool koopa_held(void){
    for(int i = 0; i < g_game.actor_count; i++) if(g_game.actors[i].active && g_game.actors[i].type == OBJ_KOOPA && g_game.actors[i].state == KOOPA_HELD) return true;
    return false;
}
static void koopa_init(Actor* a, const StageObject* o){
    a->target = a->front;
    a->args[1] = g_game.stage_index == STAGE_AIRSHIPARMADA && o ? o->rail : -1;
    if(a->args[1] >= 0) a->home = rail_position_at(a->args[1], rail_length(a->args[1]) - 1);
    actor_set_state(a, a->args[1] >= 0 ? KOOPA_COMES : KOOPA_WALK, ANIM_KOOPA_WALK);
}
static bool koopa_hidden(const Actor* a){ return a->state == KOOPA_AWAY || (a->state == KOOPA_SHELL && a->timer > 520 && a->timer & 4); }

static void koopa_into_shell(Actor* a, bool pushed){
    v3 away = v3_tangent14(v3_neg(actor_to_mario(a)), a->up, v3_neg(a->front));
    a->velocity = pushed ? v3_add(v3_scale14(away, V16(9)), v3_scale14(a->up, V16(9))) : V3(0, 0, 0);
    a->flags &= ~ACTOR_ON_GROUND;
    actor_set_state(a, KOOPA_SHELL, ANIM_KOOPA_SHELL);
    audio_play_effect(SFX_ENEMY_HIT, 3);
}
static void koopa_used_up(Actor* a){
    collectibles_pop(OBJ_STARBIT, actor_centre(a), a->up, 2);
    a->position = a->home;
    a->velocity = V3(0, 0, 0);
    actor_set_state(a, KOOPA_AWAY, -1);
}

static void koopa_throw(Actor* a){
    Player* p = &g_game.player;
    v3 way = p->front, at;
    g_mario.attack_timer = 0;
    audio_play_effect(SFX_SHELL_LAUNCH_DRY, 4);
    a->position = v3_add(p->figure.position, v3_add(v3_scale14(p->up, FX(90)), v3_scale14(p->front, FX(90))));
    if(bowserjr_target(&at)){                                  // roughly the right way is enough
        v3 to = v3_direction14(v3_sub(at, a->position), way);
        if(v3_dot14(to, way) > R14(0.35f)) way = to;
    }
    a->velocity = way;
    actor_set_state(a, KOOPA_FLY, ANIM_KOOPA_SHELL);
}

static void koopa_think(Actor* a){
    Player* p = &g_game.player;
    switch(a->state){
    case KOOPA_WALK: {
        v3 from_home = v3_reject14(v3_sub(a->position, a->home), a->up);
        if(a->timer % 150 == 149) a->target = v3_tangent14(v3_rotate_axis14(a->front, a->up, g_game.tick & 1 ? DEG(110) : -DEG(110)), a->up, a->front);
        if(v3_length_exact(from_home) > KOOPA_FAR || ((a->timer & 7) == 0 && !actor_floor_ahead(a, FX(120)))) a->target = v3_tangent14(v3_neg(from_home), a->up, v3_neg(a->front));
        if(actor_turn_toward(a, a->target, DEG(3)) < DEG(20)) actor_push_forward(a, V16(0.22f));
        break; }
    case KOOPA_COMES: {
        fx way = a->timer * 7, len = rail_length(a->args[1]) - 1;
        v3 ahead = rail_position_at(a->args[1], fx_min(way + FX(30), len));
        a->position = rail_position_at(a->args[1], fx_min(way, len));
        a->velocity = V3(0, 0, 0);
        a->front = v3_tangent14(v3_sub(ahead, a->position), a->up, a->front);
        if(way >= len){ a->target = a->front; actor_set_state(a, KOOPA_WALK, ANIM_KOOPA_WALK); return; }
        if(way < FX(450)) return;                              // still in the door
        break; }
    case KOOPA_SHELL:
        if(a->timer < 60) actor_bounce_wall(a, FX(90), R14(0.6f));
        if(a->timer > 90 && !(a->flags & ACTOR_ON_GROUND)){ koopa_used_up(a); break; }       // over the edge
        if(a->timer >= 600){ actor_set_state(a, KOOPA_LEAVE, ANIM_KOOPA_LEAVE); break; }
        if(a->timer > 20 && !g_mario.attack_timer && p->action != MA_DEATH && !koopa_held() && actor_touches_mario(a, FX(20))){
            audio_play_effect(SFX_SHELL_TAKE_DRY, 3);
            actor_set_state(a, KOOPA_HELD, ANIM_KOOPA_SHELL);
        }
        break;
    case KOOPA_HELD:
        a->up = p->up;
        a->front = p->front;
        a->position = v3_add(p->figure.position, v3_add(v3_scale14(p->up, FX(62)), v3_scale14(p->front, FX(78))));
        if(p->action == MA_DAMAGE || p->action == MA_DAMAGE_FALL || p->action == MA_DEATH){           // hurt: it drops
            a->velocity = V3(0, 0, 0);
            a->flags &= ~ACTOR_ON_GROUND;
            actor_set_state(a, KOOPA_SHELL, ANIM_KOOPA_SHELL);
        } else if(a->timer > 12 && g_mario.attack_timer > 0) koopa_throw(a);
        return;
    case KOOPA_FLY: {
        v3 at;
        if(bowserjr_target(&at)){                              // the ship sways, so the shell follows it
            v3 to = v3_direction14(v3_sub(at, a->position), a->velocity);
            if(v3_dot14(to, a->velocity) > R14(0.35f)) a->velocity = v3_blend14(a->velocity, to, R14(0.15f));
        }
        v3 next = v3_add(a->position, v3_scale14(a->velocity, KOOPA_SPEED));
        a->front = v3_rotate_axis14(a->front, a->up, DEG(24));
        if(bowserjr_target(&at) && v3_length_exact(v3_sub(next, at)) < FX(420)){
            bowserjr_shell_hits(next);
            koopa_used_up(a);
            return;
        }
        static const uint16_t foes[] = {OBJ_KURIBO, OBJ_KURIBOMINI, OBJ_KOOPA};
        Actor* foe = actor_overlapping_kind(a, next, FX(110), foes, 3);
        if(foe && foe->type == OBJ_KOOPA){ if(foe->state == KOOPA_WALK) koopa_into_shell(foe, true); }
        else if(foe) kuribo_blown_away(foe, a);
        RayHit hit;
        if(collision_ray(a->position, next, &hit, 0)){
            bool on = v3_dot14(hit.normal, a->up) > R14(0.5f);
            if(on) next = v3_add(hit.point, v3_scale14(a->up, FX(50)));               // along the ground
            for(int up = 130; up <= 520 && !on; up += 130){                          // up a step
                v3 lift = v3_scale14(a->up, FX(up));
                RayHit wall;
                if(collision_ray(v3_add(a->position, lift), v3_add(next, lift), &wall, 0)) continue;
                next = v3_add(next, lift);
                on = true;
            }
            if(!on){
                audio_play_effect(SFX_SHELL_REBOUND, 2);
                koopa_used_up(a);
                return;
            }
        }
        a->position = next;
        if(a->timer > 130) koopa_used_up(a);
        return; }
    case KOOPA_LEAVE:
        if(actor_anim_done(a)) actor_set_state(a, KOOPA_WALK, ANIM_KOOPA_WALK);
        break;
    case KOOPA_AWAY: {
        v3 at;
        if(!bowserjr_target(&at)){ actor_defeat(a, false); return; }
        if(a->timer < 260 || (a->args[1] < 0 && actor_mario_within(a, FX(250)))) return;
        if(a->args[1] >= 0) actor_set_state(a, KOOPA_COMES, ANIM_KOOPA_WALK);
        else actor_set_state(a, KOOPA_LEAVE, ANIM_KOOPA_LEAVE);
        return; }
    }
    if(a->state != KOOPA_COMES) actor_follow_gravity(a, R14(0.1f));
    if(a->state != KOOPA_COMES) actor_move(a, V16(1.5f), R14(0.90f), R14(0.99f));
    if(a->state != KOOPA_WALK && a->state != KOOPA_LEAVE && a->state != KOOPA_COMES) return;
    switch(actor_mario_contact(a, FX(60))){
    case CONTACT_TRAMPLE: mario_stomp_bounce(g_game.keys.held & KEY_A); koopa_into_shell(a, false); break;
    case CONTACT_HIPDROP: koopa_into_shell(a, false); break;
    case CONTACT_STAR:
    case CONTACT_SPIN: mario_spin_hop(); koopa_into_shell(a, true); break;
    case CONTACT_TOUCH: if(p->action != MA_HIPDROP) actor_hurt_mario(a, 1); break;
    }
}
