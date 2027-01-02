// The fire and smoke around projectiles: the original's particles (tools/fires.py), each a picture that faces the camera.
// Nothing is remembered from one picture to the next: where a particle is now follows from the time and from how its source moves.
typedef struct { int16_t half_x, half_y, travel, lift; uint8_t light[3], dark[3], alpha, picture; } FireStep;      // travel in 1/16 ticks of its first speed
typedef struct { const FireStep* step; uint8_t life, count, light, born; int16_t offset[3], around, inner, apart, way[3]; } FireLayer;    // speeds in 1/256 a tick, inner in 1/256; born: ticks in which they all start, 0 = they go on and on
#include "fires_gen.h"
#define FIRE_STEPS 8
#define FIRES_MOST 20
#define FIRE_PICTURES 280                // a picture is one polygon: so many in all, the nearest fires first
static struct { v3 at, velocity, up, front; uint8_t kind; int16_t scale, age; } g_fires[FIRES_MOST] EWRAM_BSS;
static int g_fires_n;

// velocity: 1/256 units a tick; scale: 64 is the original's size
static void fire_at(int kind, v3 at, v3 velocity, v3 up, v3 front, int scale){
    if(g_fires_n == FIRES_MOST) return;
    g_fires[g_fires_n].at = at; g_fires[g_fires_n].velocity = velocity;
    g_fires[g_fires_n].up = up; g_fires[g_fires_n].front = v3_tangent14(front, up, V3(N14_ONE, 0, 0));
    g_fires[g_fires_n].kind = kind; g_fires[g_fires_n].age = -1; g_fires[g_fires_n++].scale = scale;
}
// Smoke and flashes that come once: they stay where they were made
#define PUFFS 6
static struct { v3 at, up, front; int16_t scale, age; uint8_t kind; } g_puffs[PUFFS] EWRAM_BSS;       // age: ticks, 0 = none
static void puff_at(int kind, v3 at, v3 up, v3 front, int scale){
    int k = 0;
    for(int i = 1; i < PUFFS; i++) if(!g_puffs[i].age || (g_puffs[k].age && g_puffs[i].age > g_puffs[k].age)) k = i;
    g_puffs[k].at = at; g_puffs[k].up = up; g_puffs[k].front = front; g_puffs[k].scale = (int16_t)scale; g_puffs[k].kind = (uint8_t)kind; g_puffs[k].age = 1;
}
static void puffs_tick(void){ for(int i = 0; i < PUFFS; i++) if(g_puffs[i].age && ++g_puffs[i].age > 300) g_puffs[i].age = 0; }
static void puffs_reset(void){ memset(g_puffs, 0, sizeof g_puffs); }
static void puffs_show(void){
    for(int i = 0; i < PUFFS && g_fires_n < FIRES_MOST; i++) if(g_puffs[i].age){
        fire_at(g_puffs[i].kind, g_puffs[i].at, V3(0, 0, 0), g_puffs[i].up, g_puffs[i].front, g_puffs[i].scale);
        g_fires[g_fires_n - 1].age = g_puffs[i].age - 1;
    }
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

// Flags: the original moves 10 x 10 points on strings, pulled along by the wind and by gravity. Here waves run along the cloth instead,
// as far from each other and as fast as its gusts, and wider towards the loose end
#define CLOTHS_MOST 4
static const Actor* g_cloths[CLOTHS_MOST] EWRAM_BSS;
static int g_cloths_n;
static void cloths_show(const CameraView* view){
    enum { WIDE = 9, HIGH = 5, LONG = 400, TALL = 360 };
    static int16_t at[WIDE * HIGH][3] EWRAM_BSS;
    static uint8_t light[WIDE * HIGH] EWRAM_BSS;
    for(int n = 0; n < g_cloths_n; n++){
        const Actor* a = g_cloths[n];
        v3 up = a->up, front = v3_cross14(a->up, a->front);      // the wind blows along a->front
        v3 middle = v3_add(v3_add(a->position, v3_scale14(up, FX(TALL / 2))), v3_scale14(a->front, FX(LONG / 2)));
        if(!view_sphere_visible(view, middle, FX(300))) continue;
        for(int k = 0; k < WIDE * HIGH; k++){
            int u = k % WIDE, v = k / WIDE;
            fx turn = (g_game.tick * DEG(5) + n * DEG(77) - u * DEG(52) + v * DEG(20)) % FX_TAU;
            int out = 46 * u / (WIDE - 1) * fx_sin(turn) / FX_ONE, along = LONG * u / (WIDE - 1) - LONG / 2 - 26 * u / (WIDE - 1);
            int above = TALL / 2 - TALL * v / (HIGH - 1) - 34 * u * u / ((WIDE - 1) * (WIDE - 1));
            v3 p = v3_add(v3_add(v3_scale14(a->front, FX(along)), v3_scale14(up, FX(above))), v3_scale14(front, FX(out)));
            at[k][0] = (int16_t)p.x; at[k][1] = (int16_t)p.y; at[k][2] = (int16_t)p.z;
            light[k] = (uint8_t)(26 + 5 * u / (WIDE - 1) * fx_cos(turn) / FX_ONE);
        }
        bool golf = g_game.stage_index != STAGE_SEASLIDE;
        gx_cloth(golf ? cloth_picture_golf : cloth_picture_flag, golf ? cloth_colours_golf : cloth_colours_flag, &middle.x, (const int16_t (*)[3])at, light, WIDE, HIGH);
    }
}

static void fires_collect(void){
    const Game* game = &g_game;
    g_fires_n = g_cards_n = g_cloths_n = 0;
    bursts_show();
    puffs_show();
    tomb_fires();
    for(int i = 0; i < game->actor_count; i++){
        const Actor* a = &game->actors[i];
        if(!a->active || (a->flags & ACTOR_HIDDEN)) continue;
        switch(a->type){
        case OBJ_BLACKHOLE: {                                // the whirl turns around the hole itself, which is half as large
            int s = a->figure.scale.x;
            card_at(CARD_WHIRL, a->position, s * 2, (fx)(game->tick * DEG(2) % FX_TAU), 0); card_at(CARD_HOLE, a->position, s, 0, 20 + 2 * s); break;
        }
        case OBJ_POLEFLAG: if(actor_stage_arg(a, 1) <= 0 && g_cloths_n < CLOTHS_MOST) g_cloths[g_cloths_n++] = a; break;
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
        if(depth > FX(4500) && g_fires[which].kind != FIRE_SUN) count = fx_max(count * FX(4500) / depth, 2);
        for(int k = 0; k < count && drawn < room; k++){
            // particles start one after the other, evenly spread over a life
            uint32_t now = g_game.tick * count + k * layer->life, turn = now / (layer->life * count), chance = fire_chance(turn * 64 + k * 8 + l + which * 8192);
            int age = now / count % layer->life;
            FireStep between;
            const FireStep* s = &layer->step[age * FIRE_STEPS / layer->life];
            if(g_fires[which].age >= 0){                        // each has one life; some grow very large in it, so their steps go over into each other
                age = g_fires[which].age - k * layer->born / count;
                if(age < 0 || age >= layer->life) continue;
                chance = fire_chance(k * 8 + l + which * 8192);
                int t = fx_clamp(age * FIRE_STEPS * 256 / layer->life - 128, 0, (FIRE_STEPS - 1) * 256), i = fx_min(t >> 8, FIRE_STEPS - 2), part = t - i * 256;
                const FireStep* a = &layer->step[i]; const FireStep* b = a + 1;
                between = part < 128 ? *a : *b;
#define BETWEEN(x) between.x = a->x + (b->x - a->x) * part / 256
                BETWEEN(half_x); BETWEEN(half_y); BETWEEN(travel); BETWEEN(lift); BETWEEN(alpha);
#undef BETWEEN
                s = &between;
            }
            if(s->alpha < 8 || s->half_x < 1) continue;
            v3 way = V3((int)(chance & 255) - 128, (int)(chance >> 8 & 255) - 128, (int)(chance >> 16 & 255) - 128);       // 128 = 1
            int out = layer->around * (layer->inner + (256 - layer->inner) * (int)(chance >> 24) / 256) / 256;
            int p[3];
            for(int i = 0; i < 3; i++) p[i] = (layer->offset[i] + (&way.x)[i] * out / 128 + ((&way.x)[i] * layer->apart / 128 + layer->way[i]) * s->travel / 4096) * scale / 64;
            v3 at = v3_add(g_fires[which].at, v3_add(v3_scale14(side, p[0]), v3_add(v3_scale14(g_fires[which].up, p[1] + s->lift * scale / 64), v3_scale14(g_fires[which].front, p[2]))));
            for(int i = 0; i < 3; i++) (&at.x)[i] -= ((&g_fires[which].velocity.x)[i] >> 2) * age >> 6;
            DsFlame flame = {fire_pictures[s->picture], fire_sizes[s->picture], fire_sizes[s->picture], {s->light[0], s->light[1], s->light[2]}, {s->dark[0], s->dark[1], s->dark[2]}, s->alpha, layer->light, fire_sizes[s->picture] > 32};
            gx_flame(&flame, &at.x, s->half_x * scale / 64, s->half_y * scale / 64);
            drawn++;
        }
    }
    return drawn;
}
static void fires_show(const CameraView* view){
    cloths_show(view);
    cards_show(view);
    fx depth[FIRES_MOST];
    for(int i = 0; i < g_fires_n; i++){
        depth[i] = xform_point(&view->to_screen, g_fires[i].at).z;
        bool sun = g_fires[i].kind == FIRE_SUN;                  // large, and seen from afar
        if(depth[i] > (sun ? FX(100000) : FX(9000)) || !view_sphere_visible(view, g_fires[i].at, sun ? FX(2000) : FX(500))) depth[i] = -1;
    }
    for(int room = FIRE_PICTURES; room > 0;){
        int next = -1;
        for(int i = 0; i < g_fires_n; i++) if(depth[i] >= 0 && (next < 0 || depth[i] < depth[next])) next = i;
        if(next < 0) return;
        room -= fire_draw(view, next, depth[next], room);
        depth[next] = -1;
    }
}
