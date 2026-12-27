// Dangers that many of the new levels share: floating mines, turning bars of fire, meteors, jets of lava
static bool hazard_near(v3 at, fx reach){
    v3 d = v3_sub(mario_centre(), at);
    return fx_abs(d.x) < reach && fx_abs(d.y) < reach && fx_abs(d.z) < reach && v3_length_squared64(d) < (uint64_t)((int64_t)reach * reach);
}
static void hazard_sound(v3 at, int effect){ if(hazard_near(at, FX(3500))) audio_play_effect(effect, 2); }

// --- mine: blows up when touched ------------------------------------------------------------------------------------------
static void space_mine_init(Actor* a, const StageObject* o){
    a->state = AS_IDLE;
    int rail = actor_rail(a);
    a->target.x = rail >= 0 ? rail_nearest_coord(rail, a->position, fx_max(rail_length(rail) / 100, FX(20))) : 0;
    a->target.y = 1;
}
static void space_mine_think(Actor* a){
    int rail = actor_rail(a);
    if(rail >= 0){
        fx length = rail_length(rail), speed = fx_max(rail_point_args(rail, 0)[0], 0);
        a->target.x += a->target.y * speed;
        if(rail_get(rail)->closed) a->target.x = length > 0 ? (a->target.x + length) % length : 0;
        else if(a->target.x < 0 || a->target.x > length){
            a->target.x = fx_clamp(a->target.x, 0, length);
            a->target.y = -a->target.y;
        }
        a->position = rail_position_at(rail, a->target.x);
    }
    actor_rotate_yaw(a, DEG(1));
    if(!hazard_near(a->position, FX(100) + C_BODY_RADIUS) || g_game.player.action == MA_DEATH) return;
    if(g_mario_star_power <= 0) mario_damage(a->position, 1);
    audio_play_effect(SFX_METBO_EXPLODE, 3);
    camera_shake(1);
    a->active = 0;
}

// --- bar of fire balls that turns. args balls in a row, speed (tenths of a degree per tick), .., .., .., first ball's distance, .., rows
static int fire_bar_rows(const Actor* a){ return fx_clamp(actor_stage_arg(a, 7), 1, 4); }
static int fire_bar_balls(const Actor* a){ int n = actor_stage_arg(a, 0); return n > 0 ? fx_min(n, 12) : 5; }
static v3 fire_bar_ball(const Actor* a, int row, int ball){
    int first = actor_stage_arg(a, 5);
    v3 way = v3_rotate_axis14(a->target, a->up, (fx)((int64_t)FX_TAU * (a->value + 3600 * row / fire_bar_rows(a)) / 3600));
    return v3_add(v3_add(a->position, v3_scale14(a->up, FX(50))), v3_scale14(way, FX((first > 0 ? first : 140) + 100 * ball)));
}
static void fire_bar_init(Actor* a, const StageObject* o){
    a->target = a->front;
    a->value = 0;
    a->state = AS_IDLE;
}
static void fire_bar_think(Actor* a){
    int speed = actor_stage_arg(a, 1);
    a->value = (int16_t)((a->value + speed + 3600) % 3600);
    int balls = fire_bar_balls(a);
    if(g_mario_star_power > 0 || !hazard_near(a->position, FX(400 + 100 * balls))) return;
    for(int row = 0; row < fire_bar_rows(a); row++)
        for(int ball = 0; ball < balls; ball++){
            v3 at = fire_bar_ball(a, row, ball);
            if(!hazard_near(at, FX(35) + C_BODY_RADIUS)) continue;
            mario_damage(at, 1);
            return;
        }
}

// --- meteor: falls from the first point of its path to the second. args speed, seconds from one to the next --------------------
#define METEOR_WAITS (-1)
static void meteor_init(Actor* a, const StageObject* o){
    a->args[2] = 0;
    a->target = V3(0, 0, 0);                                  // x: how far it has come
    a->flags |= ACTOR_HIDDEN;
    a->state = AS_IDLE;
    if(actor_rail(a) < 0 || rail_point_count(actor_rail(a)) < 2) a->active = 0;
}
static void meteor_think(Actor* a){
    int rail = actor_rail(a), seconds = actor_stage_arg(a, 1), key = actor_switch_key(a, SWITCH_APPEAR);
    if(key >= 0 && !switch_on(key)){ a->flags |= ACTOR_HIDDEN; a->target.x = 0; a->args[2] = 0; return; }
    if(a->args[2] > 0){ a->args[2]--; return; }
    int speed = actor_stage_arg(a, 0);
    if(speed <= 0) speed = 10;
    v3 from = rail_point(rail, 0), to = rail_point(rail, 1), way = v3_direction14(v3_sub(to, from), v3_neg(a->up));
    fx length = (fx)isqrt64(v3_length_squared64(v3_sub(to, from)));
    if(a->flags & ACTOR_HIDDEN){
        a->flags &= ~ACTOR_HIDDEN;
        a->target.x = 0;
    }
    a->target.x += FX(speed);
    v3 next = v3_add(from, v3_scale14(way, a->target.x)), was = a->position;
    a->position = next;
    a->front = way;
    a->up = v3_tangent14(gravity_up_at(next, a->up), way, a->up);
    if(hazard_near(next, FX(90) + C_BODY_RADIUS) && g_mario_star_power <= 0) mario_damage(next, 1);
    RayHit hit;
    bool lands = a->target.x >= length ||
        (hazard_near(next, FX(6000)) && a->target.x > FX(speed) && collision_ray(was, v3_add(next, v3_scale14(way, FX(80))), &hit, 0));
    if(!lands) return;
    if(hazard_near(next, FX(2500))){ audio_play_effect(SFX_ROCK_BREAK, 2); if(hazard_near(next, FX(1000))) camera_shake(1); }
    a->flags |= ACTOR_HIDDEN;
    int gone = a->target.x / FX(speed);
    a->args[2] = (int16_t)(seconds < 0 ? INT16_MAX : fx_max(seconds * 60 - gone, 20));
}

// --- jet of lava out of the ground. args ticks before, ticks it stays ----------------------------------------------------------
enum { GEYSER_REST = 64, GEYSER_SIGN, GEYSER_UP, GEYSER_STAY, GEYSER_DOWN };
static fx geyser_size(const Actor* a){                        // of its full height, N14_ONE = all
    switch(a->state){
    case GEYSER_UP: return N14_ONE * fx_min(a->timer, 30) / 30;
    case GEYSER_STAY: return N14_ONE;
    case GEYSER_DOWN: return N14_ONE * (30 - fx_min(a->timer, 30)) / 30;
    }
    return 0;
}
static void geyser_init(Actor* a, const StageObject* o){ actor_set_state(a, GEYSER_REST, -1); }
static bool geyser_hidden(const Actor* a){ return a->state <= GEYSER_SIGN; }
static void geyser_think(Actor* a){
    int rest = actor_stage_arg(a, 0), stay = actor_stage_arg(a, 1), key = actor_switch_key(a, SWITCH_A);
    if(rest < 0) rest = 120;
    if(stay <= 0) stay = 120;
    switch(a->state){
    case GEYSER_REST: if(a->timer >= rest && (key < 0 || switch_on(key))) actor_set_state(a, GEYSER_SIGN, -1); break;
    case GEYSER_SIGN: if(a->timer >= 90){ actor_set_state(a, GEYSER_UP, -1); hazard_sound(a->position, SFX_ICEKING_BLOW); } break;
    case GEYSER_UP: if(a->timer >= 30) actor_set_state(a, GEYSER_STAY, -1); break;
    case GEYSER_STAY: if(a->timer >= stay) actor_set_state(a, GEYSER_DOWN, -1); break;
    case GEYSER_DOWN: if(a->timer >= 30) actor_set_state(a, GEYSER_REST, -1); break;
    }
    int16_t s[3];
    actor_stage_scale(a, s);
    fx size = geyser_size(a);
    a->figure.scale = V3(s[0] / 4, s[2] / 4, fx_max(mul14(s[1] / 4, size), 1));
    if(!size || g_mario_star_power > 0) return;
    v3 d = v3_sub(mario_centre(), a->position);
    fx high = v3_dot14(d, a->up);
    v3 flat = v3_reject14(d, a->up);
    fx wide = FX(90) * s[0] / 256 + C_BODY_RADIUS / 2;
    if(high < -FX(50) || high > mul14(FX(1000) * s[1] / 256, size) || fx_abs(flat.x) > wide || fx_abs(flat.y) > wide || fx_abs(flat.z) > wide) return;
    if(v3_length_squared64(flat) < (uint64_t)((int64_t)wide * wide)) mario_damage(a->position, 1);
}

static void hazards_figures(const CameraView* view){
    for(int i = 0; i < g_game.actor_count; i++){
        const Actor* a = &g_game.actors[i];
        if(!a->active || a->type != OBJ_FIREBAR) continue;
        v3 d = v3_sub(a->position, g_game.camera.position);
        if(fx_abs(d.x) > FX(7000) || fx_abs(d.y) > FX(7000) || fx_abs(d.z) > FX(7000)) continue;
        for(int row = 0; row < fire_bar_rows(a); row++)
            for(int ball = 0; ball < fire_bar_balls(a); ball++){
                v3 at = fire_bar_ball(a, row, ball);
                if(!view_sphere_visible(view, at, FX(80))) continue;
                Figure* f = extra_figure(figure_fire_bar_ball, at, a->up, a->front);
                if(!f) return;
                extra_figure_show(f);
            }
    }
}

// --- nozzle that blows fire along the ground. args turn (degrees), ticks between, ticks it burns ------------------------------
enum { NOZZLE_REST = 64, NOZZLE_READY, NOZZLE_BURN, NOZZLE_END };
#define NOZZLE_REACH 500
#define NOZZLE_BALLS 5
static fx nozzle_reach(const Actor* a){                       // how far the fire comes now
    if(a->state == NOZZLE_BURN) return a->timer < 25 ? 0 : FX(50) + FX(NOZZLE_REACH - 50) * fx_min(a->timer - 25, 70) / 70;
    return a->state == NOZZLE_END ? FX(NOZZLE_REACH) * (50 - fx_min(a->timer, 50)) / 50 : 0;
}
static v3 nozzle_mouth(const Actor* a){ return v3_add(a->position, v3_scale14(a->up, FX(40))); }
static void nozzle_init(Actor* a, const StageObject* o){
    int turn = actor_stage_arg(a, 0);
    a->target = v3_rotate_axis14(a->front, a->up, turn == -1 ? 0 : DEG(turn));
    a->target = v3_direction14(a->target, a->front);
    actor_set_state(a, NOZZLE_REST, -1);
}
static void nozzle_think(Actor* a){
    int rest = actor_stage_arg(a, 1), burn = actor_stage_arg(a, 2), key = actor_switch_key(a, SWITCH_A);
    if(rest < 0) rest = 300;
    if(burn <= 0) burn = 300;
    actor_block_mario(a, FX(70), FX(100));
    if(key >= 0 && !switch_on(key)){ if(a->state != NOZZLE_REST) actor_set_state(a, NOZZLE_REST, -1); return; }
    switch(a->state){
    case NOZZLE_REST: if(a->timer >= rest) actor_set_state(a, NOZZLE_READY, -1); break;
    case NOZZLE_READY: if(a->timer >= 34){ actor_set_state(a, NOZZLE_BURN, -1); hazard_sound(a->position, SFX_ICEKING_BLOW); } break;
    case NOZZLE_BURN: if(a->timer >= burn) actor_set_state(a, NOZZLE_END, -1); break;
    case NOZZLE_END: if(a->timer >= 50) actor_set_state(a, NOZZLE_REST, -1); break;
    }
    fx reach = nozzle_reach(a);
    if(!reach || g_mario_star_power > 0) return;
    v3 mouth = nozzle_mouth(a);
    fx along = fx_clamp(v3_dot14(v3_sub(mario_centre(), mouth), a->target), FX(50), fx_max(reach, FX(50)));
    v3 at = v3_add(mouth, v3_scale14(a->target, along));
    if(hazard_near(at, FX(50) + C_BODY_RADIUS)) mario_damage(at, 1);
}
static void nozzle_figures(const CameraView* view){
    for(int i = 0; i < g_game.actor_count; i++){
        const Actor* a = &g_game.actors[i];
        if(!a->active || a->type != OBJ_FIREPRESSURERADIATE) continue;
        fx reach = nozzle_reach(a);
        if(!reach || !hazard_near(a->position, FX(6000))) continue;
        for(int k = 0; k < NOZZLE_BALLS; k++){
            v3 at = v3_add(nozzle_mouth(a), v3_scale14(a->target, reach * ((k * 16 + a->timer * 2) % (NOZZLE_BALLS * 16)) / (NOZZLE_BALLS * 16)));
            if(!view_sphere_visible(view, at, FX(80))) continue;
            Figure* f = extra_figure(figure_fire_bar_ball, at, a->up, a->front);
            if(!f) return;
            extra_figure_show(f);
        }
    }
}
