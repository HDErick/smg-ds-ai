// Things the engine only lets work in Honeyhive and Gusty Garden, in the new levels too: switches to pound, trampolines, vines,
// lily pads, climbing plants, swings, stones to break, beetles, caterpillars. Their behaviour is the engine's own
static bool garden_kind(int type){
    if(g_game.stage_index < PART_STAGE_FIRST) return false;
    switch(type){
    case OBJ_HIPDROPROCK: case OBJ_HIPDROPSWITCH: case OBJ_PICKETSWITCH: case OBJ_JUMPSTAND: case OBJ_CREEPER: case OBJ_PLANT: case OBJ_TRAPEZE:
    case OBJ_LOTUSLEAF: case OBJ_KOTEBUG: case OBJ_TAKOHEI: case OBJ_KARIPON: case OBJ_HANACHAN: case OBJ_HANACHANBODY: case OBJ_WATERPRESSURE:
    case OBJ_WATERBULLET: return true;
    }
    return false;
}
static bool garden_init(Actor* a, const StageObject* o){
    if(a->type == OBJ_MOGUCCHI || a->type == OBJ_PICKETSWITCHBIG || a->type == OBJ_ARROWSWITCH) return dig_planet_init(a, o);
    return false;
}
static void garden_figure(const Actor* a, Figure* f){ if(a->type == OBJ_BAZOOKA || a->type == OBJ_ELBAZOOKA) gunner_pose(a, f); if(a->type == OBJ_ARROWSWITCH || a->type == OBJ_PICKETSWITCHBIG || a->type == OBJ_MOGUCCHI) f->local_yaw = dig_planet_yaw(a); }
static bool garden_think(Actor* a){
    if(!garden_kind(a->type)) return false;
    honey_kind_think(a);
    return true;
}

// --- the switches that send a land of sand up or down: they ride on it -----------------------------------------------------------------
enum { LS_WAIT = 64, LS_DOWN, LS_ON, LS_RETURN };
#define LS_HIGH 250                      // units up to its button: standing out, and pressed
#define LS_LOW 80
static bool landswitch_kind(int type){ return type == OBJ_LANDSWITCHUP || type == OBJ_LANDSWITCHDOWN; }
static void landswitch_init(Actor* a, const StageObject* o){
    bool on = actor_arg_or(a, 1, -1) != -1;
    (void)o;
    a->home = a->position;
    actor_set_state(a, on ? LS_ON : LS_WAIT, on ? ANIM_LANDSWITCHUP_ON : ANIM_LANDSWITCHUP_WAIT);
    if(on) switch_set(actor_switch_key(a, SWITCH_A), true);
}
static void landswitch_think(Actor* a){
    int key = actor_switch_key(a, SWITCH_A), ticks = actor_arg_or(a, 0, -1);
    a->position = v3_add(a->home, land_moved(a->home));
    switch(a->state){
    case LS_RETURN:
        if(a->timer == 1) switch_set(key, false);
        if(a->timer > 59){ actor_set_state(a, LS_WAIT, ANIM_LANDSWITCHUP_WAIT); break; }
        // fall through
    case LS_WAIT:
        if(g_mario_link.hipdrop != actor_index(a)) break;
        actor_set_state(a, LS_DOWN, ANIM_LANDSWITCHUP_ON);
        actor_restart_anim(a, ANIM_LANDSWITCHUP_ON);
        break;
    case LS_DOWN:
        if(a->timer < 13) break;
        sound_play(SE_OJ_HIPDROP_SWITCH_ON, a->position);
        camera_shake(1);
        switch_set(key, true);
        actor_set_state(a, LS_ON, -1);
        break;
    default:
        if(ticks > 0 && a->timer < ticks){
            int left = ticks - a->timer;
            if(left % 60 == 0) sound_here(left > 600 ? SE_SY_TIMER_A_2 : left > 120 ? SE_SY_TIMER_A_1 : SE_SY_TIMER_A_QUASI_0);
        } else if(ticks > 0 || !switch_on(key)){
            if(ticks > 0) sound_here(SE_SY_TIMER_A_0);
            actor_set_state(a, LS_RETURN, ANIM_LANDSWITCHUP_RETURN);
            actor_restart_anim(a, ANIM_LANDSWITCHUP_RETURN);
        }
    }
}

// --- rain clouds: they carry a bee, anyone else falls through; the rain under them washes a bee off ---------------------------------------
#define CLOUD_THROUGH 60                 // ticks that it lets Mario fall
static fx cloud_rain(const Actor* a){ int far = actor_arg_or(a, 0, -1); return a->args[3] > 0 ? 0 : FX(far > 0 ? far : 2000); }
static void raincloud_init(Actor* a, const StageObject* o){
    (void)o;
    int rail = actor_rail(a);
    a->velocity = V3(0, 0, 0);
    if(rail >= 0) a->velocity.x = rail_nearest_coord(rail, a->position, fx_max(rail_length(rail) / 200, FX(20)));
    a->value = 0;
    actor_set_state(a, 64, ANIM_RAINCLOUD_WAIT);
}
static void raincloud_think(Actor* a){
    Player* p = &g_game.player;
    int rail = actor_rail(a);
    if(rail >= 0){
        const StageRail* r = rail_get(rail);
        const int16_t* first = rail_point_args(rail, 0);
        a->velocity.x += (a->args[2] == -2 ? -1 : 1) * FX(first[0] > 0 ? first[0] : 4);
        if(a->velocity.x >= r->length || a->velocity.x < 0){
            bool around = r->closed || r->args[1] == 2;
            if(around) a->velocity.x = 0;
            else { a->velocity.x = fx_clamp(a->velocity.x, 0, r->length); a->args[2] = a->args[2] == -2 ? -1 : -2; }
        }
        a->position = rail_position_at(rail, a->velocity.x);
    }
    bool on = g_mario_link.ride == actor_index(a);
    if(a->value > 0) a->value--;
    else if(on && !bee_active()){ a->value = CLOUD_THROUGH; camera_shake(1); }
    if(on && bee_active() && a->state == 64){ actor_set_state(a, 65, ANIM_RAINCLOUD_ONBEE); actor_restart_anim(a, ANIM_RAINCLOUD_ONBEE); }
    if(a->state == 65 && !on && a->timer > 30) actor_set_state(a, 64, ANIM_RAINCLOUD_WAIT);
    fx rain = cloud_rain(a);
    if(!rain) return;
    v3 d = v3_sub(p->figure.position, a->position);
    fx down = -v3_dot14(d, a->up);
    if(down > 0) sound_hold(SE_OJ_LV_FOREST_RAIN, v3_sub(a->position, v3_scale14(a->up, fx_min(down, rain))), 160, 128);
    if(!bee_active() || down < FX(150) || down > rain) return;
    v3 side = v3_add(d, v3_scale14(a->up, down));
    if(v3_length_squared64(side) < (uint64_t)FX(230) * FX(230)) bee_end();
}
// --- fans: they blow the bubble and Boo Mario away, less the further they are ------------------------------------------------------------
static bool bigfan_kind(int type){ return type == OBJ_BIGFAN || type == OBJ_BIGFANNOLEG; }
static void bigfan_init(Actor* a, const StageObject* o){
    (void)o;
    int key = actor_switch_key(a, SWITCH_APPEAR);
    actor_set_state(a, key < 0 || switch_on(key) ? 65 : 64, -1);
}
static void bigfan_think(Actor* a){
    bool far = a->type == OBJ_BIGFANNOLEG;
    if(a->state == 64){                                       // stands still until its switch is on
        if(!actor_switch_on(a, SWITCH_APPEAR)) return;
        actor_set_state(a, 65, -1);
        sound_play(far ? SE_OJ_BIG_FAN_START_FAR : SE_OJ_BIG_FAN_START, a->position);
    }
    if(a->anim < 0) actor_set_state(a, 65, far ? ANIM_BIGFANNOLEG_WAIT : ANIM_BIGFAN_WAIT);
    sound_hold(far ? SE_OJ_LV_BIG_FAN_FAR : SE_OJ_LV_BIG_FAN, a->position, 256, 128);
}
static v3 fan_wind(v3 at){                                    // all of them together; N14_ONE = the full strength of an ordinary one
    v3 wind = V3(0, 0, 0);
    for(int i = 0; i < g_game.actor_count; i++){
        const Actor* a = &g_game.actors[i];
        if(!a->active || !bigfan_kind(a->type) || a->state != 65) continue;
        v3 d = v3_sub(at, a->position);
        fx reach = FX(actor_arg_or(a, 0, 4000)), far = v3_dot14(d, a->front);
        if(far < 0 || far >= reach) continue;
        int16_t s[3];
        actor_stage_scale(a, s);
        fx wide = 400 * s[0] / 256;
        if(v3_length_squared64(v3_sub(d, v3_scale14(a->front, far))) >= (uint64_t)((int64_t)wide * wide)) continue;
        int32_t strength = (int32_t)((int64_t)N14_ONE * (reach - far) / reach) * actor_arg_or(a, 1, 100) / 100;
        wind = v3_add(wind, V3((int64_t)a->front.x * strength >> 14, (int64_t)a->front.y * strength >> 14, (int64_t)a->front.z * strength >> 14));
    }
    return wind;
}
static void garden_skins(const CameraView* view){              // the rain itself: a faint veil, and drops that fall in it
    for(int i = 0; i < g_game.actor_count; i++){
        const Actor* a = &g_game.actors[i];
        if(!a->active || a->type != OBJ_RAINCLOUD) continue;
        fx rain = cloud_rain(a);
        if(!rain || !view_sphere_visible(view, v3_sub(a->position, v3_scale14(a->up, rain / 2)), rain / 2 + FX(200))) continue;
        v3 side = v3_cross14(a->up, a->front), down = v3_scale14(a->up, -rain), ring[9];
        for(int k = 0; k <= 8; k++){
            v2 round = fx_sin_cos(DEG(45) * (k & 7));
            ring[k] = v3_add(a->position, v3_add(v3_scale14(side, fx_mul(FX(206), round.x)), v3_scale14(a->front, fx_mul(FX(260), round.y))));
        }
        for(int k = 0; k < 8; k++){
            v3 q[4] = {ring[k], v3_add(ring[k], down), v3_add(ring[k + 1], down), ring[k + 1]};
            gx_fan((const int32_t (*)[3])q, 4, 24 | 28 << 5 | 31 << 10, 4, true);
        }
        for(int k = 0; k < 14; k++){
            fx out = FX(40) + FX(14) * (k * 5 % 14), falls = (FX(97) * k * 7 + FX(28) * (fx)(g_game.tick % 4096)) % rain;
            v2 round = fx_sin_cos(DEG(77) * k % FX_TAU);
            v3 top = v3_add(a->position, v3_add(v3_add(v3_scale14(side, fx_mul(out, round.x)), v3_scale14(a->front, fx_mul(out, round.y))), v3_scale14(a->up, -falls)));
            v3 q[3] = {top, v3_add(top, v3_scale14(v3_cross14(g_game.camera.front, g_game.camera.up), FX(5))), v3_sub(top, v3_scale14(a->up, fx_min(FX(110), rain - falls)))};
            gx_fan((const int32_t (*)[3])q, 3, 28 | 30 << 5 | 31 << 10, 15, true);
        }
    }
}

// --- what of all this Mario can stand on or run into -------------------------------------------------------------------------------------
static void garden_solid(v3 mario){
    for(int i = 0; i < g_game.actor_count; i++){
        const Actor* a = &g_game.actors[i];
        if(!a->active || !(a->type == OBJ_STRONGBLOCK || a->type == OBJ_RAINCLOUD || a->type == OBJ_TIMEDSWITCH || a->type == OBJ_BIGFAN || landswitch_kind(a->type) || garden_kind(a->type))) continue;
        if((a->type == OBJ_JUMPSTAND && !jumpstand_solid(a)) || (a->type == OBJ_HIPDROPROCK && a->state != ACTOR_STATE_WAIT)) continue;
        v3 d = v3_sub(a->position, mario);
        if(fx_abs(d.x) > FX(3000) || fx_abs(d.y) > FX(3000) || fx_abs(d.z) > FX(3000)) continue;
        int16_t s[3];
        actor_stage_scale(a, s);
        if(landswitch_kind(a->type)){
            bool low = a->state == LS_ON || (a->state == LS_DOWN && a->timer > 5);
            int16_t t[3] = {(int16_t)(s[0] * 272 / 256), (int16_t)(s[1] * (low ? LS_LOW : LS_HIGH) / 150), (int16_t)(s[2] * 272 / 256)};
            dyncol_add(&big_picket_mesh, a->position, a->up, a->front, t, i, 0, mario, FX(600));
            continue;
        }
        if(a->type == OBJ_RAINCLOUD){
            if(a->value > 0) continue;
            int16_t t[3] = {(int16_t)(s[0] * 210 / 143), (int16_t)(s[1] * 40 / 150), (int16_t)(s[2] * 270 / 129)};
            dyncol_add(&big_picket_mesh, a->position, a->up, a->front, t, i, 0, mario, FX(600));
            continue;
        }
        if(a->type == OBJ_BIGFAN){                            // the ring around it, and its foot
            int16_t t[3] = {(int16_t)(s[0] * 358 / 143), (int16_t)(s[1] * 1367 / 150), (int16_t)(s[2] * 171 / 129)};
            dyncol_add(&big_picket_mesh, v3_sub(a->position, v3_scale14(a->up, FX(1009))), a->up, a->front, t, i, 0, mario, FX(1500));
            continue;
        }
        if(a->type == OBJ_HIPDROPSWITCH || a->type == OBJ_TIMEDSWITCH){       // its button, up or pressed
            bool low = a->type == OBJ_TIMEDSWITCH ? a->state == LS_ON || (a->state == LS_DOWN && a->timer > 5) : a->state == HIPDROP_SWITCH_ON || (a->state == HIPDROP_SWITCH_DOWN && a->timer > 5);
            int16_t t[3] = {(int16_t)(s[0] * 166 / 143), (int16_t)(s[1] * (low ? 50 : 150) / 150), (int16_t)(s[2] * 166 / 129)};
            dyncol_add(&big_picket_mesh, a->position, a->up, a->front, t, i, 0, mario, FX(600));
            continue;
        }
        int mesh = honey_colmesh_of(a);
        if(mesh >= 0) dyncol_add(&honey_colmeshes[mesh], a->position, a->up, a->front, s, i, 0, mario, FX(600));
    }
}
static void garden_after(void){ mario_ride_carry(); }
