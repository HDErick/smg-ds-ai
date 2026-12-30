// Bowser Jr.'s Lava Reactor, dome 5: the second meeting with the king of the lava, the small flames that bounce after Mario and the
// arches of lava that leap from one place to another. Models, animations and places come from the disc; the behaviour is written anew.

// --- small flame: comes up with its switch and bounces after Mario; star bits put it out, a spin does not -----------------------
enum { FLAME_RISES = 64, FLAME_CHASES, FLAME_OUT };
#define FLAME_FAR FX(1700)                // how far it goes from home
static void lavabubble_init(Actor* a, const StageObject* o){
    (void)o;
    a->home = a->position;
    a->up = gravity_up_at(a->position, a->up);
    a->front = v3_tangent14(a->front, a->up, V3(N14_ONE, 0, 0));
    actor_set_state(a, FLAME_RISES, ANIM_LAVABUBBLE_RISE);
}
static void lavabubble_put_out(Actor* a){
    if(a->state == FLAME_OUT) return;
    a->velocity = V3(0, 0, 0);
    audio_play_effect(SFX_FIRE_BALL_BREAK, 3);
    actor_set_state(a, FLAME_OUT, ANIM_LAVABUBBLE_OUT);
}
static void lavabubble_star_hit(Actor* a){ if(a->state == FLAME_CHASES) lavabubble_put_out(a); }
static fx lavabubble_pointer_radius(const Actor* a){ (void)a; return FX(130); }
static bool lavabubble_pointer_target(const Actor* a){ return a->state == FLAME_CHASES; }
static void lavabubble_think(Actor* a){
    if(a->state == FLAME_OUT){
        if(a->timer > 45) a->active = 0;
        return;
    }
    if(a->state == FLAME_RISES){
        if(actor_anim_done(a) || a->timer > 90) actor_set_state(a, FLAME_CHASES, ANIM_LAVABUBBLE_WAIT);
        return;
    }
    actor_follow_gravity(a, R14(0.2f));
    v3 from_home = v3_sub(a->position, a->home);
    bool far = v3_length_squared64(from_home) > (uint64_t)FLAME_FAR * FLAME_FAR;
    v3 to = v3_tangent14(far ? v3_neg(from_home) : actor_to_mario(a), a->up, a->front);
    actor_turn_toward(a, to, DEG(3));
    if(a->flags & ACTOR_ON_GROUND){                           // the next hop
        a->flags &= ~ACTOR_ON_GROUND;
        a->velocity = v3_add(v3_scale14(a->front, V16(5)), v3_scale14(a->up, V16(13)));
        a->position = v3_add(a->position, v3_scale14(a->up, FX(4)));
        a->value = 0;
    } else if(++a->value > 240){ a->active = 0; return; }     // over the edge
    actor_move(a, V16(0.8f), N14_ONE, N14_ONE);
    if(!actor_touches_mario(a, 0)) return;
    if(g_mario_star_power > 0){ lavabubble_put_out(a); return; }
    if(mario_receive_enemy_attack_fire(a->position)) a->velocity = v3_add(v3_scale14(to, -V16(8)), v3_scale14(a->up, V16(12)));
}

// --- arch of lava: leaps along its path, again and again. args ticks before the first time, speed --------------------------------
#define ARCH_PIECES 4
#define ARCH_APART FX(230)
#define ARCH_REST 90
static bool lavaarch_piece(const Actor* a, int piece, v3* at, v3* front){
    int rail = actor_rail(a);
    fx along = a->target.x - piece * ARCH_APART;
    if(rail < 0 || along <= 0 || along >= rail_length(rail)) return false;
    *at = rail_position_at(rail, along);
    *front = rail_tangent(rail, along, a->front);
    return true;
}
static void lavaarch_init(Actor* a, const StageObject* o){
    (void)o;
    a->state = AS_IDLE;
    a->target = V3(0, 0, 0);                                  // x: how far its head has come
    a->value = (int16_t)fx_max(actor_stage_arg(a, 0), 0);     // ticks to wait
}
static void lavaarch_think(Actor* a){
    int rail = actor_rail(a), key = actor_switch_key(a, SWITCH_A), speed = actor_stage_arg(a, 1);
    if(rail < 0 || (key >= 0 && !switch_on(key))) return;
    if(a->value > 0){
        if(--a->value == 0) hazard_sound(rail_position_at(rail, 0), SFX_ICEKING_BLOW);
        return;
    }
    a->target.x += FX(speed > 0 ? speed : 18);
    if(a->target.x > rail_length(rail) + ARCH_PIECES * ARCH_APART){ a->target.x = 0; a->value = ARCH_REST; return; }
    if(g_mario_star_power > 0) return;
    v3 at, front;
    for(int i = 0; i < ARCH_PIECES; i++)
        if(lavaarch_piece(a, i, &at, &front) && hazard_near(at, FX(85) + C_BODY_RADIUS)){ mario_receive_enemy_attack_fire(at); return; }
}
static void lava_reactor_figures(const CameraView* view){
    for(int i = 0; i < g_game.actor_count; i++){
        const Actor* a = &g_game.actors[i];
        if(a->active && a->type == OBJ_LAVABUBBLE && a->state != FLAME_OUT) fire_at(FIRE_BUBBLE, a->position, a->velocity, a->up, a->front, 64);
        if(!a->active || a->type != OBJ_LAVAARCH) continue;
        v3 at, front;
        for(int k = 0; k < ARCH_PIECES; k++){
            if(!lavaarch_piece(a, k, &at, &front) || !view_sphere_visible(view, at, FX(300))) continue;
            Figure* f = extra_figure(figure_lavaarch, at, v3_tangent14(gravity_up_at(at, a->up), front, a->up), front);
            if(!f) return;
            fx size = 64 * (10 - 2 * k) / 10 + 32;
            f->scale = V3(size, size, size);
            extra_figure_show(f);
        }
    }
}

// --- the king's second fight: called from otaking.c ------------------------------------------------------------------------------
static bool otaking2(void){ return g_game.stage_index == STAGE_LAVAREACTOR; }
static bool otaking_bareheaded(const Figure* f){                // the crown flew off at the second hit, both times
    for(int i = 0; i < g_game.actor_count; i++){
        const Actor* a = &g_game.actors[i];
        if(a->type == OBJ_OTAKING && &a->figure == f) return a->health >= 2 && a->state != OTAKING_POWERUP;
    }
    return false;
}
static bool otaking2_wakes(const Actor* a){ return g_game.player.on_ground && actor_mario_within(a, FX(3800)); }
static int otaking2_returned(const Actor* a){ return otaking2() ? fx_max(a->health, 1) : a->health; }     // he throws the first one back as well
static void otaking2_tick(Actor* a){
    if(!otaking2()) return;
    bool over = a->state == OTAKING_DOWN || a->state == OTAKING_GONE;
    if(a->state == OTAKING_FIRE_WAIT && a->timer == 1 && !a->health && !a->args[2] && g_audio.current_music != MUSIC_BOSS_01_A) audio_play_music(MUSIC_BOSS_01_A);
    switch_set(actor_switch_key(a, SWITCH_B), a->health == 2 && a->state < OTAKING_DAMAGE);                 // his crown is gone: meteors
    if(over){
        if(a->timer < 3) for(int i = 0; i < g_game.actor_count; i++) if(g_game.actors[i].active && g_game.actors[i].type == OBJ_LAVABUBBLE) lavabubble_put_out(&g_game.actors[i]);
        return;
    }
    if(!a->health || g_game.tick % 30) return;                // from his first hit on: the flames that sleep near Mario
    const Stage* stage = &g_game.stage;
    v3 mario = g_game.player.figure.position;
    for(uint32_t i = 0; i < stage->header->object_count; i++){
        const StageObject* o = &stage->objects[i];
        if(o->type != OBJ_LAVABUBBLE) continue;
        v3 d = v3_sub(V3(o->position[0], o->position[1], o->position[2]), mario);
        if(fx_abs(d.x) < FX(1700) && fx_abs(d.y) < FX(1700) && fx_abs(d.z) < FX(1700)) switch_set(stage_object_switch(o, SWITCH_APPEAR), true);
    }
}
