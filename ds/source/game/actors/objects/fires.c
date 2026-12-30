// The fire and smoke around projectiles: the original's particles (tools/fires.py), each a picture that faces the camera.
// Nothing is remembered from one picture to the next: where a particle is now follows from the time and from how its source moves.
typedef struct { int16_t half_x, half_y, travel, lift; uint8_t light[3], dark[3], alpha, picture; } FireStep;      // travel in 1/16 ticks of its first speed
typedef struct { const FireStep* step; uint8_t life, count, light; int16_t offset[3], around, inner, apart, way[3]; } FireLayer;    // speeds in 1/256 a tick, inner in 1/256
#include "fires_gen.h"
#define FIRE_STEPS 8
#define FIRES_MOST 20
#define FIRE_PICTURES 280                // a picture is one polygon: so many in all, the nearest fires first
static struct { v3 at, velocity, up, front; uint8_t kind; int16_t scale; } g_fires[FIRES_MOST] EWRAM_BSS;
static int g_fires_n;

// velocity: 1/256 units a tick; scale: 64 is the original's size
static void fire_at(int kind, v3 at, v3 velocity, v3 up, v3 front, int scale){
    if(g_fires_n == FIRES_MOST) return;
    g_fires[g_fires_n].at = at; g_fires[g_fires_n].velocity = velocity;
    g_fires[g_fires_n].up = up; g_fires[g_fires_n].front = v3_tangent14(front, up, V3(N14_ONE, 0, 0));
    g_fires[g_fires_n].kind = kind; g_fires[g_fires_n++].scale = scale;
}
// --- glowing discs that always face the camera: queued with the fires, drawn before them ----------------------------------------
#include "cards_gen.h"
#define CARDS_MOST 96
static struct { v3 at; int16_t half, turn, nearer; uint8_t card; } g_cards[CARDS_MOST] EWRAM_BSS;
static int g_cards_n;
// scale: 64 is the original's size; nearer: units towards the camera, for one that lies on another
static void card_at(int card, v3 at, int scale, fx turn, int nearer){
    if(g_cards_n == CARDS_MOST || scale < 1) return;
    g_cards[g_cards_n].at = at; g_cards[g_cards_n].half = cards[card].reach * scale / 64; g_cards[g_cards_n].turn = turn;
    g_cards[g_cards_n].card = card; g_cards[g_cards_n++].nearer = nearer;
}
static void cards_show(const CameraView* view){
    for(int i = 0; i < g_cards_n; i++){
        if(!view_sphere_visible(view, g_cards[i].at, g_cards[i].half)) continue;
        v3 at = v3_sub(g_cards[i].at, v3_scale14(g_game.camera.front, FX(g_cards[i].nearer)));
        gx_card(cards[g_cards[i].card].picture, cards[g_cards[i].card].colours, &at.x, g_cards[i].half, fx_cos(g_cards[i].turn) * 64, fx_sin(g_cards[i].turn) * 64);
    }
}

static void fires_collect(void){
    const Game* game = &g_game;
    g_fires_n = g_cards_n = 0;
    bursts_show();
    for(int i = 0; i < game->actor_count; i++){
        const Actor* a = &game->actors[i];
        if(!a->active || (a->flags & ACTOR_HIDDEN)) continue;
        switch(a->type){
        case OBJ_BLACKHOLE: {                                // the whirl turns around the hole itself, which is half as large
            int s = a->figure.scale.x;
            card_at(CARD_WHIRL, a->position, s * 2, (fx)(game->tick * DEG(2) % FX_TAU), 0); card_at(CARD_HOLE, a->position, s, 0, 20 + 2 * s); break;
        }
        case OBJ_FIREBALL: fire_at(FIRE_BALL, a->position, a->velocity, a->up, a->front, 64); break;
        case OBJ_MARIOFIREBALL: fire_at(FIRE_MARIO, a->position, a->velocity, a->up, a->front, 64); break;
        case OBJ_KAMECKFIREBALL: fire_at(FIRE_KAMECK, a->position, a->velocity, a->up, a->front, 64); break;
        case OBJ_KILLER: fire_at(FIRE_SMOKE, a->position, a->velocity, a->up, a->front, 64); break;
        case OBJ_METEORSTRIKE: {
            int speed = actor_stage_arg(a, 0);
            fire_at(FIRE_METEOR, a->position, v3_scale14(a->front, V16(speed > 0 ? speed : 10)), a->up, a->front, 64); break;
        }
        }
    }
#ifdef FIRE_TEST                         // test aid: {kind}: two of them before the camera, one at rest and one that moves to the right
    const Camera* c = &game->camera; v3 side = v3_cross14(c->front, c->up), at = v3_add(c->position, v3_scale14(c->front, FX(900)));
    fire_at(FIRE_TEST, v3_sub(at, v3_scale14(side, FX(250))), V3(0, 0, 0), c->up, v3_neg(c->front), 64);
    fire_at(FIRE_TEST, v3_add(at, v3_scale14(side, FX(250))), v3_scale14(side, V16(12)), c->up, side, 64);
#endif
}
static uint32_t fire_chance(uint32_t n){ n = (n ^ 0x2545F491) * 2654435761u; n ^= n >> 15; n *= 2246822519u; return n ^ n >> 13; }

static int fire_draw(const CameraView* view, int which, fx depth, int room){
    v3 side = v3_cross14(g_fires[which].up, g_fires[which].front); int scale = g_fires[which].scale, drawn = 0;
    for(int l = fires[g_fires[which].kind].count - 1; l >= 0; l--){
        const FireLayer* layer = &fires[g_fires[which].kind].layer[l];
        int count = layer->count;
        if(depth > FX(4500)) count = fx_max(count * FX(4500) / depth, 2);
        for(int k = 0; k < count && drawn < room; k++){
            // particles start one after the other, evenly spread over a life
            uint32_t now = g_game.tick * count + k * layer->life, turn = now / (layer->life * count), chance = fire_chance(turn * 64 + k * 8 + l + which * 8192);
            int age = now / count % layer->life;
            const FireStep* s = &layer->step[age * FIRE_STEPS / layer->life];
            if(s->alpha < 8 || s->half_x < 1) continue;
            v3 way = V3((int)(chance & 255) - 128, (int)(chance >> 8 & 255) - 128, (int)(chance >> 16 & 255) - 128);       // 128 = 1
            int out = layer->around * (layer->inner + (256 - layer->inner) * (int)(chance >> 24) / 256) / 256;
            int p[3];
            for(int i = 0; i < 3; i++) p[i] = (layer->offset[i] + (&way.x)[i] * out / 128 + ((&way.x)[i] * layer->apart / 128 + layer->way[i]) * s->travel / 4096) * scale / 64;
            v3 at = v3_add(g_fires[which].at, v3_add(v3_scale14(side, p[0]), v3_add(v3_scale14(g_fires[which].up, p[1] + s->lift * scale / 64), v3_scale14(g_fires[which].front, p[2]))));
            for(int i = 0; i < 3; i++) (&at.x)[i] -= ((&g_fires[which].velocity.x)[i] >> 2) * age >> 6;
            DsFlame flame = {fire_pictures[s->picture], 32, 32, {s->light[0], s->light[1], s->light[2]}, {s->dark[0], s->dark[1], s->dark[2]}, s->alpha, layer->light};
            gx_flame(&flame, &at.x, s->half_x * scale / 64, s->half_y * scale / 64);
            drawn++;
        }
    }
    return drawn;
}
static void fires_show(const CameraView* view){
    cards_show(view);
    fx depth[FIRES_MOST];
    for(int i = 0; i < g_fires_n; i++){
        depth[i] = xform_point(&view->to_screen, g_fires[i].at).z;
        if(depth[i] > FX(9000) || !view_sphere_visible(view, g_fires[i].at, FX(500))) depth[i] = -1;
    }
    for(int room = FIRE_PICTURES; room > 0;){
        int next = -1;
        for(int i = 0; i < g_fires_n; i++) if(depth[i] >= 0 && (next < 0 || depth[i] < depth[next])) next = i;
        if(next < 0) return;
        room -= fire_draw(view, next, depth[next], room);
        depth[next] = -1;
    }
}
