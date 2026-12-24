// DS replacement: Buoy Base's ocean as polygons, a see-through disc over a bowl that is solid from outside.
EWRAM_BSS uint8_t g_shade_water[256];
static bool g_oceanbowl_split;
static EWRAM_BSS OceanBowlState g_oceanbowl;

static void oceanbowl_reset(void){
    g_oceanbowl_split = false;
    g_oceanbowl.alpha = 0;
    g_oceanbowl.depth = 0;
}
static void oceanbowl_tick(void){
    if(g_game.camera_underwater) g_oceanbowl.alpha = (uint8_t)fx_min(g_oceanbowl.alpha + 20, 255);
    else g_oceanbowl.alpha = (uint8_t)fx_max(g_oceanbowl.alpha - 20, 0);
}

// The deeper the camera, the less red and green. The GBA takes up to 6 of 31 off its palette, here it is fog.
static int oceanbowl_dimming(void){
    WaterSample w;
    if(!g_oceanbowl.alpha) return 0;
    if(g_game.camera_underwater && water_query(g_game.camera.position, g_game.player.gravity_up, &w))
        g_oceanbowl.depth = (uint16_t)fx_clamp(w.depth, 0, 3000);
    return 48 * g_oceanbowl.depth / 3000 * g_oceanbowl.alpha / 255;
}
static void oceanbowl_begin(void){
    g_oceanbowl_split = level_has(LEVEL_OCEAN_BOWL) &&
                        v3_length_squared64(g_game.player.figure.position) <= (int64_t)7340 * 7340;
}

#define OCEANBOWL_BLUE (13 | 18 << 5 | 24 << 10)
static const int16_t oceanbowl_ring[3][2] = {{3170, -5491}, {5491, -3170}, {6340, 0}};
static const int16_t oceanbowl_sector[8][2] = {{16384, 0},  {11585, 11585},   {0, 16384},  {-11585, 11585},
                                               {-16384, 0}, {-11585, -11585}, {0, -16384}, {11585, -11585}};

__attribute__((noinline)) static void oceanbowl_queue(const CameraView* view){
    oceanbowl_begin();
    if(!g_oceanbowl_split) return;
    static int32_t disc[64][3];
    for(int i = 0; i < 64; i++){
        disc[i][0] = oceanbowl_outline[i][0];
        disc[i][1] = oceanbowl_outline[i][1];
        disc[i][2] = 0;
    }
    gx_fan(disc, 64, OCEANBOWL_BLUE, 14, true);

    int32_t p[25][3] = {{0, 0, -6340}};
    for(int r = 0; r < 3; r++)
        for(int k = 0; k < 8; k++){
            int32_t* q = p[1 + r * 8 + k];
            q[0] = (oceanbowl_ring[r][0] * oceanbowl_sector[k][0]) >> 14;
            q[1] = (oceanbowl_ring[r][0] * oceanbowl_sector[k][1]) >> 14;
            q[2] = oceanbowl_ring[r][1];
        }
    for(int r = 0; r < 3; r++)      // solid from outside, open from inside
        for(int k = 0; k < 8; k++){
            int a = 1 + r * 8 + k, b = 1 + r * 8 + (k + 1) % 8;
            int order[4] = {b, a, r ? a - 8 : 0, b - 8}, count = r ? 4 : 3;
            int32_t face[4][3];
            for(int i = 0; i < count; i++) memcpy(face[i], p[order[i]], sizeof face[i]);
            gx_fan((const int32_t(*)[3])face, count, OCEANBOWL_BLUE, 31, false);
        }
}
