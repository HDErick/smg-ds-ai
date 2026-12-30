// Quicksand, after the original (its floors 25 and 31, and the sand of the moving land): Mario goes under within about a second. Each press of A
// lifts him a little, but he cannot jump: he has to walk out of it.
#define SINK_GONE 256
#define SINK_DEEP FX(120)                 // how far down he is by then
static struct { int16_t depth; uint32_t tick; } g_sink;
static int sink_depth(void){              // on firm ground he comes up again
    uint32_t since = (uint32_t)g_game.tick - g_sink.tick;
    if(!g_sink.depth || since < 2 || g_game.player.action == MA_DEATH) return g_sink.depth;
    return fx_max(0, g_sink.depth - 8 * (int)fx_min((int)since - 1, 32));
}
static bool sink_in(const RayHit* hit){   // true: this floor does not kill at once
    int code = col_tri(hit->tri)->floor_code;
    if(code != 25 && code != 31 && !(hit->tri >= COL_DYN_BASE && g_game.stage_index == STAGE_DUSTYDUNE)) return false;
    if(g_game.player.action == MA_DEATH) return true;
    int depth = sink_depth() + 4;
    if(depth == 4) sound_play(SE_PV_MUD_SINK, hit->point);
    g_sink.tick = (uint32_t)g_game.tick;
    g_sink.depth = (int16_t)fx_min(depth, SINK_GONE);
    sound_hold(SE_PM_LV_SAND_SINK, hit->point, 256, 128);
    if(depth < SINK_GONE) return true;
    sound_play(SE_PV_DIE_MUD, hit->point);
    return false;
}
static bool sink_holds(bool jump){        // A in quicksand: no jump, but a little time
    if(!sink_depth() || (uint32_t)g_game.tick - g_sink.tick > 2 || g_game.player.action == MA_DEATH) return false;
    if(jump){
        g_sink.depth = (int16_t)fx_max(g_sink.depth > 32 ? g_sink.depth - 32 : g_sink.depth, 64);
        sound_here(SE_PM_LV_SAND_SINK_FORCE);
    }
    return true;
}
