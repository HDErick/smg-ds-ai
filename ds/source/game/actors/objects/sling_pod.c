// A sticky ball on a stalk: Mario hangs on to it, the stylus drags it back, and letting go shoots him the other way.
// args ticks of flight, height of the stalk
enum { POD_FREE = 64, POD_HOLDS, POD_DRAGGED, POD_SHOOTS };
#define POD_TOUCH FX(90)
#define POD_REACH 500                    // how far it can be dragged
#define POD_LEAST 100                    // less than this and it only swings back
#define POD_SPEED 60                     // units per tick
static EWRAM_BSS struct { int16_t held; v3 way; } g_pod = {-1};

static v3 pod_rest(const Actor* a){
    int high = actor_stage_arg(a, 1);
    return v3_add(a->home, v3_scale14(a->up, FX(high > 0 ? high : 100)));
}
static void sling_pod_reset(void){ g_pod.held = -1; }
static void sling_pod_init(Actor* a, const StageObject* o){
    a->home = a->position;
    a->position = pod_rest(a);
    a->velocity = V3(0, 0, 0);
    actor_set_state(a, POD_FREE, -1);
}

static bool pod_stylus(const Actor* a, v3* at){               // where the stylus points, level with the ball
    v3 eye, way;
    pointer_world_ray(&eye, &way);
    int32_t down = v3_dot14(way, a->up);
    v3 rest = pod_rest(a);
    if(fx_abs(down) < R14(0.05f)) return false;
    int64_t far = (int64_t)v3_dot14(v3_sub(rest, eye), a->up) * N14_ONE / down;
    if(far <= 0 || far > FX(12000)) return false;
    *at = v3_add(eye, v3_scale14(way, (fx)far));
    return true;
}
static void pod_swing(Actor* a){                              // the stalk pulls it back to its place
    v3 off = v3_sub(pod_rest(a), a->position);
    a->velocity = V3(a->velocity.x * 15 / 16 + off.x * 6, a->velocity.y * 15 / 16 + off.y * 6, a->velocity.z * 15 / 16 + off.z * 6);
    a->position = v3_add(a->position, V3(a->velocity.x >> 8, a->velocity.y >> 8, a->velocity.z >> 8));
}
static void pod_mario(const Actor* a, v3 front){              // he hangs with his middle on the ball
    Player* p = &g_game.player;
    mario_hold_move(v3_sub(a->position, v3_scale14(p->up, C_BODY_HEIGHT)), front);
}
static void pod_catch(Actor* a){
    Player* p = &g_game.player;
    if(g_pod.held < 0) mario_hold_begin();
    g_pod.held = (int16_t)actor_index(a);
    p->on_ground = false;
    p->up = p->gravity_up = a->up;
    mario_set_action(MA_TALK);
    mario_restart_anim(ANIM_MARIO_SPACEWAIT);
    audio_play_effect(SFX_CAPTURE_ON, 2);
    a->velocity = V3(0, 0, 0);
    actor_set_state(a, POD_HOLDS, -1);
    pod_mario(a, p->front);
}
static void pod_release(Actor* a, v3 velocity){
    g_pod.held = -1;
    actor_set_state(a, POD_FREE, -1);
    mario_hold_release(velocity);
}

static void sling_pod_think(Actor* a){
    Player* p = &g_game.player;
    bool mine = g_pod.held == actor_index(a);
    if(mine && (p->action == MA_DEATH || !g_mario_held)){ g_pod.held = -1; mine = false; actor_set_state(a, POD_FREE, -1); }
    if(!mine){
        pod_swing(a);
        if(p->action == MA_DEATH || a->timer < 20 || !hazard_near(a->position, POD_TOUCH + C_BODY_RADIUS)) return;
        if(g_pod.held >= 0){                                  // he flies in from another one
            Actor* from = &g_game.actors[g_pod.held];
            if(from->state != POD_SHOOTS) return;
            actor_set_state(from, POD_FREE, -1);
        } else if(g_mario_held) return;
        pod_catch(a);
        return;
    }
    v3 rest = pod_rest(a), back = v3_sub(a->position, rest), at;
    switch(a->state){
    case POD_HOLDS:
        pod_swing(a);
        pod_mario(a, p->front);
        if(pointer_is_pointing(a, FX(200))){
            pointer_set_hand(pointer_held() ? 1 : 0);
            if(a->timer > 10 && pointer_grabs()) actor_set_state(a, POD_DRAGGED, -1);
        }
        break;
    case POD_DRAGGED:
        pointer_set_hand(1);
        if(pointer_held()){
            if(pod_stylus(a, &at)){
                v3 to = v3_sub(at, rest);
                if(v3_length_exact(to) > FX(POD_REACH)) to = v3_scale14(v3_direction14(to, a->front), FX(POD_REACH));
                v3 step = v3_sub(v3_add(rest, to), a->position);
                a->position = v3_add(a->position, V3(step.x / 12, step.y / 12, step.z / 12));
            }
            audio_level_effect(SFX_CAPTURE_PULL);
            pod_mario(a, v3_neg(v3_direction14(back, p->front)));
            break;
        }
        audio_stop_level_effect(SFX_CAPTURE_PULL);
        pointer_let_go();
        if(v3_length_exact(back) < FX(POD_LEAST)){ actor_set_state(a, POD_HOLDS, -1); break; }
        g_pod.way = v3_neg(v3_direction14(back, a->front));
        if(actor_stage_arg(a, 3) > 0) switch_set(actor_switch_key(a, SWITCH_A), true);
        mario_restart_anim(ANIM_MARIO_SPACEFLY);
        audio_play_effect(SFX_CAPTURE_RELEASE, 2);
        actor_set_state(a, POD_SHOOTS, -1);
        break;
    case POD_SHOOTS: {
        pod_swing(a);
        int ticks = actor_stage_arg(a, 0);
        if(ticks <= 0) ticks = 60;
        int speed = a->timer < ticks - 60 ? POD_SPEED : fx_max(POD_SPEED * (ticks - a->timer + 30) / 90, 20);
        v3 from = v3_add(p->figure.position, v3_scale14(p->up, C_BODY_HEIGHT)), step = v3_scale14(g_pod.way, FX(speed));
        RayHit hit;
        if(collision_ray(from, v3_add(from, v3_add(step, v3_scale14(g_pod.way, FX(50)))), &hit, 0)){
            pod_release(a, v3_scale14(hit.normal, V16(8.0f)));
            break;
        }
        mario_hold_move(v3_add(p->figure.position, step), g_pod.way);
        if(a->timer >= ticks) pod_release(a, v3_scale14(g_pod.way, V16(8.0f)));
        break; }
    }
}
