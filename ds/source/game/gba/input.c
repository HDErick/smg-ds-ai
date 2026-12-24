volatile KeyState g_keys;
volatile uint32_t g_input_latch_enabled;

static inline uint16_t input_read_keys(void){ return ds_keys(); }

// The stylus stands for the star pointer: a spot on the lower screen is the same spot on the upper one.
// x and y are in 1/16 of the game's 240x160 layout. pressed stays set until someone acts on it.
typedef struct {
    bool down, pressed, shoot, shoot_pressed;
    int x, y;
} Stylus;
static Stylus g_stylus;

// Returns the keys left for the game: with the stylus down, L shoots star bits
static uint16_t stylus_update(uint16_t keys, bool down, int x, int y, bool playing){
    Stylus* s = &g_stylus;
    s->pressed = down && (!s->down || s->pressed);
    s->down = down;
    bool shoot = down && playing && (keys & KEY_L);
    s->shoot_pressed = shoot && (!s->shoot || s->shoot_pressed);
    s->shoot = shoot;
    if(!down) return keys;
    s->x = fx_clamp(x, 0, 255) * 15;
    s->y = fx_clamp(y, 0, 191) * 40 / 3;
    return playing ? keys & ~KEY_L : keys;
}

static void input_finish_frame(KeyState* k, uint16_t now, fx dt){
    k->pending |= now;
    if(k->held & KEY_L){
        k->l_hold_time = (k->l_was_held ? k->l_hold_time : 0) + dt;
        k->l_was_held = true;
    } else {
        k->l_was_held = false;
    }
    k->pressed = k->pending & ~k->held;
    k->held = k->pending;
    k->pending = 0;
}
