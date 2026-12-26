// --- notes that appear one after the other along a path; all of them within the time limit bring the star -----------------
// NoteFairy: args number of notes, speed, seconds, way of appearing, song, jingle, music goes on, kind of star
#define NOTES_MOST 64
#define NOTES_DRAWN 14
#define NOTE_RISE 10                     // ticks a taken one takes to fly off
#define NOTE_ACROSS FX(80)
enum { NOTES_APPEAR = 64, NOTES_WAIT, NOTES_VANISH, NOTES_STAR, NOTES_OVER };
static struct {
    int16_t owner;                       // the object's number in the level, or -1
    uint8_t count, out, taken;
    uint8_t gone[NOTES_MOST];            // 0 = there, 1..NOTE_RISE = taken, more = away
    v3 at[NOTES_MOST], up[NOTES_MOST];
    Figure figures[NOTES_DRAWN];
} g_notes EWRAM_BSS;
static bool g_black_holes_vanish;        // the star that comes makes them harmless

static void new_objects_reset(void){
    g_notes.owner = -1;
    g_notes.count = 0;
    g_black_holes_vanish = false;
}

static void note_fairy_init(Actor* a, const StageObject* o){
    int rail = actor_rail(a), count = o->args[0];
    a->state = rail < 0 ? NOTES_OVER : NOTES_APPEAR;
    a->timer = 0;
    if(rail < 0) return;
    if(g_notes.owner == a->stage_index){                 // away for a moment, as Mario was too far off
        a->state = g_notes.taken == g_notes.count ? NOTES_OVER : g_notes.out == g_notes.count ? NOTES_WAIT : NOTES_APPEAR;
        return;
    }
    bool by_points = count == -2;
    fx length = rail_length(rail);
    if(by_points) count = rail_point_count(rail);
    else if(count <= 0) count = length / FX(150);
    count = fx_clamp(count, 1, NOTES_MOST);
    memset(g_notes.gone, 0, sizeof g_notes.gone);
    g_notes.owner = a->stage_index;
    g_notes.count = (uint8_t)count;
    g_notes.out = g_notes.taken = 0;
    for(int i = 0; i < count; i++){
        g_notes.at[i] = by_points ? rail_point(rail, i) : rail_position_at(rail, length * i / count);
        g_notes.up[i] = gravity_up_at(g_notes.at[i], a->up);
    }
    for(int i = 0; i < NOTES_DRAWN; i++) figure_init(&g_notes.figures[i], figure_note_red);
}

static bool note_fairy_hidden(const Actor* a){ return true; }

// The star of this mission that waits for something, else any that does
static int notes_star(void){
    const StageHeader* h = g_game.stage.header;
    int found = -1;
    uint8_t bit = g_game.scenario > 0 ? (uint8_t)(1 << (g_game.scenario - 1)) : 1;
    for(uint32_t i = 0; i < h->object_count; i++){
        const StageObject* o = &g_game.stage.objects[i];
        if(o->type != OBJ_POWERSTAR || !(o->flags & 1) || !(o->scenarios & bit) || power_star_revealed((int)i)) continue;
        if(found < 0 || o->args[0] == g_game.scenario) found = (int)i;
    }
    return found;
}

static void notes_star_come(const Actor* a){
    int object = notes_star();
    if(object < 0 || !missions_reveal_star_at(object, a->position)) return;
    for(int i = 0; i < g_game.actor_count; i++)
        if(g_game.actors[i].stage_index == object){
            star_appear_start(&g_game.actors[i], a->position, true, -1);
            return;
        }
}

static void note_fairy_think(Actor* a){
    const StageObject* o = actor_stage_object(a);
    if(!o || g_notes.owner != a->stage_index) return;
    int speed = o->args[1] > 0 ? o->args[1] : 13, seconds = o->args[2] > 0 ? o->args[2] : 20, limit = seconds * 60;
    bool alive = g_game.player.action != MA_DEATH && !g_mario_held;
    for(int i = 0; i < g_notes.out; i++){
        uint8_t* gone = &g_notes.gone[i];
        if(*gone){
            if(*gone <= NOTE_RISE) ++*gone;
            continue;
        }
        if(!alive) continue;
        v3 d = v3_sub(v3_add(g_notes.at[i], v3_scale14(g_notes.up[i], FX(40))), mario_centre());
        fx r = NOTE_ACROSS + C_BODY_RADIUS;
        if(fx_abs(d.x) > r || fx_abs(d.y) > r || fx_abs(d.z) > r || v3_length_squared64(d) > (uint64_t)((int64_t)r * r)) continue;
        *gone = 1;
        static const int16_t sounds[] = {SFX_YELLOWCHIP1, SFX_YELLOWCHIP2, SFX_YELLOWCHIP3, SFX_YELLOWCHIP4, SFX_YELLOWCHIP5};
        audio_play_effect(sounds[g_notes.taken++ % 5], 3);
    }
    if(a->state <= NOTES_WAIT && g_notes.count && g_notes.taken == g_notes.count){
        switch_set(actor_switch_key(a, SWITCH_A), true);
        g_black_holes_vanish = true;
        actor_set_state(a, NOTES_VANISH, -1);
        return;
    }
    switch(a->state){
    case NOTES_APPEAR: {
        fx length = rail_length(actor_rail(a));
        bool at_once = o->args[3] == -1;
        while(g_notes.out < g_notes.count && (at_once || a->timer * speed >= length * g_notes.out / g_notes.count)) g_notes.out++;
        if(a->timer == 0) audio_play_effect(SFX_BRIDGE_RIDDLE, 3);
        if(g_notes.out == g_notes.count) actor_set_state(a, NOTES_WAIT, -1);
        break;
    }
    case NOTES_WAIT:
        if(a->timer < limit) break;
        for(int i = 0; i < g_notes.count; i++) if(!g_notes.gone[i]) g_notes.gone[i] = NOTE_RISE + 1;
        actor_set_state(a, NOTES_OVER, -1);
        break;
    case NOTES_VANISH:
        if(a->timer >= 90 && alive && !cutscene_blocks(BLOCK_DEMO_START | BLOCK_SCENE_START)){
            notes_star_come(a);
            actor_set_state(a, NOTES_OVER, -1);
        }
        break;
    }
}

// The nearest ones are drawn, turning together; in the last seconds they blink
static void notes_figures(const CameraView* view){
    Game* game = &g_game;
    if(g_notes.owner < 0) return;
    int left = -1;
    for(int i = 0; i < game->actor_count; i++){
        const Actor* a = &game->actors[i];
        if(a->active && a->type == OBJ_NOTEFAIRY && a->stage_index == g_notes.owner && a->state == NOTES_WAIT)
            left = (actor_stage_object(a)->args[2] > 0 ? actor_stage_object(a)->args[2] : 20) * 60 - a->timer;
    }
    if(left >= 0 && left < 600 && (game->tick >> (left < 170 ? 2 : 3)) & 1) return;
    v3 eye = game->camera.position;
    int nearest[NOTES_DRAWN], n = 0;
    int32_t far[NOTES_DRAWN];
    for(int i = 0; i < g_notes.out; i++){
        if(g_notes.gone[i] > NOTE_RISE) continue;
        v3 d = v3_sub(g_notes.at[i], eye);
        int32_t away = fx_abs(d.x) + fx_abs(d.y) + fx_abs(d.z);
        if(away > FX(9000) || !view_sphere_visible(view, g_notes.at[i], FX(100))) continue;
        int k = n < NOTES_DRAWN ? n++ : NOTES_DRAWN - 1;
        if(k == NOTES_DRAWN - 1 && n == NOTES_DRAWN && k > 0 && far[k - 1] <= away && i >= NOTES_DRAWN) continue;
        for(; k > 0 && far[k - 1] > away; k--){ far[k] = far[k - 1]; nearest[k] = nearest[k - 1]; }
        far[k] = away;
        nearest[k] = i;
    }
    static const uint8_t* const colours[] = {figure_note_red, figure_note_yellow, figure_note_green, figure_note_cyan, figure_note_violet};
    for(int k = 0; k < n && game->figure_count < MAX_FIGURES; k++){
        int i = nearest[k];
        Figure* f = &g_notes.figures[k];
        f->model = (const FigureHeader*)colours[(game->tick / 6 + i) % 5];       // all of them in half a second
        f->position = v3_add(g_notes.at[i], v3_scale14(g_notes.up[i], g_notes.gone[i] * FX(30)));
        f->basis_up = g_notes.up[i];
        f->basis_front = v3_tangent14(V3(0, N14_ONE, 0), f->basis_up, V3(N14_ONE, 0, 0));
        f->use_basis = true;
        f->scale = V3(64, 64, 64);
        f->local_yaw = (fx)(game->tick * DEG(8) % FX_TAU);
        f->transform_dirty = true;
        figure_update_transform(f);
        game->figures[game->figure_count++] = f;
    }
}

// --- a black hole: whoever comes too near falls into it ---------------------------------------------------------------------
static fx black_hole_extent(const Actor* a){ return FX(1500); }
static fx black_hole_look(const Actor* a){                   // thousandths of the model's size
    const StageObject* o = actor_stage_object(a);
    if(o && o->args[0] > 0) return o->args[0] / 2;
    return o && o->scale[0] ? o->scale[0] * 500 / 256 : 500;
}
static void black_hole_init(Actor* a, const StageObject* o){
    fx s = 64 * black_hole_look(a) / 1000;
    a->figure.scale = V3(s, s, s);
    a->radius = FX(500) * (o->scale[0] ? o->scale[0] : 256) / 256;
    a->state = AS_IDLE;
}
static void black_hole_think(Actor* a){
    const Player* p = &g_game.player;
    if(a->state != AS_IDLE){                                  // it shrinks for a second and a half
        fx s = 64 * black_hole_look(a) / 1000 * fx_max(90 - a->timer, 0) / 90;
        a->figure.scale = V3(s, s, s);
        if(a->timer >= 90) a->active = 0;
        return;
    }
    if(g_black_holes_vanish || actor_switch_on(a, SWITCH_A)){
        actor_set_state(a, AS_WAIT, -1);
        audio_play_effect(SFX_WARPPOD_OUT, 3);
        return;
    }
    if(p->action != MA_DEATH && !g_mario_held && actor_touches_mario(a, 0)) areas_black_hole(a->position);
}

// --- a block that gives a coin for each jump against it, for four seconds after the first --------------------------------------
static void timer_coin_block_init(Actor* a, const StageObject* o){
    a->state = ACTOR_STATE_WAIT;
    a->value = 10;
}
static void timer_coin_block_think(Actor* a){
    const Player* p = &g_game.player;
    int limit = actor_arg_or(a, 1, 240);
    if(!g_mario.jumping) a->flags &= ~0x80;
    v3 head = v3_add(p->figure.position, v3_scale14(p->up, FX(160)));
    v3 d = v3_sub(head, a->position);
    if(a->flags & 0x80 || !g_mario.jumping || vertical_speed(g_mario.jump_vec, p->up) <= 0 ||
       v3_length_squared64(d) > (uint64_t)FX(130) * FX(130) || -v3_dot14(v3_direction14(d, a->up), a->up) < R14(0.25f))
        return;
    a->flags |= 0x80;
    g_mario.jump_vec = horizontal(g_mario.jump_vec, p->up);
    if(a->state == ACTOR_STATE_WAIT){
        a->state = ACTOR_STATE_TALK;
        a->timer = 0;
    }
    collectibles_pop_column(a, OBJ_COIN, 1);
    if(--a->value <= 0 || a->timer >= limit){
        a->active = 0;
        audio_play_effect(SFX_ENEMY_DEFEAT, 2);
    }
}

// --- all together -----------------------------------------------------------------------------------------------------------
static void new_objects_figures(const CameraView* view){ notes_figures(view); }

static void new_objects_solid(void){                          // what Mario can stand on or run into
    v3 mario = g_game.player.figure.position;
    dyncol_clear();
    for(int i = 0; i < g_game.actor_count; i++){
        const Actor* a = &g_game.actors[i];
        if(!a->active || a->type != OBJ_TIMERCOINBLOCK) continue;
        v3 d = v3_sub(a->position, mario);
        if(fx_abs(d.x) > FX(3000) || fx_abs(d.y) > FX(3000) || fx_abs(d.z) > FX(3000)) continue;
        int16_t s[3];
        actor_stage_scale(a, s);
        dyncol_add(&honey_colmeshes[HCOL_COINBLOCK], a->position, a->up, a->front, s, i, 0, mario, FX(600));
    }
}
