// Kamella's first version, on her ship in Space Junk. The engine has the second one (Deep Dark), who hides and comes out again; the first
// never hides: she flies about above the deck, away from Mario, and takes three hits. The order, times and speeds are the original's.
// args of her object: kind of star, the paths of her three rounds, the paths of the two Magikoopas who come in the last
#include "kamella_first_gen.h"
#define KAMELLA_SMOKE_AT 270              // tick of the opening in which she comes out of the smoke
#define KAMELLA_GONE_AT 160               // tick of the last scene from which only her staff is left
static bool kamella_is_first(void){ return g_game.stage_index != STAGE_DEEPDARK; }
static bool kamella_last_round(void){ return g_kamella.round == (kamella_is_first() ? 2 : 3); }
static int kamella_rail(const Actor* a){ return kamella_is_first() ? actor_stage_arg(a, 1 + fx_min(g_kamella.round, 2)) : kamella_move_rails[g_kamella.round]; }
static const KamellaOwner* kamella_first_owner(const Actor* a){
    static KamellaOwner own;
    own.object = a->stage_index;
    own.star = (int16_t)notes_star();
    own.sw_a = (uint16_t)actor_switch_key(a, SWITCH_A);
    own.scenario = (uint8_t)g_game.scenario;
    return &own;
}

// Where a shell goes that he throws: to the nearest enemy that lies ahead of him. Something like a cone looks for it, as far and as wide as in the original
static v3 shell_aim(v3 from){
    const Player* p = &g_game.player;
    int nearest = 3000;
    v3 way = p->front;
    for(int i = 0; i < g_game.actor_count; i++){
        const Actor* a = &g_game.actors[i];
        if(!a->active || (a->flags & ACTOR_HIDDEN) || (a->type != OBJ_BOSSKAMECK2 && a->type != OBJ_KAMECK)) continue;
        v3 to = v3_sub(a->position, from);
        int ahead = v3_dot14(to, p->front);
        if(ahead < 0 || ahead >= nearest) continue;
        int wide = (a->type == OBJ_BOSSKAMECK2 ? 300 : 120) + 100 + fx_max(ahead - 300, 0) * 9 / 103;
        if(v3_length_exact(v3_reject14(to, p->front)) > wide) continue;
        nearest = ahead;
        way = v3_direction14(to, p->front);
    }
    return way;
}

// What goes on without her being near him, for the levels' tables
static int kamella_unclipped(const Actor* a){
    if(a->type == OBJ_BOSSKAMECK2) return a->state > KAMELLA_DORMANT ? UNCLIPPED_YES : UNCLIPPED_DEFAULT;
    return a->type == OBJ_BOSSKAMECKBEAM || a->type == OBJ_KAMECKFIREBALL || a->type == OBJ_KAMECKTURTLE ||
           (a->type == OBJ_JETTURTLE && a->state != KAMECK_TURTLE_WAIT) ? UNCLIPPED_YES : UNCLIPPED_DEFAULT;
}

static void kamella_move_begin(Actor* a){
    actor_set_state(a, KAMELLA_MOVE, ANIM_BOSSKAMECK_WAIT);
    kamella_pick_rail_point(a, false);
}
static void kamella_charge(Actor* a){
    Actor* b = kameck_beam_charge(a, kamella_beam_kind());
    if(!b){ kamella_start_move(a); return; }
    g_kamella.charged = (int16_t)actor_index(b);
    g_kamella.pattern = (g_kamella.pattern + 1) % (g_kamella.round < 2 ? 2 : 3);
    actor_set_state(a, KAMELLA_ATTACKWAIT, ANIM_BOSSKAMECK_ATTACKWAIT);
}
static void kamella_move_think(Actor* a, int step){
    v3 mario = g_game.player.figure.position;
    if(step <= (kamella_last_round() ? 40 : 90)){
        if(v3_length_squared64(v3_sub(a->target, a->position)) < 100u * 100u || v3_length_squared64(v3_sub(a->target, mario)) < 400u * 400u) kamella_pick_rail_point(a, false);
        v3 away = v3_sub(a->position, mario);
        int far = v3_length_exact(away);
        if(far < 500) a->velocity = v3_add(a->velocity, v3_scale14(v3_direction14(away, a->up), V16(1.5f) * (500 - far) / 500));
    }
    actor_turn_toward(a, actor_to_mario(a), DEG(6));
    kamella_fly_to_target(a, V16(.09f), V16(.9f), R14(.96f), V16(.5f));
    sound_hold(SE_BM_LV_KAMECK_FLOAT, a->position, fx_min(v3_length_exact(a->velocity) * 100 / 256 * 256 / 1000, 256), 128);
    if(step > 120 && v3_length_squared64(v3_sub(a->target, a->position)) < 100u * 100u) kamella_charge(a);
}

// The scenes of both versions
typedef struct { const KamellaDemoPose* poses; int16_t ticks, anim; } KamellaScene;
static KamellaScene kamella_scene(int state){
    static const KamellaScene scenes_of[2][3] = {
        {{kamella_demo_start2, KAMELLA_DEMOBOSSKAMECKSTART2_DURATION, ANIM_KAMELLA_START2}, {kamella_demo_powerup2, KAMELLA_DEMOBOSSKAMECKPOWERUP2_DURATION, ANIM_KAMELLA_POWERUP2},
         {kamella_demo_down2, KAMELLA_DEMOBOSSKAMECKDOWN2_DURATION, ANIM_KAMELLA_DOWN2}},
        {{kamella_first_start, KAMELLA_FIRST_START_DURATION, ANIM_KAMELLA_START1}, {kamella_first_powerup, KAMELLA_FIRST_POWERUP_DURATION, ANIM_KAMELLA_POWERUP1},
         {kamella_first_down, KAMELLA_FIRST_DOWN_DURATION, ANIM_KAMELLA_DOWN1}}};
    return scenes_of[kamella_is_first()][state == KAMELLA_START ? 0 : state == KAMELLA_POWERUP ? 1 : 2];
}
_Static_assert(ANIM_KAMELLA_SUMMON == ANIM_BOSSKAMECK_SUMMON && ANIM_KAMELLA_DOWN2 == ANIM_BOSSKAMECK_DOWN2, "her animations stand in the order of the game's own");
static void kamella_scene_begin(Actor* a, int state){ kamella_demo_begin(a, state, kamella_scene(state).anim); }
// One tick of a scene: true when it is over. START goes to its end
static bool kamella_scene_tick(Actor* a, int step){
    KamellaScene s = kamella_scene(a->state);
    if(step > 10 && step < s.ticks && (g_game.keys.pressed & KEY_START)){
        if(a->state == KAMELLA_DOWN && step < 285) audio_play_music(MUSIC_MBGM_STAR_EXIST);
        a->timer = (int16_t)(s.ticks + 1);
        step = s.ticks;
    } else if(!(a->flags & ACTOR_HIDDEN)) sound_cues(kamella_cues, a->anim, step - 1, step, a->position);
    g_scene.bars = (int16_t)fx_min(g_scene.bars + 1, SCENE_BARS * 2);
    kamella_demo_pose(a, s.poses, s.ticks);
    a->anim_frame = step << 8;
    return step >= s.ticks;
}
static void kamella_first_appears(Actor* a, int step){
    bool there = step >= KAMELLA_SMOKE_AT + 4;
    if(there) a->flags &= ~ACTOR_HIDDEN;
    else a->flags |= ACTOR_HIDDEN;
    if(step < KAMELLA_SMOKE_AT) sound_hold(SE_BM_LV_KAMECK_DEMO_PRE_APPEAR, a->position, 256, 128);
    if(step == KAMELLA_SMOKE_AT){
        sound_play(SE_BM_KAMECK_DEMO_SMOKE, a->position);
        sound_play(SE_BV_KAMECK_APPEAR, a->position);
        puff_at(FIRE_KAMELLA, a->position, a->up, a->front, 64);
    }
}
static void kamella_last_scene(Actor* a, int step){
    if(step == KAMELLA_GONE_AT) puff_at(FIRE_KAMELLA, a->position, a->up, a->front, 64);
    if(step == 345) puff_at(FIRE_STAFF, a->position, a->up, a->front, 64);
}
// In her last scene the staff flies far away from where she was
static fx kamella_draw_extent(const Actor* a){ return a->state == KAMELLA_DOWN ? FX(3300) : FX(700); }
// Which of her two looks: whole, or only the staff with the star
static int kamella_look(const Figure* f){
    const Actor* a = actor_active_at(g_kamella.boss, OBJ_BOSSKAMECK2);
    return a && f == &a->figure && a->state == KAMELLA_DOWN && a->timer > KAMELLA_GONE_AT;
}

// How strong the glow around the ghost ship is, of 31: as in the original's material it flares up and then stays as a trace
__attribute__((noinline)) static int kamella_glow(void){
    int t = kamella_barrier_material_frame();
    return t < 27 ? 1 + t * 15 / 27 : t < 120 ? 16 - (t - 27) * 13 / 93 : 3;
}
