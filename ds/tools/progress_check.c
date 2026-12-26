// Plays the rules of source/game/game/progress.c at random until every star of the port is taken, many times over, and stops
// when a game gets stuck. Run it after a galaxy was added to the table:
//   cc -std=gnu11 -Wall -Wno-unused -o progress_check tools/progress_check.c && ./progress_check
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define SMG_DS_H
#define SAVE_FILES 6
typedef struct {
    uint8_t used, options, comets[6], stars[48], told[8], events[8];
    int32_t lives, star_bits, coins;
} DsSave;
static DsSave files[SAVE_FILES];
static const DsSave* save_file(int i){ return &files[i]; }
static void save_store(int i, const DsSave* d){ files[i] = *d; }
typedef struct KeyState KeyState;
enum { GALAXY_HONEYHIVE, GALAXY_GOODEGG, GALAXY_BEACHBOWL, GALAXY_FREEZEFLAME, GALAXY_DEEPDARK, GALAXY_GUSTYGARDEN, GALAXY_BUOYBASE,
       GALAXY_HURRYSCURRY, GALAXY_FLIPSWITCH, GALAXY_COUNT };
enum { STAGE_OBSERVATORY, SCENE_PLAY = 0, SFX_MENU_OPEN = 0, DEBUG_MUSIC = 64, DEBUG_SOUND = 128, CAMERA_ZOOM_COUNT = 4 };
static struct { uint32_t tick, stars_collected[48]; int stars_total, lives, star_bits, coins, stage_index, scene, stage_tick, camera, camera_zoom; } g_game;
static int fx_max(int a, int b){ return a > b ? a : b; }
static uint16_t g_debug_options;
static bool g_frame_had_load;
static void audio_play_effect(int a, int b){}
static void audio_stop_music(void){}
static void audio_play_stage_music(int track){}
static int game_stage_music(void){ return 0; }
static void camera_set_zoom(int* c, int zoom){ g_game.camera_zoom = zoom; }
static void hud_reset_counters(void* g){}
#pragma GCC diagnostic ignored "-Wunused-function"
#include "../source/game/game/progress.h"
#include "../source/game/game/progress.c"

static const int missions[GALAXY_COUNT] = {6, 6, 6, 6, 6, 6, 2, 1};
static const int hidden_in[GALAXY_COUNT] = {1, 1, 3, 1, 1, 3, 1, 9};      // the first mission that has the galaxy's hidden star, 9 = none

int main(void){
    int games = 20000, most = 0, commonest = 0;
    long steps = 0, comets = 0;
    for(int k = 0; k < games; k++){
        srand(k);
        memset(files, 0, sizeof files);
        progress_open(0);
        bool skips_hidden = k % 3 == 1, skips_comets = k % 3 == 2;        // some players never look for those
        int step = 0, all = 39, goal = skips_hidden ? 32 : skips_comets ? 27 : all;
        for(; g_game.stars_total < goal; step++){
            if(step > 5000){ printf("game %d is stuck at %d stars\n", k, g_game.stars_total); return 1; }
            struct { int galaxy, star; } can[64];
            int n = 0;
            for(int g = 0; g < GALAXY_COUNT; g++){
                if(!progress_galaxy_open(g)) continue;
                int comet = progress_comet(g);
                if(comet){
                    if(!skips_comets){ can[n].galaxy = g; can[n++].star = comet; }
                    continue;
                }
                int normal = missions[g] <= 2 ? 1 : 3, upto = 1;
                while(upto < normal && g_game.stars_collected[g] >> upto & 1) upto++;
                for(int m = 1; m <= upto; m++){ can[n].galaxy = g; can[n++].star = m; }
                if(!skips_hidden && hidden_in[g] <= upto){ can[n].galaxy = g; can[n++].star = missions[g]; }
            }
            if(k == 0 && step == 0) for(int i = 0; i < GALAXY_ROWS; i++) if(galaxy_table[i].galaxy >= 0) printf("%s needs %d of %d\n", galaxy_table[i].name, need_here(galaxy_table[i].need), galaxy_table[i].need);
            if(!n){                                                       // only comets everywhere
                comets_move();
                continue;
            }
            int c = rand() % n, before = g_game.stars_total;
            uint32_t bit = 1u << can[c].star;
            comets += can[c].star >= 4 && can[c].star <= 5;
            if(!(g_game.stars_collected[can[c].galaxy] & bit)){ g_game.stars_collected[can[c].galaxy] |= bit; g_game.stars_total++; }
            progress_star_taken();
            if(step % 7 == 0){                                            // switched off and on again
                DsSave was;
                progress_store();
                was = files[0];
                progress_open(0);
                progress_store();
                if(memcmp(&was, &files[0], sizeof was)){ printf("game %d: the save file came back different\n", k); return 1; }
            }
        }
        steps += step;
        if(step > most) most = step;
    }
    printf("%d games finished, %ld missions each on average, %d at most, %ld with a comet\n", games, steps / games, most, comets / games);
    for(int d = 1; d <= 7; d++) printf("dome or Grand Star %d: %d stars\n", d, grand_need(d));
    printf("comets from %d stars\n", need_here(NEED_COMETS));
    return 0;
}
