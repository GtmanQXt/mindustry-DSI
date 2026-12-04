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

#include <string.h>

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

static const Tile *world_tile_c(const World *w, int x, int y) {
    if (x < 0 || y < 0 || x >= WORLD_W || y >= WORLD_H) return 0;
    return &w->tiles[y * WORLD_W + x];
}

static void ore_blob(World *w, int cx, int cy, int r, OreId ore) {
    for (int y = cy - r; y <= cy + r; y++)
        for (int x = cx - r; x <= cx + r; x++) {
            Tile *t = world_tile(w, x, y);
            int dx = x - cx, dy = y - cy;
            if (!t || dx * dx + dy * dy > r * r + 1) continue;
            t->ore = (uint8_t)ore;
            if (t->block == BLOCK_ROCK) t->block = BLOCK_AIR;
        }
}

/* ------------------------------------------------------------------ */
/* Map generation                                                      */
/* ------------------------------------------------------------------ */

void world_generate(World *w, uint32_t seed) {
    memset(w, 0, sizeof(*w));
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

    /* Core in the centre with a clear area around it. */
    w->core_x = WORLD_W / 2;
    w->core_y = WORLD_H / 2;
    for (int y = w->core_y - 6; y <= w->core_y + 6; y++)
        for (int x = w->core_x - 6; x <= w->core_x + 6; x++) {
            Tile *t = world_tile(w, x, y);
            t->block = BLOCK_AIR;
            t->ore = ORE_NONE;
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
    int counts[ITEM_COUNT] = {0};
    for (int dy = 0; dy < size; dy++)
        for (int dx = 0; dx < size; dx++) {
            const Tile *t = world_tile_c(w, x + dx, y + dy);
            if (t) counts[content_drop((FloorId)t->floor, (OreId)t->ore)]++;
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

BuildResult world_can_place(const World *w, BlockId block, int x, int y) {
    if (block >= BLOCK_COUNT || !block_defs[block].buildable) return BUILD_NOT_BUILDABLE;
    int size = block_defs[block].size;
    for (int dy = 0; dy < size; dy++)
        for (int dx = 0; dx < size; dx++) {
            const Tile *t = world_tile_c(w, x + dx, y + dy);
            if (!t) return BUILD_OUT_OF_BOUNDS;
            if (t->block != BLOCK_AIR) return BUILD_OCCUPIED;
        }
    if (block == BLOCK_DRILL) {
        int count;
        if (world_drill_ore(w, x, y, size, &count) == ITEM_NONE) return BUILD_NO_ORE;
    }
    for (int i = 0; i < ITEM_COUNT; i++)
        if (w->core_items[i] < block_defs[block].cost[i]) return BUILD_NO_RESOURCES;
    return BUILD_OK;
}

static void clear_state(Tile *t) {
    t->rot = t->item = t->progress = t->aux = 0;
    t->timer = 0;
    memset(t->slot_item, 0, sizeof(t->slot_item));
    memset(t->slot_time, 0, sizeof(t->slot_time));
}

BuildResult world_place(World *w, BlockId block, int x, int y, int rot) {
    BuildResult r = world_can_place(w, block, x, y);
    if (r != BUILD_OK) return r;
    for (int i = 0; i < ITEM_COUNT; i++) w->core_items[i] -= block_defs[block].cost[i];
    int size = block_defs[block].size;
    for (int dy = 0; dy < size; dy++)
        for (int dx = 0; dx < size; dx++) {
            Tile *t = world_tile(w, x + dx, y + dy);
            clear_state(t);
            t->block = (uint8_t)block;
            t->part = (uint8_t)(dy * size + dx);
        }
    Tile *o = world_tile(w, x, y);
    o->health = block_defs[block].health;
    if (block_defs[block].rotatable) o->rot = (uint8_t)(rot & 3);
    if (block == BLOCK_DUO) o->rot = 64;   /* head points up */
    w->flow_dirty = 1;
    if (block == BLOCK_DRILL) {
        int count;
        o->item = (uint8_t)world_drill_ore(w, x, y, size, &count);
        o->aux = (uint8_t)count;
    }
    return BUILD_OK;
}

static void clear_block(World *w, int x, int y) {
    Tile *t = world_tile(w, x, y);
    int ox, oy, size = block_defs[t->block].size;
    world_origin(w, x, y, &ox, &oy);
    for (int dy = 0; dy < size; dy++)
        for (int dx = 0; dx < size; dx++) {
            Tile *p = world_tile(w, ox + dx, oy + dy);
            clear_state(p);
            p->block = BLOCK_AIR;
            p->part = 0;
            p->health = 0;
        }
    w->flow_dirty = 1;
}

BuildResult world_remove(World *w, int x, int y) {
    Tile *t = world_tile(w, x, y);
    if (!t) return BUILD_OUT_OF_BOUNDS;
    if (t->block == BLOCK_CORE) return BUILD_PROTECTED;
    if (!block_defs[t->block].buildable) return BUILD_NOT_BUILDABLE;
    BlockId block = (BlockId)t->block;
    /* deconstructRefundMultiplier = 0.5 in the original */
    for (int i = 0; i < ITEM_COUNT; i++) {
        uint32_t v = w->core_items[i] + block_defs[block].cost[i] / 2;
        w->core_items[i] = v > CORE_CAPACITY ? CORE_CAPACITY : v;
    }
    clear_block(w, x, y);
    return BUILD_OK;
}

void world_destroy_block(World *w, int x, int y) {
    Tile *t = world_tile(w, x, y);
    if (!t || t->block == BLOCK_AIR) return;
    if (t->block == BLOCK_CORE) {
        w->game_over = 1;   /* the core is never removed, the game just ends */
        return;
    }
    clear_block(w, x, y);
}

void world_rotate(World *w, int x, int y, int rot) {
    Tile *t = world_tile(w, x, y);
    if (t && block_defs[t->block].rotatable) t->rot = (uint8_t)(rot & 3);
}

void world_configure(World *w, int x, int y, ItemId item) {
    Tile *t = world_tile(w, x, y);
    if (t && t->block == BLOCK_SORTER && item < ITEM_COUNT) t->aux = (uint8_t)item;
}

static int outputs_items(int block) {
    switch (block) {
        case BLOCK_CONVEYOR: case BLOCK_JUNCTION: case BLOCK_ROUTER:
        case BLOCK_SORTER: case BLOCK_DRILL: case BLOCK_GRAPHITE_PRESS:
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
    if (o->block == BLOCK_CONVEYOR)   /* only if it points at us */
        return nx + dir_dx[o->rot] == x && ny + dir_dy[o->rot] == y;
    return outputs_items(o->block);
}

int world_conveyor_blend(World *w, int x, int y, int *flip) {
    Tile *t = world_tile(w, x, y);
    *flip = 0;
    if (!t || t->block != BLOCK_CONVEYOR) return 0;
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

const char *build_result_text(BuildResult r) {
    switch (r) {
        case BUILD_OK:            return "Construido";
        case BUILD_OUT_OF_BOUNDS: return "Fuera del mapa";
        case BUILD_OCCUPIED:      return "Casilla ocupada";
        case BUILD_NOT_BUILDABLE: return "No construible";
        case BUILD_NO_RESOURCES:  return "Faltan recursos";
        case BUILD_NO_ORE:        return "No hay mineral";
        case BUILD_PROTECTED:     return "No se puede quitar";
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

static int sorter_accept(World *w, Tile *t, int x, int y, int dir, ItemId item,
                         int commit, int from_sorter) {
    if (item == t->aux) {
        int nx = x + dir_dx[dir], ny = y + dir_dy[dir];
        Tile *n = world_tile(w, nx, ny);
        if (!n || (from_sorter && n->block == BLOCK_SORTER)) return 0;
        return accept_item(w, nx, ny, dir, item, commit, 1);
    }
    int da = (dir + 3) & 3, db = (dir + 1) & 3; /* the two sides */
    Tile *a = world_tile(w, x + dir_dx[da], y + dir_dy[da]);
    Tile *b = world_tile(w, x + dir_dx[db], y + dir_dy[db]);
    int ac = a && !(from_sorter && a->block == BLOCK_SORTER) &&
             accept_item(w, x + dir_dx[da], y + dir_dy[da], da, item, 0, 1);
    int bc = b && !(from_sorter && b->block == BLOCK_SORTER) &&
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

static int accept_item(World *w, int x, int y, int dir, ItemId item, int commit, int from_sorter) {
    Tile *t = world_tile(w, x, y);
    if (!t) return 0;
    switch (t->block) {
        case BLOCK_CORE:
            if (w->core_items[item] >= CORE_CAPACITY) return 0;
            if (commit) w->core_items[item]++;
            return 1;
        case BLOCK_CONVEYOR:
            /* cannot be fed from the tile it points at */
            if (t->item != ITEM_NONE || t->rot == DIR_OPPOSITE(dir)) return 0;
            if (commit) { t->item = (uint8_t)item; t->progress = 0; }
            return 1;
        case BLOCK_ROUTER:
            if (t->item != ITEM_NONE) return 0;
            if (commit) {
                t->item = (uint8_t)item;
                t->timer = 0;
                t->aux = (uint8_t)DIR_OPPOSITE(dir); /* side it came from */
            }
            return 1;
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
            return sorter_accept(w, t, x, y, dir, item, commit, from_sorter);
        case BLOCK_DUO:
            return duo_accept(t, item, commit);
        case BLOCK_GRAPHITE_PRESS: {
            int ox, oy;
            world_origin(w, x, y, &ox, &oy);
            Tile *o = world_tile(w, ox, oy);
            if (item != ITEM_COAL || o->progress >= PRESS_CAPACITY) return 0;
            if (commit) o->progress++;
            return 1;
        }
        default:
            return 0;
    }
}

static int give(World *w, int x, int y, int dir, ItemId item) {
    return accept_item(w, x, y, dir, item, 1, 0);
}

/* Building.dump(): hand one item to the tiles around a size x size block,
 * round-robin (*rr keeps the position between calls). */
static int dump_around(World *w, int x, int y, int size, uint8_t *rr, ItemId item) {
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

static void conveyor_update(World *w, Tile *t, int x, int y) {
    if (t->item == ITEM_NONE) return;
    if (t->progress < PROGRESS_MAX) {
        int p = t->progress + CONVEYOR_SPEED;
        t->progress = (uint8_t)(p > PROGRESS_MAX ? PROGRESS_MAX : p);
        return;
    }
    if (give(w, x + dir_dx[t->rot], y + dir_dy[t->rot], t->rot, (ItemId)t->item)) {
        t->item = ITEM_NONE;
        t->progress = 0;
    }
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
static void drill_update(World *w, Tile *t, int x, int y) {
    ItemId drop = (ItemId)t->item;
    if (drop == ITEM_NONE) return;
    uint32_t delay = drill_delay(drop);
    if (t->progress < DRILL_CAPACITY) {
        t->timer = (uint16_t)(t->timer + t->aux);
        if (t->timer >= delay) {
            t->timer = (uint16_t)(t->timer - delay);
            t->progress++;
        }
    }
    if (t->progress > 0 && dump_around(w, x, y, block_defs[BLOCK_DRILL].size, &t->rot, drop))
        t->progress--;
}

/* GenericCrafter (graphite press): 2 coal -> 1 graphite every 90 ticks. */
static void press_update(World *w, Tile *t, int x, int y) {
    if (t->progress >= PRESS_COAL_USE && t->aux < PRESS_CAPACITY) {
        if (++t->timer >= PRESS_CRAFT_TIME) {
            t->timer = 0;
            t->progress -= PRESS_COAL_USE;
            t->aux++;
        }
    }
    if (t->aux > 0 &&
        dump_around(w, x, y, block_defs[BLOCK_GRAPHITE_PRESS].size, &t->rot, ITEM_GRAPHITE))
        t->aux--;
}

int world_press_working(const World *w, int x, int y) {
    const Tile *t = world_tile_c(w, x, y);
    return t && t->progress >= PRESS_COAL_USE && t->aux < PRESS_CAPACITY;
}

void world_update(World *w) {
    if (w->game_over) return;
    for (int y = 0; y < WORLD_H; y++)
        for (int x = 0; x < WORLD_W; x++) {
            Tile *t = &w->tiles[y * WORLD_W + x];
            switch (t->block) {
                case BLOCK_CONVEYOR: conveyor_update(w, t, x, y); break;
                case BLOCK_ROUTER:   router_update(w, t, x, y); break;
                case BLOCK_JUNCTION: junction_update(w, t, x, y); break;
                case BLOCK_DRILL:    if (t->part == 0) drill_update(w, t, x, y); break;
                case BLOCK_GRAPHITE_PRESS: if (t->part == 0) press_update(w, t, x, y); break;
                case BLOCK_DUO:      duo_update(w, t, x, y); break;
                default: break;
            }
        }
    combat_update(w);
    w->tick++;
}
