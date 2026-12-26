// DS replacement: which track and effect play, with the rules of the original; sound.c does the playing.
#define MUSIC_PERIOD  1463
#define EFFECT_PERIOD 1232
#define MUSIC_VOLUME  1300
#define EFFECT_VOLUME 1500
#define AUDIO_EFFECT_QUEUE_SIZE 4

volatile AudioState g_audio EWRAM_BSS;
static const SoundBlob* const music_tracks[MUSIC_COUNT] = MUSIC_BLOBS;
static const SoundBlob* const sound_effects[SFX_COUNT] = SFX_BLOBS;
typedef struct { uint16_t id; uint8_t priority; bool soft; } EffectOrder;
static EWRAM_BSS EffectOrder g_effect_queue[AUDIO_EFFECT_QUEUE_SIZE];     // effects that wait until there is room for them
static uint8_t g_effect_read, g_effect_write;
static EffectOrder g_wanted[SND_EFFECTS];   // asked for in this frame
static int g_wanted_n;
static struct { uint16_t id, age; uint8_t priority; } g_effect[SND_EFFECTS];      // what each voice plays, and since how many frames
#define EFFECT_REPEAT 5                     // asked for again within so many frames, an effect just goes on
#define EFFECT_ALIKE 2                      // voices that one effect may have at most
static int8_t g_sub_music = -1;             // plays over the stage music, which goes on unheard
static uint8_t g_sub_lead;                  // frames of silence before it starts

static void audio_clear_effect_queue(void){ g_effect_read = g_effect_write; }

static void audio_init(void){
    snd_init();
    g_audio.current_music = -1;
}

static void audio_play_music(int track){
    if(!(g_debug_options & DEBUG_MUSIC) || track == g_audio.current_music) return;
    if(track < 0 || track >= MUSIC_COUNT) return;
    g_audio.current_music = (int8_t)track;
    snd_play(SND_MUSIC, music_tracks[track], MUSIC_PERIOD, g_sub_music >= 0 ? 0 : MUSIC_VOLUME);
}

static void audio_stop_music(void){
    g_audio.current_music = -1;
    snd_stop(SND_MUSIC);
}

static void audio_play_sub_music(int track, int lead_in){
    if(track < 0 || track >= MUSIC_COUNT || !(g_debug_options & DEBUG_MUSIC)) return;
    g_sub_music = (int8_t)track;
    g_sub_lead = (uint8_t)(lead_in < 0 ? 0 : lead_in > 255 ? 255 : lead_in);
    snd_volume(SND_MUSIC, 0);
    snd_stop(SND_SUB_MUSIC);
    if(!g_sub_lead) snd_play(SND_SUB_MUSIC, music_tracks[track], MUSIC_PERIOD, MUSIC_VOLUME);
}

static void audio_stop_sub_music(void){
    if(g_sub_music < 0) return;
    g_sub_music = -1;
    g_sub_lead = 0;
    snd_stop(SND_SUB_MUSIC);
    snd_volume(SND_MUSIC, MUSIC_VOLUME);
}

static void audio_play_stage_music(int track){
    if(track >= 0 && track < MUSIC_COUNT) audio_play_music(track);
    else audio_stop_music();
}

static void effect_want(int effect, int priority, bool soft){
    if(effect < 0 || effect >= SFX_COUNT || !(g_debug_options & DEBUG_SOUND)) return;
    int at = g_wanted_n;
    for(int i = 0; i < g_wanted_n; i++) if(g_wanted[i].id == effect) at = i;
    if(at == SND_EFFECTS){                  // no room: instead of the least important one
        at = 0;
        for(int i = 1; i < SND_EFFECTS; i++) if(g_wanted[i].priority < g_wanted[at].priority) at = i;
        if(g_wanted[at].priority > priority) return;
    } else if(at == g_wanted_n) g_wanted_n++;
    else if(g_wanted[at].priority > priority) priority = g_wanted[at].priority;
    g_wanted[at] = (EffectOrder){(uint16_t)effect, (uint8_t)priority, soft};
}

static void audio_play_effect(int effect, int priority){ effect_want(effect, priority, false); }
static void audio_play_effect_soft(int effect, int priority){ effect_want(effect, priority, true); }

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
    g_effect[i].id = e->id; g_effect[i].priority = e->priority; g_effect[i].age = 0;
    snd_play(SND_EFFECT + i, sound_effects[e->id], EFFECT_PERIOD, e->soft ? EFFECT_VOLUME / 2 : EFFECT_VOLUME);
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
    g_effect_queue[slot] = (EffectOrder){(uint16_t)effect, (uint8_t)priority, false};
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
            if(!--g_sub_lead) snd_play(SND_SUB_MUSIC, music_tracks[g_sub_music], MUSIC_PERIOD, MUSIC_VOLUME);
        } else if(!snd_playing(SND_SUB_MUSIC)) audio_stop_sub_music();
    }

    for(int i = 0; i < SND_EFFECTS; i++) if(g_effect[i].age < UINT16_MAX) g_effect[i].age++;
    for(int i = 0; i < g_wanted_n; i++) effect_start(&g_wanted[i]);
    g_wanted_n = 0;
    if(g_effect_read != g_effect_write && effect_start(&g_effect_queue[g_effect_read % AUDIO_EFFECT_QUEUE_SIZE])) g_effect_read++;
    snd_update();
}
