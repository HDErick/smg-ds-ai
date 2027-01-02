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
#define ROM_WINDOW_SIZE 0x04C00000u       // 76 MB: the DS maps nothing up to 0x0E000000, and no memory region (MPU) reaches in there, so every read faults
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
    uint8_t faded;                      // 1..30 = see-through with its textures, 0 = solid
    bool cutout;                        // black texels are holes
    bool still;                         // the pose is always the same
} DsMesh;
void gx_init(void);
void* gx_alloc(uint32_t bytes);        // malloc that gives up cached character meshes when memory is short
bool gx_stage_load(int index);
void gx_meshes_drop(void);              // the memory of all figures drawn so far
void gx_stage_drop(void);               // gives its memory back; the next gx_stage_load must come before anything is drawn
void gx_stage_hide_glass(const int32_t centre[3], int radius);    // removes a broken glass sphere until the next load
#define GX_LENS 1648                                              // 1024 / tan(half the horizontal field of view)
void gx_view(const int32_t eye[3], const int32_t front14[3], const int32_t up14[3], int shift, int lens);
int gx_stage_collect(bool far, uint16_t* leaves, int limit);      // fills in the leaves in view
void gx_stage_queue(bool far, const uint16_t* leaves, int count, int mission, int32_t time);   // drawn at gx_frame_end, nearest first
void gx_figure(const DsMesh* mesh, const int16_t (*pose)[3], const int32_t m[9], const int32_t origin[3]);
enum { GX_MARIO, GX_BEE, GX_GHOST, GX_PIPE, GX_LOCAL, GX_MODELS };      // GX_LOCAL: the one a level brings along
void gx_models_load(void);              // the detailed models, once at the start
void gx_player(bool luigi);             // the first three are Mario's or Luigi's
void gx_local_model(const char* name);  // that of a level, or none (NULL)
// texture: one of the game's, 32x32, for models without their own; 0 = none
void gx_see_through(int fade);          // Boo Mario: 0 solid to 32
void gx_model(int model, int look, uint32_t texture, const int16_t (*pose)[3], const int32_t m[9], const int32_t origin[3]);
int gx_has_object(const void* figure);      // is there a better version of this figure of the game? 2: and a simpler one of that
// Draws it. False if it cannot stand in for the figure this time; own_pose: the pose is the one stored with the figure
bool gx_object(const void* figure, bool middle, const void* textures, uint32_t texture_count, const int16_t (*pose)[3], bool own_pose, const int32_t m[9], const int32_t origin[3]);
typedef struct { const void *figure, *object, *middle; uint32_t texels; } GxVersion;       // as in object_table
void gx_version(const GxVersion* v);        // the test ROM's comparison: gx_object draws this version until NULL
void gx_version_colours(const void* colours);     // 2 KB, for its two versions with colours of their own
void gx_ground_first(void);                // call once the level is queued, before the figures
bool gx_simpler(int saves);                 // near the limit star bits are the first to take their simple version; how many triangles that saves
bool gx_crowded(void);                      // no room for more than what matters
int gx_fine(void);                          // how near figures must be for it, of 256: less when there is much to draw
void gx_shadow(const int32_t corner[4][3]);
void gx_fan(const int32_t (*points)[3], int count, uint16_t colour, int alpha, bool both_sides);
void gx_line(const int32_t a[3], const int32_t b[3], uint16_t colour);
typedef struct {                        // a picture that always faces the camera; its brightness blends dark to light
    const uint8_t* rgba;
    uint16_t width, height;
    uint8_t light[3], dark[3], alpha;   // alpha 0..255
    bool additive;                  // light added to the picture: here its brightness becomes its opacity
    bool ready;                     // 64 x 64, as the hardware has it (tools/fires.py), in place of RGBA
} DsFlame;
void gx_flame(const DsFlame* flame, const int32_t centre[3], int half_x, int half_y);
void gx_card(const uint8_t* picture, const uint16_t* colours, const int32_t centre[3], int half, int cosine, int sine);     // of tools/cards.py, turned (14 bits), always facing the camera
// Cloth with such a picture: wide x high points around `middle`, row by row from its upper edge at the pole; light: 0 to 31 for each point
void gx_cloth(const uint8_t* picture, const uint16_t* colours, const int32_t middle[3], const int16_t (*at)[3], const uint8_t* light, int wide, int high);
// The energy ball in the middle of the Observatory. look: 0 to 6, as many Grand Stars as it got; it grows with them
void gx_core(const int32_t centre[3], int look);
#ifdef SOUND_GAPS
const char* snd_gaps(void);              // test aid: how often the music had nothing new to play
#else
#define snd_gaps() ""
#endif
// a ring of water: points in steps of 2 units from its middle, two rows of them make a strip. t: along it, 16 to a dot
typedef struct { int16_t at[3], s; uint16_t colour; } GxRingPoint;
enum { GX_RING_WATER, GX_RING_INSIDE, GX_RING_OUTSIDE, GX_RING_FLAG, GX_RING_PLAIN };
void gx_ring_load(bool there);          // its pictures; before the level's own model
void gx_ring_begin(const int32_t middle[3]);
void gx_sea_begin(const int32_t middle[3], const uint8_t* picture, const uint16_t* colours, int opacity);     // of 31. The same with only a picture of the surface (tools/cards.py), for levels without room for the others
void gx_ring_look(int look);
void gx_ring_strip(const GxRingPoint* a, const GxRingPoint* b, int count, int t_a, int t_b);
void gx_ring_end(void);
void gx_water(int density);            // 0 = air, 1..127 = deep water that only dims, -1 = the usual blue haze
void gx_frame_end(void);
void gx_tune(uint32_t ticks);                                     // time the last frame took: moves the distance of full detail
void gx_only(const int32_t middle[3], int radius);                  // nothing of the level but what lies that near, all of it in full detail; NULL: everything again
int gx_reach(void);                                              // and how far objects are drawn, of 256
void gx_near(int fight);                                         // 1: full detail only close by, for a great fight in the middle of a level; 2: nothing far away; 3: a scene, which may be slower
void gx_vblank(void);                                             // call right after vblank starts

// --- 2D (screen.c) ----------------------------------------------------------------------------------------------------
void screen_init(void);
void screen_leave(void);                // before the title takes both screens
void screen_back(void);
void screen_vblank(void);
void screen_sky(const void* sky, int32_t yaw, int32_t pitch);     // 128x256 picture behind the 3D scene
bool screen_sky_round(const char* stage, const int32_t front[3], const int32_t up[3], int lens);     // the galaxy's own; false: it has none
const char* gx_stage_name(int stage);
void screen_plain(uint16_t top, uint16_t bottom);                 // test ROM: a smooth background
void screen_picture(const void* picture, int w, int h, int x16, int y16);   // the same for a menu background
void screen_window(const uint16_t* lines, bool sprites_outside);  // 160 lines of left << 8 | right, NULL = off
void screen_film(void (*vblank)(void));                           // only the picture layer, for films; NULL = back to the game, black until a level is loaded
void screen_panel(const uint8_t* picture);                        // 240x160 picture for the lower screen

// --- sound (sound.c) --------------------------------------------------------------------------------------------------
#define SND_EFFECTS 6                     // sound effects at once
enum { SND_MUSIC, SND_MUSIC_B, SND_SUB_MUSIC, SND_EFFECT, SND_VOICES = SND_EFFECT + SND_EFFECTS };      // B: the second layer of the same music
#define SND_TRACK(at) ((const void*)(0x40000000u + (at)))            // a piece of music by its place in nitro:/music.bin
void snd_init(void);
void snd_play(int voice, const void* blob, int period, int volume);   // clock ticks per sample, 0..2047
void snd_play_all(int first, int n, const void* const* blobs, const uint8_t* pans, int period, const int* volumes);     // voices from first on, together; pan 0..127
uint32_t snd_place(int voice);                                        // which sample of the piece is heard now
extern uint32_t g_snd_late;                                           // how often a voice ran dry
void snd_stop(int voice);
void snd_volume(int voice, int volume);
void snd_pan(int voice, int pan);                                     // 0 left .. 127 right
void snd_speed(int voice, int period);                                // and pitch
bool snd_playing(int voice);
void snd_open(int voice, int period, int volume);                     // sound that comes from outside
int snd_room(int voice);                                              // samples that can be given now
void snd_give(int voice, const int16_t* samples, int count);
void snd_begin(int voice);
uint32_t snd_time(int voice);                                         // samples heard since then
void snd_tend(int voice);
void snd_update(void);                                                // once per frame
const char* snd_test(void);

// --- films (film.c) ----------------------------------------------------------------------------------------------------
// Plays nitro:/films/<name>.flm until it ends or START is pressed. Before a level load: it takes the memory of the level.
// False if there is no such film: they can be left out.
bool film_play(const char* name);
extern uint32_t g_film_worst, g_film_late;                            // ticks of the slowest picture; how many came too late

// --- the title and the choice of a file (menu.c) ------------------------------------------------------------------------
int menu_run(void);                                                   // the file to play. Takes both screens and all video memory

// --- saved progress (save.c) ------------------------------------------------------------------------------------------
#define SAVE_FILES 6
typedef struct {                       // new members go at the end: files saved by older versions have zeros there
    uint8_t used, options;             // options: 1 = music off, 2 = sound effects off, 12 = camera distance, 16 = Luigi
    uint8_t comets[6];                 // place in the timetable of each dome * 2, + 1 while the comet is there
    uint8_t stars[48];                 // by place in galaxy_table; bit 0 = star 1
    uint8_t told[8], events[8];        // bits: galaxies whose opening was announced; see progress.h
    int32_t lives, star_bits, coins;
    uint8_t icon, year, month, day, hour, minute;       // head in the choice of a file: Mario, Luigi, Yoshi, Toad, Peach. Saved last, year from 2000; month 0: not known
    uint16_t misses;
} DsSave;
#define SAVE_LAST_GALAXY 37              // place of Bowser's Galaxy Reactor in galaxy_table
int save_stars(const DsSave* save);
int save_crowns(const DsSave* save);    // 1: the story is over, 2: every star
bool save_init(void);                  // reads the card. False: no SD card this program can write to
bool save_ready(void);
bool save_newer(void);                 // written by a later version of the game: stays as it is
const DsSave* save_file(int file);
int save_last(void);                   // the one played last
void save_play(int file);
bool save_text_read(const char* name, char* text, uint32_t size);        // test ROM: a file of its own on the card. False: no card
bool save_text_write(const char* name, const char* text);
void save_store(int file, const DsSave* data);   // writes only when something changed

// --- system (system.c) ------------------------------------------------------------------------------------------------
extern uint16_t g_fake_io[0x200];      // GBA registers the game writes to; the DS side reads what it needs from here
void ds_init(void);
// Freeze report: ds_step names what comes next. While starting, the steps are listed on the lower screen. When none follows
// for some seconds, a second thread writes there where the game hangs and what the card and the 3D hardware are doing.
void ds_step(const char* name);
void ds_started(void);                 // the first frame is complete: from now on the game has the lower screen
void ds_screen_lost(void);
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
