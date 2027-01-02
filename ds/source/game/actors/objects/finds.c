// Things to find, open and break in the new galaxies: treasure chests, cages, shells that pull Mario through the water, lost Lumas,
// givers of star bits, switches for a spin, and groups of Goombas that have to go.

// --- shells for the water: taken by touch, they make Mario faster; a spin sends them off ------------------------------------------
enum { SS_WAIT = 64, SS_HELD, SS_SHOT, SS_GONE };
static int16_t g_shell_held = -1;
static Actor* shell_in_hand(void){
    Actor* a = g_shell_held >= 0 ? &g_game.actors[g_shell_held] : NULL;
    return a && a->active && (a->type == OBJ_SWIMSHELL || a->type == OBJ_GOLDSHELL) && a->state == SS_HELD ? a : NULL;
}
static bool shell_swims(void){ return shell_in_hand() != NULL; }
static void swim_shell_init(Actor* a, const StageObject* o){ (void)o; a->args[2] = 0; actor_set_state(a, SS_WAIT, -1); }
static bool swim_shell_hidden(const Actor* a){ return a->state == SS_GONE; }
static bool chest_struck(Actor* by, v3 at);
static void swim_shell_think(Actor* a){
    Player* p = &g_game.player;
    switch(a->state){
    case SS_WAIT: {
        int rail = actor_rail(a);
        if(rail >= 0){                                         // the golden one swims its round
            fx at = (fx)((uint32_t)(++a->args[2]) * 9u % (uint32_t)rail_length(rail));
            v3 next = rail_position_at(rail, at);
            a->front = v3_tangent14(v3_sub(next, a->position), a->up, a->front);
            a->position = next;
            if(a->args[2] > 30000) a->args[2] = 0;
        } else a->front = v3_rotate_axis14(a->front, a->up, DEG(1));
        if(!shell_in_hand() && a->timer > 30 && p->action != MA_DEATH && actor_mario_within(a, FX(160))){
            g_shell_held = (int16_t)actor_index(a);
            audio_play_effect(SFX_SHELL_TAKE_WATER, 3);
            actor_set_state(a, SS_HELD, -1);
        }
        break; }
    case SS_HELD:
        a->up = p->up; a->front = p->front;
        if(g_swim.active){ a->up = v3_from_i16(g_swim.body_up); a->front = v3_from_i16(g_swim.body_front); }        // where he swims to, up or down too
        a->position = v3_add(p->figure.position, v3_add(v3_scale14(p->up, FX(62)), v3_scale14(a->front, FX(95))));
        if(p->action == MA_DAMAGE || p->action == MA_DAMAGE_FALL || p->action == MA_DEATH){ g_shell_held = -1; actor_set_state(a, SS_GONE, -1); }
        else if(a->timer > 15 && g_mario.attack_timer > 0){
            g_shell_held = -1;
            a->velocity = a->front;
            audio_play_effect(SFX_SHELL_LAUNCH_WATER, 4);
            actor_set_state(a, SS_SHOT, -1);
        }
        break;
    case SS_SHOT: {
        v3 goal;
        if(fin_sought(a->position, &goal)) a->velocity = v3_direction14(v3_add(v3_scale14(a->velocity, R14(0.8f)), v3_scale14(v3_direction14(v3_sub(goal, a->position), a->velocity), R14(0.2f))), a->velocity);
        v3 next = v3_add(a->position, v3_scale14(a->velocity, FX(46)));
        a->front = v3_rotate_axis14(a->front, a->up, DEG(24));
        RayHit hit;
        bool over = a->timer > 110 || chest_struck(a, next) || fin_struck(next) || gunner_struck(next);
        for(int i = 0; i < g_game.actor_count && !over; i++){
            Actor* b = &g_game.actors[i];
            if(!b->active || v3_length_exact(v3_sub(actor_centre(b), next)) > FX(140)) continue;
            if(b->type == OBJ_KURIBO || b->type == OBJ_KURIBOMINI) kuribo_blown_away(b, a);
            else if(critter_is(b) && b->state != CR_AWAY) critter_blown(b);
            else continue;
            over = true;
        }
        if(!over && collision_ray(a->position, next, &hit, 0)){ audio_play_effect(SFX_SHELL_REBOUND, 2); over = true; }
        a->position = next;
        if(over) actor_set_state(a, SS_GONE, -1);
        break; }
    default:                                                   // another one where it was
        if(a->timer < 180) break;
        a->position = a->home;
        a->args[2] = 0;
        actor_set_state(a, SS_WAIT, -1);
    }
}

// --- chests: wooden ones open to a spin, cracked ones to a shell or a Bob-omb, golden ones only to the golden shell -----------------
enum { CH_SHUT = 64, CH_OPENS, CH_OPEN };
enum { IN_NOTHING, IN_COIN, IN_ONEUP, IN_LIFE, IN_BLUECHIP, IN_YELLOWCHIP, IN_AIR };      // args[7], written by tools/galaxy.py
static int chest_clip(const Actor* a){ return a->type == OBJ_CHEST ? ANIM_CHEST_OPEN : a->type == OBJ_CRACKEDCHEST ? ANIM_CRACKEDCHEST_OPEN : ANIM_GOLDCHEST_OPEN; }
static void chest_init(Actor* a, const StageObject* o){ (void)o; actor_set_state(a, CH_SHUT, chest_clip(a)); a->anim_frame = 0; }
static void chest_open(Actor* a){
    sound_play(SE_OJ_TREASURE_BOX_OPEN, a->position);
    actor_set_state(a, CH_OPENS, chest_clip(a));
    actor_restart_anim(a, chest_clip(a));
}
static bool chest_struck(Actor* by, v3 at){
    for(int i = 0; i < g_game.actor_count; i++){
        Actor* a = &g_game.actors[i];
        if(!a->active || a->state != CH_SHUT || (a->type != OBJ_CHEST && a->type != OBJ_CRACKEDCHEST && a->type != OBJ_GOLDCHEST)) continue;
        if(v3_length_exact(v3_sub(actor_centre(a), at)) > FX(210)) continue;
        if(a->type == OBJ_GOLDCHEST && (!by || by->type != OBJ_GOLDSHELL)) sound_play(SE_OJ_TERAS_BOX_GOLD_REFUSE, a->position);
        else chest_open(a);
        return true;
    }
    return false;
}
static void chest_think(Actor* a){
    actor_block_mario(a, FX(125), FX(150));
    if(a->state == CH_SHUT){
        a->anim_frame = 0;
        if(a->type == OBJ_CHEST && g_mario.attack_timer > 0 && actor_mario_within(a, FX(260))) chest_open(a);
        return;
    }
    if(a->state != CH_OPENS) { a->anim_frame = FX(1000); return; }
    if(a->timer == 10){
        v3 at = v3_add(a->position, v3_scale14(a->up, FX(130)));
        switch(actor_arg_or(a, 7, IN_NOTHING)){
        case IN_COIN: collectibles_pop(OBJ_COIN, at, a->up, 1); break;
        case IN_ONEUP: actor_spawn(OBJ_ONEUP, at, a->up, a->front); break;
        case IN_LIFE: actor_spawn(OBJ_LIFEUP, at, a->up, a->front); break;
        case IN_AIR: actor_spawn(OBJ_AIRBUBBLE, at, a->up, a->front); break;
        case IN_BLUECHIP: case IN_YELLOWCHIP: {
            Actor* chip = actor_spawn(actor_arg_or(a, 7, 0) == IN_BLUECHIP ? OBJ_BLUECHIP : OBJ_YELLOWCHIP, at, a->up, a->front);
            if(chip) chip->args[0] = (int16_t)actor_arg_or(a, 0, 0);
            break; }
        default: switch_set(actor_switch_key(a, SWITCH_A), true); break;
        }
    }
    if(a->timer >= 34){
        switch_set(actor_switch_key(a, SWITCH_DEAD), true);
        if(a->type == OBJ_GOLDCHEST) notes_star_come(a);
        actor_set_state(a, CH_OPEN, chest_clip(a));
    }
}

// --- cages that only a Bullet Bill, a Bob-omb or a shell breaks ----------------------------------------------------------------------
static void breakcage_init(Actor* a, const StageObject* o){ (void)o; actor_set_state(a, 64, -1); }
static void breakcage_burst(Actor* a){
    sound_play(SE_OJ_IRON_CAGE_BREAK, a->position);
    switch_set(actor_switch_key(a, SWITCH_A), true);
    switch_set(actor_switch_key(a, SWITCH_DEAD), true);
    burst_from(a->position, V3(0, 0, 0), a->up, 120, 34);
    if(a->type == OBJ_TURNCAGE && actor_has_switch(a, SWITCH_APPEAR)) notes_star_come(a);          // the one with the star in it
    actor_defeat(a, false);
}
static bool breakcage_hidden(const Actor* a){ return actor_has_switch(a, SWITCH_APPEAR) && !actor_switch_on(a, SWITCH_APPEAR); }
static void breakcage_think(Actor* a){
    if(breakcage_hidden(a)) return;
    fx r = a->radius;
    if(a->type == OBJ_TURNCAGE) a->front = v3_rotate_axis14(a->front, a->up, (fx)((int64_t)FX_TAU * actor_arg_or(a, 0, 10) / 36000));
    for(int i = 0; i < g_game.actor_count; i++){
        Actor* b = &g_game.actors[i];
        if(!b->active || (b->type != OBJ_KILLER && !(b->type == OBJ_SWIMSHELL && b->state == SS_SHOT))) continue;
        if(v3_length_exact(v3_sub(b->position, a->position)) > r + FX(110)) continue;
        actor_defeat(b, false);
        breakcage_burst(a);
        return;
    }
    v3 to = v3_sub(mario_centre(), a->position);
    fx away = v3_length_exact(to);
    if(away < r && away > FX(20) && g_game.player.action != MA_DEATH && !g_mario_held){          // solid from outside
        v3 way = v3_direction14(to, a->up);
        g_game.player.figure.position = v3_add(g_game.player.figure.position, v3_scale14(way, r - away));
    }
}

// --- lost Lumas: a touch or a spin frees them, they follow Mario, and the last one brings the star -----------------------------------------
#define LUMAS 5
static struct { v3 at[LUMAS], speed[LUMAS]; int8_t found, all; int16_t left; } g_lumas EWRAM_BSS;
static void finds_reset(void){
    g_lumas.found = 0; g_lumas.left = 0; g_shell_held = -1;
    for(int i = 0; i < WRENCHES; i++) g_thrown[i].left = 0;
    for(int i = 0; i < BURSTS; i++) g_bursts[i].left = 0;
    puffs_reset();
}
static void straytico_init(Actor* a, const StageObject* o){ (void)o; actor_set_state(a, 64, ANIM_LOSTLUMA_WAIT); }
static void straytico_think(Actor* a){
    int key = actor_switch_key(a, SWITCH_APPEAR);
    bool out = key < 0 || switch_on(key);
    actor_show_model(a, out);
    if(!out) return;
    a->front = v3_rotate_axis14(a->front, a->up, DEG(2));
    if(actor_mario_within(a, FX(900))) sound_hold(SE_SM_LV_STRAYTICO_WAIT, a->position, 200, 128);
    if(!actor_mario_within(a, FX(g_mario.attack_timer > 0 ? 260 : 190)) || g_lumas.found >= LUMAS || g_game.player.action == MA_DEATH) return;
    sound_play(SE_OJ_ITEM_BUBBLE_BREAK, a->position);
    sound_play(SE_SV_STRAYTICO_GLAD, a->position);
    sound_here(SE_SM_STRAYTICO_GET);
    g_lumas.at[g_lumas.found] = a->position;
    g_lumas.speed[g_lumas.found++] = V3(0, 0, 0);
    switch_set(actor_switch_key(a, SWITCH_A), true);
    actor_defeat(a, false);
}
static void collecttico_think(Actor* a){
    const Player* p = &g_game.player;
    v3 over = v3_add(p->figure.position, v3_scale14(p->up, FX(150)));
    bool all = g_lumas.found >= LUMAS;
    if(all && g_lumas.left == 0){ g_lumas.left = 200; sound_here(SE_SM_STRAYTICO_FUSION); }
    v3 side = v3_cross14(p->up, p->front);
    for(int i = 0; i < g_lumas.found; i++){
        v3* at = &g_lumas.at[i];
        if(all && g_lumas.left > 1){                           // together they circle above him, ever closer
            fx turn = (fx)(FX_TAU * i / LUMAS + (int64_t)FX_TAU * g_lumas.left * 4 / 360), wide = FX(60 + g_lumas.left * 2);
            v3 goal = v3_add(v3_add(over, v3_scale14(p->up, FX(150))), v3_add(v3_scale14(p->front, fx_mul(fx_cos(turn), wide)), v3_scale14(side, fx_mul(fx_sin(turn), wide))));
            *at = v3_add(*at, V3((goal.x - at->x) / 6, (goal.y - at->y) / 6, (goal.z - at->z) / 6));
            continue;
        }
        v3 goal = i ? g_lumas.at[i - 1] : over, to = v3_sub(goal, *at);
        fx away = v3_length_exact(to), wish = i ? FX(150) : FX(230);
        if(away > FX(2000)){ *at = goal; g_lumas.speed[i] = V3(0, 0, 0); continue; }
        if(away > wish) g_lumas.speed[i] = v3_add(g_lumas.speed[i], v3_scale14(v3_direction14(to, p->up), V16(away > FX(700) ? 1.6f : 0.6f)));
        g_lumas.speed[i] = v3_scale14(g_lumas.speed[i], R14(0.94f));
        *at = v3_add(*at, V3(g_lumas.speed[i].x >> 8, g_lumas.speed[i].y >> 8, g_lumas.speed[i].z >> 8));
    }
    if(all && g_lumas.left > 1){
        sound_hold(SE_SM_LV_STRAYTICO_COMPLETE, over, 256, 128);
        if(--g_lumas.left == 1){
            v3 stood = a->position;
            a->position = v3_add(over, v3_scale14(p->up, FX(150)));
            switch_set(actor_switch_key(a, SWITCH_A), true);
            notes_star_come(a);
            a->position = stood;
            g_lumas.found = 0; a->active = 0;
        }
    }
}

// --- givers of star bits ---------------------------------------------------------------------------------------------------------------
static void bitmother_init(Actor* a, const StageObject* o){ (void)o; a->args[2] = 0; a->args[1] = 0; actor_set_state(a, 64, -1); }
static bool bitmother_hidden(const Actor* a){ int key = actor_switch_key(a, SWITCH_APPEAR); return key >= 0 && !switch_on(key); }
static void bitmother_think(Actor* a){
    if(bitmother_hidden(a)) return;
    int rail = actor_rail(a), n = fx_max(actor_arg_or(a, 0, 6), 1);
    a->front = v3_rotate_axis14(a->front, a->up, DEG(10));
    if(rail < 0){
        if(g_mario.attack_timer > 0 && actor_mario_within(a, FX(240))){
            sound_play(SE_OJ_STAR_PIECE_BURST, a->position);
            collectibles_pop(OBJ_STARBIT, a->position, a->up, fx_min(n, 10));
            actor_defeat(a, false);
        }
        return;
    }
    fx len = rail_length(rail) - 1;
    if(a->args[2] == 0) sound_play(SE_OJ_STAR_PIECE_MO_ST, a->position);
    fx way = (fx)(++a->args[2]) * FX(fx_max(actor_arg_or(a, 2, 15), 1));
    a->position = rail_position_at(rail, fx_min(way, len));
    a->up = gravity_up_at(a->position, a->up);
    sound_hold(SE_OJ_LV_STAR_PIECE_MO_MV, a->position, 256, 128);
    if((int64_t)way * n / len > a->args[1]){ a->args[1]++; collectibles_pop(OBJ_STARBIT, a->position, a->up, 1); }
    if(way >= len){
        sound_play(SE_OJ_STAR_PIECE_MO_ED, a->position);
        switch_set(actor_switch_key(a, SWITCH_DEAD), true);
        actor_defeat(a, false);
    }
}
static void bitring_think(Actor* a){                          // a ring of them around Mario when its switch goes on
    if(!actor_switch_on(a, SWITCH_A) || (actor_has_switch(a, SWITCH_B) && actor_switch_on(a, SWITCH_B))) return;
    const Player* p = &g_game.player;
    int n = fx_min(actor_arg_or(a, 0, 6), 10);
    v3 side = v3_cross14(p->up, p->front);
    for(int i = 0; i < n; i++){
        fx turn = (fx)(FX_TAU * i / n);
        v3 way = v3_add(v3_scale14(side, fx_cos(turn) << 6), v3_scale14(p->front, fx_sin(turn) << 6));
        Actor* b = actor_spawn_reuse(OBJ_STARBIT, v3_add(p->figure.position, v3_add(v3_scale14(way, FX(250)), v3_scale14(p->up, FX(60)))), p->up, way);
        if(!b) break;
        b->figure.model = (const FigureHeader*)starbit_figures[i % 6];
    }
    a->active = 0;
}

// --- a switch for a spin --------------------------------------------------------------------------------------------------------------
static void lever_init(Actor* a, const StageObject* o){ (void)o; actor_set_state(a, actor_has_switch(a, SWITCH_A) && !actor_switch_on(a, SWITCH_A) ? 64 : 66, actor_has_switch(a, SWITCH_A) && !actor_switch_on(a, SWITCH_A) ? ANIM_SPINLEVER_WAIT : ANIM_SPINLEVER_ON); }
static void lever_think(Actor* a){
    actor_block_mario(a, FX(60), FX(150));
    if(a->state == 64 && g_mario.attack_timer > 0 && actor_mario_within(a, FX(230))){
        sound_play(SE_OJ_SPIN_LEVER_SW_HIT, a->position);
        actor_set_state(a, 65, ANIM_SPINLEVER_ON);
        actor_restart_anim(a, ANIM_SPINLEVER_ON);
    } else if(a->state == 65 && a->timer == 20){
        sound_play(SE_OJ_SPIN_LEVER_SW_ON, a->position);
        switch_set(actor_switch_key(a, SWITCH_A), true);
        a->state = 66;
    }
}

// --- the star that comes when all Goombas around are gone -----------------------------------------------------------------------------------
static void goombahunt_think(Actor* a){
    if(a->state == 65){                                        // all gone: a moment later
        if(a->timer == 1) sound_here(SE_SY_TOTAL_COMPLETE);
        if(a->timer < 120) return;
        switch_set(actor_switch_key(a, SWITCH_A), true);
        notes_star_come(a);
        a->active = 0;
        return;
    }
    if(a->timer & 15 || !actor_mario_within(a, FX(5000))) return;
    int left = 0;
    uint8_t bit = (uint8_t)(1 << (g_game.scenario - 1));
    for(uint32_t i = 0; i < g_game.stage.header->object_count; i++){
        const StageObject* o = &g_game.stage.objects[i];
        if(o->type == OBJ_KURIBO && o->args[7] == 77 && o->scenarios & bit && !stream_object_collected((int)i)) left++;
    }
    if(!left) actor_set_state(a, 65, -1);
}

static void finds_figures(const CameraView* view){
    (void)view;
    topmaniac_figures();
    for(int i = 0; i < WRENCHES; i++) if(g_thrown[i].left > 0){
        v3 way = v3_rotate_axis14(v3_tangent14(g_thrown[i].velocity, g_thrown[i].up, g_game.player.front), g_thrown[i].up, DEG(20) * (g_thrown[i].left % 18));
        Figure* f = extra_figure(g_thrown[i].model, g_thrown[i].at, g_thrown[i].up, way);
        if(f) extra_figure_show(f);
    }
    for(int i = 0; i < g_lumas.found; i++){
        v3 up = g_game.player.up;
        Figure* f = extra_figure(figure_lostluma, g_lumas.at[i], up, v3_tangent14(v3_sub(g_game.player.figure.position, g_lumas.at[i]), up, g_game.player.front));
        if(f){ figure_play(f, (const FigureHeader*)figure_lostluma, ANIM_LOSTLUMA_CHASE, FX((g_game.tick + (uint32_t)i * 7u) % 30u)); extra_figure_show(f); }
    }
}
