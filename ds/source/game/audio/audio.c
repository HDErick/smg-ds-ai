// DS replacement: which track and effect play, with the rules of the original; sound.c does the playing.
// The music is all of the original's (tools/music.py). Effects are those of the GBA game (SFX_) or made by tools/sounds.py from the
// original's own (SE_): those have a place in the level, and some of them last as long as they are asked for.
#include "music.h"
#include "sounds.h"
#define MUSIC_PERIOD  760
#define EFFECT_PERIOD 1232
#define SOUND_PERIOD  760
#define EFFECT_VOLUME 1500
#define AUDIO_EFFECT_QUEUE_SIZE 4

volatile AudioState g_audio EWRAM_BSS;
static const SoundBlob* const sound_effects[SFX_COUNT] = SFX_BLOBS;
#define SOUND_FIRST 2048                    // numbers of effects from here on: SE_
typedef struct { uint16_t id; uint8_t priority, pan, pitch; uint16_t loud; } EffectOrder;       // pan 0..127, pitch 128 = as it is, loud 256 = full
static EWRAM_BSS EffectOrder g_effect_queue[AUDIO_EFFECT_QUEUE_SIZE];     // effects that wait until there is room for them
static uint8_t g_effect_read, g_effect_write;
static EffectOrder g_wanted[SND_EFFECTS];   // asked for in this frame
static int g_wanted_n;
static struct { uint16_t id, age, loud; uint8_t priority, held; } g_effect[SND_EFFECTS];      // what each voice plays, and since how many frames; held: frames that a lasting one still goes on
#define SOUND_HELD 8
#define EFFECT_REPEAT 5                     // asked for again within so many frames, an effect just goes on
#define EFFECT_ALIKE 2                      // voices that one effect may have at most
static int8_t g_sub_music = -1;             // plays over the stage music, which goes on unheard
static uint8_t g_sub_lead;                  // frames of silence before it starts
static struct { int now[2], to[2], step[2]; int8_t state; uint8_t all, all_to, fade; } g_layer;     // how loud the two layers of the music are, of 254 << 8; all: the whole of it, of 128

static void music_volumes(void){
    int track = g_audio.current_music;
    if(track < 0) return;
    const MusicTrack* t = &music_table[track];
    int all = g_sub_music >= 0 ? 0 : g_layer.all;
    snd_volume(SND_MUSIC, t->loud * all / 128 * (g_layer.now[0] >> 8) / 254);
    if(t->second) snd_volume(SND_MUSIC_B, t->second_loud * all / 128 * (g_layer.now[1] >> 8) / 254);
}
// Each track of two layers has eight states, as in the original: which of them is heard. ticks: how long the change takes
static void audio_music_state(int state, int ticks){
    int track = g_audio.current_music;
    if(track < 0 || state == g_layer.state) return;
    g_layer.state = (int8_t)state;
    if(music_table[track].states < 0) return;
    for(int i = 0; i < 2; i++){
        int to = music_states[music_table[track].states][state & 7][i];
        if(to == MUSIC_KEEP) continue;
        g_layer.to[i] = to << 8;
        g_layer.step[i] = (g_layer.to[i] - g_layer.now[i]) / (ticks > 0 ? ticks : 1);
        if(ticks <= 0) g_layer.now[i] = g_layer.to[i];
    }
    if(ticks <= 0) music_volumes();
}
static void audio_music_fade(int to, int ticks){ g_layer.all_to = (uint8_t)to; g_layer.fade = (uint8_t)(ticks > 0 ? fx_max(128 / ticks, 1) : 128); }      // of 128
static void music_layers(void){
    bool moves = false;
    if(g_layer.all != g_layer.all_to){
        int d = g_layer.all_to - g_layer.all;
        g_layer.all = (uint8_t)(fx_abs(d) <= g_layer.fade ? g_layer.all_to : g_layer.all + (d < 0 ? -g_layer.fade : g_layer.fade));
        moves = true;
    }
    for(int i = 0; i < 2; i++){
        if(g_layer.now[i] == g_layer.to[i]) continue;
        g_layer.now[i] += g_layer.step[i];
        if(!g_layer.step[i] || (g_layer.step[i] > 0) == (g_layer.now[i] > g_layer.to[i])) g_layer.now[i] = g_layer.to[i];
        moves = true;
    }
    if(moves) music_volumes();
}

static void audio_clear_effect_queue(void){ g_effect_read = g_effect_write; }
static void audio_level_begins(void){       // the short rings of the effects would go round while the next level is read
    audio_clear_effect_queue();
    for(int i = 0; i < SND_EFFECTS; i++) snd_stop(SND_EFFECT + i);
}

static void audio_init(void){
    snd_init();
    g_audio.current_music = -1;
}

static void audio_play_music(int track){
#ifdef NO_MUSIC
    return;
#endif
    if(!(g_debug_options & DEBUG_MUSIC) || track == g_audio.current_music) return;
    if(track < 0 || track >= MUSIC_COUNT) return;
    g_audio.current_music = (int8_t)track;
    const MusicTrack* t = &music_table[track];
    const void* blobs[2] = {SND_TRACK(t->at), SND_TRACK(t->second)};
    static const uint8_t pans[2] = {64, 64};
    int volumes[2] = {g_sub_music >= 0 ? 0 : t->loud, 0};
    g_layer.state = 0; g_layer.all = g_layer.all_to = 128;
    for(int i = 0; i < 2; i++) g_layer.now[i] = g_layer.to[i] = (i ? 0 : 254) << 8;
    snd_stop(SND_MUSIC_B);
    snd_play_all(SND_MUSIC, t->second ? 2 : 1, blobs, pans, MUSIC_PERIOD, volumes);
}

static void audio_stop_music(void){
    g_audio.current_music = -1;
    snd_stop(SND_MUSIC);
    snd_stop(SND_MUSIC_B);
}

static void audio_play_sub_music(int track, int lead_in){
    if(track < 0 || track >= MUSIC_COUNT || !(g_debug_options & DEBUG_MUSIC)) return;
    g_sub_music = (int8_t)track;
    g_sub_lead = (uint8_t)(lead_in < 0 ? 0 : lead_in > 255 ? 255 : lead_in);
    music_volumes();
    snd_stop(SND_SUB_MUSIC);
    if(!g_sub_lead) snd_play(SND_SUB_MUSIC, SND_TRACK(music_table[track].at), MUSIC_PERIOD, music_table[track].loud);
}

static void audio_stop_sub_music(void){
    if(g_sub_music < 0) return;
    g_sub_music = -1;
    g_sub_lead = 0;
    snd_stop(SND_SUB_MUSIC);
    music_volumes();
}

static void audio_play_stage_music(int track){
    if(track >= 0 && track < MUSIC_COUNT) audio_play_music(track);
    else audio_stop_music();
}

static void effect_want(int effect, int priority, int loud, int pan, int pitch){
    if(effect < 0 || (effect >= SFX_COUNT && (effect < SOUND_FIRST || effect >= SOUND_FIRST + SOUND_COUNT)) || !(g_debug_options & DEBUG_SOUND)) return;
    int at = g_wanted_n;
    for(int i = 0; i < g_wanted_n; i++) if(g_wanted[i].id == effect) at = i;
    if(at == SND_EFFECTS){                  // no room: instead of the least important one
        at = 0;
        for(int i = 1; i < SND_EFFECTS; i++) if(g_wanted[i].priority < g_wanted[at].priority) at = i;
        if(g_wanted[at].priority > priority) return;
    } else if(at == g_wanted_n) g_wanted_n++;
    else if(g_wanted[at].priority > priority) priority = g_wanted[at].priority;
    g_wanted[at] = (EffectOrder){(uint16_t)effect, (uint8_t)priority, (uint8_t)pan, (uint8_t)pitch, (uint16_t)loud};
}

static void audio_play_effect(int effect, int priority){ effect_want(effect, priority, 256, 64, 128); }
static void audio_play_effect_soft(int effect, int priority){ effect_want(effect, priority, 128, 64, 128); }

// --- the original's own, by name. at: where it comes from ---
#define SOUND_NEAR FX(1500)                 // as loud as can be
#define SOUND_FAR FX(11000)                 // and not heard any more
static int sound_loud(v3 at, int* pan){
    v3 d = v3_sub(at, g_game.camera.position);
    fx far = v3_length_exact(d);
    if(far >= SOUND_FAR) return 0;
    v3 right = v3_cross14(g_game.camera.up, g_game.camera.front);
    *pan = far < FX(100) ? 64 : fx_clamp(64 - mul14(v3_dot14(v3_direction14(d, right), right), 40), 20, 108);
    int part = far <= SOUND_NEAR ? 256 : (int)((int64_t)(SOUND_FAR - far) * 256 / (SOUND_FAR - SOUND_NEAR));
    return part * part >> 8;
}
static void sound_play_as(int sound, v3 at, int priority, int loud, int pitch){
    int pan = 64, part = sound < 0 ? 0 : sound_loud(at, &pan) * loud >> 8;
    if(part > 8) effect_want(SOUND_FIRST + sound, priority, part, pan, pitch);
}
static void sound_play(int sound, v3 at){ sound_play_as(sound, at, 3, 256, 128); }
static void sound_here(int sound){ if(sound >= 0) effect_want(SOUND_FIRST + sound, 5, 256, 64, 128); }     // no place: always full
// One that lasts: to be asked for in every tick. loud 0..256, pitch 128 = as it is
static void sound_hold(int sound, v3 at, int loud, int pitch){
    int pan = 64, part = sound < 0 ? 0 : sound_loud(at, &pan) * loud >> 8;
    if(part <= 8 || !(g_debug_options & DEBUG_SOUND)) return;
    for(int i = 0; i < SND_EFFECTS; i++){
        if(g_effect[i].id != SOUND_FIRST + sound || !snd_playing(SND_EFFECT + i)) continue;
        g_effect[i].held = SOUND_HELD; g_effect[i].loud = (uint16_t)part;
        snd_volume(SND_EFFECT + i, sound_table[sound].loud * part >> 8);
        snd_pan(SND_EFFECT + i, pan);
        snd_speed(SND_EFFECT + i, SOUND_PERIOD * 128 / pitch);
        return;
    }
    effect_want(SOUND_FIRST + sound, 2, part, pan, pitch);
}
// The sounds that belong to an animation: was and now are the ticks that it had reached and has reached (was -1 when it begins)
static void sound_cues(const SoundCue* cues, int anim, int was, int now, v3 at){
    for(const SoundCue* c = cues; c->anim >= 0; c++){
        if(c->anim != anim) continue;
        if(c->to > c->from){ if(now >= c->from && now < c->to) sound_hold(c->sound, at, c->loud * 2, c->pitch); }
        else if(was < c->from && now >= c->from) sound_play_as(c->sound, at, 3, c->loud * 2, c->pitch);
    }
}

// Mario says one thing at a time: his next call takes the place of the one before
static bool effect_mario(int effect){
    static const uint16_t calls[] = {SFX_JUMP, SFX_JUMP2, SFX_JUMP3, SFX_JUMP_LONG, SFX_JUMP_FLIP, SFX_JUMP_WALL, SFX_HIPDROP_START, SFX_DAMAGE, SFX_DIE,
                                     SFX_TRAPEZE_JUMP, SFX_MARIO_LAUNCHER_JOY};
    for(unsigned i = 0; i < sizeof calls / sizeof *calls; i++) if(calls[i] == effect) return true;
    return false;
}

// The voice for an effect: a free one, else that of the least important effect, the oldest of them. -1 = none
static int effect_voice(const EffectOrder* e){
    bool mario = effect_mario(e->id);
    int alike = 0, oldest = -1, worst = -1, free = -1;
    for(int i = 0; i < SND_EFFECTS; i++){
        if(!snd_playing(SND_EFFECT + i)){ if(free < 0) free = i; continue; }
        if(g_effect[i].id == e->id){
            if(g_effect[i].age < EFFECT_REPEAT) return -1;
            alike++;
            if(oldest < 0 || g_effect[i].age > g_effect[oldest].age) oldest = i;
        } else if(mario && effect_mario(g_effect[i].id)) return i;
        if(worst < 0 || g_effect[i].priority < g_effect[worst].priority ||
           (g_effect[i].priority == g_effect[worst].priority && g_effect[i].age > g_effect[worst].age)) worst = i;
    }
    if(alike >= (mario ? 1 : EFFECT_ALIKE)) return oldest;
    if(free >= 0) return free;
    return g_effect[worst].priority <= e->priority ? worst : -1;
}

static bool effect_start(const EffectOrder* e){
    int i = effect_voice(e);
    if(i < 0) return false;
    g_effect[i].id = e->id; g_effect[i].priority = e->priority; g_effect[i].age = 0; g_effect[i].loud = e->loud; g_effect[i].held = 0;
    int s = e->id - SOUND_FIRST;
    if(s >= 0 && sound_table[s].lasts) g_effect[i].held = SOUND_HELD;
    snd_play(SND_EFFECT + i, s < 0 ? (const void*)sound_effects[e->id] : sound_table[s].blob, s < 0 ? EFFECT_PERIOD : SOUND_PERIOD * 128 / e->pitch, (s < 0 ? EFFECT_VOLUME : sound_table[s].loud) * e->loud >> 8);
    if(e->pan != 64) snd_pan(SND_EFFECT + i, e->pan);
    return true;
}

// Effects that must not get lost: they wait for a voice
static bool effect_waits(int effect){
    static const uint16_t waiting[] = {
        SFX_CRYSTAL_CAGE_S_BREAK, SFX_BEE_FLOWER_BEE_ON, SFX_BEE_FLOWER_DISAPPEAR, SFX_BEE_FLOWER_RECOVER,
        SFX_BOSS_BUG_EXPLODE, SFX_BOSS_BUG_CLOSE_FEET, SFX_POWER_STAR_APPEAR, SFX_POWER_STAR_MOVE_END,
        SFX_POWER_STAR_MOVE_END_WATER, SFX_BRIDGE_RIDDLE, SFX_BRIDGE_LAND, SFX_BRIDGE_FALL, SFX_LIFE_PLATE_DEC,
        SFX_FF_PV_TWIST_START_0, SFX_FF_PV_TWIST_START_1, SFX_FF_PV_TWIST_START_2, SFX_FF_PV_TWIST_START_3,
        SFX_FF_PM_SPIN_ATTACK_0, SFX_FF_OJ_VALVE_SWITCH_ON_0, SFX_FF_OJ_MTL_SHUTTER_S_ST_0,
        SFX_FF_OJ_MTL_SHUTTER_S_ED_0, SFX_FF_OJ_FENCE_SHUTTER_START_0, SFX_FF_OJ_FENCE_SHUTTER_STOP_0};
    for(unsigned i = 0; i < sizeof waiting / sizeof *waiting; i++)
        if(waiting[i] == effect) return true;
    return false;
}

static void audio_queue_effect(int effect, int priority){
    if(!effect_waits(effect) || !(g_debug_options & DEBUG_SOUND)) return;
    if((uint8_t)(g_effect_write - g_effect_read) >= AUDIO_EFFECT_QUEUE_SIZE) return;
    unsigned slot = g_effect_write++ % AUDIO_EFFECT_QUEUE_SIZE;
    g_effect_queue[slot] = (EffectOrder){(uint16_t)effect, (uint8_t)priority, 64, 128, 256};
}

static void audio_stop_effects(void){
    audio_clear_effect_queue();
    g_wanted_n = 0;
    for(int i = 0; i < SND_EFFECTS; i++) snd_stop(SND_EFFECT + i);
}

// A lasting sound, asked for in every frame: starts anew whenever it has ended, but takes no voice from another effect
static void audio_level_effect(int effect){
    bool room = false;
    for(int i = 0; i < SND_EFFECTS; i++){
        if(!snd_playing(SND_EFFECT + i)) room = true;
        else if(g_effect[i].id == effect) return;
    }
    if(room) audio_play_effect(effect, 0);
}

static void audio_stop_level_effect(int effect){
    if(effect < 0 || effect >= SFX_COUNT) return;
    for(int i = 0; i < g_wanted_n; i++) if(g_wanted[i].id == effect) g_wanted[i--] = g_wanted[--g_wanted_n];
    for(int i = 0; i < SND_EFFECTS; i++) if(g_effect[i].id == effect) snd_stop(SND_EFFECT + i);
}

// Once per frame, from the main loop
void audio_vblank(void){
    if(g_sub_music >= 0){
        if(g_sub_lead){
            if(!--g_sub_lead) snd_play(SND_SUB_MUSIC, SND_TRACK(music_table[g_sub_music].at), MUSIC_PERIOD, music_table[g_sub_music].loud);
        } else if(!snd_playing(SND_SUB_MUSIC)) audio_stop_sub_music();
    }

    music_layers();
    for(int i = 0; i < SND_EFFECTS; i++){
        if(g_effect[i].age < UINT16_MAX) g_effect[i].age++;
        int s = g_effect[i].id - SOUND_FIRST;
        if(s < 0 || !sound_table[s].lasts || !snd_playing(SND_EFFECT + i)) continue;       // no longer asked for: it dies away
        if(g_effect[i].held) g_effect[i].held--;
        if(g_effect[i].held < 4) snd_volume(SND_EFFECT + i, (sound_table[s].loud * g_effect[i].loud >> 8) * g_effect[i].held / 4);
        if(!g_effect[i].held) snd_stop(SND_EFFECT + i);
    }
    for(int i = 0; i < g_wanted_n; i++) effect_start(&g_wanted[i]);
    g_wanted_n = 0;
    if(g_effect_read != g_effect_write && effect_start(&g_effect_queue[g_effect_read % AUDIO_EFFECT_QUEUE_SIZE])) g_effect_read++;
    snd_update();
}
