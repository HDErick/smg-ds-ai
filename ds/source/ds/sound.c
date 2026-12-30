// Sound: compressed tracks are decoded a little ahead of the hardware into one ring per voice.
#include <nds.h>
#include <filesystem.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ds.h"
#include "assets/asset_format.h"

#define RING 8192                    // samples, a power of two: 0.37 s of music. snd_keep fills it during a level load
#define RING_EFFECT 4096
#define SIZE(voice) ((voice) < SND_EFFECT ? RING : RING_EFFECT)
#define MARGIN 512                   // the hardware starts a little later than the clock used here says
#define READ_BLOCKS 8
#define AHEAD 2048                   // bytes of music read at once: 0.17 s

typedef struct {
    s16* ring;
    u32 size;
    SoundBlob head;
    const uint8_t *blocks, *next, *end;
    s32 s1, s2;
    u32 played, written, data_end;   // samples since the start
    u32 last, rest, period;          // clock
    bool active, loops;
    u8 stream;                       // 1 = filled from outside (snd_open), 2 = and playing
    int volume;
} Voice;
static Voice g_voice[SND_VOICES];
#define CHANNEL(voice) ((voice) < 3 ? (voice) : (voice) + 1)      // channel 3 is left for recording (snd_test)
static const s16 filters[16][2] = SOUND_FILTERS;

// --- the music has a file of its own, read past the cache of the cartridge window ---
static NitroRom* g_card;
static int g_tracks = -1;
static u32 g_tracks_size;
static struct { u8 data[AHEAD]; u32 at, spare[7]; } g_ahead[SND_EFFECT] ALIGN(32);
static inline bool is_track(const void* p) { return (u32)p >> 28 == 4; }
static void take(int voice, void* to, const void* from, u32 bytes) {
    if (!is_track(from)) { rom_read(to, from, bytes); return; }
    u32 at = (u32)from & 0x0FFFFFFF; u8* out = to;
    if (g_tracks < 0 || at + bytes > g_tracks_size) { memset(to, 0, bytes); return; }
    while (bytes) {
        u32 page = at & ~(AHEAD - 1u), n = page + AHEAD - at; if (n > bytes) n = bytes;
        if (g_ahead[voice].at != page + 1) {
            u32 all = g_tracks_size - page < AHEAD ? g_tracks_size - page : AHEAD;
            if (!nitroromReadFile(g_card, g_tracks, page, g_ahead[voice].data, all)) ds_die("cannot read the music\nat %08lx", page);
            g_ahead[voice].at = page + 1;
        }
        memcpy(out, g_ahead[voice].data + (at - page), n); out += n; at += n; bytes -= n;
    }
}

void snd_init(void) {
    if (g_voice[0].ring) return;
    soundInit();
    soundPowerOn();
    soundSetMixerVolume(127);
    for (int i = 0; i < SND_VOICES; i++) {
        g_voice[i].size = SIZE(i);
        g_voice[i].ring = memalign(32, SIZE(i) * 2);
        if (!g_voice[i].ring) ds_die("no memory for sound");
    }
    g_card = nitroromGetSelf();
    g_tracks = g_card ? nitroromResolvePath(g_card, NITROROM_ROOT_DIR, "music.bin") : -1;
    if (g_tracks >= 0) g_tracks_size = nitroromGetFileSize(g_card, g_tracks);
}

ITCM_CODE __attribute__((target("arm"), noinline)) static void decode(Voice* v, const u8* p, s16* o, int blocks) {
    s32 s1 = v->s1, s2 = v->s2;
    while (blocks--) {
        u32 h = *p++;
        s32 fa = filters[h >> 4][0], fb = filters[h >> 4][1];
        u32 rs = 28 - (h & 15);
        for (int i = 0; i < SOUND_BLOCK / 2; i++) {
            u32 b = *p++;
            s32 x = ((fa * s1 + fb * s2) >> 8) + ((s32)(b << 28) >> rs);
            s32 y = ((fa * x + fb * s1) >> 8) + ((s32)((b & 0xF0) << 24) >> rs);
            *o++ = x > 32767 ? 32767 : x < -32768 ? -32768 : x;
            *o++ = y > 32767 ? 32767 : y < -32768 ? -32768 : y;
            s2 = x; s1 = y;
        }
    }
    v->s1 = s1; v->s2 = s2;
}

// Appends count samples, a multiple of a block
static void produce(Voice* v, u32 count) {
    u8 packed[READ_BLOCKS * SOUND_BLOCK_BYTES];
    while (count) {
        u32 at = v->written & (v->size - 1), n = count / SOUND_BLOCK;
        if (n > READ_BLOCKS) n = READ_BLOCKS;
        if (n > (v->size - at) / SOUND_BLOCK) n = (v->size - at) / SOUND_BLOCK;
        if (v->next == v->end && v->loops) {
            v->next = v->blocks + v->head.loop_start / SOUND_BLOCK * SOUND_BLOCK_BYTES;
            v->s1 = v->head.loop_s1; v->s2 = v->head.loop_s2;
        }
        u32 left = (v->end - v->next) / SOUND_BLOCK_BYTES;
        if (left) {
            if (n > left) n = left;
            take(v - g_voice, packed, v->next, n * SOUND_BLOCK_BYTES);
            v->next += n * SOUND_BLOCK_BYTES;
            decode(v, packed, v->ring + at, n);
        } else memset(v->ring + at, 0, n * SOUND_BLOCK * 2);
        DC_FlushRange(v->ring + at, n * SOUND_BLOCK * 2);
        v->written += n * SOUND_BLOCK;
        count -= n * SOUND_BLOCK;
    }
}

static bool voice_ready(int voice, const void* blob, int period, int volume, int pan) {
    Voice* v = &g_voice[voice];
    snd_stop(voice);
    take(voice, &v->head, blob, sizeof v->head);
    if (v->head.length < SOUND_BLOCK) return false;
    v->blocks = v->next = (const u8*)blob + offsetof(SoundBlob, blocks);
    v->end = v->blocks + v->head.length / SOUND_BLOCK * SOUND_BLOCK_BYTES;
    v->loops = v->head.loop_start < v->head.length;
    v->data_end = v->head.length;
    v->s1 = v->s2 = 0;
    v->played = v->written = v->rest = 0;
    v->period = period * 2;          // the processor clock runs at twice the sound clock
    produce(v, voice < SND_EFFECT ? 2048 : 1024);    // several effects may start in one frame
    soundPreparePcm(CHANNEL(voice), volume, pan, period, SoundMode_Repeat, SoundFmt_Pcm16, v->ring, 0, v->size / 2);
    return true;
}
// Several at the same moment, as the two sides of a piece of music
void snd_play_all(int first, int n, const void* const* blobs, const uint8_t* pans, int period, const int* volumes) {
    u32 which = 0;
    for (int i = 0; i < n; i++) if (voice_ready(first + i, blobs[i], period, volumes[i], pans[i])) which |= 1u << CHANNEL(first + i);
    if (which) soundStart(which);
    u32 now = ds_ticks();
    for (int i = 0; i < n; i++) if (which >> CHANNEL(first + i) & 1) { g_voice[first + i].last = now; g_voice[first + i].active = true; }
}
void snd_play(int voice, const void* blob, int period, int volume) { static const uint8_t middle = 64; snd_play_all(voice, 1, &blob, &middle, period, &volume); }
uint32_t snd_place(int voice) {                                     // which sample of the piece is heard now
    const Voice* v = &g_voice[voice]; if (!v->active) return 0;
    u32 at = v->played + (ds_ticks() - v->last + v->rest) / v->period, from = v->head.loop_start;
    return at < v->head.length || !v->loops ? at : from + (at - from) % (v->head.length - from);
}

void snd_stop(int voice) {
    if (g_voice[voice].active || g_voice[voice].stream == 2) soundStop(1u << CHANNEL(voice));
    g_voice[voice].active = false; g_voice[voice].stream = 0;
}

// --- sound that comes from outside, as that of a film: open, give some, begin, give more. Its time is that of the hardware.
void snd_open(int voice, int period, int volume) {
    Voice* v = &g_voice[voice];
    snd_stop(voice);
    memset(v->ring, 0, RING * 2); DC_FlushRange(v->ring, RING * 2);
    v->played = v->written = v->rest = 0;
    v->period = period * 2; v->volume = volume; v->stream = 1;
}
int snd_room(int voice) { const Voice* v = &g_voice[voice]; return (int)(snd_time(voice) + RING - MARGIN - v->written); }
void snd_give(int voice, const int16_t* samples, int count) {      // what comes too late is not heard, and the rest stays in time
    Voice* v = &g_voice[voice];
    while (count) {
        u32 at = v->written & (RING - 1); int n = count < (int)(RING - at) ? count : (int)(RING - at);
        memcpy(v->ring + at, samples, n * 2); DC_FlushRange(v->ring + at, n * 2);
        v->written += n; samples += n; count -= n;
    }
}
void snd_begin(int voice) {
    Voice* v = &g_voice[voice];
    v->last = ds_ticks(); v->stream = 2;
    soundPreparePcm(CHANNEL(voice) | SOUND_START, v->volume, 64, v->period / 2, SoundMode_Repeat, SoundFmt_Pcm16, v->ring, 0, RING / 2);
}
uint32_t snd_time(int voice) {                                      // samples heard; also from an interrupt
    const Voice* v = &g_voice[voice];
    return v->stream == 2 ? v->played + (ds_ticks() - v->last + v->rest) / v->period : 0;
}
void snd_tend(int voice) {                                          // at least every second
    Voice* v = &g_voice[voice];
    if (v->stream != 2) return;
    u32 time = snd_time(voice), now = ds_ticks(), passed = now - v->last + v->rest;
    int block = enterCriticalSection();
    v->played += passed / v->period; v->rest = passed % v->period; v->last = now;
    leaveCriticalSection(block);
    if ((s32)(v->written - time) < 0) { memset(v->ring, 0, RING * 2); DC_FlushRange(v->ring, RING * 2); }      // silence instead of the same again
}
void snd_volume(int voice, int volume) { soundChSetVolume(CHANNEL(voice), volume); }
void snd_pan(int voice, int pan) { soundChSetPan(CHANNEL(voice), pan); }
void snd_speed(int voice, int period) {
    Voice* v = &g_voice[voice]; if (!v->active || v->period == (u32)period * 2) return;
    u32 now = ds_ticks(), passed = now - v->last + v->rest;
    v->last = now; v->played += passed / v->period; v->rest = 0; v->period = period * 2;
    soundChSetTimer(CHANNEL(voice), period);
}
bool snd_playing(int voice) { return g_voice[voice].active; }

uint32_t g_snd_late;                       // how often that happened
static bool g_updating;
void snd_update(void) {
    g_updating = true;
    for (int i = 0; i < SND_VOICES; i++) {
        Voice* v = &g_voice[i];
        if (!v->active) continue;
        u32 now = ds_ticks(), passed = now - v->last + v->rest;
        v->last = now;
        v->played += passed / v->period;
        v->rest = passed % v->period;
        if (!v->loops && v->played > v->data_end + MARGIN) { snd_stop(i); continue; }
        if (v->written < v->played + MARGIN) { v->written = (v->played + 2 * MARGIN) & ~(SOUND_BLOCK - 1u); g_snd_late++; }   // fell behind
        u32 room = v->played + v->size - MARGIN - v->written;
        u32 most = i < SND_EFFECT ? 1024 : 768;       // up to 32000 a second in the title
        if ((s32)room > 0) produce(v, (room > most ? most : room) & ~(SOUND_BLOCK - 1u));
    }
    g_updating = false;
}

void snd_keep(void) {
    static u32 last; u32 now = ds_ticks();
    if (g_updating || now - last < 33513982 / 12 || !g_voice[0].ring) return;
    for (int i = 0; i < 3; i++) snd_update();
    last = ds_ticks();
}

#ifdef SOUND_TEST            // the period to record with, that of the voice to check
// Records a moment of what the mixer puts out and looks for it in each voice's ring.
const char* snd_test(void) {
    enum { N = 256, WINDOW = 96 };
    static s16 heard[N] ALIGN(32);
    static char text[60 * (SND_VOICES + 1)];
    static u32 at[SND_VOICES], frame;
    static s16 kept[SND_VOICES][RING];
    char* t = text;
    frame++;
    if (frame % 32 == 10) {
        *t = 0;
        DC_InvalidateRange(heard, sizeof heard);
        int peak = 0;
        for (int i = 0; i < N; i++) if (abs(heard[i]) > peak) peak = abs(heard[i]);
        t += siprintf(t, "sound peak %d\n", peak);
        for (int k = 0; k < SND_VOICES; k++) {
            const Voice* v = &g_voice[k];
            if (!v->active || !at[k]) continue;
            s64 best = 0; int where = 0;
            for (int lag = 0; lag < (int)v->size; lag++) {
                s64 xy = 0, xx = 1, yy = 1;
                for (int i = 0; i < WINDOW; i += 3) {
                    int a = heard[N / 2 + i], b = kept[k][(lag + i) & (v->size - 1)];
                    xy += a * b; xx += a * a; yy += b * b;
                }
                if (xy <= 0) continue;
                s64 score = (xy >> 8) * (xy >> 8) / (((xx >> 8) * (yy >> 8) >> 7) + 1);     // 128 = the same wave
                if (score > best) { best = score; where = lag; }
            }
            t += siprintf(t, "voice %d match %d%% offset %ld lead %ld\n", k, (int)(best * 100 / 128),
                          (long)((where - (int)at[k] - N / 2) << 19) >> 19, (long)(v->written - v->played));
        }
    }
    if (frame % 32) return text;
    for (int k = 0; k < SND_VOICES; k++) {
        const Voice* v = &g_voice[k];
        at[k] = v->active ? v->played + (ds_ticks() - v->last + v->rest) / v->period : 0;
        memcpy(kept[k], v->ring, v->size * 2);
    }
    soundPreparePcm(3, 0, 64, SOUND_TEST, SoundMode_Repeat, SoundFmt_Pcm16, heard, 0, N / 2);
    soundPrepareCap(1, SoundCapDst_ChBNormal, SoundCapSrc_Mixer, false, SoundCapFmt_Pcm16, heard, N / 2);
    soundStop(1u << 3 | 1u << 17);
    soundStart(1u << 3 | 1u << 17);
    return text;
}
#endif
