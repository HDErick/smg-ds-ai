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

static void new_objects_reset(void){
    g_notes.owner = -1;
    g_notes.count = 0;
    g_black_holes_vanish = false;
    memset(g_rings, 0, sizeof g_rings);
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
#define EXTRAS 24
static Figure g_extras[EXTRAS] EWRAM_BSS;
static int g_extras_n;
static Figure* extra_figure(const uint8_t* model, v3 at, v3 up, v3 front){
    if(g_extras_n >= EXTRAS || g_game.figure_count >= MAX_FIGURES) return NULL;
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

// --- all together -----------------------------------------------------------------------------------------------------------
static void new_objects_figures(const CameraView* view){
    g_extras_n = 0;
    notes_figures(view);
    beam_robot_figures(view);
    sparks_figures(view);
}

static void new_objects_solid(void){                          // what Mario can stand on or run into
    v3 mario = g_game.player.figure.position;
    if(g_game.scene == SCENE_PLAY){
        rings_tick();
        switch_objects_tick();
    }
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
