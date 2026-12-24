// DS replacement: which track and effect play, with the rules of the original; sound.c does the playing.
#define MUSIC_PERIOD  1463
#define EFFECT_PERIOD 1232
#define MUSIC_VOLUME  1300
#define EFFECT_VOLUME 1500
#define AUDIO_EFFECT_NONE UINT16_MAX
#define AUDIO_EFFECT_QUEUE_SIZE 4

volatile AudioState g_audio EWRAM_BSS;
static const SoundBlob* const music_tracks[MUSIC_COUNT] = MUSIC_BLOBS;
static const SoundBlob* const sound_effects[SFX_COUNT] = SFX_BLOBS;
static EWRAM_BSS struct { uint16_t id; uint8_t priority; } g_effect_queue[AUDIO_EFFECT_QUEUE_SIZE];
static uint8_t g_effect_read, g_effect_write;
static uint16_t g_effect_half_id = AUDIO_EFFECT_NONE;
static int8_t g_sub_music = -1;             // plays over the stage music, which goes on unheard
static uint8_t g_sub_lead;                  // frames of silence before it starts

static void audio_clear_effect_queue(void){ g_effect_read = g_effect_write; }

static void audio_init(void){
    snd_init();
    g_audio.effect_pending = AUDIO_EFFECT_NONE;
    g_audio.current_effect = AUDIO_EFFECT_NONE;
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

static void audio_play_effect(int effect, int priority){
    if(effect < 0 || effect >= SFX_COUNT || !(g_debug_options & DEBUG_SOUND)) return;
    if(g_audio.effect_playing && priority < g_audio.effect_priority) return;
    g_audio.current_effect = (uint16_t)effect;
    g_audio.effect_priority = (uint8_t)priority;
    g_audio.effect_pending = (uint16_t)effect;
}

static void audio_play_effect_soft(int effect, int priority){
    audio_play_effect(effect, priority);
    if(g_audio.effect_pending == (uint16_t)effect) g_effect_half_id = (uint16_t)effect;
}

// Effects that wait for the one that is playing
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
    g_effect_queue[slot].id = (uint16_t)effect;
    g_effect_queue[slot].priority = (uint8_t)priority;
}

static void audio_stop_effects(void){
    audio_clear_effect_queue();
    g_audio.effect_pending = SFX_COUNT;
    g_audio.current_effect = AUDIO_EFFECT_NONE;
}

static void audio_level_effect(int effect){
    if(!g_audio.effect_playing && g_audio.effect_pending == AUDIO_EFFECT_NONE) audio_play_effect(effect, 1);
}

static void audio_stop_level_effect(int effect){
    if(effect < 0 || effect >= SFX_COUNT || g_audio.current_effect != effect) return;
    g_audio.effect_pending = SFX_COUNT;
    g_audio.current_effect = AUDIO_EFFECT_NONE;
}

// Once per frame, from the main loop
void audio_vblank(void){
    if(g_sub_music >= 0){
        if(g_sub_lead){
            if(!--g_sub_lead) snd_play(SND_SUB_MUSIC, music_tracks[g_sub_music], MUSIC_PERIOD, MUSIC_VOLUME);
        } else if(!snd_playing(SND_SUB_MUSIC)) audio_stop_sub_music();
    }

    volatile AudioState* a = &g_audio;
    a->effect_playing = snd_playing(SND_EFFECT);
    if(a->effect_pending == AUDIO_EFFECT_NONE && !a->effect_playing && g_effect_read != g_effect_write){
        unsigned slot = g_effect_read++ % AUDIO_EFFECT_QUEUE_SIZE;
        a->current_effect = a->effect_pending = g_effect_queue[slot].id;
        a->effect_priority = g_effect_queue[slot].priority;
    }
    if(a->effect_pending != AUDIO_EFFECT_NONE){
        if(a->effect_pending < SFX_COUNT){
            snd_play(SND_EFFECT, sound_effects[a->effect_pending], EFFECT_PERIOD,
                     a->effect_pending == g_effect_half_id ? EFFECT_VOLUME / 2 : EFFECT_VOLUME);
            g_effect_half_id = AUDIO_EFFECT_NONE;
            a->effect_playing = 1;
        } else {
            snd_stop(SND_EFFECT);
            a->effect_playing = 0;
            a->current_effect = AUDIO_EFFECT_NONE;
        }
        a->effect_pending = AUDIO_EFFECT_NONE;
    }
    snd_update();
}
