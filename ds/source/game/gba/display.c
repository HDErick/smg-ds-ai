// The software frame buffer only serves the screens that are still drawn by the CPU (menus, not shown yet).
volatile uint32_t g_vblank_count;
static uint8_t g_display_full_res;
static uint8_t g_display_was_full_res;
static uint8_t g_soft_frame[240 * 160] __attribute__((aligned(4)));

static void frame_timer_restart(void){}
static inline uint8_t* display_page(bool page){ return g_soft_frame; }
static inline void display_show_page(bool page){}
