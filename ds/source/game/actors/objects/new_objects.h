// Objects of the levels that are only in the DS version. Their figures come from galaxies.json.
static void star_appear_start(Actor* star, v3 from, bool star_camera, int music);
static void new_objects_reset(void);
static void new_objects_solid(void);
static void new_objects_figures(const CameraView* view);
static void note_fairy_init(Actor* a, const StageObject* o);
static void note_fairy_think(Actor* a);
static bool note_fairy_hidden(const Actor* a);
static void black_hole_init(Actor* a, const StageObject* o);
static void black_hole_think(Actor* a);
static fx black_hole_extent(const Actor* a);
static void timer_coin_block_init(Actor* a, const StageObject* o);
static void timer_coin_block_think(Actor* a);
