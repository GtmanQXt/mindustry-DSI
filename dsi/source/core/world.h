/*
 * Mindustry DSi - world: tile grid, map generation, building and simulation.
 *
 * Plays the role of mindustry.core.World, mindustry.world.Tile and the
 * update() logic of the Building classes (Conveyor, Router, Drill, CoreBlock)
 * of https://github.com/Anuken/Mindustry (GPLv3), rewritten in plain C with
 * no dynamic allocation so it fits the DSi (16 MB RAM, no FPU).
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#ifndef MDSI_WORLD_H
#define MDSI_WORLD_H

#include <stdint.h>
#include "content.h"

#define WORLD_W 64
#define WORLD_H 64

/* Directions use Mindustry's rotation order: 0 right, 1 up, 2 left, 3 down.
 * Screen y grows downwards, so "up" is -y. */
extern const int8_t dir_dx[4];
extern const int8_t dir_dy[4];
#define DIR_OPPOSITE(d) (((d) + 2) & 3)

typedef struct {
    uint8_t floor;    /* FloorId */
    uint8_t ore;      /* OreId */
    uint8_t block;    /* BlockId */
    uint8_t rot;      /* rotation; round-robin index for router/drill */
    uint8_t item;     /* ItemId carried (conveyor/router) or produced (drill) */
    uint8_t progress; /* conveyor: 0..PROGRESS_MAX; drill: items buffered */
    uint8_t timer;    /* drill/router timer */
    uint8_t aux;      /* router: direction the item came from; core: part index */
} Tile;

typedef enum {
    BUILD_OK = 0,
    BUILD_OUT_OF_BOUNDS,
    BUILD_OCCUPIED,
    BUILD_NOT_BUILDABLE,
    BUILD_NO_RESOURCES,
    BUILD_NO_ORE,
    BUILD_PROTECTED
} BuildResult;

typedef struct {
    Tile tiles[WORLD_W * WORLD_H];
    uint32_t core_items[ITEM_COUNT];
    int core_x, core_y;   /* centre tile of the core */
    uint32_t tick;
} World;

void world_generate(World *w, uint32_t seed);

Tile *world_tile(World *w, int x, int y);   /* NULL when out of bounds */

BuildResult world_can_place(const World *w, BlockId block, int x, int y);
BuildResult world_place(World *w, BlockId block, int x, int y, int rot);
BuildResult world_remove(World *w, int x, int y);
void world_rotate(World *w, int x, int y, int rot);

/* Advance the simulation by one tick (1/60 s). */
void world_update(World *w);

const char *build_result_text(BuildResult r);

#endif
