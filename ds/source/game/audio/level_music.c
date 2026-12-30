// The music of each level, by the original's own table; that of a comet goes before it.
static const uint8_t level_music_table[][3] = {      // level, mission (0 = every other one), music
    {STAGE_GOODEGG, 0, MUSIC_GALAXY_01}, {STAGE_HONEYHIVE, 3, MUSIC_GALAXY_10_HURRY}, {STAGE_HONEYHIVE, 0, MUSIC_GALAXY_10}, {STAGE_BEACHBOWL, 0, MUSIC_GALAXY_03}, {STAGE_BUOYBASE, 0, MUSIC_GALAXY_04},
    {STAGE_GUSTYGARDEN, 0, MUSIC_GALAXY_14}, {STAGE_ASTRODOME, 0, MUSIC_ASTRO_DOME}, {STAGE_FREEZEFLAME, 0, MUSIC_GALAXY_INTER},
    {STAGE_GATEWAY, 0, MUSIC_GALAXY_24}, {STAGE_CASTLE, 0, MUSIC_PROLOGUE_05}, {STAGE_SPACEJUNK, 0, MUSIC_GALAXY_09},
    {STAGE_BATTLEROCK, 5, MUSIC_GALAXY_21}, {STAGE_BATTLEROCK, 0, MUSIC_GALAXY_11}, {STAGE_DREADNOUGHT, 5, MUSIC_GALAXY_21}, {STAGE_DREADNOUGHT, 0, MUSIC_GALAXY_11},
    {STAGE_GHOSTLY, 0, MUSIC_GALAXY_INTER}, {STAGE_DUSTYDUNE, 0, MUSIC_GALAXY_19}, {STAGE_GOLDLEAF, 0, MUSIC_GALAXY_10}, {STAGE_SEASLIDE, 0, MUSIC_GALAXY_03},
    {STAGE_TOYTIME, 0, MUSIC_GALAXY_22}, {STAGE_MELTYMOLTEN, 0, MUSIC_GALAXY_02},
    {STAGE_HURRYSCURRY, 0, MUSIC_GALAXY_13}, {STAGE_FLIPSWITCH, 0, MUSIC_GALAXY_13}, {STAGE_SANDSPIRAL, 0, MUSIC_GALAXY_13}, {STAGE_SWEETSWEET, 0, MUSIC_GALAXY_17},
    {STAGE_ROLLINGGREEN, 0, MUSIC_GALAXY_17}, {STAGE_ROLLINGGIZMO, 0, MUSIC_GALAXY_17}, {STAGE_HONEYCLIMB, 0, MUSIC_GALAXY_17},
    {STAGE_BUBBLEBREEZE, 0, MUSIC_GALAXY_12}, {STAGE_BUBBLEBLAST, 0, MUSIC_GALAXY_12}, {STAGE_SLINGPOD, 0, MUSIC_GALAXY_12}, {STAGE_MATTER, 0, MUSIC_GALAXY_12}, {STAGE_BONEYARD, 0, MUSIC_GALAXY_12},
    {STAGE_LOOPDEELOOP, 0, MUSIC_GALAXY_03}, {STAGE_LOOPDEESWOOP, 0, MUSIC_GALAXY_03}, {STAGE_BIGMOUTH, 0, MUSIC_GALAXY_05}, {STAGE_DRIPDROP, 0, MUSIC_GALAXY_23},
    {STAGE_BONEFIN, 0, MUSIC_GALAXY_23}, {STAGE_SNOWCAP, 0, MUSIC_GALAXY_27},
    {STAGE_ROBOTREACTOR, 0, MUSIC_GALAXY_01_TOMB}, {STAGE_LAVAREACTOR, 0, MUSIC_GALAXY_01_TOMB}, {STAGE_AIRSHIPARMADA, 0, MUSIC_GALAXY_09},
    {STAGE_STARREACTOR, 0, MUSIC_GALAXY_15}, {STAGE_DARKMATTER, 0, MUSIC_GALAXY_15}, {STAGE_GALAXYREACTOR, 0, MUSIC_GALAXY_28}};
// The comets of the fourth missions: haste and danger have one music, a race and quick enemies another
static const uint8_t level_comets[][2] = {
    {STAGE_GOODEGG, MUSIC_GALAXY_02_HURRY}, {STAGE_SPACEJUNK, MUSIC_GALAXY_02_HURRY}, {STAGE_BATTLEROCK, MUSIC_GALAXY_02_HURRY}, {STAGE_GHOSTLY, MUSIC_GALAXY_02_HURRY},
    {STAGE_GUSTYGARDEN, MUSIC_GALAXY_02_HURRY}, {STAGE_DUSTYDUNE, MUSIC_GALAXY_02_HURRY}, {STAGE_DEEPDARK, MUSIC_GALAXY_02_HURRY}, {STAGE_DREADNOUGHT, MUSIC_GALAXY_02_HURRY}, {STAGE_MELTYMOLTEN, MUSIC_GALAXY_02_HURRY},
    {STAGE_HONEYHIVE, MUSIC_GALAXY_20}, {STAGE_BEACHBOWL, MUSIC_GALAXY_20}, {STAGE_FREEZEFLAME, MUSIC_GALAXY_20}, {STAGE_GOLDLEAF, MUSIC_GALAXY_20}, {STAGE_SEASLIDE, MUSIC_GALAXY_20}, {STAGE_TOYTIME, MUSIC_GALAXY_20}};

static int level_comet_music(int stage, int mission){
    if(mission != 4 && mission != 5) return -1;
    for(unsigned i = 0; i < sizeof level_comets / sizeof *level_comets; i++) if(level_comets[i][0] == stage) return mission == 5 ? MUSIC_GALAXY_21 : level_comets[i][1];
    return -1;
}
// -1: the level itself knows
static int level_music(int stage, int mission){
    int comet = level_comet_music(stage, mission);
    if(comet >= 0) return comet;
    if(stage == STAGE_OBSERVATORY){ int stars = progress_grand_stars(); return stars >= 5 ? MUSIC_ASTRO_OUT_3 : stars >= 3 ? MUSIC_ASTRO_OUT_2 : MUSIC_ASTRO_OUT; }
    for(unsigned i = 0; i < sizeof level_music_table / sizeof *level_music_table; i++)
        if(level_music_table[i][0] == stage && (!level_music_table[i][1] || level_music_table[i][1] == mission)) return level_music_table[i][2];
    return -1;
}

// The areas that change it, as in the original: when Mario comes into one
static void level_music_areas(void){
    static uint32_t inside[(sizeof music_areas / sizeof *music_areas + 31) / 32];
    static int8_t next = -1;
    static int stage = -1;
    int music = g_audio.current_music, state = -1;
    const Player* p = &g_game.player;
    if(stage != g_game.stage_index){ stage = g_game.stage_index; next = -1; memset(inside, 0, sizeof inside); }
    if(next >= 0 && !g_layer.all){ int to = next; next = -1; audio_stop_music(); if(to < MUSIC_COUNT) audio_play_music(to); return; }
    if(music < 0 || g_ride.held || g_game.scene != SCENE_PLAY || p->action == MA_DEATH || p->action == MA_STAR_GET || music == MUSIC_START_DEMO || music == MUSIC_STAR_EXIST || music == MUSIC_STAR_EXIST_2 ||
       music == MUSIC_GALAXY_02_CHASE || music == MUSIC_BOSS_MECHA_KOOPA || music == MUSIC_BOSS_01_A || music == MUSIC_SENARIO_SEL_1) return;
    int mission = g_game.scenario;
    bool comet = level_comet_music(stage, g_game.scenario_loaded) >= 0;
    for(unsigned i = 0; i < sizeof music_areas / sizeof *music_areas; i++){
        const MusicArea* m = &music_areas[i];
        if(m->stage != stage || (mission > 0 && !(m->missions >> (mission - 1) & 1))) continue;
        v3 d = v3_sub(p->figure.position, V3(m->at[0], m->at[1], m->at[2]));
        fx x = v3_dot14(d, V3(m->axis[0][0], m->axis[0][1], m->axis[0][2])), y = v3_dot14(d, V3(m->axis[1][0], m->axis[1][1], m->axis[1][2])), z = v3_dot14(d, V3(m->axis[2][0], m->axis[2][1], m->axis[2][2]));
        bool in = fx_abs(x) <= m->size[0] && fx_abs(z) <= m->size[2] && y >= 0 && y <= m->size[1], was = inside[i / 32] >> (i % 32) & 1;
        if(in == was) continue;
        inside[i / 32] ^= 1u << (i % 32);
        if(!in || (comet && m->kind != 2)) continue;
        int to = m->music == MUSIC_COUNT ? level_music(stage, g_game.scenario_loaded) : m->music;
        if(m->kind == 0 && to >= 0) audio_play_music(to);
        if(m->kind == 1){ next = (int8_t)(to >= 0 && to != music ? to : MUSIC_COUNT); audio_music_fade(0, m->ticks); }
        if(m->state >= 0) state = m->state, audio_music_state(state, m->ticks);
    }
}
