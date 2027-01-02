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

// The rings of light that beam robots send out
#define RINGS 6
static struct { v3 at, up; fx radius, speed; int16_t left; } g_rings[RINGS] EWRAM_BSS;

static bool g_rolls_ready;
static void thwomps_reset(void);
static void new_objects_reset(void){
    g_notes.owner = -1;
    g_notes.count = 0;
    g_black_holes_vanish = false;
    memset(g_rings, 0, sizeof g_rings);
    g_rolls_ready = false;
    moving_parts_reset();
    sling_pod_reset();
    gate_objects_reset();
    scenes_reset();
    bowser_reset();
    bowserjr_reset();
    megaleg_reset();
    tarantox_reset();
    kingfin_reset();
    gunner_reset();
    rides_reset();
    clean_reset();
    finds_reset();
    thwomps_reset();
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

// --- a figure that belongs to no object of its own --------------------------------------------------------------------------
#define EXTRAS 40
static Figure g_extras[EXTRAS] EWRAM_BSS;
static uint8_t g_extras_faded[EXTRAS];     // 1..30: see-through
static int g_extras_n;
static Figure* extra_figure(const uint8_t* model, v3 at, v3 up, v3 front){
    if(g_extras_n >= EXTRAS || g_game.figure_count >= MAX_FIGURES) return NULL;
    g_extras_faded[g_extras_n] = 0;
    Figure* f = &g_extras[g_extras_n++];
    figure_init(f, model);
    f->position = at;
    f->basis_up = up;
    f->basis_front = v3_tangent14(front, up, V3(N14_ONE, 0, 0));
    f->use_basis = true;
    f->scale = V3(64, 64, 64);
    f->transform_dirty = true;
    return f;
}
static bool extra_figure_is(const Figure* f){ return f >= g_extras && f < g_extras + EXTRAS; }
__attribute__((noinline)) static uint8_t extra_faded(const Figure* f){ return extra_figure_is(f) ? g_extras_faded[f - g_extras] : 0; }
static void extra_figure_show(Figure* f){
    figure_update_transform(f);
    g_game.figures[g_game.figure_count++] = f;
}

// --- beam robot: comes up when Mario is near and sends out rings to jump over. A hit turns it into a spring for a while ------
// args speed of a ring, ticks it lasts. Switch B off: it stays a spring
enum { ROBOT_DOWN = 64, ROBOT_RISE, ROBOT_WATCH, ROBOT_SPRING, ROBOT_SINK };
#define ROBOT_HIGH FX(60)
#define ROBOT_LOW FX(-130)
#define ROBOT_MOVE 30                    // ticks to come up
#define ROBOT_EVERY 150                  // ticks from ring to ring

static bool beam_robot_stays_spring(const Actor* a){ return actor_has_switch(a, SWITCH_B) && !actor_switch_on(a, SWITCH_B); }
static bool beam_robot_wanted(const Actor* a, fx range){
    v3 d = v3_sub(g_game.player.figure.position, a->home);
    return fx_abs(v3_dot14(d, a->up)) < FX(500) && v3_length_squared64(d) < (uint64_t)range * range;
}
static void beam_robot_init(Actor* a, const StageObject* o){
    a->home = a->position;
    a->position = v3_add(a->home, v3_scale14(a->up, ROBOT_LOW));
    a->state = ROBOT_DOWN;
}
static void beam_robot_ring(const Actor* a){
    for(int i = 0; i < RINGS; i++){
        if(g_rings[i].left > 0) continue;
        g_rings[i].at = v3_add(a->home, v3_scale14(a->up, FX(40)));
        g_rings[i].up = a->up;
        g_rings[i].radius = FX(120);
        g_rings[i].speed = actor_arg_or(a, 0, 15);
        g_rings[i].left = (int16_t)actor_arg_or(a, 1, 100);
        audio_play_effect(SFX_KAMELLA_BEAM_SHOOT, 2);
        return;
    }
}
static void beam_robot_touch(Actor* a){
    const Player* p = &g_game.player;
    bool jump = g_game.keys.held & KEY_A;
    int contact = mario_sphere_contact(v3_add(a->position, v3_scale14(a->up, FX(70))), a->up, FX(110), true);
    if(contact == CONTACT_NONE) return;
    if(contact == CONTACT_TRAMPLE && a->state == ROBOT_SPRING){
        mario_take_off(11, v3_scale14(p->up, V16(40) + (jump ? V16(4) : 0)), true);
        g_mario.spin_used = false;
        mario_set_action(MA_JUMP);
        mario_restart_anim(ANIM_MARIO_FLICKAIR);
        audio_play_effect(SFX_BUOY_EM_JGUARDER_TRAMPLE, 2);
        a->timer = 0;
    } else if(contact == CONTACT_TOUCH){
        v3 flat = v3_reject14(v3_sub(mario_centre(), a->position), a->up);
        fx away = isqrt64(v3_length_squared64(flat)), least = FX(110) + C_BODY_RADIUS;
        if(away > 0 && away < least) mario_nudge(v3_scale14(v3_direction14(flat, a->front), least - away));
    } else {
        if(contact != CONTACT_SPIN) mario_stomp_bounce(jump);
        if(a->state != ROBOT_SPRING){
            actor_set_state(a, ROBOT_SPRING, -1);
            audio_play_effect(SFX_BUOY_EM_JGUARDER_HIT, 2);
        }
    }
}
static void beam_robot_think(Actor* a){
    fx height = ROBOT_HIGH;
    switch(a->state){
    case ROBOT_DOWN:
        height = ROBOT_LOW;
        if(beam_robot_wanted(a, FX(2000))){
            actor_set_state(a, ROBOT_RISE, -1);
            audio_play_effect(SFX_BUOY_EM_JGUARDER_APPEAR, 2);
        }
        break;
    case ROBOT_RISE:
        height = ROBOT_LOW + (ROBOT_HIGH - ROBOT_LOW) * fx_min(a->timer, ROBOT_MOVE) / ROBOT_MOVE;
        if(a->timer >= ROBOT_MOVE) actor_set_state(a, ROBOT_WATCH, -1);
        break;
    case ROBOT_WATCH:
        actor_turn_toward(a, actor_to_mario(a), DEG(3));
        if(beam_robot_stays_spring(a)) actor_set_state(a, ROBOT_SPRING, -1);
        else if(!beam_robot_wanted(a, FX(2200))){
            actor_set_state(a, ROBOT_SINK, -1);
            audio_play_effect(SFX_BUOY_EM_JGUARDER_HIDE, 2);
        } else if(a->timer % ROBOT_EVERY == ROBOT_EVERY / 2) beam_robot_ring(a);
        break;
    case ROBOT_SPRING:
        if(a->timer >= 300 && !beam_robot_stays_spring(a)) actor_set_state(a, ROBOT_WATCH, -1);
        break;
    default:
        height = ROBOT_HIGH - (ROBOT_HIGH - ROBOT_LOW) * fx_min(a->timer, ROBOT_MOVE) / ROBOT_MOVE;
        if(a->timer >= ROBOT_MOVE) actor_set_state(a, ROBOT_DOWN, -1);
        break;
    }
    a->position = v3_add(a->home, v3_scale14(a->up, height));
    if(a->state != ROBOT_DOWN) beam_robot_touch(a);
}
static bool beam_robot_hidden(const Actor* a){ return a->state == ROBOT_DOWN; }

static void rings_tick(void){
    const Player* p = &g_game.player;
    for(int i = 0; i < RINGS; i++){
        if(g_rings[i].left <= 0) continue;
        g_rings[i].left--;
        g_rings[i].radius += g_rings[i].speed;
        v3 d = v3_sub(p->figure.position, g_rings[i].at);
        fx above = v3_dot14(d, g_rings[i].up);
        if(above > FX(25) || above < -FX(180)) continue;
        fx away = isqrt64(v3_length_squared64(v3_reject14(d, g_rings[i].up)));
        if(fx_abs(away - g_rings[i].radius) < FX(45)) mario_damage(g_rings[i].at, 1);
    }
}
static void beam_robot_figures(const CameraView* view){
    for(int i = 0; i < g_game.actor_count; i++){
        const Actor* a = &g_game.actors[i];
        if(!a->active || a->type != OBJ_JUMPBEAMER || a->state == ROBOT_DOWN || !view_sphere_visible(view, a->position, FX(250))) continue;
        fx lift = 0;                                          // as a spring its head bobs above the body
        if(a->state == ROBOT_SPRING) lift += FX(40) + 25 * fx_sin(a->timer * DEG(15)) / FX_ONE;
        Figure* f = extra_figure(figure_beam_robot_head, v3_add(a->position, v3_scale14(a->up, lift)), a->up, a->front);
        if(f) extra_figure_show(f);
    }
    for(int i = 0; i < RINGS; i++){
        if(g_rings[i].left <= 0) continue;
        Figure* f = extra_figure(figure_beam_ring, g_rings[i].at, g_rings[i].up, V3(0, N14_ONE, 0));
        if(!f) break;
        fx s = 64 * g_rings[i].radius / 44;
        f->scale = V3(s, s, 64 * fx_min(g_rings[i].left, 20) / 20);      // across, along, up
        extra_figure_show(f);
    }
}

// --- electric pieces that travel along a rail. args how many, speed, length. Switch A: they are gone --------------------------
#define SPARK_PARTS 3                    // each piece is drawn as so many straight ones, to go round corners
static fx sparks_length(const Actor* a){ return actor_arg_or(a, 2, 500); }
static v3 sparks_at(const Actor* a, int piece, int part){
    int rail = actor_rail(a), count = fx_max(actor_arg_or(a, 0, 10), 1);
    fx whole = rail_length(rail);
    int64_t at = (int64_t)whole * piece / count + a->value + sparks_length(a) * part / SPARK_PARTS;
    return rail_position_at(rail, (fx)(at % whole));
}
static void sparks_init(Actor* a, const StageObject* o){
    a->value = 0;
    a->state = AS_IDLE;
    if(actor_rail(a) < 0 || rail_length(actor_rail(a)) <= 0) a->active = 0;
}
static void sparks_think(Actor* a){
    if(actor_switch_on(a, SWITCH_A)){
        a->active = 0;
        audio_play_effect(SFX_ENEMY_DEFEAT, 2);
        return;
    }
    a->value = (a->value + actor_arg_or(a, 1, 10)) % rail_length(actor_rail(a));
    v3 mario = mario_centre();
    fx reach = FX(45) + C_BODY_RADIUS;
    for(int i = 0; i < fx_max(actor_arg_or(a, 0, 10), 1); i++)
        for(int k = 0; k <= SPARK_PARTS; k++){
            v3 at = sparks_at(a, i, k), d = v3_sub(mario, at);
            if(fx_abs(d.x) > reach || fx_abs(d.y) > reach || fx_abs(d.z) > reach || v3_length_squared64(d) > (uint64_t)reach * reach) continue;
            mario_damage(at, 1);
            return;
        }
}
static bool sparks_hidden(const Actor* a){ return true; }
static void sparks_figures(const CameraView* view){
    for(int i = 0; i < g_game.actor_count; i++){
        const Actor* a = &g_game.actors[i];
        if(!a->active || a->type != OBJ_ELECTRICRAILMOVING) continue;
        for(int n = 0; n < fx_max(actor_arg_or(a, 0, 10), 1); n++)
            for(int k = 0; k < SPARK_PARTS; k++){
                v3 from = sparks_at(a, n, k), to = sparks_at(a, n, k + 1), way = v3_sub(to, from);
                v3 middle = V3((from.x + to.x) / 2, (from.y + to.y) / 2, (from.z + to.z) / 2);
                fx long_ = isqrt64(v3_length_squared64(way));
                if(long_ <= 0 || !view_sphere_visible(view, middle, FX(150))) continue;
                Figure* f = extra_figure(figure_sparks, middle, a->up, v3_direction14(way, a->front));
                if(!f) return;
                f->scale = V3(64, 64 * long_ / 600, 64);
                extra_figure_show(f);
            }
    }
}

// --- a solved puzzle shows the star of the mission, where the level has it ----------------------------------------------------
static void puzzle_star_come(const Actor* a){
    int object = actor_object_arg(a, 7) >= 0 ? notes_star() : -1;
    if(object < 0) return;
    const StageObject* o = &g_game.stage.objects[object];
    v3 at = V3(o->position[0], o->position[1], o->position[2]);
    if(!missions_reveal_star_at(object, at)) return;
    for(int i = 0; i < g_game.actor_count; i++)
        if(g_game.actors[i].stage_index == object){
            star_appear_start(&g_game.actors[i], a->position, true, -1);
            return;
        }
}

// --- Freezeflame's floating blocks of ice -----------------------------------------------------------------------------------
#define ICE_BLOCKS ((int)(sizeof ice_blocks / sizeof *ice_blocks))
#define ICE_BLOCKS_DRAWN 16
#define ICE_BLOCK_KEY 0x10000            // movers: above the numbers of the level's objects
#define L (-400)
#define H 400
#define T 100
#define B (-150)
static const int16_t ice_block_solid[12][9] = {              // slippery on top
    {L, T, L, L, T, H, H, T, H}, {L, T, L, H, T, H, H, T, L}, {L, B, L, H, B, H, L, B, H}, {L, B, L, H, B, L, H, B, H},
    {L, B, H, H, T, H, L, T, H}, {L, B, H, H, B, H, H, T, H}, {L, B, L, L, T, L, H, T, L}, {L, B, L, H, T, L, H, B, L},
    {H, B, L, H, T, L, H, T, H}, {H, B, L, H, T, H, H, B, H}, {L, B, L, L, T, H, L, T, L}, {L, B, L, L, B, H, L, T, H},
};
#undef L
#undef H
#undef T
#undef B
static bool ice_block_here(int i){ return ice_blocks[i].missions >> (g_game.scenario - 1) & 1; }
static void ice_blocks_solid(void){
    v3 mario = g_game.player.figure.position;
    for(int i = 0; i < ICE_BLOCKS; i++){
        const PlacedBlock* b = &ice_blocks[i];
        if(!ice_block_here(i) || fx_abs(b->pos[0] - mario.x) > FX(2000) || fx_abs(b->pos[1] - mario.y) > FX(2000) ||
           fx_abs(b->pos[2] - mario.z) > FX(2000)) continue;
        int s = movers_alloc(ICE_BLOCK_KEY + i, ice_block_solid, 12);
        if(s < 0 || g_movers[s].placed) continue;
        MoverFrame f = mover_frame_of(V3(b->pos[0], b->pos[1], b->pos[2]), v3_from_i16(b->up), v3_from_i16(b->front), N14_ONE);
        movers_place(s, &f);
        for(int t = 0; t < 2; t++) g_col_dyn[g_col_dyn_sets[s].first + t].attr = COL_ICE;
        movers_enable(s, true);
    }
}
static void ice_blocks_figures(const CameraView* view){       // the nearest ones in view
    int nearest[ICE_BLOCKS_DRAWN], n = 0;
    int32_t far[ICE_BLOCKS_DRAWN];
    v3 eye = g_game.camera.position;
    for(int i = 0; i < ICE_BLOCKS; i++){
        if(!ice_block_here(i)) continue;
        v3 at = V3(ice_blocks[i].pos[0], ice_blocks[i].pos[1], ice_blocks[i].pos[2]), d = v3_sub(at, eye);
        int32_t away = fx_abs(d.x) + fx_abs(d.y) + fx_abs(d.z);
        if(away > FX(12000) || (n == ICE_BLOCKS_DRAWN && far[n - 1] <= away) || !view_sphere_visible(view, at, FX(600))) continue;
        int k = n < ICE_BLOCKS_DRAWN ? n++ : n - 1;
        for(; k > 0 && far[k - 1] > away; k--){ far[k] = far[k - 1]; nearest[k] = nearest[k - 1]; }
        far[k] = away;
        nearest[k] = i;
    }
    for(int k = 0; k < n; k++){
        const PlacedBlock* b = &ice_blocks[nearest[k]];
        Figure* f = extra_figure(figure_ice_block, V3(b->pos[0], b->pos[1], b->pos[2]), v3_from_i16(b->up), v3_from_i16(b->front));
        if(f) extra_figure_show(f);
    }
}

// --- Beach Bowl's rolling blocks: they roll over an edge from stop to stop and crush what lies there. Twice as fast in the
// comet mission --------------------------------------------------------------------------------------------------------------
#define ROLLS ((int)(sizeof roll_paths / sizeof *roll_paths))
#define ROLL_HALF 400                    // half an edge
#define ROLL_KEY 0x11000
#define ROLL_WAIT 90                     // ticks at a stop, and from stop to stop
#define ROLL_MOVE 30
static struct {
    v3 position, up, front;              // of the figure: it keeps turning, so any side can be on top
    v3 from_up, from_front, axis;        // when it sets off
    fx angle;                            // to roll until the next stop
    uint8_t at;
    uint8_t moving;
    int16_t timer;
} g_rolls[ROLLS] EWRAM_BSS;
#define K ROLL_HALF
static const int16_t roll_solid[12][9] = {
    {-K, K, -K, -K, K, K, K, K, K}, {-K, K, -K, K, K, K, K, K, -K}, {-K, -K, -K, K, -K, K, -K, -K, K}, {-K, -K, -K, K, -K, -K, K, -K, K},
    {-K, -K, K, K, K, K, -K, K, K}, {-K, -K, K, K, -K, K, K, K, K}, {-K, -K, -K, -K, K, -K, K, K, -K}, {-K, -K, -K, K, K, -K, K, -K, -K},
    {K, -K, -K, K, K, -K, K, K, K}, {K, -K, -K, K, K, K, K, -K, K}, {-K, -K, -K, -K, K, K, -K, K, -K}, {-K, -K, -K, -K, -K, K, -K, K, K},
};
#undef K
static bool roll_here(int i){ return g_game.stage_index == STAGE_BEACHBOWL && (roll_paths[i].missions >> (g_game.scenario - 1) & 1); }
static const RollStop* roll_stop(int i, int k){ return &roll_stops[roll_paths[i].first + k % roll_paths[i].count]; }
static v3 roll_place(const RollStop* s){ return V3(s->pos[0], s->pos[1], s->pos[2]); }
static v3 roll_way(int i){                                    // along the ground to the next stop
    v3 up = v3_from_i16(roll_stop(i, g_rolls[i].at)->up);
    return v3_tangent14(v3_direction14(v3_sub(roll_place(roll_stop(i, g_rolls[i].at + 1)), roll_place(roll_stop(i, g_rolls[i].at))), up), up, up);
}
static v3 roll_side_nearest(int i, v3 to){                    // which of its six sides looks that way most
    v3 side = v3_cross14(g_rolls[i].up, g_rolls[i].front), all[3] = {g_rolls[i].up, g_rolls[i].front, side}, best = all[0];
    fx most = -1;
    for(int k = 0; k < 3; k++){
        fx d = v3_dot14(all[k], to);
        if(fx_abs(d) > most){ most = fx_abs(d); best = d < 0 ? v3_scale14(all[k], -N14_ONE) : all[k]; }
    }
    return best;
}
static void roll_turn(int i, v3 from, v3 to, int share){      // turns it by a part of the way from one direction to the other
    v3 between = v3_direction14(v3_add(v3_scale14(from, N14_ONE - N14_ONE / share), v3_scale14(to, N14_ONE / share)), to);
    g_rolls[i].up = v3_direction14(v3_rotate_between14(g_rolls[i].up, from, between), g_rolls[i].up);       // turning shortens it a little
    g_rolls[i].front = v3_tangent14(v3_rotate_between14(g_rolls[i].front, from, between), g_rolls[i].up, g_rolls[i].front);
}
static void roll_step(int i){
    int faster = g_game.scenario == 4 ? 2 : 1, wait = ROLL_WAIT / faster, move = ROLL_MOVE / faster;
    v3 mario = g_game.player.figure.position;
    const RollStop *here = roll_stop(i, g_rolls[i].at), *next = roll_stop(i, g_rolls[i].at + 1);
    v3 up = v3_from_i16(here->up), next_up = v3_from_i16(next->up);
    g_rolls[i].timer++;
    if(!g_rolls[i].moving){
        int left = wait - g_rolls[i].timer;
        if(left > 0){
            if(left <= 15) roll_turn(i, roll_side_nearest(i, roll_way(i)), roll_way(i), left);     // squares up before it sets off
            return;
        }
        g_rolls[i].moving = 1;
        g_rolls[i].timer = 0;
        g_rolls[i].from_up = g_rolls[i].up;
        g_rolls[i].from_front = g_rolls[i].front;
        g_rolls[i].axis = v3_cross14(up, roll_way(i));
        fx bend = fx_atan2(v3_dot14(v3_cross14(up, next_up), g_rolls[i].axis), v3_dot14(up, next_up));
        g_rolls[i].angle = DEG(90) + bend;
        return;
    }
    int t = g_rolls[i].timer, part = N14_ONE * t / move;
    part = mul14(part, (N14_ONE + part) / 2);                 // slow at first, then it falls
    fx lift = ROLL_HALF * 4 * mul14(part, N14_ONE - part) / N14_ONE * 41 / 100;     // over the edge: half a diagonal high
    v3 a = roll_place(here), b = roll_place(next), way = v3_sub(b, a), above = v3_direction14(v3_add(up, next_up), up);
    g_rolls[i].position = v3_add(v3_add(a, v3_scale14(way, part)), v3_scale14(above, lift));
    fx angle = (fx)((int64_t)g_rolls[i].angle * part >> 14);
    g_rolls[i].up = v3_direction14(v3_rotate_axis14(g_rolls[i].from_up, g_rolls[i].axis, angle), next_up);
    g_rolls[i].front = v3_tangent14(v3_rotate_axis14(g_rolls[i].from_front, g_rolls[i].axis, angle), g_rolls[i].up, g_rolls[i].front);
    v3 d = v3_sub(v3_add(mario, v3_scale14(next_up, FX(60))), g_rolls[i].position);
    fx below = -v3_dot14(d, next_up);
    v3 flat = v3_reject14(d, next_up);
    if(below > 0 && below < FX(620) && v3_length_squared64(flat) < (uint64_t)FX(440) * FX(440)) mario_damage(g_rolls[i].position, 1);
    if(t < move) return;
    g_rolls[i].position = b;
    v3 on_top = roll_side_nearest(i, next_up);
    roll_turn(i, on_top, next_up, 1);                         // lies flat: no small errors add up
    g_rolls[i].at = (uint8_t)((g_rolls[i].at + 1) % roll_paths[i].count);
    g_rolls[i].moving = 0;
    g_rolls[i].timer = 0;
    uint64_t away = v3_length_squared64(v3_sub(b, mario));
    if(away < (uint64_t)FX(3500) * FX(3500)){
        audio_play_effect(SFX_HIPDROP_LAND, 3);
        camera_shake(away < (uint64_t)FX(2000) * FX(2000) ? 2 : 1);
    }
}
static void rolling_blocks_tick(void){
    if(!g_rolls_ready){
        g_rolls_ready = true;
        for(int i = 0; i < ROLLS; i++){
            const RollStop* s = roll_stop(i, 0);
            g_rolls[i].at = g_rolls[i].moving = 0;
            g_rolls[i].timer = (int16_t)(i * 17);             // not all at once
            g_rolls[i].position = roll_place(s);
            g_rolls[i].up = v3_from_i16(s->up);
            g_rolls[i].front = roll_way(i);
        }
    }
    v3 mario = g_game.player.figure.position;
    for(int i = 0; i < ROLLS; i++){
        v3 d = v3_sub(g_rolls[i].position, mario);
        if(!roll_here(i) || fx_abs(d.x) > FX(12000) || fx_abs(d.y) > FX(12000) || fx_abs(d.z) > FX(12000)) continue;
        if(g_game.scene == SCENE_PLAY) roll_step(i);
        if(fx_abs(d.x) > FX(2500) || fx_abs(d.y) > FX(2500) || fx_abs(d.z) > FX(2500)) continue;
        int s = movers_alloc(ROLL_KEY + i, roll_solid, 12);
        if(s < 0) continue;
        MoverFrame f = mover_frame_of(g_rolls[i].position, g_rolls[i].up, g_rolls[i].front, N14_ONE);
        movers_place(s, &f);
        movers_enable(s, true);
    }
}
static void rolling_blocks_figures(const CameraView* view){
    for(int i = 0; i < ROLLS; i++){
        if(!g_rolls_ready || !roll_here(i) || !view_sphere_visible(view, g_rolls[i].position, FX(700))) continue;
        v3 d = v3_sub(g_rolls[i].position, g_game.camera.position);
        if(fx_abs(d.x) + fx_abs(d.y) + fx_abs(d.z) > FX(15000)) continue;
        Figure* f = extra_figure(figure_rolling_block, g_rolls[i].position, g_rolls[i].up, g_rolls[i].front);
        if(f) extra_figure_show(f);
    }
}

// --- Thwomps (Dossun.cpp in Petari). Beach Bowl's comet mission has them 2.5 times as fast -------------------------------------------
#define THWOMPS ((int)(sizeof thwomps / sizeof *thwomps))
#define THWOMP_KEY 0x12000
static int32_t g_stones_time;
#define X 418
#define Y 951
#define Z 297
static const int16_t thwomp_solid[12][9] = {
    {-X, Y, -Z, -X, Y, Z, X, Y, Z}, {-X, Y, -Z, X, Y, Z, X, Y, -Z}, {-X, 0, -Z, X, 0, Z, -X, 0, Z}, {-X, 0, -Z, X, 0, -Z, X, 0, Z},
    {-X, 0, Z, X, Y, Z, -X, Y, Z}, {-X, 0, Z, X, 0, Z, X, Y, Z}, {-X, 0, -Z, -X, Y, -Z, X, Y, -Z}, {-X, 0, -Z, X, Y, -Z, X, 0, -Z},
    {X, 0, -Z, X, Y, -Z, X, Y, Z}, {X, 0, -Z, X, Y, Z, X, 0, Z}, {-X, 0, -Z, -X, Y, Z, -X, Y, -Z}, {-X, 0, -Z, -X, 0, Z, -X, Y, Z},
};
#undef X
#undef Y
#undef Z
static struct { fx height; int16_t timer; bool waits; } g_thwomps[THWOMPS] EWRAM_BSS;          // waits: for its switch, the first time
static bool thwomp_here(int i){ return g_game.stage_index == thwomps[i].stage && (thwomps[i].missions >> (fx_max(g_game.scenario, 1) - 1) & 1); }
static bool thwomp_quick(void){ return g_game.stage_index == STAGE_BEACHBOWL && g_game.scenario == 4; }
static v3 thwomp_place(int i){
    const Thwomp* b = &thwomps[i];
    return v3_add(V3(b->pos[0], b->pos[1], b->pos[2]), v3_scale14(v3_from_i16(b->up), g_thwomps[i].height));
}
static void thwomp_step(int i, v3 from_base){                 // waits above, trembles, falls, lies there, rises
    const Thwomp* b = &thwomps[i];
    int fives = thwomp_quick() ? 5 : 2;                 // speed in halves: 2.5 or 1
#define AT_SPEED(ticks) ((ticks) * 2 / fives)
    fx high = FX(b->height);
    int hold = AT_SPEED(fx_max(b->wait - 24, 0)), sign = hold + AT_SPEED(24), fall = AT_SPEED(b->height / 30), down = sign + fall,
        lie = down + AT_SPEED(120), rise = AT_SPEED(b->height / 10);
#undef AT_SPEED
    if(g_thwomps[i].waits){
        if(!switch_on(b->start)) return;
        g_thwomps[i].waits = false;
        g_thwomps[i].timer = (int16_t)hold;
    }
    int t = ++g_thwomps[i].timer;
    if(t == hold + 1) sound_play(SE_OJ_DOSSUN_FALL_SIGN, thwomp_place(i));
    if(t <= hold) g_thwomps[i].height = high;
    else if(t <= sign) g_thwomps[i].height = high + ((t & 2) ? FX(8) : -FX(8));
    else if(t <= down){
        fx part = N14_ONE * (t - sign) / fall;
        g_thwomps[i].height = high - mul14(high, mul14(part, part));
        v3 up = v3_from_i16(b->up), front = v3_from_i16(b->front);
        fx above = v3_dot14(from_base, up);
        if(above > -FX(20) && above < g_thwomps[i].height + FX(160) && fx_abs(v3_dot14(from_base, front)) < FX(297) * b->scale / 64 &&
           fx_abs(v3_dot14(from_base, v3_cross14(up, front))) < FX(419) * b->scale / 64) mario_damage(thwomp_place(i), 1);
        sound_hold(SE_OJ_LV_DOSSUN_FALL, thwomp_place(i), 256, 128);
        if(t == down){
            uint64_t away = v3_length_squared64(from_base);
            sound_play(SE_OJ_DOSSUN_LAND, thwomp_place(i));
            if(away < (uint64_t)FX(3500) * FX(3500)) camera_shake(away < (uint64_t)FX(2000) * FX(2000) ? 2 : 1);
        }
    } else if(t <= lie) g_thwomps[i].height = 0;
    else if(t < lie + rise){
        g_thwomps[i].height = mul14(high, N14_ONE * (t - lie) / rise);
        sound_hold(SE_OJ_LV_DOSSUN_UPPER, thwomp_place(i), 256, 128);
    } else {
        g_thwomps[i].timer = 0;
        sound_play(SE_OJ_DOSSUN_STOP, thwomp_place(i));
    }
}
static void stones_reset(void);
static void thwomps_reset(void){
    stones_reset();
    for(int i = 0; i < THWOMPS; i++){
        g_thwomps[i].height = FX(thwomps[i].height);
        g_thwomps[i].timer = 0;
        g_thwomps[i].waits = thwomps[i].start >= 0;
    }
}
static void thwomps_tick(void){
    v3 mario = g_game.player.figure.position;
    for(int i = 0; i < THWOMPS; i++){
        if(!thwomp_here(i)) continue;
        const Thwomp* b = &thwomps[i];
        v3 d = v3_sub(mario, V3(b->pos[0], b->pos[1], b->pos[2]));
        if(fx_abs(d.x) > FX(8000) || fx_abs(d.y) > FX(8000) || fx_abs(d.z) > FX(8000)) continue;
        if(g_game.scene == SCENE_PLAY) thwomp_step(i, d);
        if(fx_abs(d.x) > FX(2500) || fx_abs(d.y) > FX(2500) || fx_abs(d.z) > FX(2500)) continue;
        int s = movers_alloc(THWOMP_KEY + i, thwomp_solid, 12);
        if(s < 0) continue;
        MoverFrame f = mover_frame_of(thwomp_place(i), v3_from_i16(b->up), v3_from_i16(b->front), N14_ONE * b->scale / 64);
        movers_place(s, &f);
        movers_enable(s, true);
    }
}
static void thwomps_figures(const CameraView* view){
    for(int i = 0; i < THWOMPS; i++){
        v3 at = thwomp_place(i), d = v3_sub(at, g_game.camera.position);
        if(!thwomp_here(i) || fx_abs(d.x) + fx_abs(d.y) + fx_abs(d.z) > FX(12000) || !view_sphere_visible(view, at, FX(1050))) continue;
        Figure* f = extra_figure(figure_dossun, at, v3_from_i16(thwomps[i].up), v3_from_i16(thwomps[i].front));
        if(!f) return;
        f->scale = V3(thwomps[i].scale, thwomps[i].scale, thwomps[i].scale);
        extra_figure_show(f);
    }
}

// --- Beach Bowl's stones around the cyclone planet: drums that turn, blocks that slide, wedges -----------------------------------
#define STONES ((int)(sizeof beach_stones / sizeof *beach_stones))
#define STONE_KEY 0x13000
enum { STONE_DRUM, STONE_DRUM_OPEN, STONE_SLIDER, STONE_WEDGE };
static const struct { const int16_t (*solid)[9]; const StonePiece* pieces; int count; const uint8_t* figure; } stone_kinds[] = {
#define STONE_KIND(k, figure) {stone_solid_##k, stone_pieces_##k, sizeof stone_pieces_##k / sizeof *stone_pieces_##k, figure}
    STONE_KIND(0, figure_stone_drum), STONE_KIND(1, figure_stone_drum_open), STONE_KIND(2, figure_stone_slider), STONE_KIND(3, figure_stone_wedge),
#undef STONE_KIND
};
static uint16_t g_stone_solid[STONES] EWRAM_BSS;              // which pieces can be touched now
static bool stone_here(int i){ return beach_stones[i].missions >> (g_game.scenario - 1) & 1; }
static void stone_now(int i, v3* at, v3* up){
    const Stone* s = &beach_stones[i];
    *at = V3(s->pos[0], s->pos[1], s->pos[2]);
    *up = v3_from_i16(s->up);
    if(s->kind <= STONE_DRUM_OPEN){
        int32_t turned = (int32_t)((int64_t)g_stones_time * s->speed % 36000);
        *up = v3_direction14(v3_rotate_axis14(*up, v3_from_i16(s->front), (fx)((int64_t)FX_TAU * turned / 36000)), *up);
    } else if(s->kind == STONE_SLIDER){
        v3 reach = v3_from_i16(s->reach);
        int go = (int)(isqrt64(v3_length_squared64(reach)) / s->speed), t = (g_stones_time + (s->late ? 2 * go + s->stop : 0)) % (2 * (go + s->stop));
        int gone = t < go ? t : t < go + s->stop ? go : t < 2 * go + s->stop ? 2 * go + s->stop - t : 0;
        *at = v3_add(*at, V3(reach.x * gone / go, reach.y * gone / go, reach.z * gone / go));
    }
}
static void stones_tick(void){                                // only what is near Mario is solid: the drums have 340 triangles
    if(g_game.scene == SCENE_PLAY) g_stones_time++;
    v3 mario = g_game.player.figure.position;
    for(int i = 0; i < STONES; i++){
        const Stone* s = &beach_stones[i];
        if(!stone_here(i)) continue;
        bool close = fx_abs(s->pos[0] - mario.x) < FX(3000) && fx_abs(s->pos[1] - mario.y) < FX(3000) && fx_abs(s->pos[2] - mario.z) < FX(3000);
        if(!close && !g_stone_solid[i]) continue;
        v3 at, up;
        stone_now(i, &at, &up);
        MoverFrame f = mover_frame_of(at, up, v3_from_i16(s->front), N14_ONE);
        v3 d = v3_sub(mario, at);
        fx x = v3_dot14(d, f.x), y = v3_dot14(d, f.y), z = v3_dot14(d, f.z);         // Mario as the stone sees him
        for(int k = 0; k < stone_kinds[s->kind].count; k++){
            const StonePiece* piece = &stone_kinds[s->kind].pieces[k];
            bool near = close && piece->count && x > FX(piece->box[0] - 350) && x < FX(piece->box[1] + 350) && y > FX(piece->box[2] - 350) &&
                        y < FX(piece->box[3] + 350) && z > -FX(1150) && z < FX(750);
            if(!near && !(g_stone_solid[i] >> k & 1)) continue;
            int set = movers_alloc(STONE_KEY + i * 16 + k, stone_kinds[s->kind].solid + piece->first, piece->count);
            if(set < 0) continue;
            if(near) movers_place(set, &f);
            movers_enable(set, near);
            g_stone_solid[i] = (uint16_t)(near ? g_stone_solid[i] | 1 << k : g_stone_solid[i] & ~(1 << k));
        }
    }
}
static void stones_reset(void){
    g_stones_time = 0;
    memset(g_stone_solid, 0, sizeof g_stone_solid);
}
static void stones_figures(const CameraView* view){
    for(int i = 0; i < STONES; i++){
        const Stone* s = &beach_stones[i];
        if(!stone_here(i)) continue;
        v3 at, up;
        stone_now(i, &at, &up);
        v3 d = v3_sub(at, g_game.camera.position);
        if(fx_abs(d.x) + fx_abs(d.y) + fx_abs(d.z) > FX(15000) || !view_sphere_visible(view, at, FX(1150))) continue;
        Figure* f = extra_figure(stone_kinds[s->kind].figure, at, up, v3_from_i16(s->front));
        if(f) extra_figure_show(f);
    }
}

// --- all together -----------------------------------------------------------------------------------------------------------
#ifdef SHOW_FIGURES                      // test aid: {names,...}: these figures in rows of four before the camera, turning.
static void show_figures(void){
    static const uint8_t* const shown[] = {SHOW_FIGURES};
    const Camera* c = &g_game.camera; v3 side = v3_cross14(c->front, c->up);
    for(unsigned i = 0; i < sizeof shown / sizeof *shown; i++){
        FigureHeader h; rom_read(&h, shown[i], sizeof h);
        v3 at = v3_add(c->position, v3_add(v3_scale14(c->front, FX(1100)), v3_add(v3_scale14(side, FX(330) * ((int)(i % 4) * 2 - 3) / 2), v3_scale14(c->up, FX(330) - FX(330) * (int)(i / 4)))));
        Figure* f = extra_figure(shown[i], at, c->up, v3_rotate_axis14(side, c->up, DEG(1) * (int)(g_game.tick % 360)));
        if(!f) return;
        fx s = fx_max(64 * 520 / fx_max(h.extent, 1), 1);
        f->scale = V3(s, s, s); extra_figure_show(f);
    }
}
#endif
// The shaft and the knob of every pole whose foot is drawn, or would be if it were not below the picture
static void poles_figures(void){
    int n = g_game.figure_count;
    for(int i = 0; i < n; i++){
        const Figure* foot = g_game.figures[i];
        size_t offset = (size_t)((const uint8_t*)foot - (const uint8_t*)g_game.actors);
        if(offset >= sizeof g_game.actors) continue;
        const Actor* a = (const Actor*)((const uint8_t*)foot - offsetof(Actor, figure));
        if(a->type != OBJ_POLE) continue;
        int16_t s[3];
        actor_stage_scale(a, s);
        int height = 100 * s[1] / 256;
        Figure* f = extra_figure(figure_pole_shaft, v3_add(a->position, v3_scale14(a->up, FX(121))), a->up, a->front);
        if(f){ f->scale.z = 64 * (height - 35 - 121) / 144; extra_figure_show(f); }      // from the top of the foot to the inside of the knob
        f = extra_figure(figure_pole_knob, v3_add(a->position, v3_scale14(a->up, FX(height))), a->up, a->front);
        if(f) extra_figure_show(f);
    }
}

static void new_objects_figures(const CameraView* view){
    g_extras_n = 0;
#ifdef SHOW_FIGURES
    show_figures();
#endif
    fires_collect();
    notes_figures(view);
    beam_robot_figures(view);
    sparks_figures(view);
    hazards_figures(view);
    nozzle_figures(view);
    bowser_figures(view);
    bowserjr_figures(view);
    lava_reactor_figures(view);
    megaleg_figures(view);
    tomb_figures(view);
    fin_figures(view);
    gunner_figures(view);
    rides_figures(view);
    finds_figures(view);
    poles_figures();
    moving_parts_figures(view);
    thwomps_figures(view);
    if(g_game.stage_index == STAGE_FREEZEFLAME) ice_blocks_figures(view);
    if(g_game.stage_index == STAGE_BEACHBOWL){
        rolling_blocks_figures(view);
        stones_figures(view);
    }
}

// Poles, 100 units for each of the level's scale: foot and knob have their size, only the shaft between them is stretched, as the two joints
// of the original do it. Climbing is the engine's own (pole.c)
static void pole_init(Actor* a, const StageObject* o){
    (void)o;
    a->figure.scale = V3(64, 64, 64);
    a->state = PO_FREE;
}
static fx pole_extent(const Actor* a){
    int16_t s[3];
    actor_stage_scale(a, s);
    return FX(100) * s[1] / 256 + FX(60);
}

static void new_objects_solid(void){                          // what Mario can stand on or run into
    v3 mario = g_game.player.figure.position;
    if(g_game.scene == SCENE_PLAY){
        rings_tick();
        switch_objects_tick();
    }
    moving_parts_tick();
    thwomps_tick();
    thrown_tick();
    hipdrop_target_update();
    tomb_keep_mario();
    dyncol_clear();
    garden_solid(mario);
    bowser_solid(mario);
    for(int i = 0; i < g_game.actor_count; i++){
        const Actor* a = &g_game.actors[i];
        if(!a->active || a->type != OBJ_TIMERCOINBLOCK) continue;
        v3 d = v3_sub(a->position, mario);
        if(fx_abs(d.x) > FX(3000) || fx_abs(d.y) > FX(3000) || fx_abs(d.z) > FX(3000)) continue;
        int16_t s[3];
        actor_stage_scale(a, s);
        dyncol_add(&honey_colmeshes[HCOL_COINBLOCK], a->position, a->up, a->front, s, i, 0, mario, FX(600));
    }
    mario_ride_find();
}
