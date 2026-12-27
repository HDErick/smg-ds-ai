// The DS side of the port, seen from the game code. No libnds types here: they clash with the game's own names.
#ifndef SMG_DS_H
#define SMG_DS_H
#include <stdbool.h>
#include <stdint.h>

// --- cartridge window (rom.c) ---------------------------------------------------------------------------------------
// Large tables and all assets are linked at 0x08000000, as on the GBA, but live in nitro:/rom.bin.
// Reading them directly works (the data abort handler fetches the page and completes the load) but costs a few
// hundred cycles per load, so anything read in a loop goes through rom_read into RAM first.
#define ROM_WINDOW 0x08000000u
#define ROM_WINDOW_SIZE 0x04000000u       // twice the GBA's: the DS maps nothing there either
static inline bool rom_is(const void* p) { return (uint32_t)p - ROM_WINDOW < ROM_WINDOW_SIZE; }
void rom_init(void);
void rom_cache_grow(uint32_t reserve);
int rom_cache_slots(void);
bool rom_cache_shrink(void);
void rom_frame(void);                 // at the start of each frame
bool rom_busy(void);                  // enough read from the cartridge for this frame
void rom_read(void* to, const void* from, uint32_t bytes);   // also accepts RAM addresses
extern uint32_t g_rom_faults, g_rom_misses;
#ifdef PROFILE
#define ROM_SPOTS 512
typedef struct { uint32_t pc, count; } RomSpot;   // which code reads the window directly, and how often
extern RomSpot g_rom_spots[ROM_SPOTS];
#endif

// --- memory that lives until the next level load ----------------------------------------------------------------------
void* level_alloc(uint32_t bytes);
void level_free_all(void);

// --- 3D (render.c) ----------------------------------------------------------------------------------------------------
typedef struct {
    const void *triangles, *textures;   // FigureTriangle[], TextureReference[]
    uint16_t triangle_count, texture_count, point_count;
    const uint16_t* only;               // the triangles to keep, or NULL for all
    uint16_t only_count;
    uint8_t alpha;                      // 1..30 = see-through, 0 = solid
    bool cutout;                        // black texels are holes
    bool still;                         // the pose is always the same
} DsMesh;
void gx_init(void);
void* gx_alloc(uint32_t bytes);        // malloc that gives up cached character meshes when memory is short
bool gx_stage_load(int index);
void gx_stage_hide_glass(const int32_t centre[3], int radius);    // removes a broken glass sphere until the next load
#define GX_LENS 1648                                              // 1024 / tan(half the horizontal field of view)
void gx_view(const int32_t eye[3], const int32_t front14[3], const int32_t up14[3], int shift, int lens);
int gx_stage_collect(bool far, uint16_t* leaves, int limit);      // fills in the leaves in view
void gx_stage_queue(bool far, const uint16_t* leaves, int count, int mission, int32_t time);   // drawn at gx_frame_end, nearest first
void gx_figure(const DsMesh* mesh, const int16_t (*pose)[3], const int32_t m[9], const int32_t origin[3]);
enum { GX_MARIO, GX_BEE, GX_GHOST, GX_PIPE, GX_LOCAL, GX_MODELS };      // GX_LOCAL: the one a level brings along
void gx_models_load(void);              // the detailed models, once at the start
void gx_local_model(const char* name);  // that of a level, or none (NULL)
// texture: one of the game's, 32x32, for models without their own; 0 = none
void gx_model(int model, int look, uint32_t texture, const int16_t (*pose)[3], const int32_t m[9], const int32_t origin[3]);
bool gx_has_object(const void* figure);     // is there a rounder version of this figure of the game?
// Draws it. False if it cannot stand in for the figure this time; own_pose: the pose is the one stored with the figure
bool gx_object(const void* figure, const void* textures, uint32_t texture_count, const int16_t (*pose)[3], bool own_pose, const int32_t m[9], const int32_t origin[3]);
int gx_fine(void);                          // how near figures must be for it, of 256: less when there is much to draw
void gx_shadow(const int32_t corner[4][3]);
void gx_fan(const int32_t (*points)[3], int count, uint16_t colour, int alpha, bool both_sides);
void gx_line(const int32_t a[3], const int32_t b[3], uint16_t colour);
typedef struct {                        // a picture that always faces the camera; its brightness blends dark to light
    const uint8_t* rgba;
    uint16_t width, height;
    uint8_t light[3], dark[3], alpha;   // alpha 0..255
    bool additive;                  // light added to the picture: here its brightness becomes its opacity
} DsFlame;
void gx_flame(const DsFlame* flame, const int32_t centre[3], int half_x, int half_y);
// The energy ball in the middle of the Observatory. look: 0 to 6, as many Grand Stars as it got; it grows with them
void gx_core(const int32_t centre[3], int look);
void gx_water(int density);            // 0 = air, 1..127 = deep water that only dims, -1 = the usual blue haze
void gx_frame_end(void);
void gx_tune(uint32_t ticks);                                     // time the last frame took: moves the distance of full detail
int gx_reach(void);                                              // and how far objects are drawn, of 256
void gx_near(int fight);                                         // 1: full detail only close by, for a great fight in the middle of a level; 2: nothing far away
void gx_vblank(void);                                             // call right after vblank starts

// --- 2D (screen.c) ----------------------------------------------------------------------------------------------------
void screen_init(void);
void screen_vblank(void);
void screen_sky(const void* sky, int32_t yaw, int32_t pitch);     // 128x256 picture behind the 3D scene
void screen_picture(const void* picture, int w, int h, int x16, int y16);   // the same for a menu background
void screen_window(const uint16_t* lines, bool sprites_outside);  // 160 lines of left << 8 | right, NULL = off
void screen_panel(const uint8_t* picture);                        // 240x160 picture for the lower screen

// --- sound (sound.c) --------------------------------------------------------------------------------------------------
#define SND_EFFECTS 4                     // sound effects at once
enum { SND_MUSIC, SND_SUB_MUSIC, SND_EFFECT, SND_VOICES = SND_EFFECT + SND_EFFECTS };
void snd_init(void);
void snd_play(int voice, const void* blob, int period, int volume);   // clock ticks per sample, 0..2047
void snd_stop(int voice);
void snd_volume(int voice, int volume);
bool snd_playing(int voice);
void snd_update(void);                                                // once per frame
const char* snd_test(void);

// --- saved progress (save.c) ------------------------------------------------------------------------------------------
#define SAVE_FILES 6
typedef struct {                       // new members go at the end: files saved by older versions have zeros there
    uint8_t used, options;             // options: 1 = music off, 2 = sound effects off, 12 = camera distance
    uint8_t comets[6];                 // place in the timetable of each dome * 2, + 1 while the comet is there
    uint8_t stars[48];                 // by place in galaxy_table; bit 0 = star 1
    uint8_t told[8], events[8];        // bits: galaxies whose opening was announced; see progress.h
    int32_t lives, star_bits, coins;
} DsSave;
bool save_init(void);                  // reads the card. False: no SD card this program can write to
bool save_ready(void);
bool save_newer(void);                 // written by a later version of the game: stays as it is
const DsSave* save_file(int file);
int save_last(void);                   // the one played last
void save_play(int file);
void save_store(int file, const DsSave* data);   // writes only when something changed

// --- system (system.c) ------------------------------------------------------------------------------------------------
extern uint16_t g_fake_io[0x200];      // GBA registers the game writes to; the DS side reads what it needs from here
void ds_init(void);
// Freeze report: ds_step names what comes next. While starting, the steps are listed on the lower screen. When none follows
// for some seconds, a second thread writes there where the game hangs and what the card and the 3D hardware are doing.
void ds_step(const char* name);
void ds_started(void);                 // the first frame is complete: from now on the game has the lower screen
bool ds_screen_taken(void);            // once after a report, when the game goes on: the lower screen needs drawing again
uint32_t ds_ticks(void);
extern uint32_t g_stat_parts[10];                                 // STATS: time per step of drawing
#ifdef STATS
#define STAT(n) (g_stat_parts[n] += ds_ticks())
#define STAT_LESS(n) (g_stat_parts[n] -= ds_ticks())
#else
#define STAT(n) ((void)0)
#define STAT_LESS(n) ((void)0)
#endif               // free running, 33.514 MHz
uint16_t ds_keys(void);
bool ds_touch(int* x, int* y);          // the stylus on the lower screen, in pixels                // GBA layout
void ds_wait_vblank(void);
const char* ds_stats(uint32_t logic, uint32_t draw, uint32_t total, const int32_t pos[3], int action);
__attribute__((noreturn)) void ds_die(const char* format, ...);
#endif
