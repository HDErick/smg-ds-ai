// Test aid (-DBOSS_BOT): plays the boss of the mission by itself. It moves Mario next to where he is needed, but
// attacks with the buttons, so everything the boss does with him is the game's own. The lower screen lists what
// happened: every state of the boss with its health and the second.
static struct {
    int boss, state, health, phase, wait, wait2, started, over, mission;
    uint32_t frame;
    char log[640];
    int used;
    bool angle_set;
    v3 stand;
} g_bot = {.boss = -1};

static void bot_say(const char* what, int a, int b){
    if(g_bot.used > 215){                       // the older half goes
        int cut = 60;
        while(g_bot.log[cut] && g_bot.log[cut] != '\n') cut++;
        memmove(g_bot.log, g_bot.log + cut + 1, (size_t)(g_bot.used - cut));
        g_bot.used -= cut + 1;
    }
    int line = g_bot.used;
    while(line && g_bot.log[line - 1] != '\n') line--;
    if(g_bot.used - line > 30) g_bot.log[g_bot.used++] = '\n';
    char* t = g_bot.log + g_bot.used;
    for(const char* c = what; *c; c++) *t++ = *c;
    int n[3] = {a, b, (int)(g_bot.frame / 60)};
    for(int i = 0; i < 3; i++){
        if(i == 1 && b < 0) continue;
        if(i) *t++ = i == 1 ? '/' : '@';
        if(n[i] < 0){ *t++ = '-'; n[i] = -n[i]; }
        char d[8];
        int k = 0;
        do d[k++] = (char)('0' + n[i] % 10); while((n[i] /= 10) && k < 7);
        while(k) *t++ = d[--k];
    }
    *t++ = ' ';
    *t = 0;
    g_bot.used = (int)(t - g_bot.log);
}

// {mark, stage, mission}: a finished .nds can be patched here to play another mission
static const volatile uint32_t bot_mission[4] = {0xB0550B07, FIRST_STAGE, FIRST_MISSION, 0};      // the last one for BOT_STAY
static void boss_bot_open(void){
    game_load_stage((int)bot_mission[1], 0, (int)bot_mission[2]);
    g_bot.mission = (int)bot_mission[2];
    scenario_intro_end();
    g_game.scene = SCENE_PLAY;
}

static bool bot_boss_type(int type){
    switch(type){
    case OBJ_DINOPACKUN: case OBJ_OTAKING: case OBJ_BOSSSTINKBUG: case OBJ_STINKBUGPARENT: case OBJ_ICEKING:
    case OBJ_BOSSKAMECK2: case OBJ_DODORYU: return true;
    }
    return false;
}

static bool bot_ground(v3 at, v3 up, fx above, fx below, RayHit* hit){
    return collision_ray(v3_add(at, v3_scale14(up, above)), v3_sub(at, v3_scale14(up, below)), hit, 0) &&
           !(hit->attr & (COL_DEATH | COL_BURN));
}

// Mario stands there without losing what he is doing
static void bot_place(v3 at, v3 look){
    Player* p = &g_game.player;
    p->figure.position = at;
    g_mario.position16 = V3(at.x << 8, at.y << 8, at.z << 8);
    p->up = p->gravity_up = gravity_sample(g_game.stage.header, at).up;
    p->front = v3_tangent14(v3_sub(look, at), p->up, p->front);
}

static bool bot_free(void){
    int a = g_game.player.action;
    return a != MA_DEATH && a != MA_TALK && a != MA_STAR_GET && a != MA_STAR_LAUNCH && g_game.scene == SCENE_PLAY;
}

// Firm ground at some distance around a point
static bool bot_find_stand(v3 centre, v3 up, int near, int far, int below, v3* out){
    v3 side = v3_tangent14(V3(N14_ONE, 0, 0), up, V3(0, N14_ONE, 0));
    for(int r = near; r <= far; r += (far - near) / 4 + 1)
        for(int i = 0; i < 24; i++){
            v3 at = v3_add(centre, v3_scale14(v3_rotate_axis14(side, up, FX_TAU * i / 24), r));
            RayHit hit;
            v3 u = gravity_sample(g_game.stage.header, at).up;
            if(!bot_ground(at, u, 400, below, &hit) || v3_dot14(hit.normal, u) < R14(.8f)) continue;
            *out = v3_add(hit.point, v3_scale14(u, 5));
            return true;
        }
    return false;
}

// Ground at about her height with nothing in between
static bool bot_find_clear(const Actor* a, v3* out){
    v3 side = v3_tangent14(V3(N14_ONE, 0, 0), a->up, V3(0, N14_ONE, 0));
    for(int r = 500; r <= 1400; r += 150)
        for(int i = 0; i < 16; i++){
            v3 at = v3_add(a->position, v3_scale14(v3_rotate_axis14(side, a->up, FX_TAU * i / 16), r));
            RayHit hit, wall;
            if(!bot_ground(at, a->up, 0, 320, &hit) || v3_dot14(hit.normal, a->up) < R14(.8f)) continue;
            v3 from = v3_add(hit.point, v3_scale14(a->up, 70));
            v3 to = v3_add(a->position, v3_scale14(a->up, v3_dot14(v3_sub(from, a->position), a->up)));
            if(collision_ray(from, to, &wall, 0) && wall.tri < COL_DYN_BASE) continue;
            *out = v3_add(hit.point, v3_scale14(a->up, 5));
            return true;
        }
    return false;
}

// Beside the target with a spin; one try every 50 frames
static uint16_t bot_spin(const Actor* t, v3 at, int distance){
    if(g_bot.wait > 0) return 0;
    if(g_bot.wait == 0){
        v3 away = v3_tangent14(v3_sub(g_game.player.figure.position, at), t->up, t->front);
        v3 to = v3_add(at, v3_scale14(away, distance));
        RayHit hit;
        if(bot_ground(to, t->up, 300, 500, &hit)) to = hit.point;
        bot_place(to, at);
        g_mario.jumping = false;
        g_mario.jump_vec = V3(0, 0, 0);
        g_mario.spin_cooldown = 0;
        g_mario.ground_spin_timer = 0;
        if(g_game.player.action != MA_DAMAGE) mario_set_action(MA_WAIT);
        g_bot.wait = 50;
        return KEY_B;
    }
    return 0;
}

// Falls on the point from some height above it
static uint16_t bot_drop(v3 at, v3 up, int height){
    if(g_bot.wait == 48) return KEY_R;
    if(g_bot.wait > 0) return 0;
    bot_say("DROP", v3_length_exact(v3_sub(at, g_game.player.figure.position)), -1);
    bot_place(v3_add(at, v3_scale14(up, height)), v3_add(at, g_game.player.front));
    g_game.player.up = up;
    g_mario.jumping = true;
    g_mario.jump_type = JUMP_FIRST;
    g_mario.jump_vec = V3(0, 0, 0);
    g_game.player.on_ground = false;
    mario_set_action(MA_FALL);
    g_bot.wait = 50;
    return 0;
}

static uint16_t bot_fight(Actor* a){
    Player* p = &g_game.player;
    if(p->action == MA_HIPDROP_LAND && p->action_timer == 1) bot_say("LAND", 0, -1);
    switch(a->type){
    case OBJ_DINOPACKUN: {
        Actor* ball = dino_ball(a);
        if(!ball || ball->state != DINO_BALL_WAIT || a->state == DINOPACKUN_IDLE) return 0;
        return bot_spin(ball, ball->position, 90);
    }
    case OBJ_OTAKING:
        if(!g_bot.angle_set) g_bot.angle_set = bot_find_stand(a->position, a->up, 1300, 3000, 2500, &g_bot.stand);
        if(p->action != MA_DAMAGE && p->action != MA_DAMAGE_FALL &&
           v3_length_squared64(v3_sub(p->figure.position, g_bot.stand)) > 300u * 300u) bot_place(g_bot.stand, a->position);
        for(int i = 0; i < g_game.actor_count; i++){
            Actor* b = &g_game.actors[i];
            if(b->active && b->type == OBJ_COCONUTBALL && b->state == COCONUT_BALL_THROW && actor_mario_within(b, 380) && !g_bot.wait){
                g_bot.wait = 20;
                g_mario.spin_cooldown = 0;
                return KEY_B;
            }
        }
        return 0;
    case OBJ_STINKBUGPARENT:
        if(a->state == STINKBUG_PARENT_CHILDDEATH || a->state == STINKBUG_PARENT_ANGER) return 0;
        return bot_drop(a->value & 1 ? a->position : mandibug_child_center(a), a->up, 600);
    case OBJ_BOSSSTINKBUG: {
        if(!boss_stinkbug_can_hip_drop(a->value, a->state) && !g_bot.wait) return 0;
        v3 at, up, front;
        int16_t scale[3];
        boss_stinkbug_body_frame(a, &at, &up, &front, scale);
        if(g_bot.wait && g_bot.wait < 50 && g_mario.jumping){       // stays above it while it flies on
            v3 off = v3_reject14(v3_sub(at, p->figure.position), p->up);
            bot_place(v3_add(p->figure.position, off), v3_add(at, p->front));
        }
        return bot_drop(at, a->up, 500);
    }
    case OBJ_ICEKING:
        if(a->state == ICEKING_THROW || a->state == ICEKING_THROW2 || a->state == ICEKING_SEARCH) return bot_spin(a, a->position, 450);
        if(a->state == ICEKING_ESCAPE) return bot_spin(a, a->position, a->radius + 60);
        return 0;
    case OBJ_BOSSKAMECK2: {
        Actor* shell = actor_active_at(g_kamella.held_shell, OBJ_JETTURTLE);
        if(shell && shell->state == JET_TURTLE_HELD){
            if((a->state != KAMELLA_MOVE && a->state != KAMELLA_HIDEEND && a->state != KAMELLA_ATTACKWAIT && a->state != KAMELLA_SUMMONWAIT) || g_bot.wait) return 0;
            v3 from;            // from open ground near her, not from behind a wall
            if(kamella_is_first() || !bot_find_clear(a, &from)) from = p->figure.position;
            bot_place(from, a->position);
            bot_say("THROW", v3_dot14(v3_sub(a->position, p->figure.position), p->up), v3_length_exact(v3_sub(a->position, p->figure.position)));
            g_bot.wait = 40;
            return KEY_B;
        }
        static int seen, flying, near;
        const Actor* thrown = NULL;
        for(int i = 0; i < g_game.actor_count; i++){
            const Actor* b = &g_game.actors[i];
            if(b->active && b->type == OBJ_JETTURTLE && b->state == JET_TURTLE_THROW) thrown = b;
        }
        if(thrown){
            int d = v3_length_exact(v3_sub(thrown->position, a->position));
            if(!flying || d < near) near = d;
            flying = thrown->timer;
        } else if(flying){ bot_say("FLEW", flying, near); flying = 0; }
        for(int i = 0; i < g_game.actor_count; i++){
            Actor* b = &g_game.actors[i];
            if(!b->active || thrown) continue;
            if(b->type == OBJ_BOSSKAMECKBEAM && b->state == KAMECK_BEAM_SHOOT && b->args[0] == 1){
                if(seen != i + 1){ seen = i + 1; bot_say("BEAM", v3_length_exact(v3_sub(b->position, p->figure.position)), -1); }
                if(actor_mario_within(b, 450) && !g_bot.wait){
                    g_bot.wait = 20;
                    g_mario.spin_cooldown = 0;
                    return KEY_B;
                }
            } else if((b->type == OBJ_KAMECKTURTLE && b->state == KAMECK_TURTLE_RUN && b->timer > 30) ||
                      (b->type == OBJ_JETTURTLE && b->state == KAMECK_TURTLE_WAIT)){
                if(seen != -1){ seen = -1; bot_say("SHELL", b->state, -1); }
                return bot_spin(b, b->position, 150);
            }
        }
        return 0;
    }
    case OBJ_DODORYU: {
        int s = a->state;
        bool out = s == BURROWS_RAIL_APPEARSTART || (s == BURROWS_CHASE_APPEARSTART && a->timer > 10) || s == BURROWS_CHASE_MORE;
        bool down = s == BURROWS_RAIL_DAMAGE || (s == BURROWS_CHASE_ESCAPE && a->timer > 20);
        if(down) return bot_spin(a, a->position, a->radius + 60);
        if(s >= BURROWS_CHASE_CHASEHIDE && s <= BURROWS_CHASE_SIGN && actor_mario_within(a, 400)){    // runs from it
            v3 to = v3_add(a->position, v3_scale14(a->front, 750));
            RayHit hit;
            if(bot_ground(to, gravity_sample(g_game.stage.header, to).up, 800, 1500, &hit)) bot_place(hit.point, v3_add(hit.point, a->front));
        }
        if((out && !g_bot.wait) || g_bot.wait == 48){
            v3 to = v3_add(a->position, v3_scale14(a->front, -900));
            RayHit hit;
            if(bot_ground(to, gravity_sample(g_game.stage.header, to).up, 800, 1500, &hit)) to = hit.point;
            return bot_drop(to, gravity_sample(g_game.stage.header, to).up, 200);
        }
        return 0;
    }
    }
    return 0;
}

// A mission without a boss: Mario visits its objects one after the other, or every purple coin, and the places where a
// frame takes too long are noted. Then the star's switch is set, he takes the star, and the next mission follows.
static struct { uint32_t at; int wait, slow, worst, visits, pass; v3 last; bool counted; } g_tour;
static uint32_t g_bot_ticks;            // what the last frame took
static bool bot_tour(void){
    Game* g = &g_game;
    const Stage* st = &g->stage;
    bool purple = g->scenario == 5;
    if(!g_bot.started){
        g_bot.started = 1;
        memset(&g_tour, 0, sizeof g_tour);
        g_tour.wait = 90;
        bot_say("MISSION", g->stage_index, g->scenario);
    }
    if(g_tour.wait < 16 && !purple && g_bot_ticks > 33514 * 16){
        g_tour.slow++;
        if((int)g_bot_ticks > g_tour.worst) g_tour.worst = (int)g_bot_ticks;
    }
    if(--g_tour.wait > 0 || !bot_free()) return true;
    if(g_tour.slow > 5 && g_tour.visits) bot_say("SLOW", st->objects[g_tour.at - 1].id, g_tour.worst / 33514);
    g_tour.slow = g_tour.worst = 0;
    for(; g_tour.at < st->header->object_count; g_tour.at++){
        const StageObject* o = &st->objects[g_tour.at];
        if(!(o->scenarios >> (g->scenario - 1) & 1) || (g_object_state[g_tour.at] & OBJECT_STATE_GONE)) continue;
        v3 at = V3(o->position[0], o->position[1], o->position[2]), stand;
        if(purple && o->type != OBJ_PURPLECOIN) continue;
#ifdef BOT_STAY
        if(o->id != (int)bot_mission[3]) continue;     // only this object, and there he stays
#endif
        if(!purple){
            if(v3_length_squared64(v3_sub(at, g_tour.last)) < (uint64_t)FX(900) * FX(900)) continue;
            if(!bot_find_stand(at, gravity_sample(st->header, at).up, 200, 500, 700, &stand)) continue;
        } else stand = at;
        g_tour.last = at;
        g_tour.visits++;
        g_tour.at++;
        mario_reset(stand, gravity_sample(st->header, stand).up, v3_sub(at, stand));
        camera_snap_behind(&g->camera, &g->player);
        camera_galaxy_snap();
        g_tour.wait = purple ? 12 : 50;
#ifdef BOT_STAY
        g_tour.wait = 1 << 30;
#endif
        return true;
    }
    if(purple && g_tour.pass++ < 3){ g_tour.at = 0; g_tour.wait = 60; return true; }              // for the coins missed
    bot_say("SEEN", g_tour.visits, -1);
    for(uint32_t i = 0; i < st->header->object_count; i++){
        const StageObject* o = &st->objects[i];
        if(o->type != OBJ_POWERSTAR || !(o->scenarios >> (g->scenario - 1) & 1) || (o->args[0] > 0 && o->args[0] != g->scenario)) continue;
        v3 at = V3(o->position[0], o->position[1], o->position[2]), stand;
        if(!bot_find_stand(at, gravity_sample(st->header, at).up, 200, 900, 2500, &stand)) stand = at;
        mario_reset(stand, gravity_sample(st->header, stand).up, v3_sub(at, stand));
        camera_snap_behind(&g->camera, &g->player);
        camera_galaxy_snap();
        if(!purple && o->sw[SWITCH_APPEAR] >= 0) switch_set(o->sw[SWITCH_APPEAR], true);
        bot_say("STARSW", o->sw[SWITCH_APPEAR], o->args[0]);
        return false;
    }
    bot_say("NOSTAR", 0, -1);
    return false;
}

static uint16_t boss_bot(uint16_t keys){
    Game* g = &g_game;
    Player* p = &g->player;
    g_bot.frame++;
    if(g_bot.wait > 0) g_bot.wait--;
    if(g->scene != SCENE_PLAY || p->action == MA_TALK || g_talk.state != TALK_NONE) return g_bot.frame & 32 ? KEY_A : 0;
    if(g_bot.boss < 0){
        for(uint32_t i = 0; i < g->stage.header->object_count; i++){
            const StageObject* o = &g->stage.objects[i];
            if(!bot_boss_type(o->type) || !(o->scenarios >> (g->scenario - 1) & 1)) continue;
            g_bot.boss = (int)i;
            break;
        }
    }
    if(g_bot.over == 2 && g->stage_index == STAGE_OBSERVATORY){ g_bot.over = 3; g_bot.phase = 0; bot_say("GOT", g->stars_total, -1); }
    if(g_bot.over == 3 && g->stage_index == STAGE_OBSERVATORY && ++g_bot.phase > 240){       // back home: the next one
        int stage = (int)bot_mission[1], mission = g_bot.mission % (stage == STAGE_BUOYBASE ? 2 : 6) + 1;
        if(stage == 1 || stage == 3) stage = mission == 2 || mission == 3 ? 3 : 1;      // Honeyhive's tower is a level of its own
        g_bot.boss = -1;
        g_bot.started = g_bot.over = g_bot.phase = 0;
        g_bot.mission = mission;
        game_load_stage(stage, 0, mission);
        scenario_intro_end();
        return 0;
    }
    if(g_bot.over == 3 && g->stage_index == STAGE_OBSERVATORY) return 0;
    if(g_bot.boss < 0 && !g_bot.over){
        if(p->health > 0 && p->health < 3) p->health = 3;
        if(bot_tour()) return 0;
        g_bot.over = 1;
        g_bot.wait2 = 600;
    }
    if(g_bot.boss < 0){
        if(g_bot.over == 1 && --g_bot.wait2 == 0){             // someone gives it, or it is locked in: show it
            bot_say("SHOWN", g->purple_coins, -1);
            for(int i = 0; i < g->actor_count; i++){
                Actor* s = &g->actors[i];
                const StageObject* o = s->type == OBJ_POWERSTAR && s->stage_index >= 0 ? actor_stage_object(s) : NULL;
                if(!o || (o->args[0] > 0 && o->args[0] != g->scenario)) continue;
                bot_say("was", s->active * 100 + power_star_revealed(s->stage_index), s->flags);
                g_power_star_revealed[s->stage_index >> 3] |= (uint8_t)(1u << (s->stage_index & 7));
                power_star_reveal(s);
                s->flags &= ~ACTOR_HIDDEN;
                for(int k = 0; k < g->actor_count; k++)
                    if(g->actors[k].active && g->actors[k].type == OBJ_CRYSTALCAGEM && v3_length_exact(v3_sub(g->actors[k].position, s->position)) < 1500)
                        crystal_cage_medium_break(&g->actors[k]);
            }
        }
        goto star;
    }
    const StageObject* o = &g->stage.objects[g_bot.boss];
    if(p->action == MA_DEATH && g_bot.started){ bot_say("DEAD", 0, -1); g_bot.started = 0; }
    if(p->action == MA_DEATH) return 0;
    if(p->health > 0 && p->health < 3) { bot_say("HURT", g->player.health, -1); p->health = 3; }
    Actor* a = NULL;
    for(int i = 0; i < g->actor_count; i++)
        if(g->actors[i].active && g->actors[i].stage_index == g_bot.boss) a = &g->actors[i];
    if(!g_bot.started){
        v3 at = V3(o->position[0], o->position[1], o->position[2]), stand;
        v3 up = gravity_sample(g->stage.header, at).up;
        if(o->type == OBJ_BOSSSTINKBUG && o->rail >= 0) at = rail_point(o->rail, 0);    // it waits high above the tower
        if(!bot_find_stand(at, up, 900, 2600, 2500, &stand) && !bot_find_stand(at, up, 300, 2600, 12000, &stand)){ stand = v3_add(at, v3_scale14(up, 300)); bot_say("NOGROUND", 0, -1); }
        mario_reset(stand, gravity_sample(g->stage.header, stand).up, v3_sub(at, stand));
        camera_snap_behind(&g->camera, p);
        camera_galaxy_snap();
        g_bot.started = 1;
        g_bot.state = -1;
        g_bot.wait2 = o->type == OBJ_BOSSSTINKBUG ? 20 : 300;
        return 0;
    }
    if(a && a->type == OBJ_BOSSSTINKBUG && a->value == BOSS_STINKBUG_PHASE_END) a = NULL;
    if(!a){
        if(g_bot.state >= 0 && !g_bot.over){ g_bot.over = 1; bot_say("GONE", 0, -1); }
        if(!g_bot.over) return 0;
    star:
        for(int i = 0; i < g->actor_count && bot_free(); i++){
            Actor* s = &g->actors[i];
            if(!s->active || s->type != OBJ_POWERSTAR || (s->flags & ACTOR_HIDDEN) || !actor_mario_within(s, 6000)) continue;
            if(g_bot.over == 1){ g_bot.over = 2; g_bot.wait2 = 400; bot_say("STAR", v3_length_exact(v3_sub(s->position, p->figure.position)), -1); }
            if(--g_bot.wait2 <= 0){ bot_place(s->position, V3(0, 0, 0)); g_bot.wait2 = 60; }
        }
        return 0;
    }
    if(a->state != g_bot.state || (a->health != g_bot.health && a->type != OBJ_DODORYU)){
        g_bot.state = a->state;
        g_bot.health = a->health;
        bot_say("", a->state, a->health);
    }
    if(g_bot.wait2 > 0 && --g_bot.wait2 == 0){
        int key = actor_switch_key(a, SWITCH_A);
#ifdef BOT_NO_SWITCH
        // Mario only steps into the area that starts the fight
        if(a->type == OBJ_ICEKING) key = iceking_spec.opening_switch;
        if(a->type == OBJ_BOSSKAMECK2) key = kamella_owner(a) ? kamella_owner(a)->sw_a : -1;
        for(uint32_t i = 0; i < g->stage.header->area_count && !switch_on(key); i++){
            const StageArea* area = &g->stage.areas[i];
            if(area->cls != AREA_SWITCH || area->sw != key) continue;
            v3 at = v3_add(gcam_v32(area->centre), v3_scale14(v3_from_i16(area->axis[1]), 60));
            bot_say("AREA", key, -1);
            bot_place(at, a->position);
            break;
        }
#else
        if(a->type == OBJ_ICEKING){ switch_set(iceking_spec.opening_switch, true); switch_set(iceking_spec.throw_switch, true); }
        else if(a->type == OBJ_BOSSKAMECK2){ const KamellaOwner* w = kamella_owner(a); if(w) switch_set(w->sw_a, true); }
        else if(key >= 0 && !switch_on(key)){ switch_set(key, true); bot_say("SWITCH", key, -1); }
#endif
    }
    static int camera;
    if(camera != g_gcam.source * 1000 + g_gcam.chunk){ camera = g_gcam.source * 1000 + g_gcam.chunk; bot_say("CAM", g_gcam.source, g_gcam.chunk);
#ifdef BOT_CAMERA
        const StageCamera* c = gcam_param(g_gcam.chunk);
        bot_say("T", c->type, c->dist); bot_say("AX", c->axis[0], c->axis[1]); bot_say("AX", c->axis[2], c->num1);
        bot_say("WO", c->woffset[0], c->woffset[1]); bot_say("WO", c->woffset[2], c->loffset); bot_say("LV", c->loffsetv, c->num2);
        bot_say("AN", c->angle_a, c->angle_b); bot_say("WP", c->wpoint[0], c->wpoint[1]); bot_say("WP", c->wpoint[2], -1);
#endif
    }
#ifdef BOT_CAMERA
    if(g->tick % 60 == 0){
        RayHit h;
        v3 c0 = v3_add(p->figure.position, v3_scale14(p->up, 80)), d = v3_sub(g_gcam.eye, g_gcam.watch), e = v3_add(c0, v3_set_length(d, 1000, p->up));
        bool blocked = collision_ray(c0, e, &h, COL_NO_CAMERA);
        bot_say("L", v3_length_exact(d), g_gcam.col_len); bot_say("up", v3_dot14(v3_direction14(d, p->up), p->up), v3_length_exact(v3_sub(g_gcam.watch, p->figure.position)));
        if(blocked){ bot_say("H", h.tri, h.attr); bot_say("HD", v3_length_exact(v3_sub(h.point, c0)), v3_dot14(h.normal, p->up)); }
    }
#endif
    if(!bot_free()) return 0;
    return (uint16_t)(keys | bot_fight(a));
}
