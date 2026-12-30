// Objects that open the way when something has been done. What they wait for and what they set are the level's own switches

// --- runaway: keeps away from Mario along the ground and is caught by touching it. Three of them and the counter sets its switch --
enum { RUNAWAY_AWAY = 64, RUNAWAY_SITS, RUNAWAY_RUNS, RUNAWAY_CAUGHT };
#define RUNAWAYS_WANTED 3
static uint8_t g_runaways_caught;
static void gate_objects_reset(void){ g_runaways_caught = 0; }

static void runaway_init(Actor* a, const StageObject* o){
    a->velocity = V3(0, 0, 0);
    actor_set_state(a, RUNAWAY_AWAY, -1);
}
static bool runaway_hidden(const Actor* a){ return a->state == RUNAWAY_AWAY; }
static void runaway_think(Actor* a){
    if(a->state == RUNAWAY_AWAY){
        int key = actor_switch_key(a, SWITCH_APPEAR);
        if(key < 0 || switch_on(key)){ actor_set_state(a, RUNAWAY_SITS, -1); hazard_sound(a->position, SFX_STARBIT); }
        return;
    }
    if(a->state == RUNAWAY_CAUGHT){
        a->figure.scale = V3(64, 64, 64 + 8 * (a->timer % 8 < 4));
        if(a->timer > 40) a->active = 0;
        return;
    }
    a->up = v3_direction14(v3_add(v3_scale14(a->up, R14(0.8f)), v3_scale14(gravity_up_at(a->position, a->up), R14(0.2f))), a->up);
    v3 away = v3_reject14(v3_sub(a->position, g_game.player.figure.position), a->up);
    int32_t far = v3_length_exact(away);
    if(hazard_near(actor_centre(a), FX(90) + C_BODY_RADIUS)){
        g_runaways_caught++;
        audio_play_effect(SFX_CAPTURE_ON, 3);
        actor_set_state(a, RUNAWAY_CAUGHT, -1);
        return;
    }
    if(a->state == RUNAWAY_SITS){ if(far < FX(700)) actor_set_state(a, RUNAWAY_RUNS, -1); return; }
    if(far > FX(1300)){ actor_set_state(a, RUNAWAY_SITS, -1); return; }
    // a little slower than Mario runs, with a rest now and then, and never in a straight line
    int beat = a->timer % 150;
    if(beat > 115) return;
    fx bend = (fx)((int64_t)fx_sin((fx)((int64_t)FX_TAU * (a->timer % 110) / 110)) * DEG(50) / FX_ONE);
    v3 way = v3_rotate_axis14(v3_direction14(away, a->front), a->up, bend);
    v3 next = v3_add(a->position, v3_scale14(way, FX(11)));
    RayHit hit;
    if(collision_ray(v3_add(a->position, v3_scale14(a->up, FX(50))), v3_add(next, v3_add(v3_scale14(a->up, FX(50)), v3_scale14(way, FX(60)))), &hit, 0))
        next = v3_add(a->position, v3_scale14(v3_rotate_axis14(way, a->up, DEG(90)), FX(11)));      // along the wall
    a->front = v3_tangent14(v3_direction14(v3_sub(next, a->position), a->front), a->up, a->front);
    v3 before = a->position;
    a->position = next;
    if(!actor_stick_to_ground(a)) a->position = before;       // an edge: not over it
    a->figure.scale = V3(64, 64, 64 + (a->timer % 16 < 8 ? 6 : -6));
}
static void runaway_counter_init(Actor* a, const StageObject* o){}
static void runaway_counter_think(Actor* a){
    if(g_runaways_caught < RUNAWAYS_WANTED || a->state) return;
    a->state = 1;
    switch_set(actor_switch_key(a, SWITCH_A), true);
}

// --- a place that does its part when Mario comes: waits for switch A if another one follows, then sets that ----------------------
static void meeting_init(Actor* a, const StageObject* o){}
static void meeting_think(Actor* a){
    int wait = actor_switch_key(a, SWITCH_A), then = actor_switch_key(a, SWITCH_DEAD);
    if(then < 0){ then = wait; wait = -1; }
    if(then < 0 || switch_on(then) || (wait >= 0 && !switch_on(wait)) || !hazard_near(a->position, FX(900))) return;
    switch_set(then, true);
}
// one that talks and has switches: B when Mario has come, the last one (a launcher, a pipe) once A is done and he comes back
static void helper_think(Actor* a){
    talk_actor_think(a);
    if(g_game.stage_index < STAGE_GATEWAY || !actor_has_switch(a, SWITCH_DEAD) || !hazard_near(a->position, FX(500))) return;
    int wait = actor_switch_key(a, SWITCH_A);
    if(actor_has_switch(a, SWITCH_B)) switch_set(actor_switch_key(a, SWITCH_B), true);
    if(wait < 0 || switch_on(wait)) switch_set(actor_switch_key(a, SWITCH_DEAD), true);
}
static bool never_shown(const Actor* a){ return true; }

// --- cage: in the way until its switch is on -------------------------------------------------------------------------------------
static int cage_key(const Actor* a){
    int key = actor_switch_key(a, SWITCH_B);
    if(key >= 0) return key;
    for(int i = 0; i < (int)g_game.stage.header->object_count; i++){       // or when the level's panels are solved
        const StageObject* o = &g_game.stage.objects[i];
        if(o->type == OBJ_FLIPPANELOBSERVER) return stage_object_switch(o, SWITCH_A);
    }
    return -1;
}
static void cage_init(Actor* a, const StageObject* o){         // the bars of the original have too many corners for a figure: a crystal cage instead
    a->value = (int16_t)cage_key(a);
    int size = a->type == OBJ_HEAVENSDOORINSIDECAGE ? 130 : 64;
    a->figure.scale = V3(size, size, size);
}
static void cage_think(Actor* a){
    if(a->value >= 0 && switch_on(a->value)){
        hazard_sound(a->position, SFX_CRYSTAL_CAGE_S_BREAK);
        a->active = 0;
        return;
    }
    fx reach = a->type == OBJ_HEAVENSDOORINSIDECAGE ? FX(420) : FX(190);
    v3 d = v3_sub(mario_centre(), a->position);
    int32_t far = v3_length_exact(d);
    if(far >= reach || g_mario_held) return;                  // out again the way he came in
    mario_nudge(v3_scale14(v3_direction14(d, a->up), reach - far));
}

// --- enemies that come together; when all are beaten the switch goes on. A chief is one large one ---------------------------------
#define GROUP_SIZE 5
static bool group_is_chief(const Actor* a){ return a->type == OBJ_KURIBOCHIEF; }
static void enemy_group_init(Actor* a, const StageObject* o){ a->state = AS_IDLE; a->value = 0; }
static void enemy_group_think(Actor* a){
    int key = actor_switch_key(a, SWITCH_APPEAR);
    if(a->value == 0){
        if((key >= 0 && !switch_on(key)) || !hazard_near(a->position, FX(2500))) return;
        int n = group_is_chief(a) ? 1 : GROUP_SIZE;
        for(int i = 0; i < n; i++){
            v3 way = v3_rotate_axis14(a->front, a->up, (fx)((int64_t)FX_TAU * i / n));
            Actor* b = actor_spawn(OBJ_KURIBO, v3_add(a->position, v3_add(v3_scale14(way, n > 1 ? FX(260) : 0), v3_scale14(a->up, FX(60)))), a->up, way);
            if(!b) continue;
            kuribo_init(b, NULL);
            b->args[3] = (int16_t)(1000 + actor_index(a));
        }
        a->value = 1;
        return;
    }
    int left = 0;
    for(int i = 0; i < g_game.actor_count; i++){
        Actor* b = &g_game.actors[i];
        if(!b->active || b->type != OBJ_KURIBO || b->args[3] != 1000 + actor_index(a)) continue;
        left++;
        if(group_is_chief(a)){ b->figure.scale = V3(150, 150, 150); b->radius = FX(150); }
    }
    if(left) return;
    if(a->value == 1){ a->value = 2; switch_set(actor_switch_key(a, SWITCH_A), true); }
}
