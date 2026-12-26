// Sound: compressed tracks are decoded a little ahead of the hardware into one ring per voice.
#include <nds.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ds.h"
#include "assets/asset_format.h"

#define RING 8192                    // samples, a power of two: 0.7 s of music, longer than a level load
#define MARGIN 512                   // the hardware starts a little later than the clock used here says
#define READ_BLOCKS 8

typedef struct {
    s16* ring;
    SoundBlob head;
    const uint8_t *blocks, *next, *end;
    s32 s1, s2;
    u32 played, written, data_end;   // samples since the start
    u32 last, rest, period;          // clock
    bool active, loops;
} Voice;
static Voice g_voice[SND_VOICES];
#define CHANNEL(voice) ((voice) < 3 ? (voice) : (voice) + 1)      // channel 3 is left for recording (snd_test)
static const s16 filters[16][2] = SOUND_FILTERS;

void snd_init(void) {
    soundInit();
    soundPowerOn();
    soundSetMixerVolume(127);
    for (int i = 0; i < SND_VOICES; i++) {
        g_voice[i].ring = memalign(32, RING * 2);
        if (!g_voice[i].ring) ds_die("no memory for sound");
    }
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
        u32 at = v->written & (RING - 1), n = count / SOUND_BLOCK;
        if (n > READ_BLOCKS) n = READ_BLOCKS;
        if (n > (RING - at) / SOUND_BLOCK) n = (RING - at) / SOUND_BLOCK;
        if (v->next == v->end && v->loops) {
            v->next = v->blocks + v->head.loop_start / SOUND_BLOCK * SOUND_BLOCK_BYTES;
            v->s1 = v->head.loop_s1; v->s2 = v->head.loop_s2;
        }
        u32 left = (v->end - v->next) / SOUND_BLOCK_BYTES;
        if (left) {
            if (n > left) n = left;
            rom_read(packed, v->next, n * SOUND_BLOCK_BYTES);
            v->next += n * SOUND_BLOCK_BYTES;
            decode(v, packed, v->ring + at, n);
        } else memset(v->ring + at, 0, n * SOUND_BLOCK * 2);
        DC_FlushRange(v->ring + at, n * SOUND_BLOCK * 2);
        v->written += n * SOUND_BLOCK;
        count -= n * SOUND_BLOCK;
    }
}

void snd_play(int voice, const void* blob, int period, int volume) {
    Voice* v = &g_voice[voice];
    snd_stop(voice);
    rom_read(&v->head, blob, sizeof v->head);
    if (v->head.length < SOUND_BLOCK) return;
    v->blocks = v->next = (const u8*)blob + offsetof(SoundBlob, blocks);
    v->end = v->blocks + v->head.length / SOUND_BLOCK * SOUND_BLOCK_BYTES;
    v->loops = v->head.loop_start < v->head.length;
    v->data_end = v->head.length;
    v->s1 = v->s2 = 0;
    v->played = v->written = v->rest = 0;
    v->period = period * 2;          // the processor clock runs at twice the sound clock
    produce(v, voice < SND_EFFECT ? 2048 : 1024);    // several effects may start in one frame
    v->last = ds_ticks();
    v->active = true;
    soundPreparePcm(CHANNEL(voice) | SOUND_START, volume, 64, period, SoundMode_Repeat, SoundFmt_Pcm16, v->ring, 0, RING / 2);
}

void snd_stop(int voice) {
    if (g_voice[voice].active) soundStop(1u << CHANNEL(voice));
    g_voice[voice].active = false;
}
void snd_volume(int voice, int volume) { soundChSetVolume(CHANNEL(voice), volume); }
bool snd_playing(int voice) { return g_voice[voice].active; }

void snd_update(void) {
    for (int i = 0; i < SND_VOICES; i++) {
        Voice* v = &g_voice[i];
        if (!v->active) continue;
        u32 now = ds_ticks(), passed = now - v->last + v->rest;
        v->last = now;
        v->played += passed / v->period;
        v->rest = passed % v->period;
        if (!v->loops && v->played > v->data_end + MARGIN) { snd_stop(i); continue; }
        if (v->written < v->played + MARGIN) v->written = (v->played + 2 * MARGIN) & ~(SOUND_BLOCK - 1u);   // fell behind
        u32 room = v->played + RING - MARGIN - v->written;
        u32 most = i < SND_EFFECT ? 768 : 384;
        if ((s32)room > 0) produce(v, (room > most ? most : room) & ~(SOUND_BLOCK - 1u));
    }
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
            for (int lag = 0; lag < RING; lag++) {
                s64 xy = 0, xx = 1, yy = 1;
                for (int i = 0; i < WINDOW; i += 3) {
                    int a = heard[N / 2 + i], b = kept[k][(lag + i) & (RING - 1)];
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
        memcpy(kept[k], v->ring, RING * 2);
    }
    soundPreparePcm(3, 0, 64, SOUND_TEST, SoundMode_Repeat, SoundFmt_Pcm16, heard, 0, N / 2);
    soundPrepareCap(1, SoundCapDst_ChBNormal, SoundCapSrc_Mixer, false, SoundCapFmt_Pcm16, heard, N / 2);
    soundStop(1u << 3 | 1u << 17);
    soundStart(1u << 3 | 1u << 17);
    return text;
}
#endif
