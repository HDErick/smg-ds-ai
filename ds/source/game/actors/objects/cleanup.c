// The robot with too much rubbish (Battlerock, Dreadnought), after the original's states: it asks, and with a yes Mario has half a minute to
// blow up all fifteen heaps with the Bob-ombs that the launchers throw while its switch is on. All gone: it brings out the star. Else they are back and it asks again.
enum { CLEAN_WAITS = 64, CLEAN_SAYS, CLEAN_SHUTS, CLEAN_OPENS, CLEAN_COUNTS, CLEAN_RUNS, CLEAN_BACK, CLEAN_HOME, CLEAN_STAR, CLEAN_THANKS };
enum { SAY_OFFER = 1, SAY_WON, SAY_SLOW, SAY_ABOUT, SAY_YES, SAY_NO, SAY_AFTER, SAY_TIME, SAY_AGAIN };      // the order of its texts on the disc
#define CLEAN_HEAPS 15
#define CLEAN_COUNT_FROM 100             // ticks of looking around before the three, two, one
static EWRAM_BSS struct {
    int16_t actor, step, says, left, limit;      // actor: its number + 1; left: ticks
    uint8_t state, choice;                       // choice: 0 = yes
    bool told, won, shown;                       // told: it has said what this is about
    int32_t way;                                 // along its path, 1/256 units; it goes to and fro
    bool back;
} g_clean;

static const CleanPlaces* clean_places_here(void){
    for(unsigned i = 0; i < sizeof clean_places / sizeof clean_places[0]; i++) if(clean_places[i].stage == g_game.stage_index) return &clean_places[i];
    return NULL;
}
static void clean_reset(void){ memset(&g_clean, 0, sizeof g_clean); g_talk_beside = 0; }
static void clean_go(int state){ g_clean.state = (uint8_t)state; g_clean.step = 0; }
static Actor* clean_robot(void){ return g_clean.actor ? &g_game.actors[g_clean.actor - 1] : NULL; }
static bool clean_busy(void){ return g_clean.actor && g_clean.state > CLEAN_WAITS && g_clean.state < CLEAN_THANKS; }
// While the clock runs nothing but the robot's planet is drawn: the heaps and the Bob-ombs need the polygons. NULL: everything
static const v3* clean_arena(void){
    static v3 middle;
    const CleanPlaces* p = clean_places_here();
    if(!p || !g_clean.actor || g_clean.state < CLEAN_COUNTS || g_clean.state > CLEAN_BACK || !g_clean.shown) return NULL;
    middle = V3(FX(p->middle[0]), FX(p->middle[1]), FX(p->middle[2]));
    return &middle;
}
static void clean_pose(Actor* a, int anim){ if(a->anim != anim){ a->anim = (int16_t)anim; a->anim_frame = 0; } }

static void clean_heaps_back(const Actor* a){
    for(uint32_t i = 0; i < g_game.stage.header->object_count; i++){
        const StageObject* o = &g_game.stage.objects[i];
        if(o->type != OBJ_TRASH || !(g_object_state[i] & (OBJECT_STATE_GONE | OBJECT_STATE_DEAD))) continue;
        for(int k = 0; k < g_game.actor_count; k++) if(g_game.actors[k].stage_index == (int)i){ g_game.actors[k].active = 0; g_game.actors[k].stage_index = -1; }
        switch_set(stage_object_switch(o, SWITCH_DEAD), false);
        g_object_state[i] = 0;
    }
    switch_set(actor_switch_key(a, SWITCH_A), false);
}
static void clean_bombs_away(void){
    for(int i = 0; i < g_game.actor_count; i++) if(g_game.actors[i].type == OBJ_BOMBHEI && g_game.actors[i].active && g_game.actors[i].args[3] >= 900) g_game.actors[i].active = 0;
}
static bool clean_star_comes(const Actor* a){                  // the one of this mission, wherever the level has it
    for(uint32_t i = 0; i < g_game.stage.header->object_count; i++){
        const StageObject* o = &g_game.stage.objects[i];
        if(o->type != OBJ_POWERSTAR || o->args[0] != 6 || power_star_revealed((int)i) || !missions_reveal_star_at((int)i, a->position)) continue;
        for(int k = 0; k < g_game.actor_count; k++) if(g_game.actors[k].stage_index == (int)i) star_appear_start(&g_game.actors[k], a->position, true, -1);
        return true;
    }
    return false;
}

static bool clean_asks(void){                                  // the text that waits for a yes or no: its last page stays
    return g_clean.state == CLEAN_SAYS && (g_clean.says == SAY_TIME || g_clean.says == SAY_OFFER);
}
static bool clean_choosing(void){ return clean_asks() && talk_last_page(); }
static void clean_say(Actor* a, int text){
    const CleanPlaces* p = clean_places_here();
    g_clean.says = (int16_t)text;
    g_clean.choice = 0;
    talk_scene_start(ROBOT_SAYS + p->texts * 9 + text - 1, actor_index(a));
    clean_pose(a, text == SAY_ABOUT || text == SAY_SLOW ? ANIM_CLEANER_ANGRY : text == SAY_NO ? ANIM_CLEANER_CRY : ANIM_CLEANER_TALK);
    clean_go(CLEAN_SAYS);
}
static void clean_talk_over(bool stands){
    talk_scene_stop();
    g_talk_beside = 0;
    if(!stands && g_game.player.action == MA_TALK) mario_set_action(MA_WAIT);
}
static void clean_put_mario(const SurfSpot* s){
    Player* p = &g_game.player;
    int health = p->health;
    v3 at = surf_at(s);
    mario_reset(at, gravity_up_at(at, V3(0, 0, N14_ONE)), v3_from_i16(s->front));
    p->health = (int8_t)health;
    camera_snap_behind(&g_game.camera, p);
    g_gcam.out_valid = false;
    camera_galaxy_snap();
}

static void robot_init(Actor* a, const StageObject* o){
    const CleanPlaces* places = clean_places_here();
    a->home = a->position;
    a->anim_frame = 0;
    if(!places || o->args[0] != 0){                            // the others only stand there until their texts are in as well
        a->figure.model = (const FigureHeader*)(o->args[3] == 1 ? figure_caretaker1 : o->args[3] == 2 ? figure_caretaker2 : figure_caretaker);
        a->anim = ANIM_CARETAKER_WAIT;
        return;
    }
    a->figure.model = (const FigureHeader*)figure_cleaner;
    a->anim = ANIM_CLEANER_WAIT;
    g_clean.actor = (int16_t)(actor_index(a) + 1);
    g_clean.limit = (int16_t)((o->args[1] > 0 ? o->args[1] : 30) * 60);
    if(!g_clean.state) clean_go(CLEAN_WAITS);
}
// Only what it does by itself; everything with Mario is in clean_tick, which comes before him
static void robot_think(Actor* a){
    actor_block_mario(a, FX(100), FX(260));
    if(a->figure.model != (const FigureHeader*)figure_cleaner){
        if(actor_mario_within(a, FX(900))) actor_turn_toward(a, actor_to_mario(a), DEG(2));
        return;
    }
    if(g_clean.actor != actor_index(a) + 1) g_clean.actor = (int16_t)(actor_index(a) + 1);
    if(a->anim == ANIM_CLEANER_HIT || a->anim == ANIM_CLEANER_TRAMPLED){ if(!actor_anim_done(a)) return; clean_pose(a, ANIM_CLEANER_WAIT); }
    if(g_clean.state != CLEAN_WAITS && g_clean.state != CLEAN_THANKS) return;
    int contact = actor_mario_contact(a, 0);
    if(contact == CONTACT_SPIN || contact == CONTACT_HIPDROP || contact == CONTACT_TRAMPLE){
        bool spin = contact == CONTACT_SPIN;
        sound_play(spin ? SE_SM_CARETAKER_SPIN_HIT : SE_SM_NPC_TRAMPLED_METAL, a->position);
        sound_play(spin ? SE_SV_CARE_TAKER_SPIN_HIT : SE_SV_CARE_TAKER_TRAMPLE, a->position);
        clean_pose(a, spin ? ANIM_CLEANER_HIT : ANIM_CLEANER_TRAMPLED);
        if(contact == CONTACT_TRAMPLE) mario_stomp_bounce(false);
        return;
    }
    if(actor_mario_within(a, FX(2500))) sound_hold(SE_SM_LV_CARETAKER_WAIT, a->position, 256, 128);
    int rail = actor_rail(a);
    if(actor_mario_within(a, FX(700))){ actor_turn_toward(a, actor_to_mario(a), DEG(3)); clean_pose(a, ANIM_CLEANER_WAIT); }
    else if(rail >= 0){                                        // to and fro
        fx end = rail_length(rail) << 8;
        g_clean.way += g_clean.back ? -2 * 256 : 2 * 256;
        if(g_clean.way < 0){ g_clean.way = 0; g_clean.back = false; }
        if(g_clean.way > end){ g_clean.way = end; g_clean.back = true; }
        v3 to = rail_position_at(rail, g_clean.way >> 8), d = v3_sub(to, a->position);
        if(d.x | d.y | d.z) actor_turn_toward(a, d, DEG(3));
        a->position = to;
        clean_pose(a, ANIM_CLEANER_RUN);
    }
}

static bool clean_near(const Actor* a){
    const Player* p = &g_game.player;
    return actor_mario_within(a, FX(350)) && p->on_ground && p->action != MA_DEATH && !g_mario_held && !bomb_held() && !pointer_active() && !talk_active();
}
static void clean_tick(const KeyState* keys){
    Player* p = &g_game.player;
    Actor* a = clean_robot();
    const CleanPlaces* places = clean_places_here();
    if(!places || !a || g_clean.state == 0) return;
    if(!a->active){                                            // left behind: nothing of it goes on
        if(clean_busy() && g_clean.state != CLEAN_RUNS){ clean_talk_over(false); clean_go(CLEAN_WAITS); }
        if(g_clean.state != CLEAN_RUNS) return;
    }
    if(g_clean.state > CLEAN_WAITS && g_clean.state <= CLEAN_RUNS && (p->action == MA_DEATH || (g_clean.state == CLEAN_RUNS && g_mario_held))){       // lost, or carried off
        switch_set(actor_switch_key(a, SWITCH_B), false);
        clean_heaps_back(a);
        clean_talk_over(true);
        g_clean.shown = false;
        audio_play_stage_music(game_stage_music());
        clean_go(CLEAN_WAITS);
        return;
    }
    if(clean_busy() && g_clean.state != CLEAN_RUNS){
        mario_set_action(MA_TALK);
        mario_set_anim(ANIM_MARIO_WAIT);
        if(g_clean.state == CLEAN_SAYS){
            p->front = v3_tangent14(v3_sub(a->position, p->figure.position), p->up, p->front);
            actor_turn_toward(a, actor_to_mario(a), DEG(3));
        }
    }
    int step = g_clean.step++;
    switch(g_clean.state){
    case CLEAN_WAITS:
    case CLEAN_THANKS:
        if(!clean_near(a)) break;
        g_game.hint = HINT_TALK;
        if(!(keys->pressed & KEY_A)) break;
        mario_stop_walk();
        mario_set_action(MA_TALK);
        g_talk_beside = 150;
        talk_camera_begin();
        clean_say(a, g_clean.state == CLEAN_THANKS ? SAY_AFTER : g_clean.told ? SAY_OFFER : SAY_ABOUT);
        g_clean.told = true;
        break;
    case CLEAN_SAYS:
        if(clean_choosing()){
            if(keys->pressed & (KEY_LEFT | KEY_RIGHT)){
                int now = keys->pressed & KEY_RIGHT ? 1 : 0;
                if(now != g_clean.choice) sound_here(SE_SY_TALK_FOCUS_ITEM);
                g_clean.choice = (uint8_t)now;
            }
            if(keys->pressed & KEY_B){ g_clean.choice = 1; } else if(!(keys->pressed & KEY_A) || !talk_a_ready()) break;
            sound_here(g_clean.choice ? SE_SY_TALK_SELECT_NO : SE_SY_TALK_SELECT_YES);
            clean_say(a, g_clean.choice ? SAY_NO : SAY_YES);
            break;
        }
        if(talk_active()) break;
        switch(g_clean.says){                                  // the order of the original's conversation
        case SAY_ABOUT: clean_say(a, SAY_TIME); break;
        case SAY_SLOW: clean_say(a, SAY_AGAIN); break;
        case SAY_YES: clean_pose(a, ANIM_CLEANER_WAIT); audio_stop_music(); clean_go(CLEAN_SHUTS); break;
        case SAY_WON: clean_pose(a, ANIM_CLEANER_STAR); clean_go(CLEAN_STAR); break;
        case SAY_AFTER: clean_talk_over(false); clean_pose(a, ANIM_CLEANER_WAIT); clean_go(CLEAN_THANKS); break;
        default: clean_talk_over(false); clean_pose(a, ANIM_CLEANER_WAIT); clean_go(CLEAN_WAITS);
        }
        break;
    case CLEAN_SHUTS:
        if(step == 0) surf_wipe(true, 40);
        if(!surf_wipe_shut()) break;
        clean_talk_over(true);
        g_clean.way = 0;
        g_clean.back = false;
        a->position = actor_rail(a) >= 0 ? rail_position_at(actor_rail(a), 0) : a->home;
        clean_put_mario(&places->before);
        mario_set_action(MA_TALK);
        g_clean.left = g_clean.limit;
        g_clean.won = false;
        g_clean.shown = true;
        surf_wipe(false, 40);
        audio_play_music(MUSIC_MINIGAME_START);
        clean_go(CLEAN_COUNTS);
        break;
    case CLEAN_COUNTS:                                         // the launchers begin while he only looks
        if(step == 40) switch_set(actor_switch_key(a, SWITCH_B), true);
        step -= 40 + CLEAN_COUNT_FROM;
        if(step >= 0 && step < 180 && step % 60 == 0) audio_play_effect(SFX_RACE_COUNT, 4);
        if(step == 166) audio_play_music(MUSIC_RACE_01);
        if(step < 180) break;
        audio_play_effect(SFX_RACE_GO, 4);
        mario_set_action(MA_WAIT);
        clean_go(CLEAN_RUNS);
        break;
    case CLEAN_RUNS:
        if(g_clean.left > 0) g_clean.left--;
        if(g_clean.left % 60 == 0 && g_clean.left <= 600 && g_clean.left) sound_here(g_clean.left <= 120 ? SE_SY_E3_TIMER_COUNT_4 : g_clean.left <= 360 ? SE_SY_E3_TIMER_COUNT_2 : SE_SY_E3_TIMER_COUNT_1);
        g_clean.won = switch_on(actor_switch_key(a, SWITCH_A));
        if(!g_clean.won && g_clean.left) break;
        sound_here(g_clean.won ? SE_SY_TOTAL_COMPLETE : SE_SY_E3_TIMER_TIME_UP);
        audio_stop_music();
        mario_stop_walk();
        clean_go(CLEAN_BACK);
        break;
    case CLEAN_BACK:
        if(step == 30) surf_wipe(true, 40);
        if(step < 31 || !surf_wipe_shut()) break;
        switch_set(actor_switch_key(a, SWITCH_B), false);
        clean_bombs_away();
        if(!g_clean.won) clean_heaps_back(a);
        g_clean.shown = false;
        clean_put_mario(&places->after);
        mario_set_action(MA_TALK);
        g_talk_beside = 150;
        talk_camera_begin();
        surf_wipe(false, 40);
        audio_play_stage_music(game_stage_music());
        clean_go(CLEAN_HOME);
        break;
    case CLEAN_HOME:
        actor_turn_toward(a, actor_to_mario(a), DEG(6));
        if(step >= 90) clean_say(a, g_clean.won ? SAY_WON : SAY_SLOW);
        break;
    case CLEAN_STAR:
        if(step < 100) break;
        clean_star_comes(a);
        clean_talk_over(false);
        clean_go(CLEAN_THANKS);
        break;
    }
}

static void clean_draw_hud(void){
    if(!g_clean.actor || g_game.scene != SCENE_PLAY) return;
    int art = -1, step = g_clean.step;
    if(g_clean.state == CLEAN_COUNTS && step > 40 + CLEAN_COUNT_FROM) art = HUD_ART_RACE3 + fx_min((step - 41 - CLEAN_COUNT_FROM) / 60, 2);
    else if(g_clean.state == CLEAN_RUNS && step < 60) art = HUD_ART_RACEGO;
    else if(g_clean.state == CLEAN_BACK && !g_clean.won) art = HUD_ART_RACETIMEUP;
    if(art >= 0){ hud_load_text(SLOT_BANNER, art); hud_art_centred(art, HUD_RACE_CY, SLOT_BANNER); }
    if(clean_choosing()){
        art = g_clean.choice ? HUD_ART_ASK_NO : HUD_ART_ASK_YES;
        hud_load_text(SLOT_BANNER, art);
        hud_art_centred(art, 126, SLOT_BANNER);
    }
    if(g_clean.shown){
        hud_time_limit_tick(g_clean.left, g_clean.limit);
        hud_draw_time_limit(g_clean.left);
    }
}
