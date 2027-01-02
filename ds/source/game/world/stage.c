// DS replacement: what the game logic reads every frame is copied to RAM, the rest stays on the cartridge.
// Offsets in the header are relative to the header, so the RAM copy can point at either.
static const uint8_t* const stage_blobs[STAGE_COUNT] = STAGE_BLOBS;
static const uint8_t* const stage_far_blobs[STAGE_COUNT] = STAGE_FAR_BLOBS;
static const uint8_t* const stage_occluders[STAGE_COUNT] = STAGE_OCCLUDERS;

static uint8_t palette_nearest(int r, int g, int b){
    int best = 1, best_d = 1 << 30;
    for(int i = 1; i < 256; i++){
        uint16_t c = game_palette[i];
        int dr = (c & 31) - r, dg = (c >> 5 & 31) - g, db = (c >> 10 & 31) - b;
        int d = dr * dr * 3 + dg * dg * 4 + db * db * 2;
        if(d < best_d){
            best_d = d;
            best = i;
        }
    }
    return (uint8_t)best;
}

// textures live in DS video memory; marble_planet.c still writes to a slot here
static uint8_t g_dummy_texture[TEX_TEXELS] __attribute__((aligned(4)));
TextureReference g_texture_cache_reference[TEXCACHE_SLOTS];
static inline uint8_t* texture_cache_address(unsigned slot){ return g_dummy_texture; }
static void stage_restore_texture_cache(void){}
static const TextureReference* stage_far_raw_texture(unsigned index){ return NULL; }


// Moves one block to RAM. *offset is relative to the RAM header, before and after.
static void* pin(uint8_t* header, uint32_t* offset, uint32_t bytes){
    if(!*offset || !bytes) return NULL;
    uint8_t* copy = level_alloc(bytes);
    rom_read(copy, header + *offset, bytes);
    *offset = (uint32_t)(copy - header);
    return copy;
}

static void pin_grid(uint8_t* header, uint32_t* offset, uint32_t moved){
    GravityGrid* grid = pin(header, offset, sizeof(GravityGrid));
    if(!grid) return;
    grid->cells += moved;
    grid->lists += moved;

    uint32_t block = 1u << (3 * grid->block_shift), blocks = 0, last = grid->outside;
    uint16_t cells[64], count;
    const uint16_t* rom = (const uint16_t*)(header + grid->cells);
    for(uint32_t i = 0; i < grid->top_count; i++){
        rom_read(&count, rom + i, 2);
        if(count >= blocks) blocks = count + 1u;
    }
    uint32_t total = grid->top_count + blocks * block;
    for(uint32_t i = grid->top_count; i < total; i += 64){
        uint32_t n = total - i < 64 ? total - i : 64;
        rom_read(cells, rom + i, n * 2);
        for(uint32_t k = 0; k < n; k++)
            if(cells[k] > last) last = cells[k];
    }
    rom_read(&count, header + grid->lists + last * 2, 2);
    pin(header, &grid->cells, total * 2);
    pin(header, &grid->lists, (last + 1 + count) * 2);
}

static StageHeader* stage_pin(const uint8_t* blob, bool logic){
    StageHeader* h = level_alloc(sizeof *h);
    uint8_t* at = (uint8_t*)h;
    rom_read(h, blob, sizeof *h);
    uint32_t moved = (uint32_t)(blob - at);
    uint32_t* const offsets[] = {&h->points, &h->triangles, &h->textures, &h->chunks, &h->leaf_triangle_offsets,
        &h->leaf_triangles, &h->leaf_draw_ranks, &h->rank_triangles, &h->texture_water, &h->texture_scroll, &h->sky,
        &h->gravities, &h->collision_triangles, &h->collision_nodes, &h->objects, &h->starts, &h->rails,
        &h->rail_points, &h->rail_parts, &h->areas, &h->cameras, &h->point_home, &h->leaf_point_first,
        &h->gravity_grid, &h->area_grid, &h->parts};
    for(unsigned i = 0; i < sizeof offsets / sizeof *offsets; i++)
        if(*offsets[i]) *offsets[i] += moved;
    pin(at, &h->parts, h->part_count * sizeof(StagePart));
    if(!logic) return h;

    pin(at, &h->points, h->point_count * 6);
    pin(at, &h->collision_triangles, h->collision_triangle_count * sizeof(CollisionFace));
    pin(at, &h->collision_nodes, h->collision_node_count * sizeof(CollisionNode));
    pin(at, &h->objects, h->object_count * sizeof(StageObject));
    pin(at, &h->starts, h->start_count * sizeof(StageStart));
    pin(at, &h->areas, h->area_count * sizeof(StageArea));
    pin(at, &h->cameras, h->camera_count * sizeof(StageCamera));
    const StageRail* rails = pin(at, &h->rails, h->rail_count * sizeof(StageRail));
    uint32_t points = 0, parts = 0;
    for(uint32_t i = 0; rails && i < h->rail_count; i++){
        uint32_t p = rails[i].first_point + rails[i].point_count, q = rails[i].first_part + rails[i].part_count;
        if(p > points) points = p;
        if(q > parts) parts = q;
    }
    pin(at, &h->rail_points, points * sizeof(StageRailPoint));
    pin(at, &h->rail_parts, parts * sizeof(StageRailPart));
    Gravity* g = pin(at, &h->gravities, h->gravity_count * sizeof(Gravity));
    for(uint32_t i = 0; g && i < h->gravity_count; i++)
        if(g[i].kind == GRAV_WIRE){
            uint32_t offset = (uint32_t)g[i].extent[0] + moved;
            pin(at, &offset, (uint32_t)g[i].extent[1] * 12);
            g[i].extent[0] = (int32_t)offset;
        }
    pin_grid(at, &h->gravity_grid, moved);
    pin_grid(at, &h->area_grid, moved);
    return h;
}

// Rosalina and the bosses have detailed models of their own (tools/hires.py). There is room for one at a time: that of the mission.
static const void* g_local_figure;
static void stage_load_model(const StageHeader* header){
    static const struct { const void* figure; const char* name; int type; } models[] = {
        {figure_rosetta, "rosetta", OBJ_ROSETTA}, {figure_dinopackun, "dinopackun", OBJ_DINOPACKUN}, {figure_otaking, "otaking", OBJ_OTAKING},
        {figure_stinkbugparent, "stinkbugparent", OBJ_STINKBUGPARENT}, {figure_bossstinkbug, "bossstinkbug", OBJ_BOSSSTINKBUG},
        {figure_icemerameraking, "icemerameraking", OBJ_ICEKING}, {figure_dodoryu, "dodoryu", OBJ_DODORYU}, {figure_kamella, "kamella", OBJ_BOSSKAMECK2}, {figure_tarantox, "tarantox", OBJ_TARANTOX},
        {figure_bowser, "bowser", OBJ_BOWSER}, {figure_bowserjr, "bowserjr", OBJ_BOWSERJR}, {figure_surfray, "surfray", OBJ_SURFRAY}, {figure_kingfin, "kingfin", OBJ_KINGFIN},
        {figure_marioboo, "marioboo", OBJ_BOOMUSHROOM}, {figure_mariospring, "mariospring", OBJ_SPRINGMUSHROOM}};
    const StageObject* objects = (const StageObject*)((const uint8_t*)header + header->objects);
    bool ring = false;
    for(uint32_t i = 0; i < header->object_count; i++) ring |= objects[i].type == OBJ_SURFRAY;
    gx_ring_load(ring);
    for(unsigned k = 0; k < sizeof models / sizeof *models; k++)
        for(uint32_t i = 0; i < header->object_count; i++)
            if(objects[i].type == models[k].type && (!g_game.scenario || objects[i].scenarios >> (g_game.scenario - 1) & 1)){
                bool boo = models[k].type == OBJ_BOOMUSHROOM, spring = models[k].type == OBJ_SPRINGMUSHROOM;
                gx_local_model(models[k].type == OBJ_OTAKING && g_game.stage_index == STAGE_LAVAREACTOR ? "otakinglv2" : g_luigi && boo ? "luigiboo" : g_luigi && spring ? "luigispring" : models[k].name);
                g_local_figure = g_luigi && boo ? figure_luigiboo : g_luigi && spring ? figure_luigispring : models[k].figure;
                return;
            }
}

static CollisionTriangle* g_icestep_triangles;
static void stage_load_blob(Stage* stage, const uint8_t* blob){
    level_free_all();
    gx_local_model(g_local_figure = NULL);
    gx_stage_drop();
    gx_meshes_drop();
    while(rom_cache_shrink()) {}           // all of it: rom_cache_grow measures anew what this level leaves over
    gx_stage_load(g_game.stage_index);     // the largest block first, while the heap is empty
    const StageHeader* header = stage_pin(blob, true);
    blob = (const uint8_t*)header;
    stage->header = header;
    stage->points = (const int16_t (*)[3])(blob + header->points);
    stage->triangles = (const StageTriangle*)(blob + header->triangles);
    stage->textures = (const TextureReference*)(blob + header->textures);
    stage->chunks = (const StageChunk*)(blob + header->chunks);
    stage->leaf_triangle_offsets = (const uint16_t*)(blob + header->leaf_triangle_offsets);
    stage->leaf_triangles = (const LeafTriangle*)(blob + header->leaf_triangles);
    stage->leaf_draw_ranks = (const uint16_t*)(blob + header->leaf_draw_ranks);
    stage->rank_triangles = (const uint16_t*)(blob + header->rank_triangles);
    stage->sky = blob + header->sky;
    stage->gravities = (const Gravity*)(blob + header->gravities);
    stage->objects = (const StageObject*)(blob + header->objects);
    stage->starts = (const StageStart*)(blob + header->starts);
    stage->rails = (const StageRail*)(blob + header->rails);
    stage->rail_points = (const StageRailPoint*)(blob + header->rail_points);
    stage->rail_parts = (const StageRailPart*)(blob + header->rail_parts);
    stage->areas = (const StageArea*)(blob + header->areas);
    stage->cameras = (const StageCamera*)(blob + header->cameras);
    stage->point_shift = header->point_shift;
    memset(g_gravity_cache, 0, sizeof g_gravity_cache);   // keyed by header address, which can come back
    collision_load(header);
    stage_load_model(header);
    g_icestep_triangles = level_has(LEVEL_ICE_STEPS) ? level_alloc(ICESTEP_SLOTS * ICESTEP_PRISMS * sizeof(CollisionTriangle)) : NULL;
}

static void stage_load_far(int index){
    g_stage_occluder = NULL;
    if(stage_occluders[index]){
        StageOccluder o;
        rom_read(&o, stage_occluders[index], sizeof o);
        uint32_t bytes = sizeof o + ((2u * o.n * o.n + 3) & ~3u) + o.range_count * sizeof(StageOccluderRange);
        StageOccluder* copy = level_alloc(bytes);
        rom_read(copy, stage_occluders[index], bytes);
        g_stage_occluder = copy;
    }
    g_has_far_stage = stage_far_blobs[index] != NULL;
    if(g_has_far_stage) g_far_stage.header = stage_pin(stage_far_blobs[index], false);
}

static bool stage_water_level_at(v3 position, fx* level){
    const StageHeader* header = g_game.stage.header;
    if(!header->has_water) return false;
    if(header->has_water_region){
        v2 d = V2(position.x - header->water_centre[0], position.y - header->water_centre[1]);
        if(v2_length_squared(d) > header->water_radius_squared || position.z < header->water_min_z)
            return false;
    }
    *level = header->water_level;
    return true;
}
