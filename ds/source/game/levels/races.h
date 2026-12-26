// The two races against Cosmic Mario: levels/honeyhive/cosmic_race.c runs both, with the numbers of the galaxy it is in.
#define RACE_PLACES(X) X(ghost_start) X(mario_start) X(mario_demo) X(ghost_demo) X(mario_lose)
typedef struct {
    int stage, trigger, frames;             // the race starts when Mario sets off the switch
    const CosmicFrame* replay;
    const CosmicCamera (*cameras)[240];
#define X(place) const int32_t* place##_pos; const int16_t *place##_up, *place##_front;
    RACE_PLACES(X)
#undef X
} CosmicRace;
#define X(place) .place##_pos = cosmic_##place##_pos, .place##_up = cosmic_##place##_up, .place##_front = cosmic_##place##_front,
static const CosmicRace honey_race = {STAGE_HONEYHIVE, 2012, COSMIC_REPLAY_FRAMES, cosmic_replay, cosmic_camera_samples, RACE_PLACES(X)};
#undef X
#define X(place) .place##_pos = ice_##place##_pos, .place##_up = ice_##place##_up, .place##_front = ice_##place##_front,
static const CosmicRace ice_race = {STAGE_FREEZEFLAME, 2004, ICE_RACE_FRAMES, ice_replay, ice_camera_samples, RACE_PLACES(X)};
#undef X
static const CosmicRace* g_race = &honey_race;
