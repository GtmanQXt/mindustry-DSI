/*
 * Mindustry DSi - world implementation.
 *
 * Behaviour follows (simplified) the original Java classes of
 * https://github.com/Anuken/Mindustry (GPLv3):
 *   world/blocks/distribution/Conveyor.java  -> conveyor_update()
 *   world/blocks/distribution/Router.java    -> router_update()
 *   world/blocks/production/Drill.java       -> drill_update()
 *   world/blocks/storage/CoreBlock.java      -> accept() for BLOCK_CORE
 *
 * Simplifications for the DSi (documented in dsi/README.md):
 *   - one item per conveyor tile instead of a queue of up to 4
 *   - 1x1 drills instead of 2x2
 *   - integer math only (the DSi has no FPU)
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include "world.h"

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

    for (int i = 0; i < 14; i++) {
        OreId ore = (rng_next() % 5) < 3 ? ORE_COPPER : ORE_LEAD;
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
    ore_blob(w, w->core_x - 6, w->core_y + 4, 1, ORE_LEAD);

    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
            Tile *t = world_tile(w, w->core_x + dx, w->core_y + dy);
            t->block = BLOCK_CORE;
            t->ore = ORE_NONE;
            t->aux = (uint8_t)((dy + 1) * CORE_SIZE + (dx + 1));
        }

    w->core_items[ITEM_COPPER] = 200;
}

/* ------------------------------------------------------------------ */
/* Building                                                            */
/* ------------------------------------------------------------------ */

BuildResult world_can_place(const World *w, BlockId block, int x, int y) {
    const Tile *t = world_tile_c(w, x, y);
    if (!t) return BUILD_OUT_OF_BOUNDS;
    if (block >= BLOCK_COUNT || !block_defs[block].buildable) return BUILD_NOT_BUILDABLE;
    if (t->block != BLOCK_AIR) return BUILD_OCCUPIED;
    if (block == BLOCK_DRILL && content_drop((FloorId)t->floor, (OreId)t->ore) == ITEM_NONE)
        return BUILD_NO_ORE;
    for (int i = 0; i < ITEM_COUNT; i++)
        if (w->core_items[i] < block_defs[block].cost[i]) return BUILD_NO_RESOURCES;
    return BUILD_OK;
}

BuildResult world_place(World *w, BlockId block, int x, int y, int rot) {
    BuildResult r = world_can_place(w, block, x, y);
    if (r != BUILD_OK) return r;
    for (int i = 0; i < ITEM_COUNT; i++) w->core_items[i] -= block_defs[block].cost[i];
    Tile *t = world_tile(w, x, y);
    t->block = (uint8_t)block;
    t->rot = block_defs[block].rotatable ? (uint8_t)(rot & 3) : 0;
    t->item = ITEM_NONE;
    t->progress = 0;
    t->timer = 0;
    t->aux = 0;
    return BUILD_OK;
}

BuildResult world_remove(World *w, int x, int y) {
    Tile *t = world_tile(w, x, y);
    if (!t) return BUILD_OUT_OF_BOUNDS;
    if (t->block == BLOCK_CORE) return BUILD_PROTECTED;
    if (!block_defs[t->block].buildable) return BUILD_NOT_BUILDABLE;
    /* deconstructRefundMultiplier = 0.5 in the original */
    for (int i = 0; i < ITEM_COUNT; i++) {
        uint32_t v = w->core_items[i] + block_defs[t->block].cost[i] / 2;
        w->core_items[i] = v > CORE_CAPACITY ? CORE_CAPACITY : v;
    }
    t->block = BLOCK_AIR;
    t->rot = t->item = t->progress = t->timer = t->aux = 0;
    return BUILD_OK;
}

void world_rotate(World *w, int x, int y, int rot) {
    Tile *t = world_tile(w, x, y);
    if (t && block_defs[t->block].rotatable) t->rot = (uint8_t)(rot & 3);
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

/* Try to give `item` to the tile at (x,y); `dir` is the direction the item
 * is travelling in. Equivalent to Building.acceptItem + handleItem. */
static int accept_item(World *w, int x, int y, int dir, ItemId item) {
    Tile *t = world_tile(w, x, y);
    if (!t) return 0;
    switch (t->block) {
        case BLOCK_CORE:
            if (w->core_items[item] >= CORE_CAPACITY) return 0;
            w->core_items[item]++;
            return 1;
        case BLOCK_CONVEYOR:
            /* cannot be fed from the tile it points at */
            if (t->item != ITEM_NONE || t->rot == DIR_OPPOSITE(dir)) return 0;
            t->item = (uint8_t)item;
            t->progress = 0;
            return 1;
        case BLOCK_ROUTER:
            if (t->item != ITEM_NONE) return 0;
            t->item = (uint8_t)item;
            t->timer = 0;
            t->aux = (uint8_t)DIR_OPPOSITE(dir); /* side it came from */
            return 1;
        default:
            return 0;
    }
}

static void conveyor_update(World *w, Tile *t, int x, int y) {
    if (t->item == ITEM_NONE) return;
    if (t->progress < PROGRESS_MAX) {
        int p = t->progress + CONVEYOR_SPEED;
        t->progress = (uint8_t)(p > PROGRESS_MAX ? PROGRESS_MAX : p);
        return;
    }
    if (accept_item(w, x + dir_dx[t->rot], y + dir_dy[t->rot], t->rot, (ItemId)t->item)) {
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
        if (accept_item(w, x + dir_dx[d], y + dir_dy[d], d, (ItemId)t->item)) {
            t->item = ITEM_NONE;
            t->rot = (uint8_t)((d + 1) & 3);
            return;
        }
    }
}

static void drill_update(World *w, Tile *t, int x, int y) {
    ItemId drop = content_drop((FloorId)t->floor, (OreId)t->ore);
    if (drop == ITEM_NONE) return;
    t->item = (uint8_t)drop;
    if (t->progress < DRILL_CAPACITY) {
        if (++t->timer >= DRILL_TIME) {
            t->timer = 0;
            t->progress++;
        }
    }
    if (t->progress == 0) return;
    /* offload(): round-robin over the four sides */
    for (int i = 0; i < 4; i++) {
        int d = (t->rot + i) & 3;
        if (accept_item(w, x + dir_dx[d], y + dir_dy[d], d, drop)) {
            t->progress--;
            t->rot = (uint8_t)((d + 1) & 3);
            return;
        }
    }
}

void world_update(World *w) {
    for (int y = 0; y < WORLD_H; y++)
        for (int x = 0; x < WORLD_W; x++) {
            Tile *t = &w->tiles[y * WORLD_W + x];
            switch (t->block) {
                case BLOCK_CONVEYOR: conveyor_update(w, t, x, y); break;
                case BLOCK_ROUTER:   router_update(w, t, x, y); break;
                case BLOCK_DRILL:    drill_update(w, t, x, y); break;
                default: break;
            }
        }
    w->tick++;
}
