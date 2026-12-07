/*
 * Mindustry DSi - world implementation.
 *
 * Behaviour follows (simplified) the original Java classes of
 * https://github.com/Anuken/Mindustry (GPLv3):
 *   world/blocks/distribution/Conveyor.java  -> conveyor_update()
 *   world/blocks/distribution/Router.java    -> router_update()
 *   world/blocks/production/Drill.java       -> drill_update()
 *   world/blocks/distribution/Junction.java  -> junction_update()
 *   world/blocks/distribution/Sorter.java    -> accept_item() for BLOCK_SORTER
 *   world/blocks/production/GenericCrafter.java (graphite press) -> press_update()
 *   world/blocks/storage/CoreBlock.java      -> accept_item() for BLOCK_CORE
 *   world/blocks/Autotiler.java              -> world_conveyor_blend()
 *
 * Simplifications for the DSi (documented in dsi/README.md):
 *   - one item per conveyor tile instead of a queue of up to 4
 *   - drills and crafters have no warm-up and always run at full speed
 *   - junctions hold one item per direction instead of six
 *   - integer math only (the DSi has no FPU)
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include "world.h"
#include "combat.h"
#include "trig.h"

#include <stdlib.h>
#include <string.h>

/* The big scratch tables (over a 256x256 map) are allocated the first
 * time they are needed: as static data they would not fit in the DS's
 * RAM beside the rest of the game. */
void world_table(void **p, size_t bytes) {
    if (*p) return;
    *p = calloc(1, bytes);
    if (!*p) {
        /* out of memory: nothing sensible to do but say so */
        if (world_fatal) world_fatal("sin memoria");
        abort();
    }
}

const char *volatile mdsi_phase = "inicio";
void (*world_fatal)(const char *what);

const int8_t dir_dx[4] = { 1, 0, -1, 0 };
const int8_t dir_dy[4] = { 0, -1, 0, 1 };

/* ------------------------------------------------------------------ */
/* Random numbers and noise (integer only)                             */
/* ------------------------------------------------------------------ */

static uint32_t rng_state;

static uint32_t rng_next(void) {
    uint32_t x = rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng_state = x;
    return x;
}

static int rng_range(int lo, int hi) { /* inclusive */
    return lo + (int)(rng_next() % (uint32_t)(hi - lo + 1));
}

#define NOISE_CELL 8
#define NOISE_N (WORLD_W / NOISE_CELL + 2)

typedef struct { uint8_t v[NOISE_N][NOISE_N]; } Noise;

static void noise_init(Noise *n) {
    for (int y = 0; y < NOISE_N; y++)
        for (int x = 0; x < NOISE_N; x++)
            n->v[y][x] = (uint8_t)(rng_next() & 0xff);
}

/* Bilinear value noise, result 0..255. */
static int noise_get(const Noise *n, int x, int y) {
    int cx = x / NOISE_CELL, cy = y / NOISE_CELL;
    int fx = x % NOISE_CELL, fy = y % NOISE_CELL;
    int a = n->v[cy][cx], b = n->v[cy][cx + 1];
    int c = n->v[cy + 1][cx], d = n->v[cy + 1][cx + 1];
    int top = a * (NOISE_CELL - fx) + b * fx;
    int bot = c * (NOISE_CELL - fx) + d * fx;
    return (top * (NOISE_CELL - fy) + bot * fy) / (NOISE_CELL * NOISE_CELL);
}

/* ------------------------------------------------------------------ */
/* Basic accessors                                                     */
/* ------------------------------------------------------------------ */

Tile *world_tile(World *w, int x, int y) {
    if (x < 0 || y < 0 || x >= WORLD_W || y >= WORLD_H) return 0;
    return &w->tiles[y * WORLD_W + x];
}

const Tile *world_tile_c(const World *w, int x, int y) {
    if (x < 0 || y < 0 || x >= WORLD_W || y >= WORLD_H) return 0;
    return &w->tiles[y * WORLD_W + x];
}

static void ore_blob(World *w, int cx, int cy, int r, OreId ore) {
    for (int y = cy - r; y <= cy + r; y++)
        for (int x = cx - r; x <= cx + r; x++) {
            Tile *t = world_tile(w, x, y);
            int dx = x - cx, dy = y - cy;
            if (!t || dx * dx + dy * dy > r * r + 1 || t->floor >= FLOOR_ORE_COUNT) continue;
            t->ore = (uint8_t)ore;
            if (t->block == BLOCK_ROCK) t->block = BLOCK_AIR;
        }
}

/* ------------------------------------------------------------------ */
/* Map generation                                                      */
/* ------------------------------------------------------------------ */

/* Lakes (deep water ringed by shallow water, sandy water on sand) and tar
 * pits, away from the core and leaving the ores dry. They use their own
 * random numbers, so the rest of a seed's map is the same as before. */
static void make_lakes(World *w, uint32_t seed) {
    uint32_t r = seed * 2654435761u + 0x1234567u;
    if (!r) r = 1;
#define LAKE_RND(n) (r ^= r << 13, r ^= r >> 17, r ^= r << 5, (int)(r % (uint32_t)(n)))
    for (int i = 0; i < 5; i++) {
        int tar = i >= 3;
        int rad = tar ? 1 + LAKE_RND(2) : 2 + LAKE_RND(3);
        int cx = 0, cy = 0, ok = 0;
        for (int tries = 0; tries < 30 && !ok; tries++) {
            cx = 5 + LAKE_RND(WORLD_W - 10);
            cy = 5 + LAKE_RND(WORLD_H - 10);
            int dx = cx - w->core_x, dy = cy - w->core_y;
            ok = dx * dx + dy * dy >= (rad + 11) * (rad + 11);
        }
        if (!ok) continue;
        for (int y = cy - rad - 1; y <= cy + rad + 1; y++)
            for (int x = cx - rad - 1; x <= cx + rad + 1; x++) {
                Tile *t = world_tile(w, x, y);
                int dx = x - cx, dy = y - cy, d2 = dx * dx + dy * dy;
                if (!t || t->ore != ORE_NONE || t->block == BLOCK_CORE || x < 2 || y < 2 ||
                    x >= WORLD_W - 2 || y >= WORLD_H - 2 || d2 > rad * rad + rad)
                    continue;
                if (tar) t->floor = FLOOR_TAR;
                else if (rad >= 3 && d2 <= (rad - 2) * (rad - 2) + 1) t->floor = FLOOR_DEEP_WATER;
                else if (d2 >= rad * rad - rad && t->floor == FLOOR_SAND) t->floor = FLOOR_SAND_WATER;
                else if (d2 >= rad * rad - rad && t->floor == FLOOR_DARKSAND) t->floor = FLOOR_DARKSAND_WATER;
                else t->floor = FLOOR_SHALLOW_WATER;
                if (t->block == BLOCK_ROCK) t->block = BLOCK_AIR;
            }
    }
#undef LAKE_RND
}

/* Hot rocks (the thermal generator's heat): magma rock in the middle, hot
 * rock round it and basalt at the edge, away from the core, on dry ground
 * without ores. Their own random numbers, as for the lakes. */
static void make_vents(World *w, uint32_t seed) {
    uint32_t r = seed * 2246822519u + 0x9e3779b9u;
    if (!r) r = 1;
#define VENT_RND(n) (r ^= r << 13, r ^= r >> 17, r ^= r << 5, (int)(r % (uint32_t)(n)))
    for (int i = 0; i < 3; i++) {
        int rad = 2 + VENT_RND(2);
        int cx = 0, cy = 0, ok = 0;
        for (int tries = 0; tries < 30 && !ok; tries++) {
            cx = 6 + VENT_RND(WORLD_W - 12);
            cy = 6 + VENT_RND(WORLD_H - 12);
            int dx = cx - w->core_x, dy = cy - w->core_y;
            ok = dx * dx + dy * dy >= (rad + 13) * (rad + 13);
        }
        if (!ok) continue;
        for (int y = cy - rad - 2; y <= cy + rad + 2; y++)
            for (int x = cx - rad - 2; x <= cx + rad + 2; x++) {
                Tile *t = world_tile(w, x, y);
                int dx = x - cx, dy = y - cy, d2 = dx * dx + dy * dy;
                int edge = (rad + 1) * (rad + 1) + VENT_RND(rad + 2);
                if (!t || t->ore != ORE_NONE || t->floor >= FLOOR_ORE_COUNT || block_is_core(t->block) ||
                    x < 2 || y < 2 || x >= WORLD_W - 2 || y >= WORLD_H - 2 || d2 > edge)
                    continue;
                t->floor = d2 <= 1 + (rad > 2) ? FLOOR_MAGMAROCK : d2 <= rad * rad + 1 ? FLOOR_HOTROCK : FLOOR_BASALT;
                if (d2 <= rad * rad + 1 && t->block == BLOCK_ROCK) t->block = BLOCK_AIR;
            }
    }
#undef VENT_RND
}

void world_generate(World *w, uint32_t seed) {
    memset(w, 0, sizeof(*w));
    world_blocks_changed();
    rng_state = seed ? seed : 0x9e3779b9u;

    Noise floor_noise, rock_noise;
    noise_init(&floor_noise);
    noise_init(&rock_noise);

    for (int y = 0; y < WORLD_H; y++)
        for (int x = 0; x < WORLD_W; x++) {
            Tile *t = world_tile(w, x, y);
            int n = noise_get(&floor_noise, x, y);
            t->floor = n < 90 ? FLOOR_SAND : n > 170 ? FLOOR_DARKSAND : FLOOR_STONE;
            int border = x < 2 || y < 2 || x >= WORLD_W - 2 || y >= WORLD_H - 2;
            if (border || noise_get(&rock_noise, x, y) > 175) t->block = BLOCK_ROCK;
        }

    for (int i = 0; i < 16; i++) {
        uint32_t r = rng_next() % 10;
        OreId ore = r < 5 ? ORE_COPPER : r < 8 ? ORE_LEAD : ORE_COAL;
        ore_blob(w, rng_range(4, WORLD_W - 5), rng_range(4, WORLD_H - 5),
                 rng_range(1, 3), ore);
    }

    for (int b = 0; b < BLOCK_COUNT; b++)
        w->unlocked[b] = tech_tree[b].parent == BLOCK_CORE && !block_is_core(b);

    /* Core in the centre with a clear area around it. */
    w->core_x = WORLD_W / 2;
    w->core_y = WORLD_H / 2;
    for (int y = w->core_y - 6; y <= w->core_y + 6; y++)
        for (int x = w->core_x - 6; x <= w->core_x + 6; x++) {
            Tile *t = world_tile(w, x, y);
            t->block = BLOCK_AIR;
            t->ore = ORE_NONE;
        }

    /* titanium and thorium, away from the core (only better drills mine them) */
    for (int i = 0; i < 6; i++) {
        int x, y, tries = 0;
        do {
            x = rng_range(4, WORLD_W - 5);
            y = rng_range(4, WORLD_H - 5);
        } while (++tries < 20 && (x - w->core_x) * (x - w->core_x) + (y - w->core_y) * (y - w->core_y) < 12 * 12);
        ore_blob(w, x, y, rng_range(1, 3), i < 4 ? ORE_TITANIUM : ORE_THORIUM);
    }

    /* Guaranteed starting ores near the core. */
    ore_blob(w, w->core_x + 6, w->core_y - 1, 2, ORE_COPPER);
    ore_blob(w, w->core_x - 6, w->core_y + 4, 2, ORE_LEAD);
    ore_blob(w, w->core_x + 1, w->core_y + 8, 2, ORE_COAL);

    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
            Tile *t = world_tile(w, w->core_x + dx, w->core_y + dy);
            t->block = BLOCK_CORE;
            t->ore = ORE_NONE;
            t->part = (uint8_t)((dy + 1) * CORE_SIZE + (dx + 1));
        }

    world_tile(w, w->core_x - 1, w->core_y - 1)->health = block_defs[BLOCK_CORE].health;
    w->core_items[ITEM_COPPER] = 200;
    make_lakes(w, seed);
    make_vents(w, seed);
    world_sync_unlocks(w);
    combat_init(w, rng_next());
}

/* ------------------------------------------------------------------ */
/* Building                                                            */
/* ------------------------------------------------------------------ */

void world_origin(const World *w, int x, int y, int *ox, int *oy) {
    const Tile *t = world_tile_c(w, x, y);
    int size = t ? block_defs[t->block].size : 1;
    *ox = x;
    *oy = y;
    if (t && size > 1) {
        *ox = x - t->part % size;
        *oy = y - t->part / size;
    }
}

ItemId world_drill_ore(const World *w, int x, int y, int size, int *count) {
    return world_drill_ore_tier(w, x, y, size, 2, count);
}

/* Drill.countOre(): only the ores the drill's tier can mine count */
ItemId world_drill_ore_tier(const World *w, int x, int y, int size, int tier, int *count) {
    int counts[ITEM_COUNT] = {0};
    for (int dy = 0; dy < size; dy++)
        for (int dx = 0; dx < size; dx++) {
            const Tile *t = world_tile_c(w, x + dx, y + dy);
            if (!t) continue;
            ItemId d = content_drop((FloorId)t->floor, (OreId)t->ore);
            if (item_defs[d].hardness <= tier) counts[d]++;
        }
    int best = ITEM_NONE, best_count = 0;
    for (int i = ITEM_COPPER; i < ITEM_COUNT; i++)
        if (counts[i] > best_count) { best = i; best_count = counts[i]; }
    *count = best_count;
    return (ItemId)best;
}

uint32_t drill_delay(ItemId item) {
    return DRILL_TIME + DRILL_HARDNESS_MUL * item_defs[item].hardness;
}

uint32_t drill_delay_for(int block, ItemId item) {
    const DrillDef *d = drill_def(block);
    return (d ? d->drill_time : DRILL_TIME) + DRILL_HARDNESS_MUL * item_defs[item].hardness;
}

static int bridge_slot_free(const World *w) {
    for (int i = 0; i < MAX_BRIDGES; i++)
        if (!w->bridges[i].used) return i;
    return -1;
}

static int is_power_block_slow(int block) {
    const TurretDef *td = turret_def(block);
    const DrillDef *dd = drill_def(block);
    return block == BLOCK_COMBUSTION_GENERATOR || block == BLOCK_RTG_GENERATOR || node_def(block) ||
           block == BLOCK_SILICON_SMELTER || crafter_def(block) || (td && td->power) || (dd && dd->power) ||
           power_production(block) || battery_capacity(block) || block_power_use(block) || mend_def(block) ||
           pump_power(block) || liquid_generator_def(block) || separator_def(block) || block == BLOCK_THORIUM_REACTOR ||
           factory_def(block) || reconstructor_def(block) || repair_def(block) || block == BLOCK_PHASE_CONVEYOR ||
           block == BLOCK_OVERDRIVE_DOME || block == BLOCK_IMPACT_REACTOR || block == BLOCK_MASS_DRIVER ||
           block == BLOCK_THERMAL_GENERATOR || block == BLOCK_ADVANCED_LAUNCH_PAD ||
           block == BLOCK_INTERPLANETARY_ACCELERATOR || block == BLOCK_ILLUMINATOR;
}

/* asked for every tile of the map when the power graphs are made again:
 * from a table (the chain above took most of a frame on the DS) */
static uint8_t power_table[BLOCK_SLOTS], power_table_ready;
static inline int is_power_block(int block) {
    if (!power_table_ready) {
        for (int b = 0; b < BLOCK_COUNT; b++) power_table[b] = (uint8_t)(is_power_block_slow(b) != 0);
        power_table_ready = 1;
    }
    return power_table[block & (BLOCK_SLOTS - 1)];
}

/* The power graphs live here, not in World (whose old 8-bit fields stay
 * only so the saves keep their layout): a massive base has far more than
 * 255 graphs, every lone machine being one, and past that the machines
 * were left without power. Made again from the buildings after a load. */
static uint16_t *pgraph;                       /* graph of each origin tile */
static uint8_t psat[MAX_POWER_GRAPHS + 1];     /* satisfaction 0..100 */
static int pgraphs, power_stale = 1;           /* graphs in use: 1..pgraphs */
static inline int pgraph_at(int i) { return pgraph ? pgraph[i] : 0; }

int world_power_graph_at(const World *w, int index) { (void)w; return pgraph_at(index); }
int world_powered_at(const World *w, int index) { (void)w; int g = pgraph_at(index); return g && psat[g] > 0; }

/* blocks with their items in World.storages (Tile.timer = slot) */
int uses_storage(int block) { return storage_capacity(block) || block == BLOCK_MASS_DRIVER; }

static int storage_slot_free(const World *w) {
    for (int i = 0; i < MAX_STORAGE; i++)
        if (!w->storages[i].used) return i;
    return -1;
}

static void clear_state(Tile *t);

/* ---- the core (CoreBlock): core_x, core_y is a tile inside it (the
 * shard's centre; upgrades cover the shard) ---- */
int world_core_block(const World *w) {
    const Tile *t = world_tile_c(w, w->core_x, w->core_y);
    return t && block_is_core(t->block) ? t->block : BLOCK_CORE;
}

int world_core_size(const World *w) { return block_defs[world_core_block(w)].size; }

void world_core_origin(const World *w, int *ox, int *oy) {
    const Tile *t = world_tile_c(w, w->core_x, w->core_y);
    if (t && block_is_core(t->block)) world_origin(w, w->core_x, w->core_y, ox, oy);
    else { *ox = w->core_x - 1; *oy = w->core_y - 1; }
}

void world_core_center(const World *w, int32_t *x, int32_t *y) {
    int ox, oy, size = world_core_size(w);
    world_core_origin(w, &ox, &oy);
    *x = ox * SUB_PER_TILE + size * SUB_PER_TILE / 2;
    *y = oy * SUB_PER_TILE + size * SUB_PER_TILE / 2;
}

int world_ship_type(const World *w) { return core_unit(world_core_block(w)); }

/* StorageBlock.linkedCore: a storage block touching the core is part of it */
static int storage_linked(const World *w, int x, int y) {
    int ox, oy;
    world_origin(w, x, y, &ox, &oy);
    int size = block_defs[w->tiles[oy * WORLD_W + ox].block].size;
    int cx0, cy0, cs = world_core_size(w);
    world_core_origin(w, &cx0, &cy0);
    /* touching: the squares are adjacent (not only by a corner) */
    int sx = ox + size > cx0 && ox < cx0 + cs, sy = oy + size > cy0 && oy < cy0 + cs;
    return (sy && (ox + size == cx0 || ox == cx0 + cs)) || (sx && (oy + size == cy0 || oy == cy0 + cs));
}

uint32_t world_core_capacity(const World *w) {
    uint32_t cap = (uint32_t)core_capacity(world_core_block(w));
    int cx0, cy0, cs = world_core_size(w);
    world_core_origin(w, &cx0, &cy0);
    for (int y = cy0 - 3; y <= cy0 + cs; y++)
        for (int x = cx0 - 3; x <= cx0 + cs; x++) {
            const Tile *t = world_tile_c(w, x, y);
            if (t && t->part == 0 && storage_capacity(t->block) && storage_linked(w, x, y))
                cap += (uint32_t)storage_capacity(t->block);
        }
    return cap;
}

/* CoreBlock.canPlaceOn() / canReplace(): an upgrade goes over the whole of
 * a smaller core, on free tiles otherwise, with its items in the core */
static BuildResult core_upgrade_check(const World *w, BlockId block, int x, int y) {
    int size = block_defs[block].size, cx0, cy0, cs = world_core_size(w);
    world_core_origin(w, &cx0, &cy0);
    if (cs >= size || cx0 < x || cy0 < y || cx0 + cs > x + size || cy0 + cs > y + size) return BUILD_OCCUPIED;
    for (int dy = 0; dy < size; dy++)
        for (int dx = 0; dx < size; dx++) {
            const Tile *t = world_tile_c(w, x + dx, y + dy);
            if (!t) return BUILD_OUT_OF_BOUNDS;
            if (t->block != BLOCK_AIR && !block_is_core(t->block)) return BUILD_OCCUPIED;
            if (floor_defs[t->floor].deep) return BUILD_DEEP;
        }
    for (int i = 0; i < ITEM_COUNT; i++)
        if (w->core_items[i] < block_defs[block].cost[i]) return BUILD_NO_RESOURCES;
    return BUILD_OK;
}

/* CoreBlock.placeBegan(): the new core replaces the old one at once, with
 * the old items less its requirements; storage blocks it now touches join it */
static void core_upgrade(World *w, BlockId block, int x, int y) {
    int cx0, cy0, cs = world_core_size(w), size = block_defs[block].size;
    world_core_origin(w, &cx0, &cy0);
    for (int i = 0; i < ITEM_COUNT; i++) w->core_items[i] -= block_defs[block].cost[i];
    uint8_t was_linked[MAX_STORAGE] = {0};
    for (int i = 0; i < WORLD_W * WORLD_H; i++) {
        Tile *t = &w->tiles[i];
        if (t->part == 0 && storage_capacity(t->block) && t->timer < MAX_STORAGE)
            was_linked[t->timer] = (uint8_t)(1 + storage_linked(w, i % WORLD_W, i / WORLD_W));
    }
    for (int dy = 0; dy < cs; dy++)
        for (int dx = 0; dx < cs; dx++) {
            Tile *t = world_tile(w, cx0 + dx, cy0 + dy);
            world_blocks_changed();
            t->block = BLOCK_AIR;
            t->part = 0;
            t->health = 0;
        }
    for (int dy = 0; dy < size; dy++)
        for (int dx = 0; dx < size; dx++) {
            Tile *t = world_tile(w, x + dx, y + dy);
            clear_state(t);
            t->block = (uint8_t)block;
            t->part = (uint8_t)(dy * size + dx);
        }
    world_blocks_changed();
    world_tile(w, x, y)->health = block_defs[block].health;
    uint32_t cap = world_core_capacity(w);
    for (int i = 0; i < WORLD_W * WORLD_H; i++) {
        Tile *t = &w->tiles[i];
        if (t->part != 0 || !storage_capacity(t->block) || t->timer >= MAX_STORAGE || was_linked[t->timer] != 1 ||
            !storage_linked(w, i % WORLD_W, i / WORLD_W))
            continue;
        for (int k = 0; k < ITEM_COUNT; k++) {
            uint32_t v = w->core_items[k] + w->storages[t->timer].items[k];
            w->core_items[k] = v > cap ? cap : v;
            w->storages[t->timer].items[k] = 0;
        }
    }
    w->flow_dirty = 1;
    w->power_dirty = 1;
    world_emit(EV_BUILT, x * SUB_PER_TILE + size * SUB_PER_TILE / 2, y * SUB_PER_TILE + size * SUB_PER_TILE / 2, size, 0);
}

/* the bridge of kind `block` `k` tiles away from (x,y) in direction d, or NULL */
static Tile *bridge_at(World *w, int x, int y, int d, int k, int block) {
    Tile *t = world_tile(w, x + dir_dx[d] * k, y + dir_dy[d] * k);
    return t && t->block == block ? t : 0;
}

/* ItemBridge linking, done when a bridge is placed (the original links the
 * last placed bridge to the new one): an unlinked bridge behind the new one
 * (against `rot`) links to it, and the new one links to a bridge ahead. */
static void bridge_link_new(World *w, int x, int y, int rot) {
    Tile *t = world_tile(w, x, y);
    int back = DIR_OPPOSITE(rot), range = bridge_range(t->block);
    for (int k = 1; k <= range; k++) {
        Tile *b = bridge_at(w, x, y, back, k, t->block);
        if (!b) continue;
        if (b->aux == 0) { b->rot = (uint8_t)rot; b->aux = (uint8_t)k; }
        break;
    }
    for (int k = 1; k <= range; k++) {
        Tile *b = bridge_at(w, x, y, rot, k, t->block);
        if (!b) continue;
        if (!(b->aux == k && b->rot == back)) { t->rot = (uint8_t)rot; t->aux = (uint8_t)k; }
        break;
    }
}

/* Block.floating: these can be built on deep water */
static int block_is_pump(int block) {
    return block == BLOCK_MECHANICAL_PUMP || block == BLOCK_ROTARY_PUMP || block == BLOCK_IMPULSE_PUMP;
}
static int block_floats(int block) {
    return block_is_pump(block) || block_is_conduit(block) || block == BLOCK_LIQUID_ROUTER ||
           block == BLOCK_LIQUID_CONTAINER || block == BLOCK_LIQUID_TANK || block == BLOCK_LIQUID_JUNCTION ||
           block == BLOCK_NAVAL_FACTORY;
}

/* over the tiles of a block: 0 = liquidMultiplier of the tiles with a
 * liquid (x100), 1 = Attribute.oil (x100), 2 = tiles without a liquid,
 * 3 = Attribute.heat (x100) */
static int floor_sum(const World *w, int x, int y, int size, int kind) {
    int sum = 0;
    for (int dy = 0; dy < size; dy++)
        for (int dx = 0; dx < size; dx++) {
            const Tile *t = world_tile_c(w, x + dx, y + dy);
            if (!t) continue;
            const FloorDef *f = &floor_defs[t->floor];
            sum += kind == 0 ? (f->liquid ? f->liquid_mul : 0) : kind == 1 ? f->oil : kind == 2 ? !f->liquid : f->heat;
        }
    return sum;
}

/* ThermalGenerator: powerProduction (1.8/tick) x the heat of its tiles */
int world_thermal_power(const World *w, int x, int y) {
    return THERMAL_POWER * floor_sum(w, x, y, block_defs[BLOCK_THERMAL_GENERATOR].size, 3) / 100;
}

/* Pump.canPump: every tile with a liquid has the same one */
int world_pump_liquid(const World *w, int x, int y, int size, int *count) {
    int liquid = 0;
    *count = 0;
    for (int dy = 0; dy < size; dy++)
        for (int dx = 0; dx < size; dx++) {
            const Tile *t = world_tile_c(w, x + dx, y + dy);
            if (!t || !floor_defs[t->floor].liquid) continue;
            if (liquid && floor_defs[t->floor].liquid != liquid) { *count = 0; return 0; }
            liquid = floor_defs[t->floor].liquid;
            (*count)++;
        }
    return liquid;
}

int world_floor_speed(const World *w, int x, int y) {
    const Tile *t = world_tile_c(w, x, y);
    return t ? floor_defs[t->floor].speed : 100;
}

/* pay: 1 the cost from the core, 0 none (a finished site), PLACE_MAP none
 * and any block (a map's own buildings) */
#define PLACE_MAP 2
static BuildResult can_place(const World *w, BlockId block, int x, int y, int pay) {
    if (block >= BLOCK_COUNT || (!block_defs[block].buildable && pay != PLACE_MAP)) return BUILD_NOT_BUILDABLE;
    if (block_is_core(block)) return core_upgrade_check(w, block, x, y);
    int size = block_defs[block].size;
    for (int dy = 0; dy < size; dy++)
        for (int dx = 0; dx < size; dx++) {
            const Tile *t = world_tile_c(w, x + dx, y + dy);
            if (!t) return BUILD_OUT_OF_BOUNDS;
            if (t->block != BLOCK_AIR) return BUILD_OCCUPIED;
            if (floor_defs[t->floor].deep && !block_floats(block)) return BUILD_DEEP;
        }
    if (block_is_pump(block)) {
        int count;
        if (!world_pump_liquid(w, x, y, size, &count)) return BUILD_NO_LIQUID;
    }
    if (crafter_def(block) && crafter_def(block)->oil_floor && !floor_sum(w, x, y, size, 1)) return BUILD_NO_LIQUID;
    /* ThermalGenerator.canPlaceOn: some heat under it */
    if (block == BLOCK_THERMAL_GENERATOR && !floor_sum(w, x, y, size, 3)) return BUILD_NO_LIQUID;
    if (drill_def(block)) {
        int count;
        if (world_drill_ore_tier(w, x, y, size, drill_def(block)->tier, &count) == ITEM_NONE) return BUILD_NO_ORE;
    }
    for (int i = 0; i < ITEM_COUNT && pay == 1; i++)
        if (w->core_items[i] < block_defs[block].cost[i]) return BUILD_NO_RESOURCES;
    if (block_is_item_bridge(block) && bridge_slot_free(w) < 0) return BUILD_LIMIT;
    if (uses_storage(block) && storage_slot_free(w) < 0) return BUILD_LIMIT;
    return BUILD_OK;
}

BuildResult world_can_place(const World *w, BlockId block, int x, int y) { return can_place(w, block, x, y, 1); }

static void clear_state(Tile *t) {
    t->rot = t->item = t->progress = t->aux = 0;
    t->flags &= (uint8_t)~TILE_DERELICT;   /* a new building is ours */
    t->liquid = 0;
    t->liquid_amount = 0;
    t->timer = 0;
    memset(t->slot_item, 0, sizeof(t->slot_item));
    memset(t->slot_time, 0, sizeof(t->slot_time));
}

static BuildResult place(World *w, BlockId block, int x, int y, int rot, int pay) {
    BuildResult r = can_place(w, block, x, y, pay);
    if (r != BUILD_OK) return r;
    if (block_is_core(block)) { core_upgrade(w, block, x, y); return BUILD_OK; }
    for (int i = 0; i < ITEM_COUNT && pay == 1; i++) w->core_items[i] -= block_defs[block].cost[i];
    int size = block_defs[block].size;
    for (int dy = 0; dy < size; dy++)
        for (int dx = 0; dx < size; dx++) {
            Tile *t = world_tile(w, x + dx, y + dy);
            clear_state(t);
            t->block = (uint8_t)block;
            t->part = (uint8_t)(dy * size + dx);
        }
    world_blocks_changed_at(x, y, size);
    Tile *o = world_tile(w, x, y);
    o->health = block_defs[block].health;
    if (block_defs[block].rotatable) o->rot = (uint8_t)(rot & 3);
    if (turret_def(block)) o->rot = 64;   /* head points up */
    w->flow_dirty = 1;
    if (is_power_block(block)) w->power_dirty = 1;
    if (block_is_item_bridge(block)) {
        int slot = bridge_slot_free(w);
        memset(&w->bridges[slot], 0, sizeof(BridgeBuffer));
        w->bridges[slot].used = 1;
        o->timer = (uint16_t)slot;
        o->rot = 0;
        bridge_link_new(w, x, y, rot & 3);
    }
    if (block_is_liquid_bridge(block)) {
        o->rot = 0;
        bridge_link_new(w, x, y, rot & 3);
    }
    if (block_is_pump(block)) {
        int count;
        o->item = (uint8_t)world_pump_liquid(w, x, y, size, &count);
        o->aux = (uint8_t)(floor_sum(w, x, y, size, 0) / 10);
    }
    if (block == BLOCK_WATER_EXTRACTOR) o->aux = (uint8_t)floor_sum(w, x, y, size, 2);
    if (crafter_def(block) && crafter_def(block)->oil_floor) o->aux = (uint8_t)(floor_sum(w, x, y, size, 1) / (size * size));
    if (drill_def(block)) {
        int count;
        o->item = (uint8_t)world_drill_ore_tier(w, x, y, size, drill_def(block)->tier, &count);
        o->aux = (uint8_t)count;
    }
    if (block == BLOCK_MASS_DRIVER) o->liquid_amount = 16384;   /* rotation = 90 */
    if (uses_storage(block)) {
        int slot = storage_slot_free(w);
        memset(&w->storages[slot], 0, sizeof(StorageBuffer));
        w->storages[slot].used = 1;
        o->timer = (uint16_t)slot;
    }
    return BUILD_OK;
}

BuildResult world_place(World *w, BlockId block, int x, int y, int rot) { return place(w, block, x, y, rot, 1); }

BuildResult world_place_map(World *w, BlockId block, int x, int y, int rot, int derelict) {
    BuildResult r = place(w, block, x, y, rot, PLACE_MAP);
    if (r != BUILD_OK || !derelict) return r;
    int size = block_defs[block].size;
    for (int dy = 0; dy < size; dy++)
        for (int dx = 0; dx < size; dx++) world_tile(w, x + dx, y + dy)->flags |= TILE_DERELICT;
    return r;
}

int world_derelict(const World *w, int x, int y) {
    const Tile *t = world_tile_c(w, x, y);
    return t && (t->flags & TILE_DERELICT) && t->block != BLOCK_AIR;
}

static void clear_block(World *w, int x, int y) {
    Tile *t = world_tile(w, x, y);
    int ox, oy, size = block_defs[t->block].size;
    world_origin(w, x, y, &ox, &oy);
    if (block_is_item_bridge(t->block) && t->timer < MAX_BRIDGES) w->bridges[t->timer].used = 0;
    if (uses_storage(t->block)) {
        Tile *o = world_tile(w, ox, oy);
        if (o->timer < MAX_STORAGE) w->storages[o->timer].used = 0;
    }
    if (is_power_block(t->block)) w->power_dirty = 1;
    for (int dy = 0; dy < size; dy++)
        for (int dx = 0; dx < size; dx++) {
            Tile *p = world_tile(w, ox + dx, oy + dy);
            clear_state(p);
            p->block = BLOCK_AIR;
            p->part = 0;
            p->health = 0;
        }
    world_blocks_changed_at(ox, oy, size);
    w->flow_dirty = 1;
}

BuildResult world_remove(World *w, int x, int y) {
    Tile *t = world_tile(w, x, y);
    if (!t) return BUILD_OUT_OF_BOUNDS;
    if (block_is_core(t->block)) return BUILD_PROTECTED;
    if (!block_defs[t->block].buildable) return BUILD_NOT_BUILDABLE;
    BlockId block = (BlockId)t->block;
    /* deconstructRefundMultiplier = 0.5 in the original */
    clear_block(w, x, y);
    uint32_t cap = world_core_capacity(w);
    for (int i = 0; i < ITEM_COUNT; i++) {
        uint32_t v = w->core_items[i] + block_defs[block].cost[i] / 2;
        w->core_items[i] = v > cap ? cap : v;
    }
    return BUILD_OK;
}

/* ---- construction (ConstructBlock, BuilderComp, InputHandler) ---- */

static uint32_t site_progress(const Tile *o) { return (uint32_t)o->timer << 8 | o->slot_time[0]; }

static void set_site_progress(Tile *o, uint32_t p) {
    o->timer = (uint16_t)(p >> 8);
    o->slot_time[0] = (uint8_t)p;
}

static void plan_delete(World *w, int i) {
    memmove(&w->plans[i], &w->plans[i + 1], (size_t)(w->plan_count - i - 1) * sizeof(w->plans[0]));
    w->plan_count--;
}

/* a site of the block's size over (x,y), the block's origin */
static void make_site(World *w, int block, int x, int y, int rot, int config, uint32_t progress, int breaking,
                      int health) {
    int size = block_defs[block].size;
    for (int dy = 0; dy < size; dy++)
        for (int dx = 0; dx < size; dx++) {
            Tile *t = world_tile(w, x + dx, y + dy);
            clear_state(t);
            t->block = (uint8_t)(BLOCK_CONSTRUCT1 + size - 1);
            t->part = (uint8_t)(dy * size + dx);
            t->flags = 0;
            t->health = 0;
        }
    world_blocks_changed_at(x, y, size);
    Tile *o = world_tile(w, x, y);
    o->aux = (uint8_t)block;
    o->rot = (uint8_t)rot;
    o->item = (uint8_t)config;
    o->flags = breaking ? CONSTRUCT_BREAKING : 0;
    o->health = (uint16_t)(health < 1 ? 1 : health);
    set_site_progress(o, progress);
    w->flow_dirty = 1;
}

/* the site of `block` with its origin at (x,y) */
static int site_of(const World *w, int block, int x, int y) {
    const Tile *t = world_tile_c(w, x, y);
    return t && block_is_construct(t->block) && t->part == 0 && t->aux == block;
}

/* the area a plan covers: the block's for a build plan, the building's
 * for a breaking one */
static int plan_size(const World *w, const BuildPlan *p) {
    if (!(p->flags & PLAN_BREAKING)) return block_defs[p->block].size;
    const Tile *t = world_tile_c(w, p->x, p->y);
    return t ? block_defs[t->block].size : 1;
}

int world_plan_at(const World *w, int x, int y) {
    for (int i = 0; i < w->plan_count; i++) {
        const BuildPlan *p = &w->plans[i];
        int size = plan_size(w, p);
        if (x >= p->x && y >= p->y && x < p->x + size && y < p->y + size) return i;
    }
    return -1;
}

/* InputHandler.validPlace(): Build.validPlace() without the items (a site
 * of the same block can be taken up again), and no other build plan over
 * the area; the plan at the same place does not count (it is replaced) */
static BuildResult can_plan(const World *w, BlockId block, int x, int y, int *same) {
    *same = -1;
    if (block >= BLOCK_COUNT || !block_defs[block].buildable) return BUILD_NOT_BUILDABLE;
    const Tile *at = world_tile_c(w, x, y);
    int turn = at && at->block == block && at->part == 0 && block_defs[block].rotatable;   /* a rotation plan */
    BuildResult r = site_of(w, block, x, y) || turn ? BUILD_OK : can_place(w, block, x, y, 0);
    if (r != BUILD_OK) return r;
    int size = block_defs[block].size;
    for (int i = 0; i < w->plan_count; i++) {
        const BuildPlan *p = &w->plans[i];
        if (p->flags & PLAN_BREAKING) continue;
        if (p->x == x && p->y == y) { *same = i; continue; }
        int ps = block_defs[p->block].size;
        if (p->x < x + size && x < p->x + ps && p->y < y + size && y < p->y + ps) return BUILD_OCCUPIED;
    }
    if (*same < 0 && w->plan_count >= MAX_PLANS) return BUILD_LIMIT;
    return BUILD_OK;
}

BuildResult world_can_plan(const World *w, BlockId block, int x, int y) {
    int same;
    return can_plan(w, block, x, y, &same);
}

static void plan_add(World *w, int replace, int x, int y, int block, int flags, int config) {
    if (replace >= 0) plan_delete(w, replace);
    BuildPlan *p = &w->plans[w->plan_count++];
    p->x = (int16_t)x;
    p->y = (int16_t)y;
    p->block = (uint8_t)block;
    p->flags = (uint8_t)flags;
    p->config = (uint8_t)config;
}

BuildResult world_plan_build(World *w, BlockId block, int x, int y, int rot, int config) {
    int same;
    BuildResult r = can_plan(w, block, x, y, &same);
    if (r != BUILD_OK) return r;
    plan_add(w, same, x, y, block, block_defs[block].rotatable ? rot & PLAN_ROT : 0, config);
    return BUILD_OK;
}

BuildResult world_plan_remove(World *w, int x, int y) {
    Tile *t = world_tile(w, x, y);
    if (!t) return BUILD_OUT_OF_BOUNDS;
    /* removeSelection(): the build plans there go */
    int i = world_plan_at(w, x, y), removed = 0;
    if (i >= 0 && !(w->plans[i].flags & PLAN_BREAKING)) {
        plan_delete(w, i);
        removed = 1;
    }
    if (removed && t->block == BLOCK_AIR) return BUILD_OK;
    /* Build.validBreak(): a building of ours (or a site) */
    if (block_is_core(t->block)) return BUILD_PROTECTED;
    if (!block_defs[t->block].buildable && !block_is_construct(t->block)) return BUILD_NOT_BUILDABLE;
    int ox, oy;
    world_origin(w, x, y, &ox, &oy);
    int same = -1;
    for (int k = 0; k < w->plan_count; k++)
        if (w->plans[k].x == ox && w->plans[k].y == oy) same = k;
    if (same < 0 && w->plan_count >= MAX_PLANS) return BUILD_LIMIT;
    plan_add(w, same, ox, oy, 0, PLAN_BREAKING, 0);
    return BUILD_OK;
}

int world_plan_cancel(World *w, int x, int y) {
    int i = world_plan_at(w, x, y);
    if (i < 0) return 0;
    plan_delete(w, i);
    return 1;
}

void world_plans_clear(World *w) { w->plan_count = 0; }

/* items of a requirement paid at some progress, and given back when
 * taken down to it (deconstructRefundMultiplier = 0.5, rounded) */
static int paid_at(int amount, uint32_t p) { return (int)((uint64_t)amount * p / CONSTRUCT_MAX); }
static int refund_at(int amount, uint32_t p) { return (paid_at(amount, p) + 1) / 2; }

static void site_finish(World *w, int x, int y) {
    Tile *o = world_tile(w, x, y);
    int block = o->aux, rot = o->rot, config = o->item, breaking = o->flags & CONSTRUCT_BREAKING;
    int health = o->health, size = block_defs[block].size;
    clear_block(w, x, y);
    world_emit(EV_BUILT, x * SUB_PER_TILE + size * SUB_PER_TILE / 2, y * SUB_PER_TILE + size * SUB_PER_TILE / 2,
               size, breaking != 0);
    if (breaking) return;
    /* ConstructBlock.constructFinish(): the building keeps the site's health fraction */
    if (place(w, (BlockId)block, x, y, rot, 0) != BUILD_OK) return;
    Tile *b = world_tile(w, x, y);
    if (block_defs[block].health) {
        int hp = block_defs[block].health * health / CONSTRUCT_HEALTH;
        b->health = (uint16_t)(hp < 1 ? 1 : hp);
    }
    if (config) world_configure(w, x, y, (ItemId)config);
}

int world_build_step(World *w, int x, int y, int speed, int breaking) {
    Tile *t = world_tile(w, x, y);
    if (!t || !block_is_construct(t->block) || speed <= 0) return PLAN_INVALID;
    int ox, oy;
    world_origin(w, x, y, &ox, &oy);
    Tile *o = world_tile(w, ox, oy);
    const uint16_t *cost = block_defs[o->aux].cost;
    /* BuilderComp: 1 / buildCost * buildSpeed per tick */
    uint32_t step = (uint32_t)((uint64_t)CONSTRUCT_MAX * (uint32_t)speed / 10 / (uint32_t)block_build_time10(o->aux));
    if (!step) step = 1;
    uint32_t p0 = site_progress(o), p1;
    if (breaking) {
        /* ConstructBuild.deconstruct(): items back to the core as it goes */
        o->flags |= CONSTRUCT_BREAKING;
        p1 = p0 > step ? p0 - step : 0;
        uint32_t cap = world_core_capacity(w);
        for (int i = 0; i < ITEM_COUNT; i++) {
            if (!cost[i]) continue;
            uint32_t v = w->core_items[i] + (uint32_t)(refund_at(cost[i], p0) - refund_at(cost[i], p1));
            w->core_items[i] = v > cap ? (w->core_items[i] > cap ? w->core_items[i] : cap) : v;
        }
        set_site_progress(o, p1);
        if (p1 == 0) { site_finish(w, ox, oy); return PLAN_DONE; }
        return PLAN_WORKING;
    }
    /* ConstructBuild.construct(): the items as the work goes on
     * (checkRequired); with any of them missing the work waits */
    o->flags &= (uint8_t)~CONSTRUCT_BREAKING;
    p1 = p0 + step < CONSTRUCT_MAX ? p0 + step : CONSTRUCT_MAX;
    for (int i = 0; i < ITEM_COUNT; i++)
        if (cost[i] && (!w->core_items[i] ||
                        w->core_items[i] < (uint32_t)(paid_at(cost[i], p1) - paid_at(cost[i], p0))))
            return PLAN_WAITING;
    for (int i = 0; i < ITEM_COUNT; i++)
        if (cost[i]) w->core_items[i] -= (uint32_t)(paid_at(cost[i], p1) - paid_at(cost[i], p0));
    set_site_progress(o, p1);
    if (p1 == CONSTRUCT_MAX) { site_finish(w, ox, oy); return PLAN_DONE; }
    return PLAN_WORKING;
}

int world_work_plan(World *w, BuildPlan *p, int speed) {
    Tile *t = world_tile(w, p->x, p->y);
    if (!t) return PLAN_INVALID;
    int breaking = (p->flags & PLAN_BREAKING) != 0;
    if (!breaking && t->block == p->block && t->part == 0 && block_defs[p->block].rotatable) {
        /* BuildPlan.isRotation(): the same block, only turned */
        t->rot = (uint8_t)(p->flags & PLAN_ROT);
        return PLAN_DONE;
    }
    if (!block_is_construct(t->block)) {
        if (!breaking && block_is_core(p->block)) {
            /* a core upgrade: CoreBlock.placeBegan() finishes it at once */
            return place(w, (BlockId)p->block, p->x, p->y, 0, 1) == BUILD_OK ? PLAN_DONE : PLAN_INVALID;
        }
        if (!breaking) {
            /* Build.beginPlace(), once the core has at least one of each item */
            if (can_place(w, (BlockId)p->block, p->x, p->y, 0) != BUILD_OK) return PLAN_INVALID;
            for (int i = 0; i < ITEM_COUNT; i++)
                if (block_defs[p->block].cost[i] && !w->core_items[i]) {
                    p->flags |= PLAN_STUCK;
                    return PLAN_WAITING;
                }
            make_site(w, p->block, p->x, p->y, p->flags & PLAN_ROT, p->config, 0, 0, CONSTRUCT_HEALTH);
        } else {
            /* Build.beginBreak(): the building stops working; the site keeps
             * its health fraction */
            if (t->part != 0 || block_is_core(t->block) || !block_defs[t->block].buildable) return PLAN_INVALID;
            int block = t->block, rot = block_defs[block].rotatable ? t->rot & 3 : 0;
            int config = block_is_sorter(block) || block == BLOCK_UNLOADER ? t->aux : 0;
            int health = block_defs[block].health ? (int)t->health * CONSTRUCT_HEALTH / block_defs[block].health
                                                  : CONSTRUCT_HEALTH;
            clear_block(w, p->x, p->y);
            make_site(w, block, p->x, p->y, rot, config, CONSTRUCT_MAX, 1, health);
        }
    } else if (t->part != 0 || (!breaking && t->aux != p->block)) {
        return PLAN_INVALID;   /* another site there */
    } else if (!breaking) {
        t->rot = (uint8_t)(p->flags & PLAN_ROT);   /* lastConfig, the plan's rotation */
        t->item = p->config;
    }
    int r = world_build_step(w, p->x, p->y, speed, breaking);
    if (r == PLAN_WAITING) p->flags |= PLAN_STUCK;
    else p->flags &= (uint8_t)~PLAN_STUCK;
    return r;
}

int world_construct_info(const World *w, int x, int y, int *block, int *percent, int *breaking) {
    const Tile *t = world_tile_c(w, x, y);
    if (!t || !block_is_construct(t->block)) return 0;
    int ox, oy;
    world_origin(w, x, y, &ox, &oy);
    const Tile *o = world_tile_c(w, ox, oy);
    if (block) *block = o->aux;
    if (percent) *percent = (int)((uint64_t)site_progress(o) * 100 / CONSTRUCT_MAX);
    if (breaking) *breaking = (o->flags & CONSTRUCT_BREAKING) != 0;
    return 1;
}

/* BuilderComp.validatePlans(): finished plans go */
static void plans_validate(World *w) {
    for (int i = 0; i < w->plan_count;) {
        const BuildPlan *p = &w->plans[i];
        const Tile *t = world_tile_c(w, p->x, p->y);
        int done = !t || ((p->flags & PLAN_BREAKING) ? t->block == BLOCK_AIR
                                                    : t->block == p->block && t->part == 0 &&
                                                      (!block_defs[p->block].rotatable || (t->rot & 3) == (p->flags & PLAN_ROT)));
        if (done) plan_delete(w, i);
        else i++;
    }
}

static int64_t plan_dst2(const World *w, const BuildPlan *p, int32_t ux, int32_t uy) {
    int size = plan_size(w, p);
    int64_t dx = p->x * SUB_PER_TILE + size * SUB_PER_TILE / 2 - ux, dy = p->y * SUB_PER_TILE + size * SUB_PER_TILE / 2 - uy;
    return dx * dx + dy * dy;
}

/* BuilderComp.shouldSkip() */
static int plan_skip(const World *w, const BuildPlan *p) {
    if (p->flags & PLAN_BREAKING) return 0;
    const uint16_t *cost = block_defs[p->block].cost;
    int lacks_all = 0;
    for (int i = 0; i < ITEM_COUNT; i++) {
        if (!cost[i]) continue;
        if (w->core_items[i] < cost[i]) lacks_all = 1;
        if (w->core_items[i] < (uint32_t)(cost[i] < 15 ? cost[i] : 15)) return 1;
    }
    return (p->flags & PLAN_STUCK) && lacks_all;
}

int world_build_current(const World *w) {
    const Unit *u = &w->units[PLAYER_UNIT];
    if (!u->alive || !w->plan_count) return -1;
    return plan_dst2(w, &w->plans[0], u->x, u->y) <= (int64_t)BUILD_RANGE * BUILD_RANGE ? 0 : -1;
}

static void plans_reverse(World *w, int a, int b) {   /* [a, b) */
    for (b--; a < b; a++, b--) {
        BuildPlan p = w->plans[a];
        w->plans[a] = w->plans[b];
        w->plans[b] = p;
    }
}

/* the first k plans go to the back, in their order (three reversals: with
 * a long queue, moving them one at a time took a frame every tick) */
static void plans_rotate(World *w, int k) {
    int n = w->plan_count;
    if (n < 2 || (k %= n) == 0) return;
    plans_reverse(w, 0, k);
    plans_reverse(w, k, n);
    plans_reverse(w, 0, n);
}

/* BuilderComp.updateBuildLogic() for the ship */
static void builders_update(World *w) {
    plans_validate(w);
    Unit *u = &w->units[PLAYER_UNIT];
    if (!u->alive || !w->plan_count || !unit_defs[u->type].build_speed) return;
    const int64_t range2 = (int64_t)BUILD_RANGE * BUILD_RANGE;
    if (w->plan_count > 1) {
        /* the first plan in range that is worth working on; the others go
         * to the back. With none, the closest one in range */
        int found = -1, best = -1;
        int64_t best_dst = INT64_MAX;
        for (int i = 0; i < w->plan_count; i++) {
            int64_t d = plan_dst2(w, &w->plans[i], u->x, u->y);
            if (d <= range2 && !plan_skip(w, &w->plans[i])) { found = i; break; }
            if (d <= range2 && d < best_dst) { best = i; best_dst = d; }
        }
        if (found > 0) plans_rotate(w, found);
        else if (found < 0 && best > 0 && plan_dst2(w, &w->plans[0], u->x, u->y) > range2) plans_rotate(w, best);
    }
    BuildPlan *p = &w->plans[0];
    if (plan_dst2(w, p, u->x, u->y) > range2) return;
    int size = plan_size(w, p);
    int32_t cx = p->x * SUB_PER_TILE + size * SUB_PER_TILE / 2, cy = p->y * SUB_PER_TILE + size * SUB_PER_TILE / 2;
    int r = world_work_plan(w, p, unit_defs[u->type].build_speed);
    if (r == PLAN_INVALID || r == PLAN_DONE) plan_delete(w, 0);
    else if (r == PLAN_WORKING && w->tick % 6 == 0) world_emit_beam(BEAM_BUILD, u->x, u->y, cx, cy);
}

/* events: a ring buffer outside the World (they are not saved) */
static WorldEvent events[MAX_EVENTS];
static int ev_head, ev_count;

void world_emit(EventType type, int32_t x, int32_t y, int arg, int arg2) {
    if (ev_count == MAX_EVENTS) {          /* drop the oldest */
        ev_head = (ev_head + 1) % MAX_EVENTS;
        ev_count--;
    }
    WorldEvent *e = &events[(ev_head + ev_count) % MAX_EVENTS];
    e->type = (uint8_t)type;
    e->arg = (uint8_t)arg;
    e->arg2 = (uint8_t)arg2;
    e->x = x;
    e->y = y;
    e->x2 = e->y2 = 0;
    ev_count++;
}

void world_emit_beam(BeamKind kind, int32_t x, int32_t y, int32_t x2, int32_t y2) {
    world_emit(EV_BEAM, x, y, kind, 0);
    WorldEvent *e = &events[(ev_head + ev_count - 1) % MAX_EVENTS];
    e->x2 = x2;
    e->y2 = y2;
}

int world_poll_event(WorldEvent *e) {
    if (ev_count == 0) return 0;
    *e = events[ev_head];
    ev_head = (ev_head + 1) % MAX_EVENTS;
    ev_count--;
    return 1;
}

void world_destroy_block(World *w, int x, int y) {
    Tile *t = world_tile(w, x, y);
    if (!t || t->block == BLOCK_AIR) return;
    int ox, oy, size = block_defs[t->block].size;
    world_origin(w, x, y, &ox, &oy);
    int32_t cx = ox * SUB_PER_TILE + size * SUB_PER_TILE / 2, cy = oy * SUB_PER_TILE + size * SUB_PER_TILE / 2;
    if (block_is_core(t->block)) {
        w->game_over = 1;   /* the core is never removed, the game just ends */
        world_emit(EV_CORE_DESTROYED, cx, cy, size, t->block);
        return;
    }
    world_emit(EV_BLOCK_DESTROYED, cx, cy, size, t->block);
    Tile *o = world_tile(w, ox, oy);
    /* TeamData.plans: what the enemy destroyed, for the poly to build again
     * (the oldest goes when the list is full) */
    int lost = block_is_construct(t->block) ? (o->flags & CONSTRUCT_BREAKING ? BLOCK_AIR : o->aux) : t->block;
    if (lost != BLOCK_AIR && block_defs[lost].buildable) {
        if (w->rebuild_count >= MAX_REBUILD) {
            memmove(&w->rebuild[0], &w->rebuild[1], (MAX_REBUILD - 1) * sizeof(w->rebuild[0]));
            w->rebuild_count = MAX_REBUILD - 1;
        }
        w->rebuild[w->rebuild_count].x = (int16_t)ox;
        w->rebuild[w->rebuild_count].y = (int16_t)oy;
        w->rebuild[w->rebuild_count].block = (uint8_t)lost;
        w->rebuild[w->rebuild_count].rot = (uint8_t)(block_defs[lost].rotatable ? o->rot & 3 : 0);
        w->rebuild_count++;
    }
    /* NuclearReactor.shouldExplode(): with some fuel or heat in it */
    int boom = t->block == BLOCK_THORIUM_REACTOR && (o->progress >= 5 || o->timer >= 5000);
    /* ImpactReactor.onDestroyed(): with warmup >= 0.3 */
    int impact = t->block == BLOCK_IMPACT_REACTOR && o->timer >= IMPACT_WARMUP_MAX * 3 / 10;
    BlockId was = (BlockId)t->block;
    clear_block(w, x, y);
    if (boom) {
        world_emit(EV_EXPLOSION, cx, cy, size, BLOCK_THORIUM_REACTOR);
        world_explosion(w, cx, cy, REACTOR_EXPLOSION_RADIUS * SUB_PER_TILE, REACTOR_EXPLOSION_DAMAGE);
    }
    if (impact) {
        world_emit(EV_EXPLOSION, cx, cy, size, was);
        world_explosion(w, cx, cy, IMPACT_EXPLOSION_RADIUS * SUB_PER_TILE, IMPACT_EXPLOSION_DAMAGE);
    }
}

void world_rotate(World *w, int x, int y, int rot) {
    Tile *t = world_tile(w, x, y);
    if (t && block_defs[t->block].rotatable) t->rot = (uint8_t)(rot & 3);
    /* a plan turns the block it will be */
    for (int i = 0; t && i < w->plan_count; i++) {
        BuildPlan *p = &w->plans[i];
        if (p->x == x && p->y == y && !(p->flags & PLAN_BREAKING) && block_defs[p->block].rotatable)
            p->flags = (uint8_t)((p->flags & ~PLAN_ROT) | (rot & PLAN_ROT));
    }
}

void world_configure(World *w, int x, int y, ItemId item) {
    Tile *t = world_tile(w, x, y);
    if (t && (block_is_sorter(t->block) || t->block == BLOCK_UNLOADER) && item < ITEM_COUNT) t->aux = (uint8_t)item;
    if (t && t->block == BLOCK_LANDING_PAD && item < ITEM_COUNT) {
        int ox, oy;
        world_origin(w, x, y, &ox, &oy);
        world_tile(w, ox, oy)->aux = (uint8_t)item;
    }
}

int world_door_open(const World *w, int x, int y) {
    const Tile *t = world_tile_c(w, x, y);
    if (!t || !block_is_door(t->block)) return 0;
    int ox, oy;
    world_origin(w, x, y, &ox, &oy);
    return w->tiles[oy * WORLD_W + ox].aux;
}

int world_toggle_door(World *w, int x, int y) {
    Tile *t = world_tile(w, x, y);
    if (!t || !block_is_door(t->block)) return 0;
    int ox, oy;
    world_origin(w, x, y, &ox, &oy);
    Tile *o = world_tile(w, ox, oy);
    o->aux = !o->aux;
    w->flow_dirty = 1;
    return 1;
}

int world_solid(const World *w, int x, int y) {
    const Tile *t = world_tile_c(w, x, y);
    if (!t) return 1;
    if (block_is_door(t->block)) return !world_door_open(w, x, y);
    return block_defs[t->block].solid;
}

static int outputs_items(int block) {
    if (drill_def(block) || crafter_def(block)) return 1;
    switch (block) {
        case BLOCK_CONVEYOR: case BLOCK_TITANIUM_CONVEYOR: case BLOCK_JUNCTION: case BLOCK_ROUTER:
        case BLOCK_SORTER: case BLOCK_INVERTED_SORTER: case BLOCK_DRILL: case BLOCK_GRAPHITE_PRESS:
        case BLOCK_BRIDGE: case BLOCK_OVERFLOW_GATE: case BLOCK_UNDERFLOW_GATE:
        case BLOCK_ARMORED_CONVEYOR: case BLOCK_DISTRIBUTOR: case BLOCK_PHASE_CONVEYOR:
        case BLOCK_SILICON_SMELTER: case BLOCK_UNLOADER: case BLOCK_SEPARATOR: case BLOCK_DISASSEMBLER:
        case BLOCK_PLASTANIUM_CONVEYOR: case BLOCK_MASS_DRIVER:
            return 1;
        default:
            return 0;
    }
}

/* Autotiler.blends(): does the neighbour in relative direction i (0 front,
 * 1 right, 2 back, 3 left) feed this conveyor? */
static int conveyor_blends(World *w, int x, int y, int rot, int i) {
    int d = (rot - i) & 3;
    int nx = x + dir_dx[d], ny = y + dir_dy[d];
    Tile *o = world_tile(w, nx, ny);
    if (!o) return 0;
    /* ArmoredConveyor.blends(): from the sides only conveyors */
    if (i != 2 && world_tile(w, x, y)->block == BLOCK_ARMORED_CONVEYOR && !block_is_conveyor(o->block)) return 0;
    if (block_is_conveyor(o->block) || o->block == BLOCK_PLASTANIUM_CONVEYOR)   /* only if it points at us */
        return nx + dir_dx[o->rot] == x && ny + dir_dy[o->rot] == y;
    return outputs_items(o->block);
}

int world_conveyor_blend(World *w, int x, int y, int *flip) {
    Tile *t = world_tile(w, x, y);
    *flip = 0;
    if (!t || !block_is_conveyor(t->block)) return 0;
    int right = conveyor_blends(w, x, y, t->rot, 1);
    int back  = conveyor_blends(w, x, y, t->rot, 2);
    int left  = conveyor_blends(w, x, y, t->rot, 3);
    /* same order of cases as Autotiler.buildBlending + transformCase */
    if (back && right && left) return 3;
    if (right && left) return 4;
    if (right && back) return 2;
    if (left && back) { *flip = 1; return 2; }
    if (right) { *flip = 1; return 1; }
    if (left) return 1;
    return 0;
}

int world_unlocked(const World *w, BlockId b) {
    return b < BLOCK_COUNT && w->unlocked[b];
}

static int in_tree(BlockId b) {
    return b < BLOCK_COUNT && b != BLOCK_CORE && tech_tree[b].parent != BLOCK_AIR;
}

int world_research_left(const World *w, BlockId b, ItemId item) {
    if (!in_tree(b) || w->unlocked[b]) return 0;
    int left = (int)tech_tree[b].cost[item] - w->research_done[b][item] * RESEARCH_SCALE(b, item);
    return left > 0 ? left : 0;
}

int world_research_can_spend(const World *w, BlockId b) {
    if (!in_tree(b) || w->unlocked[b]) return 0;
    BlockId parent = (BlockId)tech_tree[b].parent;
    if (parent != BLOCK_CORE && !w->unlocked[parent]) return 0;
    if (!world_tech_selectable(w, b)) return 0;
    int missing = 0;
    for (int i = 0; i < ITEM_COUNT; i++) {
        if (!world_research_left(w, b, (ItemId)i)) continue;
        missing = 1;
        if (w->core_items[i] >= (uint32_t)RESEARCH_SCALE(b, i)) return 1;
    }
    return !missing;
}

int world_research_percent(const World *w, BlockId b) {
    if (!in_tree(b)) return -1;
    int sum = 0, used = 0;
    for (int i = 0; i < ITEM_COUNT; i++) {
        sum += tech_tree[b].cost[i] * item_research_weight[i];
        used += w->research_done[b][i] * RESEARCH_SCALE(b, i) * item_research_weight[i];
    }
    if (!used || !sum) return -1;
    int pct = used * 100 / sum;
    return pct > 99 ? 99 : pct;
}

int world_tech_unlocked(const World *w, TechContent c) {
    if (TECH_IS_LIQUID(c)) {
        int l = c - TECH_LIQUID;
        return l == LIQUID_WATER || (l > 0 && l < LIQUID_COUNT && w->liquids_unlocked[l]);
    }
    if (TECH_IS_ITEM(c)) return c - TECH_ITEM < ITEM_COUNT && w->items_unlocked[c - TECH_ITEM];
    return c == BLOCK_CORE || (c < BLOCK_COUNT && w->unlocked[c]);
}

/* SectorComplete objective: only in the campaign (a free game has no sectors) */
int world_sector_missing(const World *w, TechContent c) {
    if (c >= BLOCK_COUNT || !tech_tree[c].sector || !w->sector.id) return -1;
    int s = tech_tree[c].sector - 1;
    return w->sector.done >> s & 1 ? -1 : s;
}

int world_tech_selectable(const World *w, TechContent c) {
    if (world_tech_unlocked(w, c)) return 1;
    if (TECH_IS_PRODUCE(c)) return 0;   /* Produce objective: get the item or liquid */
    return c < BLOCK_COUNT && (!tech_tree[c].requires || world_tech_unlocked(w, tech_tree[c].requires)) &&
           world_sector_missing(w, c) < 0;
}

int world_research_visible(const World *w, TechContent c) {
    if (c == BLOCK_CORE) return 1;
    TechContent parent = tech_parent(c);
    if (!parent) return 0;
    return parent == BLOCK_CORE || (world_tech_unlocked(w, parent) && world_research_visible(w, parent));
}

void world_sync_unlocks(World *w) {
    for (int i = ITEM_COPPER; i < ITEM_COUNT; i++)
        if (w->core_items[i]) w->items_unlocked[i] = 1;
}

ResearchResult world_research(World *w, BlockId b) {
    if (!in_tree(b)) return RESEARCH_NONE;
    if (w->unlocked[b]) return RESEARCH_DONE;
    BlockId parent = (BlockId)tech_tree[b].parent;
    if (parent != BLOCK_CORE && !w->unlocked[parent]) return RESEARCH_PARENT;
    if (!world_tech_selectable(w, b)) return RESEARCH_OBJECTIVE;
    if (!world_research_can_spend(w, b)) return RESEARCH_ITEMS;
    int complete = 1;
    for (int i = 0; i < ITEM_COUNT; i++) {
        int left = world_research_left(w, b, (ItemId)i);
        int have = (int)w->core_items[i];
        int used = left < have ? left : have;
        int scale = RESEARCH_SCALE(b, i);
        used -= used % scale;   /* in hundreds for the biggest costs */
        w->core_items[i] -= (uint32_t)used;
        w->research_done[b][i] = (uint16_t)(w->research_done[b][i] + used / scale);
        if (used < left) complete = 0;
    }
    if (!complete) return RESEARCH_PROGRESS;
    w->unlocked[b] = 1;
    memset(w->research_done[b], 0, sizeof(w->research_done[b]));
    return RESEARCH_OK;
}

const char *research_result_text(ResearchResult r) {
    switch (r) {
        case RESEARCH_OK:     return "Investigado";
        case RESEARCH_PROGRESS: return "Pagado en parte";
        case RESEARCH_DONE:   return "Ya investigado";
        case RESEARCH_PARENT: return "Investiga antes el anterior";
        case RESEARCH_OBJECTIVE: return "Falta un requisito";
        case RESEARCH_ITEMS:  return "Faltan recursos";
        case RESEARCH_NONE:   return "No investigable";
    }
    return "?";
}

const char *build_result_text(BuildResult r) {
    switch (r) {
        case BUILD_OK:            return "Construido";
        case BUILD_OUT_OF_BOUNDS: return "Fuera del mapa";
        case BUILD_OCCUPIED:      return "Casilla ocupada";
        case BUILD_NOT_BUILDABLE: return "No construible";
        case BUILD_NO_RESOURCES:  return "Faltan recursos";
        case BUILD_NO_ORE:        return "No hay mineral";
        case BUILD_PROTECTED:     return "No se puede quitar";
        case BUILD_LIMIT:         return "Limite alcanzado";
        case BUILD_NO_LIQUID:     return "Suelo no valido";
        case BUILD_DEEP:          return "Agua profunda";
    }
    return "?";
}

/* ------------------------------------------------------------------ */
/* Simulation                                                          */
/* ------------------------------------------------------------------ */

/* Building.acceptItem + handleItem: offer `item`, travelling in direction
 * `dir`, to the block at (x,y). With commit = 0 it only checks.
 * `from_sorter` stops chains of sorters, like Sorter.isSame() does. */
static int accept_item(World *w, int x, int y, int dir, ItemId item, int commit, int from_sorter);
static int conveyor_accept(Tile *t, int dir, ItemId item, int commit);
static int unit_block_accept(World *w, int x, int y, ItemId item, int commit);

/* position (x, y) next to a size x size block at (ox, oy), numbered like
 * dump_around() does; -1 if it is not next to it */
static int perimeter_index(int ox, int oy, int size, int x, int y) {
    if (x == ox + size && y >= oy && y < oy + size) return y - oy;
    if (y == oy - 1 && x >= ox && x < ox + size) return size + x - ox;
    if (x == ox - 1 && y >= oy && y < oy + size) return 2 * size + y - oy;
    if (y == oy + size && x >= ox && x < ox + size) return 3 * size + x - ox;
    return -1;
}

static void perimeter_pos(int ox, int oy, int size, int k, int *x, int *y) {
    int d = k / size, j = k % size;
    switch (d) {
        case 0:  *x = ox + size; *y = oy + j;    break;
        case 1:  *x = ox + j;    *y = oy - 1;    break;
        case 2:  *x = ox - 1;    *y = oy + j;    break;
        default: *x = ox + j;    *y = oy + size; break;
    }
}

/* Block.instantTransfer: items cannot jump between two of these at once */
static int is_instant(int block) {
    return block_is_sorter(block) || block == BLOCK_OVERFLOW_GATE || block == BLOCK_UNDERFLOW_GATE;
}

/* Sorter: the filter item goes on (the inverted sorter: every other item) */
static int sorter_accept(World *w, Tile *t, int x, int y, int dir, ItemId item,
                         int commit, int from_sorter) {
    if ((item == t->aux) != (t->block == BLOCK_INVERTED_SORTER)) {
        int nx = x + dir_dx[dir], ny = y + dir_dy[dir];
        Tile *n = world_tile(w, nx, ny);
        if (!n || (from_sorter && is_instant(n->block))) return 0;
        return accept_item(w, nx, ny, dir, item, commit, 1);
    }
    int da = (dir + 3) & 3, db = (dir + 1) & 3; /* the two sides */
    Tile *a = world_tile(w, x + dir_dx[da], y + dir_dy[da]);
    Tile *b = world_tile(w, x + dir_dx[db], y + dir_dy[db]);
    int ac = a && !(from_sorter && is_instant(a->block)) &&
             accept_item(w, x + dir_dx[da], y + dir_dy[da], da, item, 0, 1);
    int bc = b && !(from_sorter && is_instant(b->block)) &&
             accept_item(w, x + dir_dx[db], y + dir_dy[db], db, item, 0, 1);
    int to;
    if (ac && !bc) to = da;
    else if (bc && !ac) to = db;
    else if (!bc) return 0;
    else {
        /* both free: alternate, remembering the side per input direction */
        to = (t->rot & (1 << dir)) ? db : da;
        if (commit) t->rot ^= (uint8_t)(1 << dir);
    }
    if (!commit) return 1;
    return accept_item(w, x + dir_dx[to], y + dir_dy[to], to, item, 1, 1);
}

/* OverflowGate.getTileTarget(): front first, sides (alternating) when the
 * front is blocked; the underflow gate (invert) tries the sides first. */
static int gate_accept(World *w, Tile *t, int x, int y, int dir, ItemId item,
                       int commit, int from_inst, int invert) {
    int fx = x + dir_dx[dir], fy = y + dir_dy[dir];
    Tile *f = world_tile(w, fx, fy);
    int can_forward = f && !(from_inst && is_instant(f->block)) &&
                      accept_item(w, fx, fy, dir, item, 0, 1);
    int to = dir;
    if (!can_forward || invert) {
        int da = (dir + 3) & 3, db = (dir + 1) & 3;
        Tile *a = world_tile(w, x + dir_dx[da], y + dir_dy[da]);
        Tile *b = world_tile(w, x + dir_dx[db], y + dir_dy[db]);
        int ac = a && !(from_inst && is_instant(a->block)) &&
                 accept_item(w, x + dir_dx[da], y + dir_dy[da], da, item, 0, 1);
        int bc = b && !(from_inst && is_instant(b->block)) &&
                 accept_item(w, x + dir_dx[db], y + dir_dy[db], db, item, 0, 1);
        if (!ac && !bc) {
            if (!(invert && can_forward)) return 0;
        } else if (ac && !bc) {
            to = da;
        } else if (bc && !ac) {
            to = db;
        } else {
            int from = DIR_OPPOSITE(dir);
            to = (t->rot & (1 << from)) ? db : da;
            if (commit) t->rot ^= (uint8_t)(1 << from);
        }
    }
    if (!commit) return 1;
    return accept_item(w, x + dir_dx[to], y + dir_dy[to], to, item, 1, 1);
}

/* ---- bridges ---- */

static BridgeBuffer *bridge_buf(World *w, Tile *t) {
    return t->timer < MAX_BRIDGES ? &w->bridges[t->timer] : 0;
}

/* does a bridge in direction d (1..range away) send to (x,y)? */
static int bridge_incoming(World *w, int x, int y, int d, int block) {
    for (int k = 1; k <= bridge_range(block); k++) {
        Tile *b = bridge_at(w, x, y, d, k, block);
        if (b && b->aux == k && b->rot == DIR_OPPOSITE(d)) return 1;
    }
    return 0;
}

static int bridge_link_valid(World *w, Tile *t, int x, int y) {
    if (t->aux == 0) return 0;
    if (!bridge_at(w, x, y, t->rot, t->aux, t->block)) { t->aux = 0; return 0; }   /* removed */
    return 1;
}

/* ItemBridge.acceptItem / checkAccept: a linked bridge takes items from any
 * side except the one it sends to; an unlinked one only from bridges. */
static int bridge_accept(World *w, Tile *t, int x, int y, int dir, ItemId item, int commit) {
    BridgeBuffer *b = bridge_buf(w, t);
    if (!b) return 0;
    int from = DIR_OPPOSITE(dir);
    int from_bridge = bridge_incoming(w, x, y, from, t->block);
    if (bridge_link_valid(w, t, x, y)) {
        if (!from_bridge && from == t->rot) return 0;
        if (b->count >= (t->block == BLOCK_PHASE_CONVEYOR ? BRIDGE_CAPACITY : BRIDGE_BUFFER)) return 0;
    } else {
        if (!from_bridge || b->count >= BRIDGE_CAPACITY) return 0;
    }
    if (commit) {
        int i = (b->head + b->count) % BRIDGE_BUFFER;
        b->items[i] = (uint8_t)item;
        b->enter[i] = (uint16_t)w->tick;
        b->count++;
    }
    return 1;
}

static int graph_of(World *w, int x, int y);

/* ---- plastanium conveyor (StackConveyor) and mass driver: state ---- */

static int is_stack(const Tile *t) { return t && t->block == BLOCK_PLASTANIUM_CONVEYOR; }

static int stack_state_d(World *w, int x, int y, int depth);

/* StackConveyor.blends() while the state is being worked out (stateMove):
 * only stack conveyors, the one in front, those pointing at this one and
 * an unloading one behind (it does not output rotated) */
static int stack_blends_base(World *w, int x, int y, int rot, int i, int depth) {
    int d = (rot - i) & 3, nx = x + dir_dx[d], ny = y + dir_dy[d];
    Tile *o = world_tile(w, nx, ny);
    if (!is_stack(o)) return 0;
    if (i == 0 || o->rot == DIR_OPPOSITE(d)) return 1;
    return i == 2 && depth > 0 && stack_state_d(w, nx, ny, depth - 1) == STACK_UNLOAD;
}

/* StackConveyorBuild.onProximityUpdate(): a loading dock at the start of
 * a line (nothing joins it from the sides or behind), an unloading one at
 * its end; `depth` bounds the look at the neighbours' states */
static int stack_state_d(World *w, int x, int y, int depth) {
    Tile *t = world_tile(w, x, y);
    int rot = t->rot & 3;
    if (stack_blends_base(w, x, y, rot, 1, depth) || stack_blends_base(w, x, y, rot, 3, depth)) return STACK_MOVE;
    int front = stack_blends_base(w, x, y, rot, 0, depth), back = stack_blends_base(w, x, y, rot, 2, depth);
    int bx = x - dir_dx[rot], by = y - dir_dy[rot];
    if (front && (!back || (depth > 0 && is_stack(world_tile(w, bx, by)) &&
                            stack_state_d(w, bx, by, depth - 1) == STACK_UNLOAD))) {
        /* it cannot load while another one faces it */
        for (int d = 0; d < 4; d++) {
            Tile *o = world_tile(w, x + dir_dx[d], y + dir_dy[d]);
            if (is_stack(o) && o->rot == DIR_OPPOSITE(d)) return STACK_MOVE;
        }
        return STACK_LOAD;
    }
    return !front && back ? STACK_UNLOAD : STACK_MOVE;
}

static int stack_state(World *w, int x, int y) { return stack_state_d(w, x, y, 2); }

static int outputs_items(int block);

int world_stack_state(World *w, int x, int y, int *blend) {
    Tile *t = world_tile(w, x, y);
    if (!is_stack(t)) return -1;
    int state = stack_state(w, x, y), rot = t->rot & 3;
    *blend = 0;
    for (int i = 0; i < 4; i++) {
        int b;
        if (state == STACK_LOAD) {
            /* a loading dock joins whatever feeds it (lookingAtEither) */
            int d = (rot - i) & 3;
            Tile *o = world_tile(w, x + dir_dx[d], y + dir_dy[d]);
            int rotated = o && (block_is_conveyor(o->block) || is_stack(o));
            b = o && (outputs_items(o->block) || is_stack(o)) &&
                (i == 0 || !rotated || (o->rot & 3) == DIR_OPPOSITE(d));
        } else {
            b = stack_blends_base(w, x, y, rot, i, 2);
        }
        if (b) *blend |= 1 << i;
    }
    return state;
}

int world_stack_pos(const World *w, int x, int y, int *dx, int *dy, int *percent) {
    const Tile *t = world_tile_c(w, x, y);
    if (!t || t->block != BLOCK_PLASTANIUM_CONVEYOR || !t->aux || !t->progress) return 0;
    *dx = *dy = 0;
    *percent = 100;
    if (t->aux >= 2) {
        int d = (t->aux - 2) & 3, c = t->timer > STACK_ONE ? STACK_ONE : t->timer;
        *dx = dir_dx[d];
        *dy = dir_dy[d];
        *percent = 100 - c * 100 / STACK_ONE;
    }
    return 1;
}

/* the mass driver with its origin at (x,y) */
static Tile *driver_at(World *w, int x, int y) {
    Tile *t = world_tile(w, x, y);
    return t && t->block == BLOCK_MASS_DRIVER && t->part == 0 ? t : 0;
}

static int driver_in_range(int x, int y, int tx, int ty) {
    int32_t dx = (tx - x) * SUB_PER_TILE, dy = (ty - y) * SUB_PER_TILE;
    return dist2_sat(dx, dy) <= (int32_t)DRIVER_RANGE * DRIVER_RANGE;
}

static uint16_t *driver_items(World *w, const Tile *o) {
    return o->timer < MAX_STORAGE ? w->storages[o->timer].items : 0;
}

static int driver_total(World *w, const Tile *o) {
    uint16_t *items = driver_items(w, o);
    int n = 0;
    for (int i = 0; items && i < ITEM_COUNT; i++) n += items[i];
    return n;
}

/* A mass driver keeps other drivers' positions relative to its own, one
 * byte each: d + 128 (never 0, so 0 = none; the range is under 128 tiles) */
#define REL(d) ((uint8_t)((d) + 128))
_Static_assert(DRIVER_RANGE < 127 * SUB_PER_TILE, "a driver's link does not fit in a byte");

/* MassDriverBuild.linkValid() */
static int driver_link(World *w, const Tile *o, int x, int y, int *lx, int *ly) {
    if (!o->slot_item[0]) return 0;
    *lx = x + o->slot_item[0] - 128;
    *ly = y + o->slot_item[1] - 128;
    return driver_at(w, *lx, *ly) && (*lx != x || *ly != y) && driver_in_range(x, y, *lx, *ly);
}

int world_driver_configure(World *w, int x, int y, int tx, int ty) {
    Tile *t = world_tile(w, x, y), *u = world_tile(w, tx, ty);
    if (!t || !u || t->block != BLOCK_MASS_DRIVER || u->block != BLOCK_MASS_DRIVER) return -1;
    int ox, oy, px, py;
    world_origin(w, x, y, &ox, &oy);
    world_origin(w, tx, ty, &px, &py);
    Tile *o = world_tile(w, ox, oy);
    if ((ox == px && oy == py) || (o->slot_item[0] == REL(px - ox) && o->slot_item[1] == REL(py - oy))) {
        o->slot_item[0] = o->slot_item[1] = 0;
        return 0;
    }
    if (!driver_in_range(ox, oy, px, py)) return -1;
    o->slot_item[0] = REL(px - ox);
    o->slot_item[1] = REL(py - oy);
    return 1;
}

int world_driver_info(const World *w, int x, int y, int *lx, int *ly, int *items, int *state, int *angle) {
    World *ww = (World *)w;
    Tile *t = world_tile(ww, x, y);
    if (!t || t->block != BLOCK_MASS_DRIVER) return 0;
    int ox, oy;
    world_origin(w, x, y, &ox, &oy);
    Tile *o = world_tile(ww, ox, oy);
    if (lx && ly) {
        int linked = driver_link(ww, o, ox, oy, lx, ly);
        if (!linked) *lx = *ly = -1;
    }
    if (items) *items = driver_total(ww, o);
    if (state) *state = o->aux;
    if (angle) *angle = o->liquid_amount;
    return 1;
}

static int accel_accept(World *w, int x, int y, ItemId item, int commit);

static MDSI_HOT int accept_item(World *w, int x, int y, int dir, ItemId item, int commit, int from_sorter) {
    Tile *t = world_tile(w, x, y);
    if (!t || (t->flags & TILE_DERELICT)) return 0;
    switch (t->block) {
        case BLOCK_CORE:
        case BLOCK_CORE_FOUNDATION:
        case BLOCK_CORE_NUCLEUS:
        core:
            if (w->core_items[item] >= world_core_capacity(w)) return 0;
            if (commit) {
                w->core_items[item]++;
                w->items_unlocked[item] = 1;
            }
            return 1;
        case BLOCK_CONTAINER:
        case BLOCK_VAULT: {
            if (storage_linked(w, x, y)) goto core;
            int ox, oy;
            world_origin(w, x, y, &ox, &oy);
            Tile *o = world_tile(w, ox, oy);
            if (o->timer >= MAX_STORAGE) return 0;
            uint16_t *n = &w->storages[o->timer].items[item];
            if (*n >= storage_capacity(t->block)) return 0;
            if (commit) (*n)++;
            return 1;
        }
        case BLOCK_GROUND_FACTORY:
        case BLOCK_AIR_FACTORY: case BLOCK_NAVAL_FACTORY:
        case BLOCK_ADDITIVE_RECONSTRUCTOR:
        case BLOCK_MULTIPLICATIVE_RECONSTRUCTOR:
        case BLOCK_EXPONENTIAL_RECONSTRUCTOR:
        case BLOCK_TETRATIVE_RECONSTRUCTOR:
            return unit_block_accept(w, x, y, item, commit);
        case BLOCK_ADVANCED_LAUNCH_PAD: {
            int ox, oy;
            world_origin(w, x, y, &ox, &oy);
            Tile *o = world_tile(w, ox, oy);
            if (o->timer >= LAUNCH_CAPACITY || (o->timer && o->item != item)) return 0;
            if (commit) { o->item = (uint8_t)item; o->timer++; }
            return 1;
        }
        case BLOCK_INTERPLANETARY_ACCELERATOR:
            return accel_accept(w, x, y, item, commit);
        case BLOCK_INCINERATOR:
            /* Incinerator: burns everything while it has power */
            return graph_of(w, x, y) && psat[graph_of(w, x, y)] > 0;
        case BLOCK_RTG_GENERATOR: {
            /* ConsumeItemRadioactive: thorium and phase fabric */
            if (item != ITEM_THORIUM && item != ITEM_PHASE_FABRIC) return 0;
            int ox, oy;
            world_origin(w, x, y, &ox, &oy);
            Tile *o = world_tile(w, ox, oy);
            uint8_t *n = &o->slot_item[item == ITEM_THORIUM ? 0 : 1];
            if (o->slot_item[0] + o->slot_item[1] >= GENERATOR_CAPACITY) return 0;
            if (commit) (*n)++;
            return 1;
        }
        case BLOCK_PLASTANIUM_CONVEYOR:
            /* StackConveyorBuild.acceptItem(): only a loading dock, not while
             * it cools down, one kind of item, not from its front */
            if (t->timer > STACK_RECHARGE - STACK_ONE || t->progress >= STACK_CAPACITY ||
                (t->progress && t->item != item) || t->rot == DIR_OPPOSITE(dir) ||
                stack_state(w, x, y) != STACK_LOAD)
                return 0;
            if (commit) {
                if (!t->progress) t->aux = 1;   /* poofIn() */
                t->item = (uint8_t)item;
                t->progress++;
            }
            return 1;
        case BLOCK_MASS_DRIVER: {
            /* only while it has a link: items.total() < itemCapacity */
            int ox, oy, lx, ly;
            world_origin(w, x, y, &ox, &oy);
            Tile *o = world_tile(w, ox, oy);
            uint16_t *items = driver_items(w, o);
            if (!items || driver_total(w, o) >= DRIVER_CAPACITY || !driver_link(w, o, ox, oy, &lx, &ly)) return 0;
            if (commit) items[item]++;
            return 1;
        }
        case BLOCK_ARMORED_CONVEYOR:
            /* ArmoredConveyor: from the sides only out of other conveyors */
            if (dir != t->rot) {
                Tile *src = world_tile(w, x - dir_dx[dir], y - dir_dy[dir]);
                if (!src || !block_is_conveyor(src->block)) return 0;
            }
            /* fall through */
        case BLOCK_CONVEYOR:
        case BLOCK_TITANIUM_CONVEYOR:
            return conveyor_accept(t, dir, item, commit);
        case BLOCK_ROUTER:
            if (t->item != ITEM_NONE) return 0;
            if (commit) {
                t->item = (uint8_t)item;
                t->timer = 0;
                t->aux = (uint8_t)DIR_OPPOSITE(dir); /* side it came from */
            }
            return 1;
        case BLOCK_DISTRIBUTOR: {
            /* Router (itemCapacity 1): remembers where the item came from */
            int ox, oy;
            world_origin(w, x, y, &ox, &oy);
            Tile *o = world_tile(w, ox, oy);
            if (o->item != ITEM_NONE) return 0;
            if (commit) {
                o->item = (uint8_t)item;
                o->timer = 0;
                o->aux = (uint8_t)(perimeter_index(ox, oy, 2, x - dir_dx[dir], y - dir_dy[dir]) + 1);
            }
            return 1;
        }
        case BLOCK_OVERDRIVE_DOME:
        case BLOCK_IMPACT_REACTOR: {
            int ox, oy;
            world_origin(w, x, y, &ox, &oy);
            Tile *o = world_tile(w, ox, oy);
            uint8_t *n = t->block == BLOCK_IMPACT_REACTOR ? (item == ITEM_BLAST_COMPOUND ? &o->progress : 0)
                       : item == ITEM_PHASE_FABRIC ? &o->slot_item[0] : item == ITEM_SILICON ? &o->slot_item[1] : 0;
            if (!n || *n >= (t->block == BLOCK_IMPACT_REACTOR ? IMPACT_CAPACITY : DOME_CAPACITY)) return 0;
            if (commit) (*n)++;
            return 1;
        }
        case BLOCK_JUNCTION: {
            /* Junction.acceptItem: there must be a building on the far side */
            Tile *next = world_tile(w, x + dir_dx[dir], y + dir_dy[dir]);
            if (t->slot_item[dir] != ITEM_NONE || !next ||
                next->block == BLOCK_AIR || next->block == BLOCK_ROCK || next->block == BLOCK_SPAWN)
                return 0;
            if (commit) { t->slot_item[dir] = (uint8_t)item; t->slot_time[dir] = 0; }
            return 1;
        }
        case BLOCK_SORTER:
        case BLOCK_INVERTED_SORTER:
            return sorter_accept(w, t, x, y, dir, item, commit, from_sorter);
        case BLOCK_OVERFLOW_GATE:
            return gate_accept(w, t, x, y, dir, item, commit, from_sorter, 0);
        case BLOCK_UNDERFLOW_GATE:
            return gate_accept(w, t, x, y, dir, item, commit, from_sorter, 1);
        case BLOCK_BRIDGE:
        case BLOCK_PHASE_CONVEYOR:
            return bridge_accept(w, t, x, y, dir, item, commit);
        case BLOCK_COMBUSTION_GENERATOR:
            /* ConsumeItemFlammable: flammability >= 0.2 */
            if (item_defs[item].flammability < 20 || t->progress >= GENERATOR_CAPACITY) return 0;
            if (commit) { t->progress++; t->item = (uint8_t)item; }
            return 1;
        case BLOCK_DISASSEMBLER:
        case BLOCK_STEAM_GENERATOR:
        case BLOCK_DIFFERENTIAL_GENERATOR:
        case BLOCK_THORIUM_REACTOR: {
            int ox, oy;
            world_origin(w, x, y, &ox, &oy);
            Tile *o = world_tile(w, ox, oy);
            int cap = GENERATOR_CAPACITY;
            if (t->block == BLOCK_DISASSEMBLER) {
                if (item != ITEM_SCRAP) return 0;
                cap = separator_def(t->block)->capacity;
            } else if (t->block == BLOCK_THORIUM_REACTOR) {
                if (item != ITEM_THORIUM) return 0;
                cap = REACTOR_CAPACITY;
            } else if (t->block == BLOCK_STEAM_GENERATOR) {
                if (item_defs[item].flammability < 20) return 0;
            } else if (item != ITEM_PYRATITE) {
                return 0;
            }
            if (o->progress >= cap) return 0;
            if (commit) { o->progress++; if (t->block == BLOCK_STEAM_GENERATOR) o->item = (uint8_t)item; }
            return 1;
        }
        case BLOCK_SILICON_SMELTER: {
            int ox, oy;
            world_origin(w, x, y, &ox, &oy);
            Tile *o = world_tile(w, ox, oy);
            uint8_t *store = item == ITEM_COAL ? &o->progress : item == ITEM_SAND ? &o->aux : 0;
            if (!store || *store >= SMELTER_CAPACITY) return 0;
            if (commit) (*store)++;
            return 1;
        }
        case BLOCK_GRAPHITE_PRESS: {
            int ox, oy;
            world_origin(w, x, y, &ox, &oy);
            Tile *o = world_tile(w, ox, oy);
            if (item != ITEM_COAL || o->progress >= PRESS_CAPACITY) return 0;
            if (commit) o->progress++;
            return 1;
        }
        default: {
            /* walls, nodes, panels...: most neighbours a dump tries take
             * nothing; one look in a table built once says so */
            static uint8_t takes[BLOCK_COUNT];   /* 0 unknown, 1 no, 2 yes */
            if (!takes[t->block])
                takes[t->block] = crafter_def(t->block) || mend_def(t->block) || turret_def(t->block) ||
                                  t->block == BLOCK_OVERDRIVE_PROJECTOR || t->block == BLOCK_FORCE_PROJECTOR ? 2 : 1;
            if (takes[t->block] == 1) return 0;
            int ox, oy;
            world_origin(w, x, y, &ox, &oy);
            Tile *o = world_tile(w, ox, oy);
            const CrafterDef *c = crafter_def(t->block);
            if (c) {
                for (int i = 0; i < CRAFTER_INPUTS; i++)
                    if (c->in_amount[i] && c->in_item[i] == item) {
                        if (o->slot_item[i] >= c->capacity) return 0;
                        if (commit) o->slot_item[i]++;
                        return 1;
                    }
                return 0;
            }
            /* boost items of menders and projectors (silicon, phase fabric) */
            const MendDef *m = mend_def(t->block);
            ItemId boost = m ? (ItemId)m->boost_item
                         : t->block == BLOCK_OVERDRIVE_PROJECTOR || t->block == BLOCK_FORCE_PROJECTOR ? ITEM_PHASE_FABRIC
                         : ITEM_NONE;
            if (boost != ITEM_NONE) {
                if (item != boost || o->item >= 10) return 0;
                if (commit) o->item++;
                return 1;
            }
            if (turret_def(t->block)) return turret_accept(o, item, commit);
            return 0;
        }
    }
}

static int give(World *w, int x, int y, int dir, ItemId item) {
    return accept_item(w, x, y, dir, item, 1, 0);
}

/* Building.dump(): hand one item to the tiles around a size x size block,
 * round-robin (*rr keeps the position between calls). */
static MDSI_HOT int dump_around(World *w, int x, int y, int size, uint8_t *rr, ItemId item) {
    int sides = 4 * size;
    for (int i = 0; i < sides; i++) {
        int k = (*rr + i) % sides;
        int d = k / size, j = k % size, nx, ny;
        switch (d) {
            case 0:  nx = x + size; ny = y + j;    break; /* right */
            case 1:  nx = x + j;    ny = y - 1;    break; /* up */
            case 2:  nx = x - 1;    ny = y + j;    break; /* left */
            default: nx = x + j;    ny = y + size; break; /* down */
        }
        if (give(w, nx, ny, d, item)) {
            *rr = (uint8_t)((k + 1) % sides);
            return 1;
        }
    }
    return 0;
}


/* ---- liquids ----
 * Building.liquids: one tank per block, in the origin tile (blocks with an
 * input and an output liquid keep the output in the tile of part 1).
 * Amounts are in 1/LIQ_UNIT; capacities in the same units. */

static int tank_cap(int block) { return liquid_capacity(block) * LIQ_UNIT; }

static int two_tanks(int block) {
    const CrafterDef *c = crafter_def(block);
    return c && c->in_liquid && c->out_liquid;
}

/* the tank a block (origin ox,oy) gives its liquid from */
static Tile *out_tank(World *w, Tile *o, int ox, int oy) {
    return two_tanks(o->block) ? world_tile(w, ox + 1, oy) : o;
}

static void tank_add(Tile *t, int liquid, int amount) {
    if (t->liquid != liquid) { t->liquid = (uint8_t)liquid; t->liquid_amount = 0; }
    t->liquid_amount = (uint16_t)(t->liquid_amount + amount);
}

static void tank_take(Tile *t, int amount) {
    t->liquid_amount = (uint16_t)(amount >= t->liquid_amount ? 0 : t->liquid_amount - amount);
    if (!t->liquid_amount) t->liquid = LIQUID_NONE;
}

/* how much of `liquid` a tank holds (none if it holds another one) */
static int tank_has(const Tile *t, int liquid) { return t->liquid == liquid ? t->liquid_amount : 0; }

/* LiquidBridge.acceptLiquid / checkAccept, like the item bridge */
static int liquid_bridge_accepts(World *w, Tile *t, int x, int y, int dir) {
    int from = DIR_OPPOSITE(dir);
    if (bridge_incoming(w, x, y, from, t->block)) return 1;
    return bridge_link_valid(w, t, x, y) && from != t->rot;
}

/* Building.acceptLiquid (after getLiquidDestination: liquid junctions pass
 * it straight on): can the block at (x,y) take `liquid` travelling in
 * direction dir? Gives its tank and capacity (0 = no). A tank holding
 * another liquid only takes a new one when almost empty. */
static int liquid_target(World *w, int x, int y, int dir, int liquid, Tile **tank) {
    for (int hops = 0; hops < 8; hops++) {
        Tile *t = world_tile(w, x, y);
        if (!t || liquid == LIQUID_NONE || (t->flags & TILE_DERELICT)) return 0;
        int b = t->block;
        if (b == BLOCK_LIQUID_JUNCTION) {
            x += dir_dx[dir];
            y += dir_dy[dir];
            continue;
        }
        int cap = tank_cap(b);
        if (!cap) return 0;
        int ox, oy;
        world_origin(w, x, y, &ox, &oy);
        Tile *o = world_tile(w, ox, oy);
        int limit = LIQUID_MIX_LIMIT;
        if (block_is_conduit(b)) {
            if (t->rot == DIR_OPPOSITE(dir)) return 0;   /* not from the tile it points at */
            if (b == BLOCK_PLATED_CONDUIT && t->rot != dir) {
                /* ArmoredConduit: from the sides only out of other conduits */
                Tile *src = world_tile(w, x - dir_dx[dir], y - dir_dy[dir]);
                if (!src || !block_is_conduit(src->block)) return 0;
            }
        } else if (block_is_liquid_bridge(b)) {
            if (!liquid_bridge_accepts(w, t, x, y, dir)) return 0;
        } else {
            switch (b) {
                case BLOCK_LIQUID_ROUTER:
                case BLOCK_LIQUID_CONTAINER:
                case BLOCK_LIQUID_TANK:
                    break;
                case BLOCK_SEPARATOR:
                case BLOCK_DISASSEMBLER:
                    if (liquid != LIQUID_SLAG) return 0;
                    break;
                case BLOCK_THORIUM_REACTOR:
                case BLOCK_IMPACT_REACTOR:
                case BLOCK_EXPONENTIAL_RECONSTRUCTOR:
                case BLOCK_TETRATIVE_RECONSTRUCTOR:
                    if (liquid != LIQUID_CRYOFLUID) return 0;
                    break;
                case BLOCK_REPAIR_TURRET:
                    if (!liquid_defs[liquid].coolant) return 0;
                    break;
                case BLOCK_ADVANCED_LAUNCH_PAD:
                    if (liquid != LIQUID_OIL) return 0;
                    break;
                case BLOCK_LANDING_PAD:
                    if (liquid != LIQUID_WATER) return 0;
                    break;
                case BLOCK_HYPER_PROCESSOR:
                    if (liquid != LIQUID_CRYOFLUID) return 0;
                    break;
                case BLOCK_WAVE:
                case BLOCK_TSUNAMI:
                    /* LiquidTurret: another liquid once less than a shot is left */
                    limit = turret_def(b)->ammo_cost;
                    break;
                default: {
                    const CrafterDef *c = crafter_def(b);
                    const LiquidGeneratorDef *g = liquid_generator_def(b);
                    const TurretDef *td = turret_def(b);
                    if (c) { if (c->in_liquid != liquid) return 0; }
                    else if (g) { if (g->liquid != liquid) return 0; }
                    else if (td && td->coolant) { if (!liquid_defs[liquid].coolant) return 0; }
                    else return 0;   /* pumps and blocks that only give liquids */
                }
            }
        }
        if (o->liquid != liquid && o->liquid_amount >= limit) return 0;
        *tank = o;
        return cap;
    }
    return 0;
}

/* a * b / c, the same as in 64 bits: with both under 2^16 the product fits
 * in 32, and the ARM9's 32-bit division is far cheaper than a 64-bit one */
static inline uint32_t mul_div(uint32_t a, uint32_t b, uint32_t c) {
    return (a | b) < 65536 ? a * b / c : (uint32_t)((uint64_t)a * b / c);
}

/* Building.moveLiquid(): the flow evens out how full the two tanks are,
 * the source's fullness scaled by its pressure */
static int move_liquid(World *w, Tile *src, int src_cap, int pressure, int x, int y, int dir) {
    int liquid = src->liquid, amount = src->liquid_amount;
    if (!liquid || !amount) return 0;
    Tile *dst;
    int dcap = liquid_target(w, x, y, dir, liquid, &dst);
    if (!dcap || dst == src) return 0;
    int have = tank_has(dst, liquid);
    int64_t flow = (int64_t)mul_div((uint32_t)amount, (uint32_t)pressure, 1000) - mul_div((uint32_t)have, (uint32_t)src_cap, (uint32_t)dcap);
    if (flow > src_cap) flow = src_cap;
    if (flow > amount) flow = amount;
    if (flow > dcap - have) flow = dcap - have;
    if (flow <= 0) return 0;
    tank_add(dst, liquid, (int)flow);
    tank_take(src, (int)flow);
    return (int)flow;
}

/* Building.dumpLiquid(liquid, 2): to every block around that is less full,
 * half the difference. out_dir >= 0: only that side. */
static void dump_liquid(World *w, int x, int y, int size, Tile *src, int src_cap, int out_dir) {
    int liquid = src->liquid;
    if (!liquid || !src->liquid_amount) return;
    w->liquids_unlocked[liquid] = 1;
    Tile *seen[4 * MAX_BLOCK_SIZE];
    int nseen = 0, sides = 4 * size, start = (int)(w->tick % (uint32_t)sides);
    for (int i = 0; i < sides && src->liquid_amount; i++) {
        int k = (start + i) % sides;
        int d = k / size, j = k % size, nx, ny;
        if (out_dir >= 0 && d != out_dir) continue;
        switch (d) {
            case 0:  nx = x + size; ny = y + j;    break;
            case 1:  nx = x + j;    ny = y - 1;    break;
            case 2:  nx = x - 1;    ny = y + j;    break;
            default: nx = x + j;    ny = y + size; break;
        }
        Tile *dst;
        int dcap = liquid_target(w, nx, ny, d, liquid, &dst);
        if (!dcap || dst == src) continue;
        int dup = 0;
        for (int s = 0; s < nseen; s++) dup |= seen[s] == dst;
        if (dup) continue;
        seen[nseen++] = dst;
        int64_t have = tank_has(dst, liquid), amount = src->liquid_amount;
        if (have * src_cap >= amount * dcap) continue;    /* ofract >= fract */
        int64_t flow = (amount - mul_div((uint32_t)have, (uint32_t)src_cap, (uint32_t)dcap)) / 2;
        if (flow > dcap - have) flow = dcap - have;
        if (flow <= 0) continue;
        tank_add(dst, liquid, (int)flow);
        tank_take(src, (int)flow);
    }
}

/* Conveyor (Conveyor.java): the items on a tile are in slot_item /
 * slot_time (position, CONVEYOR_ONE = the front edge), from the back one
 * to the front one; aux is how many. `item` and `progress` show the front
 * one (what the rest of the game and older saves know: an item there and
 * no count is taken in as the only one). */
static void conveyor_sync(Tile *t) {
    int n = t->aux;
    t->item = n ? t->slot_item[n - 1] : ITEM_NONE;
    t->progress = n ? (uint8_t)(t->slot_time[n - 1] * PROGRESS_MAX / CONVEYOR_ONE) : 0;
}

static void conveyor_adopt(Tile *t) {
    if (t->aux || t->item == ITEM_NONE) return;
    t->slot_item[0] = t->item;
    t->slot_time[0] = (uint8_t)(t->progress * CONVEYOR_ONE / PROGRESS_MAX);
    t->aux = 1;
}

int world_conveyor_items(const Tile *t, uint8_t *items, uint8_t *pos) {
    if (!t->aux && t->item != ITEM_NONE) {
        items[0] = t->item;
        pos[0] = (uint8_t)(t->progress * CONVEYOR_ONE / PROGRESS_MAX);
        return 1;
    }
    int n = t->aux > CONVEYOR_CAPACITY ? CONVEYOR_CAPACITY : t->aux;
    for (int i = 0; i < n; i++) { items[i] = t->slot_item[i]; pos[i] = t->slot_time[i]; }
    return n;
}

static void conveyor_update(World *w, Tile *t, int x, int y) {
    conveyor_adopt(t);
    int n = t->aux;
    if (!n) return;
    int speed = t->block == BLOCK_CONVEYOR ? CONVEYOR_SPEED : TITANIUM_CONVEYOR_SPEED;
    /* the front one first: each stops itemSpace behind the one ahead */
    for (int i = n - 1; i >= 0; i--) {
        int limit = i == n - 1 ? CONVEYOR_ONE : t->slot_time[i + 1] - CONVEYOR_SPACE;
        int p = t->slot_time[i], move = limit - p;
        if (move > speed) move = speed;
        if (move > 0) t->slot_time[i] = (uint8_t)(p + move);
    }
    if (t->slot_time[n - 1] >= CONVEYOR_ONE &&
        give(w, x + dir_dx[t->rot], y + dir_dy[t->rot], t->rot, (ItemId)t->slot_item[n - 1])) {
        t->slot_item[n - 1] = ITEM_NONE;
        t->aux = (uint8_t)(n - 1);
    }
    conveyor_sync(t);
}

/* ConveyorBuild.acceptItem / handleItem: from behind at the back edge
 * while the last item is itemSpace in; from a side at the middle while
 * every item is past 0.7 */
static int conveyor_accept(Tile *t, int dir, ItemId item, int commit) {
    if (t->rot == DIR_OPPOSITE(dir)) return 0;   /* not from the tile it points at */
    conveyor_adopt(t);
    int n = t->aux, back = dir == t->rot;
    if (n >= CONVEYOR_CAPACITY) return 0;
    if (n && t->slot_time[0] < (back ? CONVEYOR_SPACE : CONVEYOR_ONE * 7 / 10 + 1)) return 0;
    if (commit) {
        for (int i = n; i > 0; i--) {
            t->slot_item[i] = t->slot_item[i - 1];
            t->slot_time[i] = t->slot_time[i - 1];
        }
        t->slot_item[0] = (uint8_t)item;
        t->slot_time[0] = back ? 0 : CONVEYOR_ONE / 2;
        t->aux = (uint8_t)(n + 1);
        conveyor_sync(t);
    }
    return 1;
}

static void router_update(World *w, Tile *t, int x, int y) {
    if (t->item == ITEM_NONE) return;
    if (t->timer < ROUTER_DELAY) { t->timer++; return; }
    for (int i = 0; i < 4; i++) {
        int d = (t->rot + i) & 3;
        if (d == t->aux) continue; /* do not send it back */
        if (give(w, x + dir_dx[d], y + dir_dy[d], d, (ItemId)t->item)) {
            t->item = ITEM_NONE;
            t->rot = (uint8_t)((d + 1) & 3);
            return;
        }
    }
}

/* Router (the distributor, 2x2): the same, round the blocks around it,
 * never back into the block the item came from */
static void distributor_update(World *w, Tile *t, int x, int y) {
    if (t->item == ITEM_NONE) return;
    if (t->timer < ROUTER_DELAY) { t->timer++; return; }
    int size = block_defs[t->block].size, sides = 4 * size;
    int fx = -1, fy = -1;   /* the origin of the block it came from */
    if (t->aux) {
        int sx, sy;
        perimeter_pos(x, y, size, t->aux - 1, &sx, &sy);
        if (world_tile(w, sx, sy)) world_origin(w, sx, sy, &fx, &fy);
    }
    for (int i = 0; i < sides; i++) {
        int k = (t->rot + i) % sides, nx, ny, ox, oy;
        perimeter_pos(x, y, size, k, &nx, &ny);
        if (!world_tile(w, nx, ny)) continue;
        world_origin(w, nx, ny, &ox, &oy);
        if (ox == fx && oy == fy) continue;
        if (give(w, nx, ny, k / size, (ItemId)t->item)) {
            t->item = ITEM_NONE;
            t->rot = (uint8_t)((k + 1) % sides);
            return;
        }
    }
}

/* Junction: items keep their direction and cross after a short delay. */
static void junction_update(World *w, Tile *t, int x, int y) {
    for (int d = 0; d < 4; d++) {
        if (t->slot_item[d] == ITEM_NONE) continue;
        if (t->slot_time[d] < JUNCTION_DELAY) { t->slot_time[d]++; continue; }
        if (give(w, x + dir_dx[d], y + dir_dy[d], d, (ItemId)t->slot_item[d]))
            t->slot_item[d] = ITEM_NONE;
    }
}

/* Drill.updateTile(): progress grows by the number of ore tiles under the
 * drill; every getDrillTime() units one item is mined, up to itemCapacity. */
static int power_use(World *w, int x, int y, int amount);

/* OverdriveProjector: extra speed of each tile in % (0 = none), worked
 * out every BOOST_SCAN ticks; force projectors are listed at the same time */
#define BOOST_SCAN 30
#define MAX_SHIELDS 64   /* force projectors (beyond: no shield) */
static uint8_t *boost_map;        /* [WORLD_W * WORLD_H], made by scan_projectors */
static int32_t shields[MAX_SHIELDS];
static int shield_count;

int world_boost(const World *w, int x, int y) {
    (void)w;
    if (x < 0 || y < 0 || x >= WORLD_W || y >= WORLD_H || !boost_map) return 100;
    return 100 + boost_map[y * WORLD_W + x];
}

/* Building.dumpTime: drills and crafters hand on their output once every
 * 5 ticks, like the original (they tried every tick: a full drill with
 * nowhere to put it asked all its neighbours 60 times a second). With
 * `dt` ticks at once, when one of them is a dump tick. */
#define DUMP_TIME 5
static inline int dump_turn(const World *w, int x, int y, int dt) {
    return (w->tick + (uint32_t)(x + y)) % DUMP_TIME < (uint32_t)dt;
}

/* `dt`: the ticks this update stands for (2 in a big base: see half_rate) */
static void drill_update(World *w, Tile *t, int x, int y, int dt) {
    ItemId drop = (ItemId)t->item;
    if (drop == ITEM_NONE) return;
    const DrillDef *d = drill_def(t->block);
    uint32_t delay = drill_delay_for(t->block, drop);
    int cap = d->capacity ? d->capacity : DRILL_CAPACITY;
    if (t->progress < cap) {
        uint32_t timer = t->timer;
        if (d->power) {
            /* the laser drill: progress x100, slowed down by its power */
            int sat = power_use(w, x, y, d->power) * world_boost(w, x, y) / 100;
            timer += (uint32_t)(t->aux * sat * dt);
            delay *= 100;
        } else {
            timer += (uint32_t)(t->aux * world_boost(w, x, y) / 100 * dt);
        }
        while (timer >= delay && t->progress < cap) {
            timer -= delay;
            t->progress++;
        }
        if (timer > 0xffff) timer = 0xffff;
        t->timer = (uint16_t)timer;
    }
    if (t->progress > 0 && dump_turn(w, x, y, dt) && dump_around(w, x, y, block_defs[t->block].size, &t->rot, drop))
        t->progress--;
}

/* the tick a drill sits out: it still asks for its power */
static void drill_rest(World *w, Tile *t, int x, int y) {
    const DrillDef *d = drill_def(t->block);
    if (d->power && t->item != ITEM_NONE && t->progress < (d->capacity ? d->capacity : DRILL_CAPACITY))
        power_use(w, x, y, d->power);
}

/* GenericCrafter: inputs in slot_item[0..3], output in `item`, timer =
 * progress x100. A liquid input must be there, a liquid output must not
 * be full (shouldConsume). The oil extractor (Fracker) keeps the oil of
 * the floor under it (x100) in aux. */
static int crafter_can_craft(const World *w, int x, int y) {
    const Tile *t = world_tile_c(w, x, y);
    const CrafterDef *c = crafter_def(t->block);
    for (int i = 0; i < CRAFTER_INPUTS; i++)
        if (t->slot_item[i] < c->in_amount[i]) return 0;
    if (c->in_liquid && !tank_has(t, c->in_liquid)) return 0;
    if (c->out_liquid) {
        const Tile *out = two_tanks(t->block) ? world_tile_c(w, x + 1, y) : t;
        if (tank_has(out, c->out_liquid) >= tank_cap(t->block)) return 0;
    }
    if (c->oil_floor && !t->aux) return 0;
    return t->item + c->out_amount <= c->capacity;
}

/* the liquid of `rate` per second over this tick and the dt - 1 before */
static int liquid_over(int rate, uint32_t tick, int dt) {
    return liquid_per_tick(rate, tick) + (dt > 1 ? liquid_per_tick(rate, tick - 1) : 0);
}

static void crafter_update(World *w, Tile *t, int x, int y, int dt) {
    const CrafterDef *c = crafter_def(t->block);
    int size = block_defs[t->block].size;
    Tile *out = out_tank(w, t, x, y);
    if (crafter_can_craft(w, x, y)) {
        int sat = power_use(w, x, y, c->power) * world_boost(w, x, y) / 100;
        if (c->oil_floor) sat = sat * t->aux / 100;
        if (c->in_liquid) {
            /* not enough liquid this tick: it works as much as it can */
            int need = liquid_over(c->in_rate, w->tick, dt) * sat / 100, have = tank_has(t, c->in_liquid);
            if (need > have) { sat = need ? sat * have / need : sat; need = have; }
            tank_take(t, need);
        }
        if (c->out_liquid) {
            int made = liquid_over(c->out_rate, w->tick, dt) * sat / 100, room = tank_cap(t->block) - tank_has(out, c->out_liquid);
            tank_add(out, c->out_liquid, made < room ? made : room);
        }
        t->timer = (uint16_t)(t->timer + sat * dt);
        if (t->timer >= c->craft_time * 100) {
            t->timer = 0;
            for (int i = 0; i < CRAFTER_INPUTS; i++) t->slot_item[i] = (uint8_t)(t->slot_item[i] - c->in_amount[i]);
            t->item = (uint8_t)(t->item + c->out_amount);
        }
    }
    if (t->item > 0 && dump_turn(w, x, y, dt) && dump_around(w, x, y, size, &t->rot, (ItemId)c->out_item))
        t->item--;
    if (c->out_liquid)
        for (int k = 0; k < dt; k++) dump_liquid(w, x, y, size, out, tank_cap(t->block), -1);
}

static void crafter_rest(World *w, Tile *t, int x, int y) {
    const CrafterDef *c = crafter_def(t->block);
    if (c->power && crafter_can_craft(w, x, y)) power_use(w, x, y, c->power);
}

/* GenericCrafter (graphite press): 2 coal -> 1 graphite every 90 ticks. */
static void press_update(World *w, Tile *t, int x, int y, int dt) {
    for (int k = 0; k < dt; k++)
        if (t->progress >= PRESS_COAL_USE && t->aux < PRESS_CAPACITY) {
            if (++t->timer >= PRESS_CRAFT_TIME) {
                t->timer = 0;
                t->progress -= PRESS_COAL_USE;
                t->aux++;
            }
        }
    if (t->aux > 0 && dump_turn(w, x, y, dt) &&
        dump_around(w, x, y, block_defs[BLOCK_GRAPHITE_PRESS].size, &t->rot, ITEM_GRAPHITE))
        t->aux--;
}

/* BufferedItemBridge.updateTransport(): an item leaves the buffer once it
 * has spent BRIDGE_TIME ticks inside, at most one every 4 ticks. An
 * unlinked bridge (the end of a chain) dumps its items around instead,
 * except back towards the bridges that feed it. */
static void bridge_update(World *w, Tile *t, int x, int y) {
    BridgeBuffer *b = bridge_buf(w, t);
    if (!b) return;
    int phase = t->block == BLOCK_PHASE_CONVEYOR;
    int linked = bridge_link_valid(w, t, x, y);
    if (phase && linked) {
        /* ItemBridge: uses power while linked; one item every
         * transportTime ticks, slower with less power */
        int sat = power_use(w, x, y, PHASE_CONVEYOR_POWER) * world_boost(w, x, y) / 100;
        int acc = t->slot_time[1] + sat;
        t->slot_time[1] = (uint8_t)(acc > 255 ? 255 : acc);
    }
    if (b->count == 0) return;
    ItemId item = (ItemId)b->items[b->head];
    int sent = 0;
    if (phase && linked) {
        if (t->slot_time[1] >= PHASE_TRANSPORT_TIME * 100) {
            int lx = x + dir_dx[t->rot] * t->aux, ly = y + dir_dy[t->rot] * t->aux;
            sent = give(w, lx, ly, t->rot, item);
            if (sent) t->slot_time[1] = (uint8_t)(t->slot_time[1] - PHASE_TRANSPORT_TIME * 100);
        }
    } else if (linked) {
        if ((uint16_t)(w->tick - b->enter[b->head]) >= BRIDGE_TIME && (w->tick % BRIDGE_MOVE_TIME) == 0) {
            int lx = x + dir_dx[t->rot] * t->aux, ly = y + dir_dy[t->rot] * t->aux;
            sent = give(w, lx, ly, t->rot, item);
        }
    } else {
        for (int i = 0; i < 4 && !sent; i++) {
            int d = (t->slot_item[0] + i) & 3;
            if (bridge_incoming(w, x, y, d, t->block)) continue;
            if (give(w, x + dir_dx[d], y + dir_dy[d], d, item)) {
                sent = 1;
                t->slot_item[0] = (uint8_t)((d + 1) & 3);
            }
        }
    }
    if (sent) {
        b->head = (uint8_t)((b->head + 1) % BRIDGE_BUFFER);
        b->count--;
    }
}

int world_bridge_link(const World *w, int x, int y, int *lx, int *ly) {
    const Tile *t = world_tile_c(w, x, y);
    if (!t || (!block_is_item_bridge(t->block) && !block_is_liquid_bridge(t->block)) || t->aux == 0) return 0;
    *lx = x + dir_dx[t->rot] * t->aux;
    *ly = y + dir_dy[t->rot] * t->aux;
    const Tile *o = world_tile_c(w, *lx, *ly);
    return o && o->block == t->block;
}

int world_bridge_items(const World *w, int x, int y) {
    const Tile *t = world_tile_c(w, x, y);
    if (!t || !block_is_item_bridge(t->block) || t->timer >= MAX_BRIDGES) return 0;
    return w->bridges[t->timer].count;
}

/* ---- plastanium conveyor and mass driver: update ---- */

/* StackConveyorBuild.updateTile(): the stack is reeled in, then a full
 * loading dock (or any other) passes it all to an empty one in front, and
 * the last one hands it out like a router */
static void stack_update(World *w, Tile *t, int x, int y) {
    if (t->timer) {
        int dec = STACK_SPEED * world_boost(w, x, y) / 100;
        t->timer = (uint16_t)(t->timer > dec ? t->timer - dec : 0);
    }
    if (!t->aux || t->timer) return;
    if (!t->progress) { t->aux = 0; t->item = ITEM_NONE; return; }
    int state = stack_state(w, x, y), rot = t->rot & 3;
    if (state == STACK_UNLOAD) {
        while (t->progress && dump_around(w, x, y, 1, &t->slot_item[0], (ItemId)t->item)) t->progress--;
        if (!t->progress) { t->item = ITEM_NONE; t->aux = 0; }   /* poofOut() */
    } else if (state != STACK_LOAD || t->progress >= STACK_CAPACITY) {
        Tile *f = world_tile(w, x + dir_dx[rot], y + dir_dy[rot]);
        if (is_stack(f) && !f->aux) {
            f->item = t->item;
            f->progress = t->progress;
            f->aux = (uint8_t)(2 + DIR_OPPOSITE(rot));
            f->timer = STACK_ONE;
            t->item = ITEM_NONE;
            t->progress = 0;
            t->aux = 0;
            t->timer = STACK_RECHARGE;
        }
    }
}

static int driver_sat(World *w, int x, int y) {
    int g = graph_of(w, x, y);
    return g ? psat[g] : 0;
}

/* angle from the driver at (x,y) to the one at (tx,ty), 65536 a turn */
static uint16_t driver_angle(int x, int y, int tx, int ty) {
    return (uint16_t)((trig_atan2(y - ty, tx - x) & 255) << 8);
}

static uint16_t driver_turn(uint16_t cur, uint16_t target, int speed) {
    int diff = (int16_t)(uint16_t)(target - cur);
    if (diff > speed) diff = speed;
    if (diff < -speed) diff = -speed;
    return (uint16_t)(cur + diff);
}

static int driver_near(uint16_t a, uint16_t b) {
    int diff = (int16_t)(uint16_t)(a - b);
    return diff <= DRIVER_NEAR && diff >= -DRIVER_NEAR;
}

/* waitingShooters (the first two) of the driver o at (ox, oy):
 * slot_item[2 + k] = REL(x - ox), slot_time[2 + k] = REL(y - oy) */
static void driver_unqueue(Tile *o, int k) {
    if (k == 0) { o->slot_item[2] = o->slot_item[3]; o->slot_time[2] = o->slot_time[3]; }
    o->slot_item[3] = 0;
    o->slot_time[3] = 0;
    if (!o->slot_item[2]) o->slot_time[2] = 0;
}

static void driver_unqueue_at(Tile *o, int ox, int oy, int x, int y) {
    for (int k = 1; k >= 0; k--)
        if (o->slot_item[2 + k] == REL(x - ox) && o->slot_time[2 + k] == REL(y - oy)) driver_unqueue(o, k);
}

static void driver_queue(Tile *o, int ox, int oy, int x, int y) {
    for (int k = 0; k < 2; k++) {
        if (o->slot_item[2 + k] == REL(x - ox) && o->slot_time[2 + k] == REL(y - oy)) return;
        if (!o->slot_item[2 + k]) {
            o->slot_item[2 + k] = REL(x - ox);
            o->slot_time[2 + k] = REL(y - oy);
            return;
        }
    }
}

/* MassDriverBuild.shooterValid() */
static int driver_shooter_valid(World *w, int x, int y, int sx, int sy) {
    Tile *s = driver_at(w, sx, sy);
    return s && s->slot_item[0] == REL(x - sx) && s->slot_item[1] == REL(y - sy) && driver_sat(w, sx, sy) > 0 &&
           driver_in_range(x, y, sx, sy);
}

/* Building.dump(): one item to the next building around that takes one,
 * trying the items in content order */
static void driver_dump(World *w, Tile *o, int x, int y, uint16_t *items) {
    for (int i = 0; i < 12; i++) {
        int k = (o->slot_time[0] + i) % 12, nx, ny;
        perimeter_pos(x, y, 3, k, &nx, &ny);
        for (int item = 1; item < ITEM_COUNT; item++) {
            if (!items[item] || !give(w, nx, ny, k / 3, (ItemId)item)) continue;
            items[item]--;
            o->slot_time[0] = (uint8_t)((k + 1) % 12);
            return;
        }
    }
}

/* MassDriverBuild.fire(): up to itemCapacity items in one bolt */
static void driver_fire(World *w, Tile *o, int x, int y, int lx, int ly) {
    int slot = -1, bi = -1;
    for (int i = 0; i < MAX_DRIVER_SHOTS && slot < 0; i++)
        if (!w->shots[i].used) slot = i;
    for (int i = 0; i < MAX_BULLETS && bi < 0; i++)
        if (!w->bullets[i].alive) bi = i;
    if (slot < 0) return;
    o->progress = DRIVER_RELOAD;
    o->rot = 0;
    DriverShot *s = &w->shots[slot];
    memset(s, 0, sizeof(*s));
    s->used = 1;
    s->fx = (int16_t)x; s->fy = (int16_t)y; s->tx = (int16_t)lx; s->ty = (int16_t)ly;
    uint16_t *items = driver_items(w, o);
    int total = 0;
    for (int i = 1; i < ITEM_COUNT; i++) {
        int n = items[i] < DRIVER_CAPACITY - total ? items[i] : DRIVER_CAPACITY - total;
        s->items[i] = (uint8_t)n;
        items[i] = (uint16_t)(items[i] - n);
        total += n;
    }
    int32_t cx = x * SUB_PER_TILE + 3 * SUB_PER_TILE / 2, cy = y * SUB_PER_TILE + 3 * SUB_PER_TILE / 2;
    int32_t dx = (lx - x) * SUB_PER_TILE, dy = (ly - y) * SUB_PER_TILE;
    int32_t len = ilen(dx, dy);
    if (len < 1) len = 1;
    /* timeToArrive = min(bulletLifetime, dst / bulletSpeed) */
    int arrive = len / DRIVER_BOLT_SPEED;
    s->arrive = (uint8_t)(arrive > DRIVER_BOLT_LIFE ? DRIVER_BOLT_LIFE : arrive < 1 ? 1 : arrive);
    s->bullet = SHOT_NO_BULLET;
    if (bi >= 0) {
        Bullet *b = &w->bullets[bi];
        memset(b, 0, sizeof(*b));
        b->alive = 1;
        b->type = BULLET_DRIVER;
        b->team = TEAM_SHARDED;
        b->life = DRIVER_BOLT_LIFE;
        b->x = cx + dx * DRIVER_TRANSLATION / len;
        b->y = cy + dy * DRIVER_TRANSLATION / len;
        b->vx = dx * DRIVER_BOLT_SPEED / len;
        b->vy = dy * DRIVER_BOLT_SPEED / len;
        b->aim_x = b->aim_y = -1;
        b->pad = (uint8_t)(slot + 1);
        s->bullet = (uint8_t)bi;
    }
    /* shootSound: the plain shot sound here */
    world_emit(EV_SHOOT, cx + dx * DRIVER_TRANSLATION / len, cy + dy * DRIVER_TRANSLATION / len, UNIT_TYPE_COUNT + 1, 0);
}

/* MassDriverBuild.updateTile() */
static void driver_update(World *w, Tile *o, int x, int y) {
    uint16_t *items = driver_items(w, o);
    if (!items) return;
    int lx = 0, ly = 0, has_link = driver_link(w, o, x, y, &lx, &ly);
    int eff = power_use(w, x, y, DRIVER_POWER);
    if (o->progress) {
        /* reloadCounter -= edelta() / reload */
        int acc = o->rot + eff * world_boost(w, x, y) / 100;
        while (acc >= 100 && o->progress) { o->progress--; acc -= 100; }
        o->rot = (uint8_t)(o->progress ? acc : 0);
    }
    if (o->slot_item[2] && !driver_shooter_valid(w, x, y, x + o->slot_item[2] - 128, y + o->slot_time[2] - 128))
        driver_unqueue(o, 0);
    int space = DRIVER_CAPACITY - driver_total(w, o);
    if (o->aux == DRIVER_IDLE) {
        if (o->slot_item[2] && space >= DRIVER_MIN) o->aux = DRIVER_ACCEPTING;
        else if (has_link) o->aux = DRIVER_SHOOTING;
    }
    if (o->aux == DRIVER_IDLE || o->aux == DRIVER_ACCEPTING) driver_dump(w, o, x, y, items);
    if (eff <= 0) return;
    int speed = DRIVER_ROTATE_SPEED * eff / 100;
    space = DRIVER_CAPACITY - driver_total(w, o);
    if (o->aux == DRIVER_ACCEPTING) {
        if (!o->slot_item[2] || space < DRIVER_MIN) { o->aux = DRIVER_IDLE; return; }
        o->liquid_amount = driver_turn(o->liquid_amount, driver_angle(x, y, x + o->slot_item[2] - 128, y + o->slot_time[2] - 128), speed);
    } else if (o->aux == DRIVER_SHOOTING) {
        if (!has_link || (o->slot_item[2] && space >= DRIVER_MIN)) { o->aux = DRIVER_IDLE; return; }
        Tile *l = driver_at(w, lx, ly);
        uint16_t target = driver_angle(x, y, lx, ly);
        if (DRIVER_CAPACITY - space >= DRIVER_MIN && DRIVER_CAPACITY - driver_total(w, l) >= DRIVER_MIN) {
            driver_queue(l, lx, ly, x, y);
            if (!o->progress) {
                o->liquid_amount = driver_turn(o->liquid_amount, target, speed);
                if (l->slot_item[2] == REL(x - lx) && l->slot_time[2] == REL(y - ly) && l->aux == DRIVER_ACCEPTING &&
                    driver_near(o->liquid_amount, target) && driver_near(l->liquid_amount, (uint16_t)(target + 32768))) {
                    driver_fire(w, o, x, y, lx, ly);
                    o->aux = DRIVER_IDLE;
                }
            }
        }
    }
}

/* MassDriverBolt.update(): the bolt reaches its target (handlePayload);
 * the target waits for it until timeToArrive */
static void shots_update(World *w) {
    for (int i = 0; i < MAX_DRIVER_SHOTS; i++) {
        DriverShot *s = &w->shots[i];
        if (!s->used) continue;
        if (s->bullet != SHOT_NO_BULLET) {
            Bullet *b = &w->bullets[s->bullet];
            Tile *to = driver_at(w, s->tx, s->ty);
            if (!b->alive || b->type != BULLET_DRIVER || b->pad != i + 1) {
                s->bullet = SHOT_NO_BULLET;   /* it hit a unit or flew off: the items are lost */
            } else if (to) {
                int32_t half = 3 * SUB_PER_TILE / 2;
                int32_t fx = s->fx * SUB_PER_TILE + half, fy = s->fy * SUB_PER_TILE + half;
                int32_t tx = s->tx * SUB_PER_TILE + half, ty = s->ty * SUB_PER_TILE + half;
                int32_t base = ilen(tx - fx, ty - fy);
                int32_t d1 = ilen(b->x - fx, b->y - fy);
                int32_t d2 = ilen(b->x - tx, b->y - ty);
                int32_t off = d1 + d2 - base;
                if (d1 > base || (off < WU(4) && off > -WU(4) && d2 <= DRIVER_HIT_DST)) {
                    uint16_t *items = driver_items(w, to);
                    int total = driver_total(w, to);
                    for (int k = 1; items && k < ITEM_COUNT && total < 2 * DRIVER_CAPACITY; k++) {
                        int n = s->items[k] < 2 * DRIVER_CAPACITY - total ? s->items[k] : 2 * DRIVER_CAPACITY - total;
                        items[k] = (uint16_t)(items[k] + n);
                        total += n;
                    }
                    to->progress = DRIVER_RELOAD;
                    to->rot = 0;
                    world_emit(EV_HIT, tx, ty, 1, 0);
                    b->alive = 0;
                    s->bullet = SHOT_NO_BULLET;
                }
            }
        }
        if (s->arrive && --s->arrive == 0) {
            Tile *to = driver_at(w, s->tx, s->ty);
            if (to) {
                driver_unqueue_at(to, s->tx, s->ty, s->fx, s->fy);
                to->aux = DRIVER_IDLE;
            }
        }
        if (s->bullet == SHOT_NO_BULLET && !s->arrive) s->used = 0;
    }
}

/* ---- power ---- */

/* union-find over origin tiles, used only while rebuilding the graphs */
/* Union-find over tile indices. Each entry carries the pass it was set in
 * (pass << 16 | parent): an entry of an older pass counts as its own root,
 * so a pass needs no clearing of 256 KB first. */
static uint32_t *uf_parent;   /* [WORLD_W * WORLD_H] */
static uint32_t uf_pass;      /* 1..0xffff */

static inline int uf_get(int i) {
    uint32_t v = uf_parent[i];
    return (v >> 16) == uf_pass ? (int)(v & 0xffff) : i;
}
static inline void uf_set(int i, int parent) { uf_parent[i] = uf_pass << 16 | (uint32_t)parent; }

static void uf_new_pass(void) {
    world_table((void **)&uf_parent, WORLD_W * WORLD_H * sizeof(*uf_parent));
    if (++uf_pass > 0xffff) {
        memset(uf_parent, 0, WORLD_W * WORLD_H * sizeof(*uf_parent));
        uf_pass = 1;
    }
}

static int uf_find(int i) {
    int p;
    while ((p = uf_get(i)) != i) {
        int gp = uf_get(p);
        uf_set(i, gp);
        i = gp;
    }
    return i;
}

static void uf_union(int a, int b) {
    a = uf_find(a);
    b = uf_find(b);
    if (a != b) uf_set(a > b ? a : b, a < b ? a : b);
}

static int origin_index(World *w, int x, int y) {
    int ox, oy;
    world_origin(w, x, y, &ox, &oy);
    return oy * WORLD_W + ox;
}

/* PowerNode.overlaps(): the laser circle around the node touches the
 * building's square. Half-tile units. */
static int node_reaches(int nx, int ny, int nsize, int range, int ox, int oy, int size) {
    int cx = 2 * nx + nsize, cy = 2 * ny + nsize;
    int px = cx < 2 * ox ? 2 * ox : cx > 2 * (ox + size) ? 2 * (ox + size) : cx;
    int py = cy < 2 * oy ? 2 * oy : cy > 2 * (oy + size) ? 2 * (oy + size) : cy;
    int r = 2 * range + nsize - 1;
    return (px - cx) * (px - cx) + (py - cy) * (py - cy) <= r * r;
}

/* PowerGraph: buildings that touch are connected (connectedPower), and each
 * node links to the closest NODE_MAX_LINKS power buildings in laser range
 * (the original links them when the node is placed). Goes through the
 * list of buildings (blist), not the 65536 tiles of the map: it runs each
 * time a power building is placed or destroyed. The abandoned buildings
 * are of no team: never in a graph. */
static int32_t *blist;          /* [WORLD_W * WORLD_H] */
static int bcount;

static int power_tile(const World *w, int x, int y) {
    const Tile *t = world_tile_c(w, x, y);
    return t && is_power_block(t->block) && !(t->flags & TILE_DERELICT);
}

/* The graphs are made again a part at a time (POWER_BUDGET tiles looked
 * at per tick, like the enemies' paths), so placing a power block in a big
 * base does not stop the game for a few frames; meanwhile the old graphs
 * stay. A small base is done within the tick. After a load or a new map
 * (power_stale) it is done whole at once. */
#ifndef POWER_BUDGET
#define POWER_BUDGET 5000
#endif
static uint16_t *pr_list, *pr_done;   /* this pass's power buildings; the last pass's */
static int pr_count, pr_k, pr_done_count, pr_running;

/* one building: joined to what touches it and, a node, to what it reaches;
 * returns the tiles looked at */
static int power_join(World *w, int i) {
    int x = i % WORLD_W, y = i / WORLD_W, work = 0;
    const Tile *t = &w->tiles[i];
    if (!is_power_block(t->block)) return 1;   /* taken down since */
    int nsize = block_defs[t->block].size;
    work += 4 * nsize + 1;
    /* touching neighbours: the tiles around it */
    for (int j = 0; j < nsize; j++) {
        const int nx[4] = { x + nsize, x - 1, x + j, x + j }, ny[4] = { y + j, y + j, y + nsize, y - 1 };
        for (int d = 0; d < 4; d++)
            if (power_tile(w, nx[d], ny[d])) uf_union(i, origin_index(w, nx[d], ny[d]));
    }
    const NodeDef *nd = node_def(t->block);
    if (!nd) return work;
    /* laser links: rings of growing distance, closest first */
    int links = 0;
    for (int r = 1; r <= nd->range + 3 && links < nd->links; r++)
        for (int dy = -r; dy <= r + nsize - 1 && links < nd->links; dy++) {
            /* ring only: the rows in between have just their two ends
             * (going through the whole square, a rebuild in a big base
             * cost several frames on the DS) */
            int edge = dy == -r || dy == r + nsize - 1, step = edge ? 1 : 2 * r + nsize - 1;
            for (int dx = -r; dx <= r + nsize - 1 && links < nd->links; dx += step) {
                work++;
                Tile *o = world_tile(w, x + dx, y + dy);
                if (!o || o->part != 0 || !power_tile(w, x + dx, y + dy)) continue;
                int size = block_defs[o->block].size;
                if (!node_reaches(x, y, nsize, nd->range, x + dx, y + dy, size)) continue;
                uf_union(i, (y + dy) * WORLD_W + x + dx);
                links++;
            }
        }
    return work;
}

static void power_start(World *w) {
    world_table((void **)&pr_list, WORLD_W * WORLD_H * sizeof(*pr_list));
    world_table((void **)&pr_done, WORLD_W * WORLD_H * sizeof(*pr_done));
    world_table((void **)&pgraph, WORLD_W * WORLD_H * sizeof(*pgraph));
    uf_new_pass();
    pr_count = 0;
    for (int k = 0; k < bcount; k++)
        if (is_power_block(w->tiles[blist[k]].block)) pr_list[pr_count++] = (uint16_t)blist[k];
    pr_k = 0;
    pr_running = 1;
    w->power_dirty = 0;
    power_stale = 0;
}

/* number the graphs, in the map's order, in place of the old ones */
static void power_finish(void) {
    static uint16_t *root_id;
    world_table((void **)&root_id, WORLD_W * WORLD_H * sizeof(*root_id));
    for (int k = 0; k < pr_done_count; k++) pgraph[pr_done[k]] = 0;
    for (int k = 0; k < pr_count; k++) root_id[uf_find(pr_list[k])] = 0;
    int next = 1;
    for (int k = 0; k < pr_count; k++) {
        int i = pr_list[k], r = uf_find(i);
        if (!root_id[r] && next <= MAX_POWER_GRAPHS) root_id[r] = (uint16_t)next++;
        pgraph[i] = root_id[r];
    }
    pgraphs = next - 1;
    uint16_t *l = pr_done;
    pr_done = pr_list;
    pr_list = l;
    pr_done_count = pr_count;
    pr_running = 0;
}

static void power_step(World *w, int budget) {
    while (pr_k < pr_count && budget > 0) budget -= power_join(w, pr_list[pr_k++]);
    if (pr_k == pr_count) power_finish();
}

/* called each tick, after the list of buildings is made */
static void power_rebuild(World *w) {
    if (power_stale) {   /* a new world: whole, now */
        power_start(w);
        power_step(w, INT32_MAX);
        return;
    }
    /* changed while a pass runs: that one ends first (buildings it knows
     * nothing of are in no graph until the next) */
    if (w->power_dirty && !pr_running) power_start(w);
    if (pr_running) power_step(w, POWER_BUDGET);
}

/* this tick's production and demand of each graph (hundredths per tick) */
/* [MAX_POWER_GRAPHS + 1] each, on the heap (the DS-mode binary has no
 * room left for them); made by world_update before the first use */
static uint32_t *power_made, *power_needed;

static int graph_of(World *w, int x, int y) { (void)w; return pgraph_at(y * WORLD_W + x); }

/* ConsumeGenerator burning a flammable item: 1 item per 120 ticks gives
 * powerProduction * flammability while it burns. */
static void generator_update(World *w, Tile *t, int x, int y) {
    if (t->timer == 0 && t->progress > 0) {
        t->progress--;
        t->slot_item[0] = (uint8_t)item_defs[t->item].flammability;
        t->timer = GENERATOR_ITEM_DURATION;
    }
    if (t->timer > 0) {
        t->timer--;
        power_made[graph_of(w, x, y)] += GENERATOR_POWER * t->slot_item[0] / 100;
    }
}

int world_generator_working(const World *w, int x, int y) {
    const Tile *t = world_tile_c(w, x, y);
    return t && t->block == BLOCK_COMBUSTION_GENERATOR && t->timer > 0;
}

/* GenericCrafter: 1 coal + 2 sand -> 1 silicon in 40 ticks, slowed down by
 * the power satisfaction of its graph. progress = coal, aux = sand,
 * item = silicon made, timer = craft progress x100. */
static int smelter_can_craft(const Tile *t) {
    return t->progress >= SMELTER_COAL_USE && t->aux >= SMELTER_SAND_USE && t->item < SMELTER_CAPACITY;
}

static void smelter_update(World *w, Tile *t, int x, int y, int dt) {
    int g = graph_of(w, x, y);
    if (smelter_can_craft(t)) {
        power_needed[g] += SMELTER_POWER;
        t->timer = (uint16_t)(t->timer + (g ? psat[g] : 0) * dt);
        if (t->timer >= SMELTER_CRAFT_TIME * 100) {
            t->timer = 0;
            t->progress -= SMELTER_COAL_USE;
            t->aux -= SMELTER_SAND_USE;
            t->item++;
        }
    }
    if (t->item > 0 && dump_turn(w, x, y, dt) &&
        dump_around(w, x, y, block_defs[BLOCK_SILICON_SMELTER].size, &t->rot, ITEM_SILICON))
        t->item--;
}

static void smelter_rest(World *w, Tile *t, int x, int y) {
    if (smelter_can_craft(t)) power_needed[graph_of(w, x, y)] += SMELTER_POWER;
}

int world_crafter_working(const World *w, int x, int y) {
    const Tile *t = world_tile_c(w, x, y);
    if (!t || !crafter_def(t->block) || t->part != 0 || !crafter_can_craft(w, x, y)) return 0;
    int g = pgraph_at(y * WORLD_W + x);
    return g && psat[g] > 0;
}

/* A consumer asks for power this tick: it gets the satisfaction (0..100)
 * its graph had last tick (no graph: none) */
static int power_use(World *w, int x, int y, int amount) {
    int g = graph_of(w, x, y);
    power_needed[g] += (uint32_t)amount;
    return g ? psat[g] : 0;
}

int world_power_use(World *w, int x, int y, int amount) { return power_use(w, x, y, amount); }

int world_smelter_working(const World *w, int x, int y) {
    const Tile *t = world_tile_c(w, x, y);
    if (!t || t->block != BLOCK_SILICON_SMELTER || !smelter_can_craft(t)) return 0;
    int g = pgraph_at(y * WORLD_W + x);
    return g && psat[g] > 0;
}

/* Batteries of this tick (origin indices), and per graph what they hold
 * and can hold (hundredths) */
#define MAX_BATTERIES 1024
static int32_t battery_at[MAX_BATTERIES];
static int battery_count;
static uint64_t *battery_stored, *battery_cap;   /* [MAX_POWER_GRAPHS + 1], on the heap */

static void battery_update(World *w, Tile *t, int x, int y) {
    int g = graph_of(w, x, y);
    if (!g || battery_count >= MAX_BATTERIES) return;
    battery_at[battery_count++] = y * WORLD_W + x;
    /* timer: whole units; aux: the hundredths (or a generator's 0.12 per
     * tick would never get in) */
    battery_stored[g] += (uint64_t)t->timer * 100 + t->aux % 100;
    battery_cap[g] += (uint64_t)battery_capacity(t->block) * 100;
}

/* PowerDiode: the diodes of this tick (tile indices) */
#define MAX_DIODES 256
static int32_t diode_at[MAX_DIODES];
static int diode_count;

static int graph_at(World *w, int x, int y) {
    if (!world_tile(w, x, y)) return 0;
    int ox, oy;
    world_origin(w, x, y, &ox, &oy);
    return pgraph_at(oy * WORLD_W + ox);
}

/* PowerDiode.updateTile(): if the batteries behind are fuller (in
 * proportion) than the ones in front, half the difference moves forward */
static void diodes_settle(World *w) {
    for (int i = 0; i < diode_count; i++) {
        int x = diode_at[i] % WORLD_W, y = diode_at[i] / WORLD_W;
        Tile *t = &w->tiles[diode_at[i]];
        int gb = graph_at(w, x - dir_dx[t->rot], y - dir_dy[t->rot]);
        int gf = graph_at(w, x + dir_dx[t->rot], y + dir_dy[t->rot]);
        if (!gb || !gf || gb == gf || !battery_cap[gb] || !battery_cap[gf]) continue;
        uint64_t pb = battery_stored[gb] * 10000 / battery_cap[gb], pf = battery_stored[gf] * 10000 / battery_cap[gf];
        if (pb <= pf) continue;
        uint64_t amount = battery_stored[gb] * (pb - pf) / 20000;
        uint64_t room = battery_cap[gf] * (10000 - pf) / 10000;
        if (amount > room) amount = room;
        battery_stored[gb] -= amount;
        battery_stored[gf] += amount;
    }
}

/* PowerGraph.update(): satisfaction = produced / needed, at most 1; the
 * surplus charges the batteries, a shortage drains them (all of a graph's
 * batteries share the charge in proportion to their capacity) */
static void power_settle(World *w) {
    for (int g = 1; g <= pgraphs; g++) {
        uint32_t need = power_needed[g], made = power_made[g];
        uint64_t stored = battery_stored[g];
        if (made >= need) {
            psat[g] = 100;
            stored += made - need;
            if (stored > battery_cap[g]) stored = battery_cap[g];
        } else {
            uint64_t taken = need - made < stored ? need - made : stored;
            stored -= taken;
            psat[g] = (uint8_t)((made + taken) * 100 / need);
        }
        battery_stored[g] = stored;
    }
    psat[0] = 0;
    diodes_settle(w);
    for (int i = 0; i < battery_count; i++) {
        Tile *t = &w->tiles[battery_at[i]];
        int g = pgraph_at(battery_at[i]);
        if (!battery_cap[g]) continue;
        /* full or empty graphs (most, in a settled base) need no division:
         * a 64-bit one is a library call on the ARM9 */
        uint32_t cap = (uint32_t)battery_capacity(t->block) * 100, hundredths;
        if (battery_stored[g] >= battery_cap[g]) hundredths = cap;
        else if (!battery_stored[g]) hundredths = 0;
        else hundredths = (uint32_t)(battery_stored[g] * cap / battery_cap[g]);
        t->timer = (uint16_t)(hundredths / 100);
        t->aux = (uint8_t)(hundredths % 100);
    }
}

int world_battery_percent(const World *w, int x, int y) {
    const Tile *t = world_tile_c(w, x, y);
    if (!t || !battery_capacity(t->block)) return -1;
    int ox, oy;
    world_origin(w, x, y, &ox, &oy);
    return w->tiles[oy * WORLD_W + ox].timer * 100 / battery_capacity(t->block);
}

/* ConsumeGenerator with ConsumeItemRadioactive (RTG): thorium lasts 14 s at
 * full power, phase fabric 15 times longer at 60% */
static void rtg_update(World *w, Tile *t, int x, int y) {
    if (t->timer == 0) {
        if (t->slot_item[0]) { t->slot_item[0]--; t->timer = RTG_THORIUM_TIME; t->slot_time[0] = 100; }
        else if (t->slot_item[1]) { t->slot_item[1]--; t->timer = RTG_PHASE_TIME; t->slot_time[0] = 60; }
    }
    if (t->timer > 0) {
        t->timer--;
        power_made[graph_of(w, x, y)] += RTG_POWER * t->slot_time[0] / 100;
    }
}

int world_rtg_working(const World *w, int x, int y) {
    const Tile *t = world_tile_c(w, x, y);
    if (!t || t->block != BLOCK_RTG_GENERATOR) return 0;
    int ox, oy;
    world_origin(w, x, y, &ox, &oy);
    return w->tiles[oy * WORLD_W + ox].timer > 0;
}

/* the boost item of menders and projectors: one used every BOOST_USE_TIME
 * ticks of work; returns whether it is boosted */
static int use_boost(Tile *t, int working, int use_time) {
    if (!t->item) return 0;
    if (working && (++t->slot_time[0] >= 4)) {
        t->slot_time[0] = 0;
        if (++t->progress >= use_time / 4) { t->progress = 0; t->item--; }
    }
    return 1;
}

/* MendProjector.updateTile(): charge with power; when full, heal every
 * building whose centre is in range */
static void mender_update(World *w, Tile *t, int x, int y, int dt) {
    const MendDef *m = mend_def(t->block);
    int sat = power_use(w, x, y, m->power) * world_boost(w, x, y) / 100;
    int boosted = use_boost(t, sat > 0, BOOST_USE_TIME);
    if (dt > 1) use_boost(t, sat > 0, BOOST_USE_TIME);
    t->timer = (uint16_t)(t->timer + sat * dt);
    if (t->timer < m->reload * 100) return;
    t->timer = 0;
    int size = block_defs[t->block].size;
    int32_t cx = x * SUB_PER_TILE + size * SUB_PER_TILE / 2, cy = y * SUB_PER_TILE + size * SUB_PER_TILE / 2;
    int32_t r = m->range + (boosted ? m->boost_range : 0);
    int pct = m->heal_percent + (boosted ? m->boost_percent : 0);
    int tiles = r / SUB_PER_TILE + MAX_BLOCK_SIZE;
    for (int ty = y - tiles; ty <= y + tiles; ty++)
        for (int tx = x - tiles; tx <= x + tiles; tx++) {
            Tile *o = world_tile(w, tx, ty);
            if (!o || o->part != 0 || o->block == BLOCK_AIR || o->block == BLOCK_ROCK) continue;
            int max = block_defs[o->block].health;
            if (!max || o->health >= max) continue;
            int bs = block_defs[o->block].size;
            int32_t dx = tx * SUB_PER_TILE + bs * SUB_PER_TILE / 2 - cx, dy = ty * SUB_PER_TILE + bs * SUB_PER_TILE / 2 - cy;
            if ((int64_t)dx * dx + (int64_t)dy * dy > (int64_t)r * r) continue;
            int h = o->health + max * pct / 100;
            o->health = (uint16_t)(h > max ? max : h);
        }
    world_emit(EV_HEAL, cx, cy, size, 0);
}

/* OverdriveProjector: works while powered; the boost map is filled by
 * scan_projectors() */
static void overdrive_update(World *w, Tile *t, int x, int y) {
    int sat = power_use(w, x, y, block_power_use(t->block));
    t->aux = (uint8_t)sat;
    use_boost(t, sat > 0, BOOST_USE_TIME);
}

/* the overdrive dome: works while it has phase fabric and silicon and
 * power, using one of each every DOME_USE_TIME ticks */
static void dome_update(World *w, Tile *t, int x, int y) {
    int sat = t->slot_item[0] && t->slot_item[1] ? power_use(w, x, y, DOME_POWER) : 0;
    t->aux = (uint8_t)sat;
    if (sat > 0 && ++t->timer >= DOME_USE_TIME) {
        t->timer = 0;
        t->slot_item[0]--;
        t->slot_item[1]--;
    }
}

/* ImpactReactor.updateTile(): with blast compound, cryofluid and all its
 * power it warms up (lerp 0.001 a tick towards 1), otherwise it cools
 * down (lerp 0.01 towards 0); it makes powerProduction * warmup^5 */
static void impact_update(World *w, Tile *t, int x, int y) {
    int warm = t->timer;
    int ready = t->progress > 0 && tank_has(t, LIQUID_CRYOFLUID) > 0;
    int sat = ready ? power_use(w, x, y, IMPACT_POWER_USE) : 0;
    if (ready && sat >= 99) {
        warm += (IMPACT_WARMUP_MAX - warm + 999) / 1000;
        if (warm > IMPACT_WARMUP_MAX - IMPACT_WARMUP_MAX / 1000) warm = IMPACT_WARMUP_MAX;
        int used = liquid_per_tick(LIQ_RATE(0.25f), w->tick);
        tank_take(t, used < t->liquid_amount ? used : t->liquid_amount);
        if (++t->slot_time[0] >= IMPACT_ITEM_DURATION) {
            t->slot_time[0] = 0;
            t->progress--;
        }
    } else {
        warm -= (warm + 99) / 100;
    }
    t->timer = (uint16_t)warm;
    uint64_t f = (uint64_t)warm * 4096 / IMPACT_WARMUP_MAX;   /* 0..4096 = 2^12 */
    uint64_t f5 = f * f * f * f * f >> 30;                   /* x 2^30 */
    power_made[graph_of(w, x, y)] += (uint32_t)(IMPACT_POWER * f5 >> 30);
}

int world_impact_warmup(const World *w, int x, int y) {
    const Tile *t = world_tile_c(w, x, y);
    if (!t || t->block != BLOCK_IMPACT_REACTOR) return 0;
    int ox, oy;
    world_origin(w, x, y, &ox, &oy);
    return w->tiles[oy * WORLD_W + ox].timer * 100 / IMPACT_WARMUP_MAX;
}

/* ForceProjector.updateTile(): the shield cools down; too much damage
 * breaks it until it has cooled down completely. timer = buildup x10,
 * aux = broken, slot_item[0] = powered */
static void force_update(World *w, Tile *t, int x, int y) {
    int sat = power_use(w, x, y, block_power_use(t->block));
    t->slot_item[0] = sat > 0;
    int boosted = use_boost(t, sat > 0, SHIELD_PHASE_USE);
    int cool = t->aux ? SHIELD_COOLDOWN_BROKEN : SHIELD_COOLDOWN;
    t->timer = (uint16_t)(t->timer > cool ? t->timer - cool : 0);
    if (t->aux && t->timer == 0) t->aux = 0;
    if (!t->aux && t->timer >= SHIELD_HEALTH + (boosted ? SHIELD_PHASE_HEALTH : 0)) {
        t->aux = 1;
        world_emit(EV_EXPLOSION, x * SUB_PER_TILE + 3 * SUB_PER_TILE / 2, y * SUB_PER_TILE + 3 * SUB_PER_TILE / 2, 0, 0);
    }
}

int world_shield_radius(const World *w, int x, int y) {
    const Tile *t = world_tile_c(w, x, y);
    if (!t || t->block != BLOCK_FORCE_PROJECTOR || t->part != 0 || t->aux || !t->slot_item[0]) return 0;
    return SHIELD_RADIUS + (t->item ? SHIELD_PHASE_RADIUS : 0);
}

int world_shield_absorb(World *w, int32_t x, int32_t y, int damage) {
    for (int i = 0; i < shield_count; i++) {
        int sx = shields[i] % WORLD_W, sy = shields[i] / WORLD_W;
        int32_t r = world_shield_radius(w, sx, sy);
        if (!r) continue;
        int32_t dx = x - (sx * SUB_PER_TILE + 3 * SUB_PER_TILE / 2), dy = y - (sy * SUB_PER_TILE + 3 * SUB_PER_TILE / 2);
        if ((int64_t)dx * dx + (int64_t)dy * dy > (int64_t)r * r) continue;
        Tile *t = &w->tiles[shields[i]];
        int b = t->timer + damage * 10;
        t->timer = (uint16_t)(b > 65535 ? 65535 : b);
        return 1;
    }
    return 0;
}

int world_shield_count(void) { return shield_count; }
int world_shield_at(int i, int *x, int *y) {
    if (i < 0 || i >= shield_count) return 0;
    *x = shields[i] % WORLD_W;
    *y = shields[i] / WORLD_W;
    return 1;
}

/* the overdrive boost of every tile and the list of force projectors */
/* The buildings (origin tiles, in map order): world_update and the units'
 * searches go through them instead of the 65536 tiles of the map. Made
 * again when a block is placed or removed (world_blocks_changed) or when
 * the world is another one (a new game, a loaded save). */
static int blist_dirty = 1;
static const World *blist_world;
static uint32_t blist_tick;     /* the tick it is valid for */

/* A building placed or taken down changes only its own tiles: the list is
 * mended there (a whole scan reads 1.5 MB, a few frames on the DS each
 * time something was built or destroyed). Too many changes, or a change
 * anywhere (world_blocks_changed), and it is made again whole. */
#define BLIST_AREAS 16
static struct { int16_t x, y, size; } blist_area[BLIST_AREAS];
static int blist_areas;

static uint32_t blocks_gen, terrain_gen;
void world_blocks_changed(void) { blist_dirty = 1; power_stale = 1; blocks_gen++; terrain_gen++; }
uint32_t world_blocks_gen(void) { return blocks_gen; }
uint32_t world_terrain_gen(void) { return terrain_gen; }

void world_blocks_changed_at(int x, int y, int size) {
    blocks_gen++;
    if (blist_dirty) return;
    if (blist_areas == BLIST_AREAS) { blist_dirty = 1; return; }
    blist_area[blist_areas].x = (int16_t)x;
    blist_area[blist_areas].y = (int16_t)y;
    blist_area[blist_areas].size = (int16_t)size;
    blist_areas++;
}

static inline int blist_wanted(const Tile *t) {
    /* the abandoned buildings (Team.derelict) do nothing */
    return t->part == 0 && t->block != BLOCK_AIR && t->block != BLOCK_ROCK && t->block != BLOCK_SPAWN &&
           !(t->flags & TILE_DERELICT);
}

/* the list over one changed square: out with what was there, in with what is */
static void blist_mend(World *w, int x0, int y0, int size) {
    int x1 = x0 + size, y1 = y0 + size;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > WORLD_W) x1 = WORLD_W;
    if (y1 > WORLD_H) y1 = WORLD_H;
    if (x0 >= x1 || y0 >= y1) return;
    int lo = y0 * WORLD_W + x0, hi = (y1 - 1) * WORLD_W + x1 - 1;
    /* the entries between lo and hi (sorted: found by halving) */
    int a = 0, b = bcount;
    while (a < b) { int m = (a + b) / 2; if (blist[m] < lo) a = m + 1; else b = m; }
    int start = a;
    b = bcount;
    while (a < b) { int m = (a + b) / 2; if (blist[m] <= hi) a = m + 1; else b = m; }
    int end = a;
    /* kept: those of the span outside the square, and the square's buildings */
    static int32_t span[WORLD_W * 4 + 64];
    int n = 0, cap = (int)(sizeof(span) / sizeof(span[0]));
    for (int y = y0, k = start; y < y1; y++) {
        for (; k < end && blist[k] < y * WORLD_W + x0; k++)
            if (n < cap) span[n++] = blist[k];
        for (; k < end && blist[k] < y * WORLD_W + x1; k++) {}
        for (int x = x0; x < x1; x++)
            if (blist_wanted(&w->tiles[y * WORLD_W + x]) && n < cap) span[n++] = y * WORLD_W + x;
        if (y == y1 - 1)
            for (; k < end; k++)
                if (n < cap) span[n++] = blist[k];
    }
    if (n == cap) { blist_dirty = 1; return; }   /* a square too big: made whole */
    memmove(blist + start + n, blist + end, (size_t)(bcount - end) * sizeof(*blist));
    memcpy(blist + start, span, (size_t)n * sizeof(*blist));
    bcount += n - (end - start);
}

/* 1 if the list was made again */
static int blist_refresh(World *w) {
    if (!blist_dirty && blist_world == w && blist_tick == w->tick) {
        if (!blist_areas) return 0;
        for (int k = 0; k < blist_areas && !blist_dirty; k++)
            blist_mend(w, blist_area[k].x, blist_area[k].y, blist_area[k].size);
        blist_areas = 0;
        if (!blist_dirty) return 1;
    }
    blist_areas = 0;
    world_table((void **)&blist, WORLD_W * WORLD_H * sizeof(*blist));
    bcount = 0;
    for (int i = 0; i < WORLD_W * WORLD_H; i++)
        if (blist_wanted(&w->tiles[i])) blist[bcount++] = i;
    blist_dirty = 0;
    blist_world = w;
    blist_tick = w->tick;
    return 1;
}

const int32_t *world_buildings(World *w, int *count) {
    blist_refresh(w);
    *count = bcount;
    return blist;
}

static void scan_projectors(World *w) {
    static int boosted;   /* some tile has a boost */
    world_table((void **)&boost_map, WORLD_W * WORLD_H);
    if (boosted) memset(boost_map, 0, WORLD_W * WORLD_H);
    boosted = 0;
    shield_count = 0;
    for (int k = 0; k < bcount; k++) {
        int i = blist[k];
        Tile *t = &w->tiles[i];
        if (t->part != 0) continue;
        if (t->block == BLOCK_FORCE_PROJECTOR && shield_count < MAX_SHIELDS) shields[shield_count++] = (int32_t)i;
        if ((t->block != BLOCK_OVERDRIVE_PROJECTOR && t->block != BLOCK_OVERDRIVE_DOME) || !t->aux) continue;
        int x = i % WORLD_W, y = i / WORLD_W, dome = t->block == BLOCK_OVERDRIVE_DOME;
        int extra = dome ? (DOME_BOOST - 100) * t->aux / 100
                         : (OVERDRIVE_BOOST - 100) * t->aux / 100 + (t->item ? OVERDRIVE_PHASE_BOOST : 0);
        int32_t r = dome ? DOME_RANGE : OVERDRIVE_RANGE + (t->item ? OVERDRIVE_PHASE_RANGE : 0);
        int size = block_defs[t->block].size;
        int32_t cx = x * SUB_PER_TILE + size * SUB_PER_TILE / 2, cy = y * SUB_PER_TILE + size * SUB_PER_TILE / 2;
        int tiles = r / SUB_PER_TILE + 1;
        for (int ty = y - tiles; ty <= y + tiles + size; ty++)
            for (int tx = x - tiles; tx <= x + tiles + size; tx++) {
                if (tx < 0 || ty < 0 || tx >= WORLD_W || ty >= WORLD_H) continue;
                int32_t dx = tx * SUB_PER_TILE + SUB_PER_TILE / 2 - cx, dy = ty * SUB_PER_TILE + SUB_PER_TILE / 2 - cy;
                if ((int64_t)dx * dx + (int64_t)dy * dy > (int64_t)r * r) continue;
                uint8_t *b = &boost_map[ty * WORLD_W + tx];
                if (extra > *b) *b = (uint8_t)extra;
                boosted = 1;
            }
    }
}

/* Unloader: takes an item (its filter, or each kind in turn) from a storage
 * block or the core next to it and gives it to a block next to it that is
 * not storage. 11 items per second. */
static int is_storage(const World *w, int x, int y) {
    const Tile *t = world_tile_c(w, x, y);
    return t && (block_is_core(t->block) || storage_capacity(t->block));
}

static uint32_t *storage_count(World *w, int x, int y, ItemId item, uint16_t **small) {
    Tile *t = world_tile(w, x, y);
    *small = 0;
    if (!t) return 0;
    if (block_is_core(t->block) || (storage_capacity(t->block) && storage_linked(w, x, y))) return &w->core_items[item];
    if (!storage_capacity(t->block)) return 0;
    int ox, oy;
    world_origin(w, x, y, &ox, &oy);
    Tile *o = world_tile(w, ox, oy);
    if (o->timer < MAX_STORAGE) *small = &w->storages[o->timer].items[item];
    return 0;
}

static void unloader_update(World *w, Tile *t, int x, int y) {
    if (++t->timer < UNLOADER_DELAY) return;
    for (int k = 0; k < ITEM_COUNT - 1; k++) {
        ItemId item = t->aux ? (ItemId)t->aux : (ItemId)((t->item + k) % (ITEM_COUNT - 1) + 1);
        for (int s = 0; s < 4; s++) {
            int sx = x + dir_dx[s], sy = y + dir_dy[s];
            if (!is_storage(w, sx, sy)) continue;
            uint16_t *small;
            uint32_t *big = storage_count(w, sx, sy, item, &small);
            if (!(big ? *big : small ? *small : 0)) continue;
            for (int i = 0; i < 4; i++) {
                int d = (t->rot + i) & 3;
                if (d == s || is_storage(w, x + dir_dx[d], y + dir_dy[d])) continue;
                if (!give(w, x + dir_dx[d], y + dir_dy[d], d, item)) continue;
                if (big) (*big)--;
                else (*small)--;
                t->rot = (uint8_t)((d + 1) & 3);
                t->item = (uint8_t)(item % (ITEM_COUNT - 1));
                t->timer = 0;
                return;
            }
        }
        if (t->aux) break;
    }
}

int world_block_item(World *w, int x, int y, ItemId item) {
    if (item <= ITEM_NONE || item >= ITEM_COUNT) return 0;
    uint16_t *small;
    uint32_t *big = storage_count(w, x, y, item, &small);
    if (big || small) return big ? (int)*big : *small;
    int ox, oy;
    Tile *t = world_tile(w, x, y);
    if (!t) return 0;
    world_origin(w, x, y, &ox, &oy);
    Tile *o = world_tile(w, ox, oy);
    if (o->block == BLOCK_ADVANCED_LAUNCH_PAD) return o->item == item ? o->timer : 0;
    return 0;
}

int world_storage_items(const World *w, int x, int y) {
    const Tile *t = world_tile_c(w, x, y);
    if (!t || !storage_capacity(t->block)) return -1;
    int ox, oy;
    world_origin(w, x, y, &ox, &oy);
    const Tile *o = &w->tiles[oy * WORLD_W + ox];
    if (storage_linked(w, x, y) || o->timer >= MAX_STORAGE) return -1;
    int n = 0;
    for (int i = 0; i < ITEM_COUNT; i++) n += w->storages[o->timer].items[i];
    return n;
}

int world_power_status(World *w, int x, int y, int *produced, int *needed) {
    Tile *t = world_tile(w, x, y);
    if (!t || !is_power_block(t->block)) return -1;
    int ox, oy;
    world_origin(w, x, y, &ox, &oy);
    int g = graph_of(w, ox, oy);
    if (!g) return -1;
    if (produced) *produced = (int)power_made[g];
    if (needed) *needed = (int)power_needed[g];
    return psat[g];
}

int world_press_working(const World *w, int x, int y) {
    const Tile *t = world_tile_c(w, x, y);
    return t && t->progress >= PRESS_COAL_USE && t->aux < PRESS_CAPACITY;
}


/* ---- liquid blocks ---- */

/* Conduit: moves its liquid to the tile it points at */
static void conduit_update(World *w, Tile *t, int x, int y) {
    move_liquid(w, t, tank_cap(t->block), liquid_pressure(t->block), x + dir_dx[t->rot], y + dir_dy[t->rot], t->rot);
}

/* LiquidRouter (and the container and tank): to every side */
static void liquid_router_update(World *w, Tile *t, int x, int y) {
    dump_liquid(w, x, y, block_defs[t->block].size, t, tank_cap(t->block), -1);
}

/* LiquidBridge: linked, it moves the liquid to the other end (the phase
 * conduit needs power); the end of a chain dumps it around */
static void liquid_bridge_update(World *w, Tile *t, int x, int y) {
    if (!t->liquid_amount) {
        if (t->block == BLOCK_PHASE_CONDUIT) power_use(w, x, y, 0);
        return;
    }
    if (bridge_link_valid(w, t, x, y)) {
        if (t->block == BLOCK_PHASE_CONDUIT && !power_use(w, x, y, pump_power(t->block))) return;
        move_liquid(w, t, tank_cap(t->block), 1000, x + dir_dx[t->rot] * t->aux, y + dir_dy[t->rot] * t->aux, t->rot);
    } else {
        dump_liquid(w, x, y, 1, t, tank_cap(t->block), -1);
    }
}

/* Pump: pumpAmount for each tile with the liquid (times its
 * liquidMultiplier: item = liquid, aux = the multipliers / 10); the water
 * extractor (SolidPump) makes water on the tiles without a liquid (aux) */
static void pump_update(World *w, Tile *t, int x, int y) {
    int size = block_defs[t->block].size, cap = tank_cap(t->block);
    int liquid = t->block == BLOCK_WATER_EXTRACTOR ? LIQUID_WATER : t->item;
    int sat = pump_power(t->block) ? power_use(w, x, y, pump_power(t->block)) : 100;
    sat = sat * world_boost(w, x, y) / 100;
    int rate = t->block == BLOCK_WATER_EXTRACTOR ? pump_rate(t->block) * t->aux / (size * size)
                                                 : pump_rate(t->block) * t->aux / 10;
    int made = liquid_per_tick(rate, w->tick) * sat / 100, room = cap - tank_has(t, liquid);
    if (liquid && (t->liquid == liquid || !t->liquid_amount) && made > 0)
        tank_add(t, liquid, made < room ? made : room);
    dump_liquid(w, x, y, size, t, cap, -1);
}

static uint32_t wrand(World *w, uint32_t n) {
    w->rng = w->rng * 1664525u + 1013904223u;
    return (w->rng >> 8) % n;
}

/* Separator: slag and power give one item at random (by weight) every
 * craftTime; the disassembler also uses scrap (in progress). The results
 * wait in slot_item[0..3]. */
static void separator_update(World *w, Tile *t, int x, int y) {
    const SeparatorDef *s = separator_def(t->block);
    int size = block_defs[t->block].size;
    int total = t->slot_item[0] + t->slot_item[1] + t->slot_item[2] + t->slot_item[3];
    if (total < s->capacity && tank_has(t, LIQUID_SLAG) && (!s->in_item || t->progress)) {
        int sat = power_use(w, x, y, s->power) * world_boost(w, x, y) / 100;
        int need = liquid_per_tick(s->slag_rate, w->tick) * sat / 100, have = tank_has(t, LIQUID_SLAG);
        if (need > have) { sat = sat * have / need; need = have; }
        tank_take(t, need);
        t->timer = (uint16_t)(t->timer + sat);
        if (t->timer >= s->craft_time * 100) {
            t->timer = 0;
            if (s->in_item) t->progress--;
            int sum = s->weight[0] + s->weight[1] + s->weight[2] + s->weight[3];
            int r = (int)wrand(w, (uint32_t)sum), i = 0;
            while (r >= s->weight[i]) r -= s->weight[i++];
            t->slot_item[i]++;
        }
    } else if (s->power) {
        power_use(w, x, y, 0);
    }
    for (int k = 0; k < 4; k++) {
        int i = (t->aux + k) & 3;
        if (!t->slot_item[i]) continue;
        if (dump_around(w, x, y, size, &t->rot, (ItemId)s->item[i])) {
            t->slot_item[i]--;
            t->aux = (uint8_t)((i + 1) & 3);
            break;
        }
    }
}

/* ConsumeGenerator with a liquid (steam, differential): an item burns for
 * its duration while the liquid lasts. progress = items, item = the kind
 * (steam), timer = ticks left, slot_item[0] = efficiency % */
static void liquid_generator_update(World *w, Tile *t, int x, int y) {
    const LiquidGeneratorDef *g = liquid_generator_def(t->block);
    int need = liquid_per_tick(g->rate, w->tick);
    if (!tank_has(t, g->liquid) || tank_has(t, g->liquid) < need) return;   /* ConsumeLiquid: no power without it */
    if (t->timer == 0 && t->progress > 0) {
        t->progress--;
        if (g->item) {
            t->slot_item[0] = 100;
            t->timer = g->duration;
        } else {
            t->slot_item[0] = (uint8_t)item_defs[t->item].flammability;
            t->timer = (uint16_t)(g->duration * (t->item == ITEM_PYRATITE ? 3 : 1));
        }
    }
    if (t->timer > 0) {
        t->timer--;
        tank_take(t, need);
        power_made[graph_of(w, x, y)] += (uint32_t)g->power * t->slot_item[0] / 100;
    }
}

/* NuclearReactor: heat (timer, x10000) grows with the thorium in it
 * (progress); cryofluid takes it away; full heat and it blows up. Fuel is
 * used every itemDuration / (1 + 10 heat) ticks (slot_item[0..1]: the
 * count, x100). */
static void reactor_update(World *w, Tile *t, int x, int y) {
    int fuel = t->progress, heat = t->timer;
    if (fuel > 0) {
        int last = REACTOR_HEATING * fuel / REACTOR_CAPACITY;
        heat += last;
        int acc = t->slot_item[0] | t->slot_item[1] << 8;
        acc += 100 + (heat > last ? heat / 10 : 0);
        if (acc >= REACTOR_ITEM_DURATION * 100) { acc = 0; t->progress--; }
        t->slot_item[0] = (uint8_t)acc;
        t->slot_item[1] = (uint8_t)(acc >> 8);
        power_made[graph_of(w, x, y)] += (uint32_t)(REACTOR_POWER * fuel / REACTOR_CAPACITY);
    } else {
        /* ambientCooldownTime: 20 s from full heat to none */
        heat -= 8 + (w->tick % 3 == 0);
        if (heat < 0) heat = 0;
    }
    if (heat > 0 && tank_has(t, LIQUID_CRYOFLUID)) {
        int used = heat * LIQ_UNIT / REACTOR_COOLANT_POWER + 1;
        if (used > t->liquid_amount) used = t->liquid_amount;
        heat -= used * REACTOR_COOLANT_POWER / LIQ_UNIT;
        if (heat < 0) heat = 0;
        tank_take(t, used);
    }
    if (heat > 10000) heat = 10000;
    t->timer = (uint16_t)heat;
    if (heat >= 9990) world_destroy_block(w, x, y);
}

int world_reactor_heat(const World *w, int x, int y) {
    const Tile *t = world_tile_c(w, x, y);
    if (!t || t->block != BLOCK_THORIUM_REACTOR) return 0;
    int ox, oy;
    world_origin(w, x, y, &ox, &oy);
    return w->tiles[oy * WORLD_W + ox].timer / 100;
}

int world_liquid(const World *w, int x, int y, int *amount, int *capacity) {
    const Tile *t = world_tile_c(w, x, y);
    *amount = *capacity = 0;
    if (!t || !liquid_capacity(t->block)) return 0;
    int ox, oy;
    world_origin(w, x, y, &ox, &oy);
    const Tile *o = &w->tiles[oy * WORLD_W + ox];
    *amount = o->liquid_amount;
    *capacity = liquid_capacity(t->block);
    return o->liquid;
}

int world_liquid_out(const World *w, int x, int y, int *amount, int *capacity) {
    const Tile *t = world_tile_c(w, x, y);
    *amount = *capacity = 0;
    if (!t || !two_tanks(t->block)) return 0;
    int ox, oy;
    world_origin(w, x, y, &ox, &oy);
    const Tile *o = &w->tiles[oy * WORLD_W + ox + 1];
    *amount = o->liquid_amount;
    *capacity = liquid_capacity(t->block);
    return o->liquid;
}

/* ------------------------------------------------------------------ */
/* Units: UnitFactory and Reconstructor                                */
/* ------------------------------------------------------------------ */

/* item slot i of a unit block: its item and how much it takes */
static int unit_block_slot(int block, int i, int *capacity) {
    const FactoryDef *f = factory_def(block);
    if (f) { *capacity = f->capacity[i]; return f->items[i]; }
    const ReconstructorDef *r = reconstructor_def(block);
    if (r) { *capacity = r->capacity[i]; return r->items[i]; }
    *capacity = 0;
    return 0;
}

/* items in slot i of a unit block (origin ox, oy): slot_item, or for the
 * exponential reconstructor (more than 255) the timer of part i + 1 */
static int big_slots(int block) {
    return block == BLOCK_EXPONENTIAL_RECONSTRUCTOR || block == BLOCK_TETRATIVE_RECONSTRUCTOR;
}
static int unit_slot_get(World *w, int ox, int oy, int i) {
    Tile *o = world_tile(w, ox, oy);
    return big_slots(o->block) ? world_tile(w, ox + 1 + i, oy)->timer : o->slot_item[i];
}
static void unit_slot_add(World *w, int ox, int oy, int i, int n) {
    Tile *o = world_tile(w, ox, oy);
    if (big_slots(o->block)) {
        Tile *p = world_tile(w, ox + 1 + i, oy);
        p->timer = (uint16_t)(p->timer + n);
    } else {
        o->slot_item[i] = (uint8_t)(o->slot_item[i] + n);
    }
}
int world_unit_block_items(World *w, int x, int y, int i) {
    Tile *t = world_tile(w, x, y);
    if (!t || (!factory_def(t->block) && !reconstructor_def(t->block)) || i < 0 || i > 3) return 0;
    int ox, oy;
    world_origin(w, x, y, &ox, &oy);
    return unit_slot_get(w, ox, oy, i);
}

static int unit_block_accept(World *w, int x, int y, ItemId item, int commit) {
    Tile *t = world_tile(w, x, y);
    int ox, oy;
    world_origin(w, x, y, &ox, &oy);
    for (int i = 0; i < 4; i++) {
        int cap, it = unit_block_slot(t->block, i, &cap);
        if (!cap || it != (int)item) continue;
        if (unit_slot_get(w, ox, oy, i) >= cap) return 0;
        if (commit) unit_slot_add(w, ox, oy, i, 1);
        return 1;
    }
    return 0;
}

/* progress in hundredths of a tick: timer ticks + slot_time[1] */
static uint32_t unit_progress(const Tile *o) { return (uint32_t)o->timer * 100 + o->slot_time[1]; }
static void unit_progress_add(Tile *o, int sat) {
    uint32_t p = unit_progress(o) + (uint32_t)sat;
    if (p > 0xffffu * 100u) p = 0xffffu * 100u;
    o->timer = (uint16_t)(p / 100);
    o->slot_time[1] = (uint8_t)(p % 100);
}
static void unit_progress_reset(Tile *o) { o->timer = 0; o->slot_time[1] = 0; }

/* ---- payloads (units only) ----
 * PayloadConveyor / PayloadRouter: a unit goes in by a side, reaches the
 * middle in PAYLOAD_MOVE / 2 ticks and leaves by the front (a router: the
 * next side that takes it, PayloadRouter.pickNext) in as many more. */
int block_is_payload(int block) { return block == BLOCK_PAYLOAD_CONVEYOR || block == BLOCK_PAYLOAD_ROUTER; }

/* PayloadBlock.moveOutPayload() / PayloadConveyor: hand `unit` out of the
 * side d of a block (origin ox,oy, size): into a reconstructor touching the
 * middle of that side if it upgrades it (not facing back), into a payload
 * block in line with this one (empty, not facing back, payloadLimit 3
 * blocks), or onto the ground (or in the air) when nothing is built there.
 * 1 = done (or possible, without commit), 0 = wait (the block there is
 * busy), -1 = blocked (another building). force: the blocked case goes to
 * the ground (unit blocks do that). */
static int payload_offer(World *w, int ox, int oy, int size, int d, int unit, int commit, int force) {
    int cx = ox + size / 2, cy = oy + size / 2;
    int fx = cx + dir_dx[d] * (size / 2 + 1), fy = cy + dir_dy[d] * (size / 2 + 1);
    Tile *f = world_tile(w, fx, fy);
    int blocked = 0;
    if (!f || f->block == BLOCK_ROCK) blocked = 1;
    else if (f->block != BLOCK_AIR) {
        int rx, ry;
        world_origin(w, fx, fy, &rx, &ry);
        Tile *r = world_tile(w, rx, ry);
        if (reconstructor_def(r->block) && reconstructor_upgrade(r->block, unit) >= 0 &&
            (r->rot & 3) != DIR_OPPOSITE(d)) {
            if (r->progress) return 0;   /* busy: wait */
            if (commit) {
                r->progress = (uint8_t)(unit + 1);
                r->slot_time[0] = 0;
                unit_progress_reset(r);
            }
            return 1;
        }
        if (block_is_payload(r->block) && rx + 1 == cx + dir_dx[d] * (size / 2 + 2) &&
            ry + 1 == cy + dir_dy[d] * (size / 2 + 2) &&
            !(r->block == BLOCK_PAYLOAD_CONVEYOR && (r->rot & 3) == DIR_OPPOSITE(d)) &&
            unit_defs[unit].hit_size <= WU(24)) {
            if (r->aux) return 0;
            if (commit) {
                r->aux = (uint8_t)(unit + 1);
                r->timer = 0;
                r->slot_item[0] = (uint8_t)DIR_OPPOSITE(d);
                r->slot_item[1] = 0xff;
            }
            return 1;
        }
        blocked = 1;
    }
    if (blocked && !force) return -1;
    if (!commit) return combat_can_create(w, unit) ? 1 : 0;
    int32_t px = cx * SUB_PER_TILE + SUB_PER_TILE / 2, py = cy * SUB_PER_TILE + SUB_PER_TILE / 2;
    int32_t out = size * SUB_PER_TILE / 2 + unit_defs[unit].hit_size / 2 + SUB_PER_TILE / 4;
    return combat_spawn_unit(w, unit, px + dir_dx[d] * out, py + dir_dy[d] * out, d * 64) ? 1 : 0;   /* dir 1 = up = 64 */
}

/* the unit made by a factory or reconstructor leaves by the front; 0
 * while it cannot */
static int unit_block_output(World *w, Tile *o, int ox, int oy) {
    return payload_offer(w, ox, oy, block_defs[o->block].size, o->rot & 3, o->progress - 1, 1, 1) > 0;
}

static void payload_update(World *w, Tile *t, int x, int y) {
    if (!t->aux) return;
    int unit = t->aux - 1, half = PAYLOAD_MOVE / 2;
    if (t->block == BLOCK_PAYLOAD_ROUTER && t->timer >= half && t->slot_item[1] == 0xff) {
        /* pickNext: the next side (not the one it came by) that takes it */
        for (int i = 1; i <= 4; i++) {
            int d = (t->rot + i) & 3;
            if (d == t->slot_item[0] || payload_offer(w, x, y, 3, d, unit, 0, 0) <= 0) continue;
            t->rot = (uint8_t)d;
            t->slot_item[1] = (uint8_t)d;
            break;
        }
        if (t->slot_item[1] == 0xff) return;   /* waits in the middle */
    }
    if (t->timer < PAYLOAD_MOVE) {
        t->timer++;
        return;
    }
    int d = t->block == BLOCK_PAYLOAD_ROUTER ? t->slot_item[1] : t->rot & 3;
    if (payload_offer(w, x, y, 3, d, unit, 1, 0) > 0) {
        t->aux = 0;
        t->timer = 0;
        t->slot_item[1] = 0xff;
    }
}

int world_payload(const World *w, int x, int y, int32_t *px, int32_t *py, int *angle) {
    const Tile *t = world_tile_c(w, x, y);
    if (!t || !block_is_payload(t->block) || t->part || !t->aux) return -1;
    int half = PAYLOAD_MOVE / 2, d, k;
    if (t->timer < half) { d = DIR_OPPOSITE(t->slot_item[0] & 3); k = t->timer - half; }
    else {
        d = t->block == BLOCK_PAYLOAD_ROUTER ? (t->slot_item[1] == 0xff ? t->rot & 3 : t->slot_item[1]) : t->rot & 3;
        k = t->block == BLOCK_PAYLOAD_ROUTER && t->slot_item[1] == 0xff ? 0 : t->timer - half;
    }
    /* from the middle: k / half of 1.5 tiles along d */
    int32_t len = (int32_t)k * (3 * SUB_PER_TILE / 2) / half;
    *px = (x + 1) * SUB_PER_TILE + SUB_PER_TILE / 2 + dir_dx[d] * len;
    *py = (y + 1) * SUB_PER_TILE + SUB_PER_TILE / 2 + dir_dy[d] * len;
    if (angle) *angle = d * 64;
    return t->aux - 1;
}

/* ---- launch pads ---- */

/* LaunchPad: holds one kind of item (itemCapacity 100); with power and oil
 * it launches them every launchTime ticks to World.launch_dest */
static void launch_pad_update(World *w, Tile *t, int x, int y) {
    if (t->slot_item[2]) t->slot_item[2]--;   /* the pod flying off (drawing) */
    int sat = power_use(w, x, y, LAUNCH_POWER);
    int oil = (w->tick % 5 == 0) ? 24 : 0;   /* 9/60 a tick: 4.8 / LIQ_UNIT 32 */
    if (!sat || tank_has(t, LIQUID_OIL) < oil) return;
    tank_take(t, oil);
    uint16_t c = (uint16_t)(t->slot_time[0] | t->slot_time[1] << 8);
    if (c < LAUNCH_TIME) c = (uint16_t)(c + 1);
    if (c >= LAUNCH_TIME && t->timer >= LAUNCH_CAPACITY && w->launch_dest && w->sector.id) {
        w->exports[t->item] += t->timer;
        t->timer = 0;
        t->item = ITEM_NONE;
        t->slot_item[2] = 60;
        c = 0;
        world_emit(EV_LAUNCH, x * SUB_PER_TILE + 2 * SUB_PER_TILE, y * SUB_PER_TILE + 2 * SUB_PER_TILE, 0, 0);
    }
    t->slot_time[0] = (uint8_t)c;
    t->slot_time[1] = (uint8_t)(c >> 8);
}

/* LandingPad: with 1500 water, items launched to this sector (of its
 * configured kind) come down in LANDING_TIME ticks and are handed out;
 * then it cools down as long */
static void landing_pad_update(World *w, Tile *t, int x, int y) {
    switch (t->progress) {
        case LANDING_IDLE:
            if (!t->aux || !w->imports[t->aux] || tank_has(t, LIQUID_WATER) < LANDING_WATER * LIQ_UNIT) return;
            tank_take(t, LANDING_WATER * LIQ_UNIT);
            {
                uint32_t n = w->imports[t->aux] < LAUNCH_CAPACITY ? w->imports[t->aux] : LAUNCH_CAPACITY;
                w->imports[t->aux] -= n;
                t->item = t->aux;
                t->slot_time[0] = (uint8_t)n;
            }
            t->progress = LANDING_ARRIVING;
            t->timer = 0;
            return;
        case LANDING_ARRIVING:
            if (++t->timer < LANDING_TIME) return;
            t->progress = LANDING_UNLOADING;
            world_emit(EV_LAND, x * SUB_PER_TILE + 2 * SUB_PER_TILE, y * SUB_PER_TILE + 2 * SUB_PER_TILE, 0, 0);
            return;
        case LANDING_UNLOADING:
            if (t->slot_time[0] && dump_around(w, x, y, 4, &t->rot, (ItemId)t->item)) t->slot_time[0]--;
            if (!t->slot_time[0]) { t->progress = LANDING_COOLING; t->timer = 0; }
            return;
        default:
            if (++t->timer >= LANDING_TIME) { t->progress = LANDING_IDLE; t->item = ITEM_NONE; }
            return;
    }
}

/* Accelerator: the items of a nucleus (in hundreds in slot_item[], units
 * in slot_time[]), then a charge of ACCEL_CHARGE ticks at full power. The
 * original launches to another planet: this port has none. */
static int accel_need(int slot, ItemId *item) {
    int k = 0;
    for (int i = 0; i < ITEM_COUNT; i++)
        if (block_defs[BLOCK_CORE_NUCLEUS].cost[i] && k++ == slot) {
            if (item) *item = (ItemId)i;
            return block_defs[BLOCK_CORE_NUCLEUS].cost[i];
        }
    return 0;
}

int world_accel_items(const World *w, int x, int y, int slot, int *need, ItemId *item) {
    const Tile *t = world_tile_c(w, x, y);
    if (!t || t->block != BLOCK_INTERPLANETARY_ACCELERATOR || slot >= 4) return -1;
    int ox, oy;
    world_origin(w, x, y, &ox, &oy);
    t = world_tile_c(w, ox, oy);
    int n = accel_need(slot, item);
    if (need) *need = n;
    return n ? t->slot_item[slot] * 100 + t->slot_time[slot] : -1;
}

static int accel_accept(World *w, int x, int y, ItemId item, int commit) {
    int ox, oy;
    world_origin(w, x, y, &ox, &oy);
    Tile *o = world_tile(w, ox, oy);
    if (o->aux) return 0;
    for (int s = 0; s < 4; s++) {
        ItemId it;
        int need = accel_need(s, &it);
        if (!need || it != item) continue;
        if (o->slot_item[s] * 100 + o->slot_time[s] >= need) return 0;
        if (commit && ++o->slot_time[s] >= 100) { o->slot_time[s] = 0; o->slot_item[s]++; }
        return 1;
    }
    return 0;
}

static void accel_update(World *w, Tile *t, int x, int y) {
    if (t->aux) return;
    for (int s = 0; s < 4; s++) {
        int need = accel_need(s, 0);
        if (need && t->slot_item[s] * 100 + t->slot_time[s] < need) return;
    }
    int sat = power_use(w, x, y, ACCEL_POWER);
    t->timer = (uint16_t)(t->timer + sat);
    while (t->timer >= ACCEL_CHARGE) {
        t->timer = (uint16_t)(t->timer - ACCEL_CHARGE);
        if (++t->progress >= 100) {
            t->aux = 1;
            w->accel_done = 1;
            memset(t->slot_item, 0, sizeof(t->slot_item));
            memset(t->slot_time, 0, sizeof(t->slot_time));
            break;
        }
    }
}

int world_illuminator_lit(const World *w, int x, int y) {
    const Tile *t = world_tile_c(w, x, y);
    if (!t || t->block != BLOCK_ILLUMINATOR || t->aux) return 0;
    int g = pgraph_at(y * WORLD_W + x);
    return g && psat[g] > 0;
}

int world_launch_next_dest(World *w) {
    if (!w->sector.id) return 0;
    for (int i = 1; i <= SECTOR_COUNT + 1; i++) {
        int s = (w->launch_dest + i) % (SECTOR_COUNT + 1);   /* 0 = none */
        if (!s || (s != w->sector.id && (w->sector.done >> (s - 1) & 1))) {
            w->launch_dest = (uint8_t)s;
            return s;
        }
    }
    return w->launch_dest;
}

/* UnitFactory.updateTile(): with the items of its plan and power, it makes
 * the unit in plan.time ticks (only while the unit cap allows one more) */
static void factory_update(World *w, Tile *t, int x, int y) {
    const FactoryDef *f = factory_def(t->block);
    if (t->progress) {
        if (unit_block_output(w, t, x, y)) t->progress = 0;
        return;
    }
    if (t->aux >= f->plan_count) t->aux = 0;
    const UnitPlan *p = &f->plans[t->aux];
    for (int i = 0; i < 4; i++)
        if (t->slot_item[i] < p->amount[i]) return;
    if (!combat_can_create(w, p->unit)) return;
    unit_progress_add(t, power_use(w, x, y, f->power) * world_boost(w, x, y) / 100);
    if (unit_progress(t) < (uint32_t)p->time * 100) return;
    for (int i = 0; i < 4; i++) t->slot_item[i] = (uint8_t)(t->slot_item[i] - p->amount[i]);
    unit_progress_reset(t);
    t->progress = (uint8_t)(p->unit + 1);
    if (unit_block_output(w, t, x, y)) t->progress = 0;
}

/* Reconstructor.updateTile(): a unit inside, the items and power: after
 * constructTime it comes out as the next tier */
static void reconstructor_update(World *w, Tile *t, int x, int y) {
    const ReconstructorDef *r = reconstructor_def(t->block);
    if (!t->progress) return;
    if (t->slot_time[0]) {
        if (unit_block_output(w, t, x, y)) { t->progress = 0; t->slot_time[0] = 0; }
        return;
    }
    int to = reconstructor_upgrade(t->block, t->progress - 1);
    if (to < 0) { t->progress = 0; return; }
    for (int i = 0; i < 4; i++)
        if (unit_slot_get(w, x, y, i) < r->amount[i]) return;
    /* consumeLiquid: a tick's worth to work (LIQ_UNIT per unit) */
    int use = r->liquid_use * LIQ_UNIT / 100;
    if (r->liquid && tank_has(t, r->liquid) < use) return;
    if (!combat_can_create(w, to)) return;
    int sat = power_use(w, x, y, r->power);
    if (r->liquid && sat) tank_take(t, use * sat / 100);
    unit_progress_add(t, sat * world_boost(w, x, y) / 100);
    if (unit_progress(t) < (uint32_t)r->time * 100) return;
    for (int i = 0; i < 4; i++) unit_slot_add(w, x, y, i, -(int)r->amount[i]);
    unit_progress_reset(t);
    t->progress = (uint8_t)(to + 1);
    t->slot_time[0] = 1;
    if (unit_block_output(w, t, x, y)) { t->progress = 0; t->slot_time[0] = 0; }
}

static const Tile *unit_block_origin(const World *w, int x, int y) {
    const Tile *t = world_tile_c(w, x, y);
    if (!t || (!factory_def(t->block) && !reconstructor_def(t->block))) return 0;
    int ox, oy;
    world_origin(w, x, y, &ox, &oy);
    return world_tile_c(w, ox, oy);
}

int world_factory_unit(const World *w, int x, int y) {
    const Tile *o = unit_block_origin(w, x, y);
    if (!o) return -1;
    if (o->progress) return o->progress - 1;
    const FactoryDef *f = factory_def(o->block);
    return f ? f->plans[o->aux < f->plan_count ? o->aux : 0].unit : -1;
}

int world_factory_progress(const World *w, int x, int y) {
    const Tile *o = unit_block_origin(w, x, y);
    if (!o) return 0;
    const FactoryDef *f = factory_def(o->block);
    uint32_t time;
    if (f) {
        if (o->progress) return 100;
        time = f->plans[o->aux < f->plan_count ? o->aux : 0].time;
    } else {
        if (!o->progress) return 0;
        if (o->slot_time[0]) return 100;
        time = reconstructor_def(o->block)->time;
    }
    uint32_t p = unit_progress(o) / time;
    return p > 100 ? 100 : (int)p;
}

int world_factory_next_plan(World *w, int x, int y) {
    Tile *t = world_tile(w, x, y);
    if (!t || !factory_def(t->block)) return -1;
    int ox, oy;
    world_origin(w, x, y, &ox, &oy);
    Tile *o = world_tile(w, ox, oy);
    const FactoryDef *f = factory_def(o->block);
    o->aux = (uint8_t)((o->aux + 1) % f->plan_count);
    unit_progress_reset(o);
    return f->plans[o->aux].unit;
}

/* one building's tick (Building.updateTile) */
/* A big base (half_rate_min buildings or more): drills, crafters, presses,
 * smelters and menders work every other tick, for two ticks at a time, in
 * a checkerboard (half of them each tick). They are slow machines: it does
 * not show, and it halves their cost. They still ask for their power every
 * tick, so the power graphs see the same demand. */
static int half_rate_min = 1500, half_rate;
void world_set_half_rate(int min_buildings) { half_rate_min = min_buildings; }

/* 0: this one rests this tick; else the ticks its update stands for */
static inline int half_turn(const World *w, int x, int y) {
    if (!half_rate) return 1;
    return ((uint32_t)(x + y) + w->tick) & 1 ? 0 : 2;
}

static MDSI_HOT void building_update(World *w, Tile *t, int x, int y) {
    int dt;
    switch (t->block) {
        case BLOCK_CONVEYOR:
        case BLOCK_ARMORED_CONVEYOR:
        case BLOCK_TITANIUM_CONVEYOR: conveyor_update(w, t, x, y); break;
        case BLOCK_DISTRIBUTOR: if (t->part == 0) distributor_update(w, t, x, y); break;
        case BLOCK_PLASTANIUM_CONVEYOR: stack_update(w, t, x, y); break;
        case BLOCK_MASS_DRIVER: if (t->part == 0) driver_update(w, t, x, y); break;
        case BLOCK_OVERDRIVE_DOME: if (t->part == 0) dome_update(w, t, x, y); break;
        case BLOCK_IMPACT_REACTOR: if (t->part == 0) impact_update(w, t, x, y); break;
        case BLOCK_REPAIR_POINT:
        case BLOCK_REPAIR_TURRET: if (t->part == 0) repair_block_update(w, t, x, y); break;
        case BLOCK_DIODE: if (diode_count < MAX_DIODES) diode_at[diode_count++] = y * WORLD_W + x; break;
        case BLOCK_UNLOADER: unloader_update(w, t, x, y); break;
        case BLOCK_SHOCK_MINE: shock_mine_update(w, t, x, y); break;
        case BLOCK_INCINERATOR: power_use(w, x, y, block_power_use(t->block)); break;
        case BLOCK_SOLAR_PANEL:
        case BLOCK_LARGE_SOLAR_PANEL:
            if (t->part == 0) power_made[graph_of(w, x, y)] += (uint32_t)power_production(t->block);
            break;
        case BLOCK_THERMAL_GENERATOR:
            if (t->part == 0) power_made[graph_of(w, x, y)] += (uint32_t)world_thermal_power(w, x, y);
            break;
        case BLOCK_BATTERY:
        case BLOCK_BATTERY_LARGE: if (t->part == 0) battery_update(w, t, x, y); break;
        case BLOCK_RTG_GENERATOR: if (t->part == 0) rtg_update(w, t, x, y); break;
        case BLOCK_MENDER:
        case BLOCK_MEND_PROJECTOR:
            if (t->part == 0) {
                if ((dt = half_turn(w, x, y))) mender_update(w, t, x, y, dt);
                else power_use(w, x, y, mend_def(t->block)->power);
            }
            break;
        case BLOCK_OVERDRIVE_PROJECTOR: if (t->part == 0) overdrive_update(w, t, x, y); break;
        case BLOCK_FORCE_PROJECTOR: if (t->part == 0) force_update(w, t, x, y); break;
        case BLOCK_ROUTER:   router_update(w, t, x, y); break;
        case BLOCK_JUNCTION: junction_update(w, t, x, y); break;
        case BLOCK_DRILL:
        case BLOCK_PNEUMATIC_DRILL:
        case BLOCK_LASER_DRILL:
        case BLOCK_BLAST_DRILL:
            if (t->part == 0) {
                if ((dt = half_turn(w, x, y))) drill_update(w, t, x, y, dt);
                else drill_rest(w, t, x, y);
            }
            break;
        case BLOCK_PYRATITE_MIXER:
        case BLOCK_PLASTANIUM_COMPRESSOR:
        case BLOCK_PHASE_WEAVER:
        case BLOCK_KILN:
        case BLOCK_PULVERIZER:
        case BLOCK_SURGE_SMELTER:
        case BLOCK_BLAST_MIXER:
        case BLOCK_SILICON_CRUCIBLE:
        case BLOCK_CULTIVATOR:
        case BLOCK_OIL_EXTRACTOR:
        case BLOCK_SPORE_PRESS:
        case BLOCK_MELTER:
        case BLOCK_CRYOFLUID_MIXER:
        case BLOCK_COAL_CENTRIFUGE:
        case BLOCK_MULTI_PRESS:
            if (t->part == 0) {
                if ((dt = half_turn(w, x, y))) crafter_update(w, t, x, y, dt);
                else crafter_rest(w, t, x, y);
            }
            break;
        case BLOCK_CONDUIT:
        case BLOCK_PULSE_CONDUIT:
        case BLOCK_PLATED_CONDUIT: conduit_update(w, t, x, y); break;
        case BLOCK_LIQUID_ROUTER:
        case BLOCK_LIQUID_CONTAINER:
        case BLOCK_LIQUID_TANK: if (t->part == 0) liquid_router_update(w, t, x, y); break;
        case BLOCK_BRIDGE_CONDUIT:
        case BLOCK_PHASE_CONDUIT: liquid_bridge_update(w, t, x, y); break;
        case BLOCK_MECHANICAL_PUMP:
        case BLOCK_ROTARY_PUMP:
        case BLOCK_IMPULSE_PUMP:
        case BLOCK_WATER_EXTRACTOR: if (t->part == 0) pump_update(w, t, x, y); break;
        case BLOCK_SEPARATOR:
        case BLOCK_DISASSEMBLER: if (t->part == 0) separator_update(w, t, x, y); break;
        case BLOCK_STEAM_GENERATOR:
        case BLOCK_DIFFERENTIAL_GENERATOR: if (t->part == 0) liquid_generator_update(w, t, x, y); break;
        case BLOCK_THORIUM_REACTOR: if (t->part == 0) reactor_update(w, t, x, y); break;
        case BLOCK_GRAPHITE_PRESS: if (t->part == 0 && (dt = half_turn(w, x, y))) press_update(w, t, x, y, dt); break;
        case BLOCK_BRIDGE:
        case BLOCK_PHASE_CONVEYOR: bridge_update(w, t, x, y); break;
        case BLOCK_COMBUSTION_GENERATOR: generator_update(w, t, x, y); break;
        case BLOCK_SILICON_SMELTER:
            if (t->part == 0) {
                if ((dt = half_turn(w, x, y))) smelter_update(w, t, x, y, dt);
                else smelter_rest(w, t, x, y);
            }
            break;
        case BLOCK_GROUND_FACTORY:
        case BLOCK_AIR_FACTORY: case BLOCK_NAVAL_FACTORY: if (t->part == 0) factory_update(w, t, x, y); break;
        case BLOCK_ADDITIVE_RECONSTRUCTOR:
        case BLOCK_MULTIPLICATIVE_RECONSTRUCTOR:
        case BLOCK_EXPONENTIAL_RECONSTRUCTOR:
        case BLOCK_TETRATIVE_RECONSTRUCTOR: if (t->part == 0) reconstructor_update(w, t, x, y); break;
        case BLOCK_PAYLOAD_CONVEYOR:
        case BLOCK_PAYLOAD_ROUTER: if (t->part == 0) payload_update(w, t, x, y); break;
        case BLOCK_ADVANCED_LAUNCH_PAD: if (t->part == 0) launch_pad_update(w, t, x, y); break;
        case BLOCK_LANDING_PAD: if (t->part == 0) landing_pad_update(w, t, x, y); break;
        case BLOCK_INTERPLANETARY_ACCELERATOR: if (t->part == 0) accel_update(w, t, x, y); break;
        case BLOCK_MICRO_PROCESSOR:
        case BLOCK_LOGIC_PROCESSOR: if (t->part == 0) logic_proc_update(w, x, y, logic_ipt(t->block)); break;
        case BLOCK_HYPER_PROCESSOR:
            if (t->part == 0) {
                /* consumeLiquid(cryofluid, 0.08): 2.56 / LIQ_UNIT 32 a tick */
                int use = w->tick % 25 < 14 ? 3 : 2;
                if (tank_has(t, LIQUID_CRYOFLUID) < use) break;
                tank_take(t, use);
                logic_proc_update(w, x, y, logic_ipt(t->block));
            }
            break;
        case BLOCK_ILLUMINATOR: power_use(w, x, y, ILLUMINATOR_POWER); break;
        case BLOCK_DUO: case BLOCK_SCATTER: case BLOCK_HAIL: case BLOCK_SCORCH: case BLOCK_ARC:
        case BLOCK_LANCER: case BLOCK_PARALLAX: case BLOCK_SEGMENT: case BLOCK_SALVO: case BLOCK_RIPPLE:
        case BLOCK_FUSE: case BLOCK_SWARMER: case BLOCK_CYCLONE: case BLOCK_WAVE: case BLOCK_TSUNAMI:
        case BLOCK_SPECTRE: case BLOCK_MELTDOWN: case BLOCK_FORESHADOW:
            /* the blocks turret_def() knows; walls and the rest end below */
            if (t->part == 0) turret_update(w, t, turret_def(t->block), x, y);
            break;
        default: break;
    }
}

MDSI_HOT void world_update(World *w) {
    if (w->game_over) return;
    mdsi_phase = "mundo: lista";
    world_sync_unlocks(w);   /* items given by other ways (refunds, the ship) */
    int fresh = blist_refresh(w);
    mdsi_phase = "mundo: energia";
    power_rebuild(w);   /* after the list: it goes through it */
    mdsi_phase = "mundo: edificios";
    if (w->tick % BOOST_SCAN == 0 || fresh) scan_projectors(w);
    world_table((void **)&power_made, (MAX_POWER_GRAPHS + 1) * sizeof(*power_made));
    world_table((void **)&power_needed, (MAX_POWER_GRAPHS + 1) * sizeof(*power_needed));
    world_table((void **)&battery_stored, (MAX_POWER_GRAPHS + 1) * sizeof(*battery_stored));
    world_table((void **)&battery_cap, (MAX_POWER_GRAPHS + 1) * sizeof(*battery_cap));
    /* only the graphs in use: 4096 of each would be ~100 KB a tick */
    size_t used = (size_t)pgraphs + 1;
    memset(power_made, 0, used * sizeof(*power_made));
    memset(power_needed, 0, used * sizeof(*power_needed));
    memset(battery_stored, 0, used * sizeof(*battery_stored));
    memset(battery_cap, 0, used * sizeof(*battery_cap));
    battery_count = 0;
    diode_count = 0;
    half_rate = bcount >= half_rate_min;
    for (int k = 0; k < bcount; k++) {
        int i = blist[k];
        building_update(w, &w->tiles[i], i % WORLD_W, i / WORLD_W);
    }
    mdsi_phase = "mundo: red";
    power_settle(w);
    combat_update(w);
    mdsi_phase = "mundo: disparos";
    shots_update(w);
    mdsi_phase = "mundo: constructores";
    builders_update(w);
    mdsi_phase = "mundo: fin";
    w->tick++;
    if (blist_tick == w->tick - 1) blist_tick = w->tick;   /* still valid */
}
