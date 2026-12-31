// The scenes inside the game: a figure and Mario act, the camera follows its own path, and what is said waits for the A button (tools/scenes.py
// takes all of it from the disc). As in the original, time stands still at the end of a part with a text, while the figures go on moving from
// the part's loop point; START goes to the end. After Bowser's one Mario falls to the planet (led there: the platform would pull him back), watched by a camera that stays where it is.
#include "scenes_gen.h"
#define SCENE_BARS 8                       // as the bars of a mission's opening
static EWRAM_BSS struct {
    const Scene* on;
    int16_t actor, tick, part, step, more, bars, landed;      // step: of the part; more: ticks that the figures moved on while time stood still
    bool falls, asked;
    v3 at, eye;                                               // the middle of the scene (of the planet in the fall); where the camera of the fall is
    v3 up;
    fx high;
    int32_t speed;                                            // of the fall: height above the ground, 1/256 units a tick
} g_scene;

static void scenes_reset(void){ memset(&g_scene, 0, sizeof g_scene); }
static bool scene_on(void){ return g_scene.on || g_scene.falls; }
static bool scene_falling(void){ return g_scene.falls; }
static Actor* scene_actor(void){ return scene_on() ? &g_game.actors[g_scene.actor] : NULL; }
static int scene_shown(void){               // the tick whose pose the figures are in
    const ScenePart* p = &scene_parts[g_scene.on->part + g_scene.part];
    int from = g_scene.tick - g_scene.step;
    return g_scene.more ? from + p->loop + (g_scene.step - p->loop + g_scene.more) % (p->ticks - p->loop) : g_scene.tick;
}
static const SceneFrame* scene_frame(int tick){ return &scene_frames[g_scene.on->first + fx_clamp(tick, 0, g_scene.on->ticks - 1)]; }
static v3 scene_place(const int32_t p[3]){ return v3_add(g_scene.at, V3((p[0] + 8) >> 4, (p[1] + 8) >> 4, (p[2] + 8) >> 4)); }
static int scene_lens(void){ return g_scene.on ? scene_frame(g_scene.tick)->lens : GX_LENS; }

static void scene_pose(Actor* a){
    Player* p = &g_game.player;
    int shown = scene_shown();
    const SceneFrame* f = scene_frame(shown);
    a->up = p->up = p->gravity_up = V3(0, 0, N14_ONE);
    a->front = V3(0, N14_ONE, 0);
    a->position = scene_place(f->who[0]);
    a->anim_frame = shown << 8;
    p->anim_frame = shown << 8;
    p->anim_speed = 0;
    mario_hold_move(scene_place(f->who[1]), V3(0, N14_ONE, 0));
    p->front = V3(0, N14_ONE, 0);           // both animations have the turn towards each other in them
}

static void scene_start(Actor* a, int scene, v3 at){
    scenes_reset();
    g_scene.on = &scenes[scene];
    g_scene.actor = (int16_t)actor_index(a);
    g_scene.at = at;
    camera_event_cancel();
    mario_hold_begin();
    mario_set_action(MA_TALK);
    g_mario_clips = (const FigureHeader*)figure_marioscene;
    mario_restart_anim(g_scene.on->mario);
    a->anim = g_scene.on->anim;
    scene_pose(a);
}

static void scene_music_until(int from, int to){             // what the music does in these ticks
    for(int i = 0; i < g_scene.on->musics; i++){
        const SceneMusic* m = &scene_music[g_scene.on->music + i];
        if(m->tick < from || m->tick >= to) continue;
        if(m->track >= 0) audio_play_music(m->track);
        else if(m->fades > 8) audio_music_fade(0, m->fades);
        else audio_stop_music();
    }
}

static bool scene_tick(Actor* a){           // true when it is over
    const Scene* s = g_scene.on;
    const ScenePart* p = &scene_parts[s->part + g_scene.part];
    if(g_scene.tick > 10 && (g_game.keys.pressed & KEY_START)){
        talk_scene_stop();
        for(int t = 0; t < s->musics; t++) if(scene_music[s->music + t].track >= 0 && t == s->musics - 1) audio_play_music(scene_music[s->music + t].track);
        g_scene.tick = s->ticks;
    }
    if(g_scene.tick >= s->ticks){
        g_mario_clips = NULL;
        g_scene.on = NULL;
        return true;
    }
    if(p->says >= 0 && !g_scene.asked){ talk_scene_start(p->says, g_scene.actor); g_scene.asked = true; }
    g_scene.bars = (int16_t)fx_min(g_scene.bars + 1, SCENE_BARS * 2);
    scene_pose(a);
    if(p->says >= 0 && g_scene.step >= p->ticks - 2 && talk_active()){ g_scene.more++; return false; }
    scene_music_until(g_scene.tick, g_scene.tick + 1);
    g_scene.tick++;
    if(++g_scene.step >= p->ticks){ g_scene.part++; g_scene.step = g_scene.more = 0; g_scene.asked = false; }
    return false;
}

// Mario is let go and falls to a planet; the camera stays at one place and looks after him until he has landed
static void scene_fall(Actor* a, v3 from, v3 front, v3 eye, v3 middle, fx ground){
    Player* p = &g_game.player;
    g_scene.falls = true;
    g_scene.landed = 0;
    g_scene.actor = (int16_t)actor_index(a);
    g_scene.eye = eye;
    g_scene.at = v3_add(middle, v3_scale14(g_scene.up = v3_direction14(v3_sub(from, middle), V3(0, 0, -N14_ONE)), ground));
    g_scene.high = v3_length_exact(v3_sub(from, middle)) - ground;
    g_scene.speed = 0;
    if(!g_mario_held) mario_hold_begin();
    mario_set_action(MA_FALL);
    mario_restart_anim(ANIM_MARIO_FALL);
    p->up = p->gravity_up = g_scene.up;
    p->on_ground = false;
    p->anim_speed = FX_ONE;
    g_mario.air_frames = 0;
    mario_hold_move(from, front);
}
static void scene_fall_tick(void){
    if(!g_scene.falls) return;
    if(g_scene.bars > 0) g_scene.bars--;
    if(g_scene.high > 0){
        g_scene.speed = (g_scene.speed + 256) * 251 / 256;     // faster and faster, as everything falls in the original
        g_scene.high = fx_max(g_scene.high - (g_scene.speed >> 8), 0);
        g_mario.air_frames = 0;
        mario_hold_move(v3_add(g_scene.at, v3_scale14(g_scene.up, g_scene.high)), g_game.player.front);
        if(!g_scene.high) mario_hold_release(v3_scale14(g_scene.up, -V16(10)));
        return;
    }
    if(!g_game.player.on_ground || ++g_scene.landed < 20) return;
    g_scene.falls = false;
    g_scene.bars = 0;
    g_gcam.out_valid = false;
    camera_galaxy_snap();
    camera_snap_behind(&g_game.camera, &g_game.player);
}

static bool scene_camera(Camera* cam){
    if(!scene_on()) return false;
    v3 eye = g_scene.eye, watch = v3_add(g_game.player.figure.position, v3_scale14(g_game.player.up, FX(80)));
    v3 way = v3_sub(watch, eye);
    int32_t roll = 0;
    if(g_scene.on){
        const SceneFrame* f = scene_frame(g_scene.tick);
        eye = scene_place(f->eye);
        watch = scene_place(f->watch);
        way = v3_sub(V3(f->watch[0], f->watch[1], f->watch[2]), V3(f->eye[0], f->eye[1], f->eye[2]));       // finer than places are
        roll = f->roll;
    }
    cam->position = eye;
    cam->target = watch;
    cam->front = v3_direction14(way, cam->front);
    cam->up = v3_tangent14(V3(0, 0, N14_ONE), cam->front, cam->up);
    cam->up = v3_direction14(v3_add(cam->up, v3_scale14(v3_cross14(cam->front, cam->up), roll)), cam->up);
    cam->smooth_up = cam->up;
    cam->heading = v3_tangent14(cam->front, cam->smooth_up, cam->heading);
    return true;
}

static bool scene_bars(void){               // black above and below
    static uint16_t lines[160];
    if(!g_scene.bars) return false;
    for(int y = 0; y < 160; y++) lines[y] = y < g_scene.bars || y >= 160 - g_scene.bars ? 0 : 240;
    screen_window(lines, true);
    return true;
}
