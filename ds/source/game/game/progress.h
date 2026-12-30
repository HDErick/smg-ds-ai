// What is open, by the rules of the original (Petari: GameEventFlagTable, GalaxyCometScheduler, PowerStarNumTable).
// Galaxies that are not in the port yet are in the table too. Their stars cannot be had, so the numbers of stars that open
// something are lowered to the same share of the stars that can: they become the original's as galaxies come in.
enum { ROW_GALAXY, ROW_GRAND, ROW_HUNGRY, ROW_LATER };     // Grand Star; fed Hungry Lumas; after the ending
typedef struct {
    const char* name;
    uint8_t dome, kind, stars, need;
    int8_t galaxy;                                          // GALAXY_..., -1 = not in the port
    uint8_t comet, purple;                                  // these comets come after this star of the galaxy
} GalaxyRow;
#define GALAXY_ROWS 42
#define PROGRESS_COMET_PRICE 20

enum { EVENT_COMETS, EVENT_FINAL_FILM };                    // DsSave.events: the comets have begun; the film before the last galaxy was shown

static bool g_luigi;                                        // who is played
static bool progress_dome_open(int dome);                   // 1 to 6; 0 is the first one too
static void progress_dome_locked(int dome);                 // says on the lower screen what opens it
static bool progress_galaxy_open(int galaxy);               // GALAXY_..., -1 = no
static int progress_comet(int galaxy);                      // the mission the comet there makes, or 0
static int progress_grand_stars(void);
static void progress_star_taken(void);
static void films_before(int stage);                        // plays what belongs before that level, the first time
static bool films_ending(void);                             // after the last Grand Star: films and credits, then the title. False if they were left out
static void progress_missed(void);                          // Mario lost a life
static void lower_pause_open(void);
static void lower_pause_tick(const KeyState* keys);
static void lower_pause_draw(uint8_t* page);
static int lower_dome_tap(int dome);                        // the row of the dome's list that is touched, or -1
