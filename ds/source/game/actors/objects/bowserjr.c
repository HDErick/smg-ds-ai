// Bowser Jr. and his airship, at the end of dome 3. Models and animations come from the disc (tools/bosses.py); the fight is written
// anew, to play like the original: the ship hovers off the edge of the deck and fires, and Mario throws Koopa shells at it. Cannonballs
// at first, Bullet Bills from the first hit on, both at once from the second. At the third the ship goes down and he gets away in a pod.
enum { JR_AWAY = 64, JR_COMES, JR_TAUNTS, JR_HOVERS, JR_FIRES, JR_HURT, JR_ENDS, JR_ESCAPES, JR_GONE };
#define JR_HITS 3
#define JR_SHOTS 6
#define JR_FALL_TICKS 80                  // of a cannonball
static const v3 jr_deck = {FX(600), -FX(47800), FX(5470)};      // the middle of the original's deck; the ship is that way: -y
static EWRAM_BSS struct {
    struct { v3 at, from, to; int16_t age; bool bill; } shot[JR_SHOTS];         // age: ticks, 0 = none
    int16_t shots, swing;
    v3 pod;
} g_jr;

// From now on Mario starts over at the boss: number and zone of the original's own start there
static void boss_restart_here(int start, int zone){
    g_game.restart_id = start;
    g_game.restart_zone = zone;
}

static void bowserjr_reset(void){ memset(&g_jr, 0, sizeof g_jr); }
static void bowserjr_init(Actor* a, const StageObject* o){
    (void)o;
    a->health = 0;
    a->home = a->position;
    a->up = V3(0, 0, N14_ONE);
    a->front = V3(0, N14_ONE, 0);
    actor_set_state(a, JR_AWAY, ANIM_BOWSERJR_WAIT);
}
static bool bowserjr_hidden(const Actor* a){ return a->state == JR_AWAY || a->state >= JR_ESCAPES || (a->state == JR_HURT && a->timer < 90 && a->timer & 4); }
static Actor* bowserjr_here(void){
    for(int i = 0; i < g_game.actor_count; i++) if(g_game.actors[i].active && g_game.actors[i].type == OBJ_BOWSERJR) return &g_game.actors[i];
    return NULL;
}
static bool jr_mario_on_deck(void){
    v3 d = v3_sub(g_game.player.figure.position, jr_deck);
    return fx_abs(d.x) < FX(3600) && fx_abs(d.y) < FX(1900) && d.z > -FX(400) && d.z < FX(2500);
}

// Where a shell has to go, while there is a ship to hit
static bool bowserjr_target(v3* at){
    const Actor* a = bowserjr_here();
    if(!a || a->state < JR_COMES || a->state >= JR_ENDS) return false;
    *at = v3_add(a->position, v3_scale14(a->front, FX(500)));
    return true;
}
static void bowserjr_shell_hits(v3 at){
    Actor* a = bowserjr_here();
    camera_shake(1);
    audio_play_effect(SFX_METBO_EXPLODE, 4);
    if(!a || a->state < JR_TAUNTS || a->state >= JR_HURT) return;
    a->health++;
    collectibles_pop_spread(OBJ_STARBIT, at, a->up, 8, 60, 50);
    audio_play_effect(SFX_ICEKING_DAMAGE, 4);
    memset(g_jr.shot, 0, sizeof g_jr.shot);
    actor_set_state(a, a->health >= JR_HITS ? JR_ENDS : JR_HURT, ANIM_BOWSERJR_DAMAGE);
}

static void jr_shoot(const Actor* a, bool bill){
    for(int i = 0; i < JR_SHOTS; i++){
        if(g_jr.shot[i].age) continue;
        v3 side = v3_cross14(a->up, a->front), to = g_game.player.figure.position;
        g_jr.shot[i].from = g_jr.shot[i].at = v3_add(a->position, v3_add(v3_scale14(a->front, bill ? FX(300) : FX(1150)), v3_add(v3_scale14(side, bill ? (i & 1 ? FX(430) : -FX(430)) : 0), v3_scale14(a->up, -FX(150)))));
        g_jr.shot[i].to = bill ? a->front : to;                // a Bullet Bill keeps the way it flies in here
        g_jr.shot[i].bill = bill;
        g_jr.shot[i].age = 1;
        audio_play_effect(bill ? SFX_BUOY_EM_KILLER_FIRING : SFX_BUOYROCKET_KILLER_EXPLOSION, 3);
        return;
    }
}
static void jr_burst(int i, fx reach){
    v3 at = g_jr.shot[i].at;
    bool bill = g_jr.shot[i].bill;
    g_jr.shot[i].age = 0;
    camera_shake(1);
    audio_play_effect(SFX_METBO_EXPLODE, 3);
    if(hazard_near(at, reach + C_BODY_RADIUS)){ if(bill) mario_damage(at, 1); else mario_receive_enemy_attack_fire(at); }        // his shells are fire
}
static void jr_shots_tick(void){
    for(int i = 0; i < JR_SHOTS; i++){
        if(!g_jr.shot[i].age) continue;
        int t = g_jr.shot[i].age++;
        if(!g_jr.shot[i].bill){                                // in an arc to where Mario was
            v3 d = v3_sub(g_jr.shot[i].to, g_jr.shot[i].from);
            fx high = FX(520) * t / JR_FALL_TICKS * (JR_FALL_TICKS - t) / JR_FALL_TICKS * 4;
            g_jr.shot[i].at = v3_add(g_jr.shot[i].from, V3((fx)((int64_t)d.x * t / JR_FALL_TICKS), (fx)((int64_t)d.y * t / JR_FALL_TICKS), (fx)((int64_t)d.z * t / JR_FALL_TICKS) + high));
            if(t >= JR_FALL_TICKS || hazard_near(g_jr.shot[i].at, FX(80) + C_BODY_RADIUS)) jr_burst(i, FX(170));
            continue;
        }
        v3 want = v3_direction14(v3_sub(v3_add(g_game.player.figure.position, v3_scale14(g_game.player.up, FX(90))), g_jr.shot[i].at), g_jr.shot[i].to);
        if(t < 330) g_jr.shot[i].to = v3_blend14(g_jr.shot[i].to, want, R14(0.028f));
        v3 next = v3_add(g_jr.shot[i].at, v3_scale14(g_jr.shot[i].to, FX(t < 40 ? 22 : 13)));
        RayHit hit;
        bool wall = t > 40 && !(t & 1) && collision_ray(g_jr.shot[i].at, v3_add(next, v3_scale14(g_jr.shot[i].to, FX(60))), &hit, 0);
        g_jr.shot[i].at = next;
        if(wall || t > 420 || hazard_near(next, FX(60) + C_BODY_RADIUS)) jr_burst(i, FX(110));
    }
}

static void bowserjr_think(Actor* a){
    const Player* p = &g_game.player;
    if(a->state == JR_GONE || p->action == MA_DEATH) return;
    if(a->state > JR_AWAY && a->state < JR_ENDS) jr_shots_tick();
    // it sways from side to side; the more it was hit, the faster
    if(a->state >= JR_TAUNTS && a->state < JR_ENDS) g_jr.swing = (int16_t)((g_jr.swing + 2 + a->health) % 1440);
    v3 rest = v3_add(a->home, V3((fx)((int64_t)FX(950) * fx_sin(FX_TAU * g_jr.swing / 1440) / FX_ONE), 0, FX(40) * fx_sin(DEG(3) * (g_game.tick % 120)) / FX_ONE));
    v3 to = v3_tangent14(v3_sub(p->figure.position, a->position), V3(0, 0, N14_ONE), a->front);

    switch(a->state){
    case JR_AWAY:
        if(!jr_mario_on_deck() || !p->on_ground) return;
        audio_play_music(MUSIC_BOSS_06_A);
        boss_restart_here(0, 1);
        actor_set_state(a, JR_COMES, ANIM_BOWSERJR_WAIT);
        a->position = v3_add(rest, V3(0, -FX(6000), FX(1800)));
        return;
    case JR_COMES: {                                           // from behind the clouds
        int32_t left = fx_max(150 - a->timer, 0);
        a->position = v3_add(rest, V3(0, -(fx)((int64_t)FX(6000) * left * left / 22500), (fx)((int64_t)FX(1800) * left * left / 22500)));
        if(!left) actor_set_state(a, JR_TAUNTS, ANIM_BOWSERJR_ANGRY);
        return; }
    case JR_TAUNTS:
        a->position = rest;
        if(a->timer == 20) audio_play_effect(SFX_ICEKING_ANGRY1, 4);
        if(a->timer >= 100) actor_set_state(a, JR_HOVERS, ANIM_BOWSERJR_WAIT);
        return;
    case JR_HOVERS:
        actor_turn_toward(a, to, DEG(1));
        a->position = rest;
        if(a->timer < 130 - 30 * a->health) return;
        g_jr.shots = 0;
        actor_set_state(a, JR_FIRES, ANIM_BOWSERJR_TALK);
        return;
    case JR_FIRES: {
        actor_turn_toward(a, to, DEG(1));
        a->position = rest;
        if(!jr_mario_on_deck()) return;
        int most = 3 + a->health, wait = 46 - 6 * a->health;
        if(a->timer % wait == wait / 2){ jr_shoot(a, a->health == 1 ? g_jr.shots == 0 : a->health == 2 && !(g_jr.shots & 1)); g_jr.shots++; }
        if(g_jr.shots >= most && a->timer % wait == wait - 1) actor_set_state(a, JR_HOVERS, ANIM_BOWSERJR_WAIT);
        return; }
    case JR_HURT:
        a->position = v3_add(rest, V3(0, -FX(5) * fx_max(60 - fx_abs(a->timer - 60), 0), 0));
        a->up = v3_direction14(V3((fx)(mul14(R14(0.35f), fx_sin(DEG(6) * (a->timer % 60)) << 6) * fx_max(100 - a->timer, 0) / 100), 0, N14_ONE), a->up);
        a->front = v3_tangent14(a->front, a->up, a->front);
        if(a->timer == 100) actor_set_anim(a, ANIM_BOWSERJR_ANGRY);
        if(a->timer < 190) return;
        if(a->health == JR_HITS - 1) audio_play_music(MUSIC_BOSS_06_B);
        a->up = V3(0, 0, N14_ONE);
        a->front = v3_tangent14(a->front, a->up, V3(0, N14_ONE, 0));
        actor_set_state(a, JR_HOVERS, ANIM_BOWSERJR_WAIT);
        return;
    case JR_ENDS:                                              // the ship leans over and goes down
        if(a->timer % 20 == 10){ camera_shake(1); audio_play_effect(SFX_ROCK_BREAK, 3); }
        a->up = v3_direction14(V3(mul14(R14(0.6f), a->timer * N14_ONE / 170), 0, N14_ONE), a->up);
        a->front = v3_tangent14(a->front, a->up, a->front);
        a->position.z -= FX(a->timer / 12);
        if(a->timer < 170) return;
        audio_play_effect(SFX_BOSS_BUG_EXPLODE, 5);
        camera_shake(2);
        g_jr.pod = v3_add(a->position, v3_scale14(a->up, FX(300)));
        actor_set_state(a, JR_ESCAPES, -1);
        return;
    case JR_ESCAPES:
        g_jr.pod = v3_add(g_jr.pod, V3(FX(a->timer / 6), -FX(8 + a->timer / 5), FX(14 + a->timer / 8)));
        if(a->timer < 130) return;
        if(!boss_power_star_appear(a, v3_add(jr_deck, V3(0, -FX(600), FX(700))), FX(9000), true, BOSS_AFTER_BGM)) power_stars_reveal_near(a, FX(9000));
        actor_set_switch_dead(a, FX(9000));
        a->state = JR_GONE;
        a->active = 0;
        return;
    }
}

// From behind Mario, with the ship ahead
static bool bowserjr_camera_on(void){
    const Actor* a = g_game.stage_index == STAGE_AIRSHIPARMADA ? bowserjr_here() : NULL;
    return a && a->state >= JR_COMES && a->state < JR_GONE && jr_mario_on_deck();
}
static bool bowserjr_camera(void){
    if(!bowserjr_camera_on()) return false;
    GalaxyCamera* c = &g_gcam;
    v3 at = g_game.player.figure.position;
    v3 watch = v3_add(at, V3((jr_deck.x - at.x) / 6, -FX(700), FX(130))), eye = v3_add(at, V3((jr_deck.x - at.x) / 8, FX(1000), FX(400)));
    int32_t ease = cam_ease(R14(0.08f), g_cam_ticks);
    c->watch = v3_add(c->watch, v3_scale14(v3_sub(watch, c->watch), ease));
    c->eye = v3_add(c->eye, v3_scale14(v3_sub(eye, c->eye), ease));
    c->up = v3_direction14(v3_blend14(c->up, V3(0, 0, N14_ONE), ease), V3(0, 0, N14_ONE));
    return true;
}

static void bowserjr_figures(const CameraView* view){
    const Actor* a = bowserjr_here();
    if(!a) return;
    for(int i = 0; i < JR_SHOTS; i++){
        if(!g_jr.shot[i].age || !view_sphere_visible(view, g_jr.shot[i].at, FX(120))) continue;
        v3 way = g_jr.shot[i].bill ? g_jr.shot[i].to : V3(0, N14_ONE, 0), up = v3_tangent14(V3(0, 0, N14_ONE), way, V3(N14_ONE, 0, 0));
        Figure* f = extra_figure(g_jr.shot[i].bill ? figure_homingkiller : figure_cannon_shell, g_jr.shot[i].at, up, way);
        if(f) extra_figure_show(f);
    }
    if(a->state != JR_ESCAPES) return;
    Figure* f = extra_figure(figure_jr_pod, g_jr.pod, V3(0, 0, N14_ONE), v3_rotate_axis14(V3(0, N14_ONE, 0), V3(0, 0, N14_ONE), DEG(4) * (a->timer % 90)));
    if(f) extra_figure_show(f);
}
