// Kingfin, the fish of bones around the sunken volcano of Bonefin. Models, animations, paths, numbers, cameras and sounds come from the disc
// (tools/bosses.py, tools/kingfin.py); what he does follows the original: he swims round and round on a path that changes with every round, opens
// his mouth when Mario is before him, and only a shell hurts him. From the second round on smaller fish swim beside him and go for Mario, one at a time.
typedef enum { FS_AWAY = 64, FS_MEETS, FS_SWIMS, FS_HURT, FS_DOWN, FS_RISES, FS_LAST, FS_DIES, FS_BREAKS, FS_GONE } FinState;
typedef enum { FG_NONE, FG_COMES, FG_BESIDE, FG_APART, FG_FOLLOWS, FG_STRAIGHT, FG_BREAKS } FinGuardState;
#include "kingfin_gen.h"
#define FIN_SEA FX(4600)                  // how far out the water goes
#define FIN_BODY FX(360)
#define FIN_HEAD FX(470)
#define FIN_BURSTS 206                    // tick of the last scene in which his head goes
static EWRAM_BSS struct {
    int16_t actor;                        // + 1; 0: none
    uint8_t round, energy, turned;        // turned: the music of the later rounds
    fx along;                             // on his path
    v3 at[FIN_ROWS], way[FIN_ROWS], up[FIN_ROWS];
    int32_t sways;                        // 1/256 ticks
    int16_t mouth;                        // ticks since it began to move
    struct { uint8_t state, seen; int16_t ticks, waits; int32_t speed; v3 at, way; } guard[4];       // at: 1/256 units
} g_fin;

static Actor* fin_actor(void){
    Actor* a = g_fin.actor ? &g_game.actors[g_fin.actor - 1] : NULL;
    return a && a->active && a->type == OBJ_KINGFIN ? a : NULL;
}
static v3 fin_mario_at(void){ return v3_add(g_game.player.figure.position, v3_scale14(g_game.player.up, FX(60))); }
static bool fin_bends(const Actor* a){ return a->state == FS_SWIMS || a->state == FS_HURT || a->state == FS_DOWN || a->state == FS_LAST; }
static const FinRound* fin_round(void){ return &fin_rounds[g_fin.round]; }
static v3 fin_up(v3 at){ return v3_direction14(at, V3(0, 0, N14_ONE)); }          // the volcano is in the middle of everything
static v3 fin_path(fx along){ return rail_position_at(fin_round()->rail, along); }

// Where each part of his spine is: as far behind his head on the path as in his model
static void fin_lie(void){
    v3 before = fin_path(g_fin.along + FX(250));
    for(int j = 0; j < FIN_ROWS; j++) g_fin.at[j] = fin_path(g_fin.along + FX(fin_spine[j].at));
    for(int j = 0; j < FIN_ROWS; j++){
        v3 behind = g_fin.at[fx_min(j + 1, FIN_ROWS - 1)];
        g_fin.way[j] = v3_direction14(v3_sub(before, behind), V3(0, N14_ONE, 0));
        g_fin.up[j] = v3_tangent14(fin_up(g_fin.at[j]), g_fin.way[j], V3(0, 0, N14_ONE));
        before = g_fin.at[j];
    }
}
// His points, bent along the path, and beating his tail
static const int16_t (*fin_bent(const Figure* f, const int16_t (*pose)[3], int count))[3]{
    static int16_t bent[FIN_POINTS][3] EWRAM_BSS, read[FIN_POINTS][3] EWRAM_BSS;
    const Actor* a = fin_actor();
    if(!a || &a->figure != f || !fin_bends(a) || count > FIN_POINTS) return pose;
    if(rom_is(pose)){ rom_read(read, pose, (unsigned)count * 6); pose = (const int16_t (*)[3])read; }
    fx t = (fx)((int64_t)(g_fin.sways % (FIN_SWAYS << 8)) * FX_TAU / (FIN_SWAYS << 8)), c = fx_cos(t), s = fx_sin(t);
    v3 side[FIN_ROWS], way[FIN_ROWS], at[FIN_ROWS];
    for(int j = 0; j < FIN_ROWS; j++){
        const FinJoint* n = &fin_spine[j];
        int aside = (n->sway[0] * c + n->sway[1] * s) >> 8, turn = (n->turn[0] * c + n->turn[1] * s) >> 8;
        v3 right = v3_cross14(g_fin.way[j], g_fin.up[j]);
        way[j] = v3_direction14(v3_sub(g_fin.way[j], v3_scale14(right, turn)), g_fin.way[j]);
        side[j] = v3_cross14(way[j], g_fin.up[j]);
        v3 d = v3_sub(v3_sub(g_fin.at[j], v3_scale14(right, FX(aside))), a->position);
        at[j] = V3(d.x * 4, d.y * 4, d.z * 4);
    }
    for(int i = 0; i < count; i++){
        int j = fin_bones[i], x = pose[i][0], y = pose[i][1] - 4 * fin_spine[j].at, z = pose[i][2];
        const v3 *r = &side[j], *f = &way[j], *u = &g_fin.up[j];
        bent[i][0] = (int16_t)(at[j].x + ((r->x * x + f->x * y + u->x * z) >> 14));
        bent[i][1] = (int16_t)(at[j].y + ((r->y * x + f->y * y + u->y * z) >> 14));
        bent[i][2] = (int16_t)(at[j].z + ((r->z * x + f->z * y + u->z * z) >> 14));
    }
    return (const int16_t (*)[3])bent;
}
static int fin_look(const Figure* f){ const Actor* a = fin_actor(); return a && f->model == figure_kingfin && g_fin.round == 2 && a->state != FS_RISES; }     // his bones are cracked

static void fin_moves(Actor* a, int anim){ actor_restart_anim(a, anim); g_fin.mouth = 0; }
static void fin_play(Actor* a, FinState state, int anim){ actor_set_state(a, state, anim); actor_restart_anim(a, anim); }
static void kingfin_reset(void){ memset(&g_fin, 0, sizeof g_fin); }
static void kingfin_init(Actor* a, const StageObject* o){
    (void)o;
    a->up = V3(0, 0, N14_ONE);
    a->front = V3(0, N14_ONE, 0);
    if(!fin_actor()){
        memset(&g_fin, 0, sizeof g_fin);
        g_fin.actor = (int16_t)(actor_index(a) + 1);
        g_fin.energy = (uint8_t)fin_rounds[0].energy;
    }
    actor_set_state(a, FS_AWAY, ANIM_KINGFIN_SWIM);
}
static bool kingfin_hidden(const Actor* a){ return a->state == FS_AWAY || a->state == FS_GONE; }
static fx kingfin_extent(const Actor* a){ (void)a; return FX(4500); }

static void fin_scene(bool on, int spot){
    static const struct { int16_t at[3], front[3]; } spots[2] = {{{-708, 1047, 2951}, {-9397, 13421, 0}}, {{-575, -1726, 2892}, {-4240, -15826, 0}}};       // where Mario is afterwards, as the disc has it
    Player* p = &g_game.player;
    if(!on){
        v3 at = V3(FX(spots[spot].at[0]), FX(spots[spot].at[1]), FX(spots[spot].at[2]));
        p->up = p->gravity_up = fin_up(at);
        mario_hold_move(at, V3(spots[spot].front[0], spots[spot].front[1], spots[spot].front[2]));
        p->figure.hidden = false;
    }
    g_tomb.at = V3(0, 0, 0);
    tomb_scene(on);                       // Mario stays where he is, and the camera follows its own path
    if(on) p->figure.hidden = true;
}
// Where a place from the disc is now that is known every so many ticks
static v3 fin_place(const FinPlace* places, int ticks, int t){
    t = fx_clamp(t, 0, ticks);
    const FinPlace *p = &places[t / FIN_EVERY], *q = p + 1;
    int f = t % FIN_EVERY;
    return V3(FX(p->at[0] + (q->at[0] - p->at[0]) * f / FIN_EVERY), FX(p->at[1] + (q->at[1] - p->at[1]) * f / FIN_EVERY), FX(p->at[2] + (q->at[2] - p->at[2]) * f / FIN_EVERY));
}
static void fin_view(const FinView* views, int ticks, int t){
    t = fx_clamp(t, 0, ticks - 1);
    const FinView *a = &views[t / FIN_EVERY], *b = a + 1;
    int f = t % FIN_EVERY;
#define FIN_MIX(x) (a->x + (b->x - a->x) * f / FIN_EVERY)
    g_tomb.eye = V3(FX(FIN_MIX(eye[0])), FX(FIN_MIX(eye[1])), FX(FIN_MIX(eye[2])));
    g_tomb.watch = V3(FX(FIN_MIX(watch[0])), FX(FIN_MIX(watch[1])), FX(FIN_MIX(watch[2])));
    g_tomb.up = V3(0, 0, N14_ONE);
    g_tomb.roll = FIN_MIX(roll);
    g_tomb.lens = FIN_MIX(lens);
#undef FIN_MIX
}

// --- the smaller fish -------------------------------------------------------------------------------------------------------------------
static v3 fin_guard_at(int i){ return V3(g_fin.guard[i].at.x >> 8, g_fin.guard[i].at.y >> 8, g_fin.guard[i].at.z >> 8); }
static void fin_guard_put(int i, v3 at){ g_fin.guard[i].at = V3(at.x << 8, at.y << 8, at.z << 8); }
static void fin_guard_be(int i, FinGuardState state){ g_fin.guard[i].state = state; g_fin.guard[i].ticks = 0; }
static v3 fin_beside(int i, int ahead, v3* way){              // its place beside him, in so many ticks
    const FinRound* r = fin_round();
    fx along = g_fin.along + FX(r->guard[i].at[2] + r->speed * ahead);
    v3 at = fin_path(along), up = fin_up(at);
    *way = v3_direction14(v3_sub(fin_path(along + FX(60)), at), V3(0, N14_ONE, 0));
    return v3_add(at, v3_sub(v3_scale14(up, FX(r->guard[i].at[1])), v3_scale14(v3_cross14(*way, up), FX(r->guard[i].at[0]))));
}
static void fin_guard_breaks(int i, bool by_shell){
    if(g_fin.guard[i].state == FG_NONE || g_fin.guard[i].state == FG_BREAKS) return;
    v3 at = fin_guard_at(i);
    sound_play(SE_BM_SKL_GUARD_EXPLODE, at);
    burst_from(at, V3(0, 0, 0), fin_up(at), 90, 24);
    if(by_shell){ collectibles_pop(OBJ_STARBIT, at, fin_up(at), 3); sound_play(SE_OJ_STAR_PIECE_BURST_W_F, at); }
    fin_guard_be(i, FG_BREAKS);
}
static v3 fin_turned(v3 way, v3 to, fx most){                 // no further than that
    v3 aside = v3_sub(to, v3_scale14(way, v3_dot14(to, way)));
    fx wide = v3_length_exact(aside);
    if(wide < 8) return way;
    if(v3_dot14(to, way) > 0 && wide < fx_sin(most) * 64) return to;
    aside = v3_scale14(v3_direction14(aside, way), fx_sin(most) * 64);
    return v3_direction14(v3_add(v3_scale14(way, fx_cos(most) * 64), aside), way);
}
static void fin_guard_think(int i, bool free){
    v3 way, at = fin_guard_at(i), mario = fin_mario_at();
    int t = g_fin.guard[i].ticks++;
    switch(g_fin.guard[i].state){
    case FG_NONE: if(t >= 120 && free) { fin_guard_put(i, V3(FX(15), FX(2), FX(1400))); sound_play(SE_BM_SKL_GUARD_APPEAR, fin_guard_at(i)); fin_guard_be(i, FG_COMES); } return;
    case FG_COMES: {                                          // out of the volcano and round to its place
        v3 from = V3(FX(15), FX(2), FX(2400)), to = fin_beside(i, 300 - t, &way);
        if(t < 99) to = V3(FX(15), FX(2), FX(1400 + 1000 * t / 99));
        else {
            fx k = (t - 99) * 256 / 201, ease = (fx)((int64_t)k * k * (768 - 2 * k) >> 16);
            v3 middle = v3_add(from, v3_scale(v3_sub(to, from), ease));
            fx high = FX(2400) + fx_mul(v3_length_exact(to) - FX(2400), ease);        // around the volcano, not through it
            to = v3_scale14(fin_up(middle), high);
        }
        way = v3_direction14(v3_sub(to, at), g_fin.guard[i].way);
        g_fin.guard[i].way = fin_turned(g_fin.guard[i].way, way, DEG(8));
        fin_guard_put(i, to);
        if(t >= 300) fin_guard_be(i, FG_BESIDE);
        break; }
    case FG_BESIDE:
        fin_guard_put(i, fin_beside(i, 0, &g_fin.guard[i].way));
        at = fin_guard_at(i);
        if(g_fin.guard[i].waits > 0) g_fin.guard[i].waits--;
        if(!free || g_fin.guard[i].waits > 0 || v3_length_exact(v3_sub(mario, at)) > FX(5000)) break;
        { RayHit hit; if(!g_fin.guard[i].seen || collision_ray(at, mario, &hit, 0)) break; }       // only where he can be seen coming
        for(int k = 0; k < 4; k++) if(k != i) g_fin.guard[k].waits = 120;
        fin_guard_be(i, FG_APART);
        break;
    case FG_APART:                                            // stops beside him and turns to Mario
        g_fin.guard[i].way = fin_turned(g_fin.guard[i].way, v3_direction14(v3_sub(mario, at), g_fin.guard[i].way), DEG(5) * t / 80);
        sound_hold(SE_BM_LV_SKL_GUARD_ALARM, at, 256, 128);
        if(t >= 80){ g_fin.guard[i].speed = 0; sound_play(SE_BM_SKL_GUARD_ATTACK_START, at); fin_guard_be(i, FG_FOLLOWS); }
        break;
    case FG_FOLLOWS: case FG_STRAIGHT: {
        v3 to = v3_sub(mario, at);
        fx far = v3_length_exact(to);
        if(pointer_is_pointing_at(at, FX(200), v3_neg(g_game.camera.front)) && pointer_held()) return;           // the stylus holds it
        if(g_fin.guard[i].state == FG_FOLLOWS){
            fx rest = 256 - fx_clamp((far - FX(1000)) * 256 / FX(500), 0, 256);
            g_fin.guard[i].way = fin_turned(g_fin.guard[i].way, v3_direction14(to, g_fin.guard[i].way), DEG(3) / 2 * (256 - rest * rest / 256) / 256);
            if(v3_dot14(to, g_fin.guard[i].way) < 0) fin_guard_be(i, FG_STRAIGHT);
        }
        v3 was = at;
        g_fin.guard[i].at = v3_add(g_fin.guard[i].at, v3_scale14(g_fin.guard[i].way, g_fin.guard[i].speed));
        g_fin.guard[i].speed = fx_min(g_fin.guard[i].speed + 205, 22 * 256);
        at = fin_guard_at(i);
        sound_hold(SE_BM_LV_SKL_GUARD_SWIM_ATTACK, at, 256, 128);
        sound_hold(SE_BM_LV_SKL_GUARD_ALARM, at, 256, 128);
        RayHit hit;
        if(collision_ray(was, v3_add(at, v3_scale14(g_fin.guard[i].way, FX(120))), &hit, 0) || v3_length_exact(at) > FIN_SEA || t > 900) fin_guard_breaks(i, false);
        break; }
    case FG_BREAKS: if(t >= 60) fin_guard_be(i, FG_NONE); return;
    }
    if(g_fin.guard[i].state != FG_BREAKS && free && v3_length_exact(v3_sub(fin_guard_at(i), mario)) < FX(190) && g_game.player.action != MA_DEATH && g_game.player.invincible_timer <= 0){
        mario_damage(fin_guard_at(i), 1);
        fin_guard_breaks(i, false);
    }
}

// --- Mario and his shells ---------------------------------------------------------------------------------------------------------------
static void fin_struck_by(Actor* a, v3 at){
    a->velocity = V3(0, 0, 0);
    bool last = g_fin.round == sizeof fin_rounds / sizeof *fin_rounds - 1;
    camera_shake(2);
    burst_from(at, V3(0, 0, 0), fin_up(at), 200, 30);
    if(--g_fin.energy > 0){
        collectibles_pop(OBJ_STARBIT, at, fin_up(at), last ? 15 : 10);
        sound_play(SE_OJ_STAR_PIECE_BURST_W_F, at);
        sound_play(SE_BM_SKL_BOSS_DAMAGE_S, at); sound_here(SE_SY_VS_BOSS_DAMAGE_1);
        fin_play(a, FS_HURT, ANIM_KINGFIN_DAMAGE);
        return;
    }
    sound_play(last ? SE_BM_SKL_BOSS_DAMAGE_LAST : SE_BM_SKL_BOSS_DAMAGE_L, at); sound_here(last ? SE_SY_VS_BOSS_LAST_HIT : SE_SY_VS_BOSS_DAMAGE_3);
    if(last) for(int i = 0; i < 4; i++) fin_guard_breaks(i, false);
    fin_play(a, last ? FS_LAST : FS_DOWN, ANIM_KINGFIN_DAMAGE);
}
static bool fin_struck(v3 at){                                // a shell that flies: has it hit one of them?
    Actor* a = fin_actor();
    if(!a || !fin_bends(a)) return false;
    for(int i = 0; i < 4; i++) if(g_fin.guard[i].state > FG_NONE && g_fin.guard[i].state < FG_BREAKS && v3_length_exact(v3_sub(fin_guard_at(i), at)) < FX(230)){ fin_guard_breaks(i, true); return true; }
    for(int j = 0; j < FIN_ROWS; j++){
        if(v3_length_exact(v3_sub(g_fin.at[j], at)) > (j ? FX(480) : FX(620))) continue;
        if(a->state == FS_SWIMS) fin_struck_by(a, at);
        return true;
    }
    return false;
}
static bool fin_sought(v3 from, v3* at){                       // where the red shell turns to
    const Actor* a = fin_actor();
    if(!a || a->state != FS_SWIMS || v3_length_exact(v3_sub(g_fin.at[0], from)) > FX(2500)) return false;
    *at = g_fin.at[0];
    return true;
}
static void fin_mario(Actor* a){
    Player* p = &g_game.player;
    if(p->action == MA_DEATH || g_mario_held) return;
    v3 mario = fin_mario_at();
    for(int j = 0; j < FIN_ROWS; j++){
        v3 middle = j ? g_fin.at[j] : v3_add(g_fin.at[0], v3_sub(v3_scale14(g_fin.way[0], FX(320)), v3_scale14(g_fin.up[0], FX(120)))), d = v3_sub(mario, middle);
        fx reach = (j ? FIN_BODY : FIN_HEAD) + FX(60);
        if(fx_abs(d.x) > reach || fx_abs(d.y) > reach || fx_abs(d.z) > reach) continue;
        fx far = v3_length_exact(d);
        if(far >= reach) continue;
        v3 out = v3_direction14(d, g_fin.up[j]);
        mario_nudge(v3_scale14(out, reach - far));
        if(j || v3_dot14(out, g_fin.way[0]) < R14(0.5f) || a->state != FS_SWIMS || p->invincible_timer > 0) continue;
        mario_damage(g_fin.at[0], 1);                         // he bites
        fin_moves(a, ANIM_KINGFIN_BITE);
    }
}

// --- what he does ------------------------------------------------------------------------------------------------------------------------
static void fin_music(int track){ audio_play_music(track); }
static void fin_next_round(Actor* a){
    g_fin.round++;
    g_fin.energy = (uint8_t)fin_round()->energy;
    for(int i = 0; i < 4; i++) fin_guard_be(i, FG_NONE);
    fin_scene(true, 0);
    sound_play(SE_BM_SKL_GUARD_APPEAR, a->position);
    if(g_fin.round > 1) audio_stop_music();
    fin_play(a, FS_RISES, g_fin.round > 1 ? ANIM_KINGFIN_RISE2 : ANIM_KINGFIN_RISE);
}
static void fin_fight(Actor* a, int spot){
    g_fin.along = 0;
    fin_lie();
    a->position = g_fin.at[0];
    for(int i = 0; i < fin_round()->guards; i++){ fin_guard_be(i, FG_BESIDE); g_fin.guard[i].waits = (int16_t)(120 + fin_round()->guard[i].wait); }
    fin_scene(false, spot);
    fin_play(a, FS_SWIMS, ANIM_KINGFIN_SWIM);
}
static void fin_mouth(Actor* a){
    v3 ahead = v3_add(g_fin.at[0], v3_scale14(g_fin.way[0], FX(5000))), mario = fin_mario_at();
    bool over = ++g_fin.mouth >= anim_length_of(actor_model(a), a->anim);
    switch(a->anim){
    case ANIM_KINGFIN_SWIM: if(v3_length_exact(v3_sub(ahead, mario)) < FX(5000)){ fin_moves(a, ANIM_KINGFIN_OPEN); sound_play(SE_BM_SKL_BOSS_MOUTH_OPEN, a->position); } break;
    case ANIM_KINGFIN_OPEN: if(over) fin_moves(a, ANIM_KINGFIN_OPENWAIT); break;
    case ANIM_KINGFIN_OPENWAIT:
        if(v3_length_exact(v3_sub(v3_add(g_fin.at[0], v3_scale14(g_fin.way[0], FX(7000))), mario)) >= FX(7000)){ fin_moves(a, ANIM_KINGFIN_CLOSE); sound_play(SE_BM_SKL_BOSS_MOUTH_CLOSE, a->position); }
        break;
    default: if(over) fin_moves(a, ANIM_KINGFIN_SWIM); break;
    }
}
static void kingfin_think(Actor* a){
    Player* p = &g_game.player;
    int t = a->timer;
    a->up = V3(0, 0, N14_ONE);
    a->front = V3(0, N14_ONE, 0);
    if(fin_bends(a)){
        g_fin.along += FX(fin_round()->speed);
        fx lap = rail_length(fin_round()->rail);
        if(g_fin.along >= lap && lap > 0) g_fin.along -= lap;
        g_fin.sways += a->state == FS_SWIMS ? 256 : 900;
        fin_lie();
        a->position = g_fin.at[0];
        fin_mario(a);
        for(int i = 0; i < fin_round()->guards; i++) fin_guard_think(i, a->state == FS_SWIMS);
        sound_hold(SE_BM_LV_SKL_BOSS_SWIM_FAR, a->position, 256, 128);
        sound_hold(SE_BM_LV_SKL_BOSS_SWIM_NEAR, a->position, 256, 128);
    }
    switch(a->state){
    case FS_AWAY:
        if(!actor_switch_on(a, SWITCH_A) || g_mario_held || (p->action != MA_SWIM && !p->on_ground) || cutscene_blocks(BLOCK_DEMO_START | BLOCK_SCENE_START)) break;
        fin_scene(true, 0);
        audio_stop_music();
        a->position = fin_place(fin_start_places, FIN_START_TICKS, 0);
        fin_play(a, FS_MEETS, ANIM_KINGFIN_START);
        fin_view(fin_start_views, FIN_START_VIEWS, 0);
        break;
    case FS_MEETS:
        a->position = fin_place(fin_start_places, FIN_START_TICKS, t);
        fin_view(fin_start_views, FIN_START_VIEWS, t);
        sound_hold(SE_BM_LV_SKL_BOSS_SWIM_APPEAR, g_tomb.watch, 256, 128);
        if(t == 280) fin_music(MUSIC_BOSS_09_A);
        if(t >= FIN_START_TICKS || (t > 30 && g_game.keys.pressed & KEY_START)){ if(t < 280) fin_music(MUSIC_BOSS_09_A); fin_fight(a, 0); }
        break;
    case FS_SWIMS: fin_mouth(a); break;
    case FS_HURT:
        if(t < 159) break;
        collectibles_pop(OBJ_STARBIT, a->position, fin_up(a->position), 6);
        sound_play(SE_OJ_STAR_PIECE_BURST_W_F, a->position);
        fin_play(a, FS_SWIMS, ANIM_KINGFIN_SWIM);
        break;
    case FS_DOWN: if(t >= 120) fin_next_round(a); break;
    case FS_RISES: {
        bool second = g_fin.round > 1;
        a->position = second ? fin_place(fin_rise2_places, FIN_RISE2_TICKS, t) : fin_place(fin_rise_places, FIN_RISE_TICKS, t);
        if(second) fin_view(fin_rise2_views, FIN_RISE2_VIEWS, t); else fin_view(fin_rise_views, FIN_RISE_VIEWS, t);
        for(int i = 0; i < fin_round()->guards; i++){         // the small ones come out of the volcano
            v3 was = fin_guard_at(i), now = second ? fin_place(fin_rise2_guards[i], FIN_RISE2_TICKS, t) : fin_place(fin_rise_guards[i & 1], FIN_RISE_TICKS, t);
            if(t && v3_length_exact(v3_sub(now, was)) > FX(3)) g_fin.guard[i].way = fin_turned(g_fin.guard[i].way, v3_direction14(v3_sub(now, was), g_fin.guard[i].way), DEG(10));
            else if(!t) g_fin.guard[i].way = V3(0, 0, N14_ONE);
            g_fin.guard[i].state = FG_BESIDE;
            g_fin.guard[i].ticks++;
            fin_guard_put(i, now);
        }
        if(second && t == 240) sound_here(SE_BM_SKL_GUARD_COME_FRONT);
        sound_hold(SE_BM_LV_SKL_BOSS_SWIM_POW_UP, g_tomb.watch, 256, 128);
        if(t < (second ? FIN_RISE2_TICKS : FIN_RISE_TICKS) && !(t > 30 && g_game.keys.pressed & KEY_START)) break;
        if(second) fin_music(MUSIC_BOSS_09_B);
        fin_fight(a, 1);
        break; }
    case FS_LAST:
        if(t < 120) break;
        audio_stop_music();
        fin_scene(true, 0);
        sound_play(SE_BM_SKL_BOSS_MOUTH_OPEN, a->position);
        a->position = fin_place(fin_down_places, FIN_DOWN_TICKS, 0);
        fin_view(fin_down_views, FIN_DOWN_VIEWS, 0);
        fin_play(a, FS_DIES, ANIM_KINGFIN_DOWN);
        break;
    case FS_DIES:
        a->position = fin_place(fin_down_places, FIN_DOWN_TICKS, t);
        fin_view(fin_down_views, FIN_DOWN_VIEWS, t);
        if(t == 30) sound_play(SE_BM_SKL_BOSS_BODY_SOLID, a->position);
        if(t < 218) sound_hold(SE_BM_LV_SKL_BOSS_SWIM_DIE, a->position, 256, 128);
        if(t < FIN_DOWN_TICKS) break;
        a->position = V3(0, 0, 0);
        sound_play(SE_BM_SKL_BOSS_EXPLODE, g_tomb.watch);
        camera_shake(1);
        fin_play(a, FS_BREAKS, ANIM_KINGFIN_BREAK);
        break;
    case FS_BREAKS:
        fin_view(fin_down_views, FIN_DOWN_VIEWS, FIN_DOWN_TICKS + t);
        if(t == FIN_BURSTS){
            v3 head = V3(FX(410), FX(-1488), FX(3269));
            sound_play(SE_BM_SKL_BOSS_EXPLODE_2, head);
            burst_from(head, V3(0, 0, 0), fin_up(head), 320, 60);
            puff_at(FIRE_SPIDER, head, V3(0, 0, N14_ONE), V3(0, N14_ONE, 0), 96);
            camera_shake(2);
        }
        if(t < 300) break;
        fin_scene(false, 1);
        a->position = V3(0, 0, FX(1573));
        if(!boss_power_star_appear(a, a->position, FX(9000), true, BOSS_AFTER_BGM)) power_stars_reveal_near(a, FX(9000));
        actor_set_switch_dead(a, FX(9000));
        a->state = FS_GONE;
        break;
    default: break;
    }
}
static void fin_figures(const CameraView* view){
    const Actor* a = fin_actor();
    if(!a || a->state == FS_AWAY || a->state >= FS_LAST) return;
    scene_keep(&a->figure);
    for(int i = 0; i < 4; i++){
        int state = g_fin.guard[i].state, t = g_fin.guard[i].ticks;
        if(state == FG_NONE) continue;
        v3 at = fin_guard_at(i), way = g_fin.guard[i].way;
        g_fin.guard[i].seen = view_sphere_visible(view, at, FX(300));
        if(!g_fin.guard[i].seen) continue;
        Figure* f = extra_figure(figure_finguard, at, v3_tangent14(fin_up(at), way, V3(0, 0, N14_ONE)), way);
        if(!f) return;
        bool attacks = state == FG_APART || state == FG_FOLLOWS || state == FG_STRAIGHT;
        figure_play(f, (const FigureHeader*)figure_finguard, state == FG_BREAKS ? ANIM_FINGUARD_BREAK : attacks ? ANIM_FINGUARD_ATTACK : ANIM_FINGUARD_SWIM, (state == FG_BREAKS ? t : (int)((g_game.tick + i * 37) % (attacks ? 120 : 240))) << 8);
        extra_figure_show(f);
    }
}
