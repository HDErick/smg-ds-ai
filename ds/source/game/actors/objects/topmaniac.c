// Topmaniac: the great top in the electric arenas of Battlerock and Dreadnought. Its order of things, times and speeds are the original's:
// it winds up and charges; a jump onto its button pulls the needles in; then it flees for seven seconds, and a spin sends it into the
// electric fence. Three times. From the second round on it sends out small spiked tops.
enum { TM_SLEEPS = 64, TM_SIGN, TM_PURSUE, TM_TURN, TM_PRESSED, TM_WEAK, TM_AWARE, TM_BLOWN, TM_SHOCKED, TM_BACK, TM_GONE };
#define TM_HITS 3
#define TM_FENCE FX(1000)                // from the middle of the arena to the fence
static void topmaniac_init(Actor* a, const StageObject* o){
    (void)o;
    a->health = 0;                       // hits taken
    a->args[1] = 0; a->args[2] = 0;
    a->radius = FX(170);
    actor_set_state(a, TM_SLEEPS, ANIM_TOPMANIAC_WAIT);
}
static bool topmaniac_hidden(const Actor* a){ return a->state == TM_GONE; }
static void topmaniac_small(Actor* a){                      // two small ones, at most four about
    int about = 0;
    for(int i = 0; i < g_game.actor_count; i++) about += g_game.actors[i].active && g_game.actors[i].type == OBJ_TOPSPIKE && g_game.actors[i].args[3] == 777;
    for(int i = 0; i < 2 && about + i < 4; i++){
        v3 way = v3_rotate_axis14(a->front, a->up, i ? DEG(100) : -DEG(100));
        Actor* b = actor_spawn(OBJ_TOPSPIKE, v3_add(a->position, v3_add(v3_scale14(way, FX(100)), v3_scale14(a->up, FX(120)))), a->up, way);
        if(!b) return;
        critter_init(b, NULL);
        b->home = a->home;
        b->args[3] = 777;
        b->velocity = v3_add(v3_scale14(way, V16(10)), v3_scale14(a->up, V16(20)));
        sound_play(SE_BM_BBEGO_PURSUE_START, a->position);
    }
}
static void topmaniac_push(Actor* a, fx strength){
    v3 away = v3_tangent14(actor_to_mario(a), g_game.player.up, g_game.player.front);
    if(g_game.player.action == MA_DEATH || g_mario_held) return;
    mario_take_off(JUMP_FORCED, v3_add(v3_scale14(away, strength), v3_scale14(g_game.player.up, V16(12))), true);
    a->velocity = v3_scale14(away, -strength / 2);
    sound_play(SE_EM_BEGOMAN_COLLI, a->position);
    a->args[2] = 25;
}
static void topmaniac_think(Actor* a){
    Player* p = &g_game.player;
    bool alive = p->action != MA_DEATH;
    fx turn = 0, friction = R14(0.95f);
    v3 to = actor_to_mario(a);
    if(a->args[2]) a->args[2]--;
    switch(a->state){
    case TM_SLEEPS:
        turn = FX_TAU * 15 / 700;
        if(alive && p->on_ground && actor_mario_within(a, FX(1100))){
            audio_play_music(MUSIC_BOSS_01_A);
            switch_set(actor_switch_key(a, SWITCH_A), true);
            actor_set_state(a, TM_SIGN, ANIM_TOPMANIAC_SIGN);
        }
        break;
    case TM_SIGN:
        if(a->timer == 1) sound_play(SE_BM_BBEGO_PRE_PURSUE, a->position);
        turn = FX_TAU / 12; friction = R14(0.8f);
        if(a->timer >= 40){ sound_play(SE_BM_BBEGO_PURSUE_START, a->position); a->target = v3_tangent14(to, a->up, a->front); actor_set_state(a, TM_PURSUE, ANIM_TOPMANIAC_SPIN); }
        break;
    case TM_PURSUE: {
        v3 want = v3_tangent14(to, a->up, a->target);
        a->target = v3_tangent14(v3_blend14(a->target, want, R14(0.045f)), a->up, want);
        a->velocity = v3_add(a->velocity, v3_scale14(a->target, V16(0.75f)));
        turn = FX_TAU / 12; friction = R14(0.955f);
        sound_hold(SE_BM_LV_BBEGO_PURSUE, a->position, 256, 128);
        if(a->timer >= 200 || !alive){
            if(a->health >= 1) topmaniac_small(a);
            actor_set_state(a, TM_TURN, ANIM_TOPMANIAC_SPIN);
        }
        break; }
    case TM_TURN:
        turn = FX_TAU / 15;
        sound_hold(SE_BM_LV_BBEGO_TURN, a->position, 256, 128);
        if(a->timer >= 90 && alive) actor_set_state(a, TM_SIGN, ANIM_TOPMANIAC_SIGN);
        break;
    case TM_PRESSED:
        turn = FX_TAU / 25; friction = R14(0.9f);
        if(a->timer >= 80) actor_set_state(a, TM_WEAK, ANIM_TOPMANIAC_WAIT);
        break;
    case TM_WEAK: {                                           // flees, a little to the side
        turn = FX_TAU / (a->timer > 360 ? 8 : 30);
        v3 away = v3_tangent14(v3_neg(to), a->up, a->front);
        if(actor_mario_within(a, FX(600))) a->velocity = v3_add(a->velocity, v3_add(v3_scale14(away, V16(0.5f)), v3_scale14(v3_cross14(a->up, away), V16(0.35f))));
        sound_hold(a->timer >= 360 ? SE_BM_LV_BBEGO_ALARM_FAST : a->timer >= 240 ? SE_BM_LV_BBEGO_ALARM : SE_BM_LV_BBEGO_ROT_WEAK, a->position, 256, 128);
        if(a->timer >= 420) actor_set_state(a, TM_AWARE, ANIM_TOPMANIAC_RECOVER);
        break; }
    case TM_AWARE:
        turn = FX_TAU / 40;
        if(a->timer == 30) sound_play(SE_BM_BBEGO_NEEDLE_ON, a->position);
        if(a->timer >= 60) actor_set_state(a, TM_SIGN, ANIM_TOPMANIAC_SIGN);
        break;
    case TM_BLOWN:
        turn = FX_TAU / 9; friction = R14(0.985f);
        sound_hold(SE_EM_LV_BEGOMAN_SPARK, a->position, 256, 128);
        if(a->timer >= 90) actor_set_state(a, TM_WEAK, ANIM_TOPMANIAC_WAIT);
        break;
    case TM_SHOCKED:
        a->velocity = V3(0, 0, 0);
        if(a->timer == 1){ sound_play(SE_EM_BEGOMAN_ELEC_DAMAGE, a->position); camera_shake(2); }
        if(a->timer == 30){ sound_play(SE_OJ_STAR_PIECE_BURST, a->position); collectibles_pop(OBJ_STARBIT, v3_add(a->position, v3_scale14(a->up, FX(150))), a->up, 8); }
        if(a->timer < 110) break;
        if(a->health >= TM_HITS){
            sound_play(SE_BM_BBEGO_DEAD, a->position);
            for(int i = 0; i < 8; i++) burst_from(a->position, v3_scale14(v3_rotate_axis14(a->front, a->up, FX_TAU * i / 8), V16(9)), a->up, 100, 34);
            for(int i = 0; i < g_game.actor_count; i++) if(g_game.actors[i].active && g_game.actors[i].type == OBJ_TOPSPIKE && g_game.actors[i].args[3] == 777) critter_blown(&g_game.actors[i]);
            switch_set(actor_switch_key(a, SWITCH_DEAD), true);
            if(!boss_power_star_appear(a, v3_add(a->home, v3_scale14(a->up, FX(400))), FX(2500), true, BOSS_AFTER_BGM)) power_stars_reveal_near(a, FX(2500));
            actor_set_state(a, TM_GONE, -1);
            return;
        }
        sound_play(SE_BM_BBEGO_BIG_JUMP, a->position);
        a->target = a->position;
        actor_set_state(a, TM_BACK, ANIM_TOPMANIAC_RECOVER);
        break;
    case TM_BACK: {                                           // in one jump to the middle
        int32_t t = fx_min(a->timer * N14_ONE / 60, N14_ONE);
        a->position = v3_add(v3_add(a->target, v3_scale14(v3_sub(a->home, a->target), t)), v3_scale14(a->up, mul14(FX(600), mul14(t, N14_ONE - t)) * 4));
        a->front = v3_rotate_axis14(a->front, a->up, FX_TAU / 20);
        if(a->timer < 60) return;
        sound_play(SE_BM_BBEGO_NEEDLE_ON, a->position);
        camera_shake(1);
        if(a->health == TM_HITS - 1) audio_play_music(MUSIC_BOSS_01_B);
        topmaniac_small(a);
        actor_set_state(a, TM_SIGN, ANIM_TOPMANIAC_SIGN);
        return; }
    case TM_GONE:
        if(a->timer > 200) a->active = 0;
        return;
    }
    if(turn) a->front = v3_rotate_axis14(a->front, a->up, turn);
    if(a->state == TM_SLEEPS) return;
    actor_follow_gravity(a, R14(0.1f));
    actor_move(a, V16(3), friction, R14(0.98f));
    // the fence: it only hurts the top when it was sent there; otherwise it brakes before it
    v3 out = v3_reject14(v3_sub(a->position, a->home), a->up);
    fx away = v3_length_exact(out);
    if(away > TM_FENCE - FX(150)){
        v3 way = v3_direction14(out, a->front);
        if(a->state == TM_BLOWN){ a->health++; actor_set_state(a, TM_SHOCKED, ANIM_TOPMANIAC_SHOCK); return; }
        a->position = v3_sub(a->position, v3_scale14(way, away - (TM_FENCE - FX(150))));
        int32_t outward = v3_dot14(a->velocity, way);
        if(outward > 0) a->velocity = v3_sub(a->velocity, v3_scale14(way, outward + outward / 2));
    }
    if(a->state == TM_SHOCKED || a->args[2]) return;
    int contact = actor_mario_contact(a, FX(70));
    bool soft = a->state == TM_WEAK || a->state == TM_PRESSED;
    if(contact == CONTACT_NONE) return;
    if(contact == CONTACT_TRAMPLE || contact == CONTACT_HIPDROP){
        mario_take_off(JUMP_FORCED, v3_add(v3_scale14(p->up, V16(28)), v3_scale14(v3_tangent14(to, p->up, p->front), V16(6))), true);
        a->args[2] = 30;
        if(!soft && a->state != TM_BLOWN){
            sound_play(SE_BM_BBEGO_STOMPED, a->position);
            sound_play(SE_BM_BBEGO_NEEDLE_OFF, a->position);
            a->velocity = V3(0, 0, 0);
            actor_set_state(a, TM_PRESSED, ANIM_TOPMANIAC_PRESSED);
        }
        return;
    }
    if((contact == CONTACT_SPIN || contact == CONTACT_STAR) && soft && (a->state == TM_WEAK || a->timer > 30)){
        a->velocity = v3_add(v3_scale14(v3_tangent14(v3_neg(to), a->up, v3_neg(a->front)), V16(38)), v3_scale14(a->up, V16(8)));
        a->flags &= ~ACTOR_ON_GROUND;
        a->args[2] = 20;
        mario_spin_hop();
        sound_play(SE_EM_BEGOMAN_ROT_STOP, a->position);
        audio_play_effect(SFX_ENEMY_HIT, 4);
        actor_set_state(a, TM_BLOWN, ANIM_TOPMANIAC_SPIN);
        return;
    }
    topmaniac_push(a, V16(soft ? 10 : 24));
    if(contact == CONTACT_TOUCH && !soft && a->state == TM_PURSUE){ actor_hurt_mario(a, 1); a->args[2] = 60; }
}
static void topmaniac_figures(void){                          // its button, up while the needles are out
    for(int i = 0; i < g_game.actor_count; i++){
        const Actor* a = &g_game.actors[i];
        if(!a->active || a->type != OBJ_TOPMANIAC || a->state == TM_GONE) continue;
        Figure* f = extra_figure(figure_topmaniac_head, a->position, a->up, a->front);
        if(!f) return;
        f->scale = a->figure.scale;
        bool in = a->state == TM_PRESSED || a->state == TM_WEAK || a->state == TM_BLOWN;
        figure_play(f, (const FigureHeader*)figure_topmaniac_head, in ? ANIM_TOPMANIAC_HEAD_OFF : ANIM_TOPMANIAC_HEAD_ON, FX(in ? (a->state == TM_PRESSED ? fx_min(a->timer, 16) : 16) : 18));
        extra_figure_show(f);
    }
}
