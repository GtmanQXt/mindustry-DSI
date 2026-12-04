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

/* Multi-tile blocks (drill 2x2, core 3x3) store the block id in every tile
 * they cover; `part` is the tile's index inside the block (dy*size + dx), so
 * part 0 is the top-left "origin" tile, which holds the block's state. */
typedef struct {
    uint8_t floor;    /* FloorId */
    uint8_t ore;      /* OreId */
    uint8_t block;    /* BlockId */
    uint8_t part;     /* index inside a multi-tile block, 0 = origin */
    uint8_t rot;      /* rotation; round-robin index for router/drill/press;
                         sorter: which side gets the next item */
    uint8_t item;     /* ItemId carried (conveyor/router) or mined (drill) */
    uint8_t progress; /* conveyor: 0..PROGRESS_MAX; drill: items buffered;
                         press: coal stored */
    uint8_t aux;      /* router: side the item came from; drill: ore tiles;
                         sorter: filter item; press: graphite stored */
    uint16_t timer;   /* drill progress / router delay / press craft time */
    uint8_t slot_item[4]; /* junction: item crossing in each direction */
    uint8_t slot_time[4]; /* junction: ticks spent by that item */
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

/* Origin (top-left) tile of the block covering (x,y). */
void world_origin(const World *w, int x, int y, int *ox, int *oy);

/* Item a drill placed with its origin at (x,y) would mine, and on how many
 * of its tiles (the "dominant item" of Drill.java). */
ItemId world_drill_ore(const World *w, int x, int y, int size, int *count);

/* Drill.getDrillTime(): progress needed per item. Each tick a drill adds one
 * unit of progress per ore tile it covers. */
uint32_t drill_delay(ItemId item);

/* (x,y) is the origin (top-left) of the block for multi-tile blocks;
 * world_remove and world_rotate accept any tile of the block. */
BuildResult world_can_place(const World *w, BlockId block, int x, int y);
BuildResult world_place(World *w, BlockId block, int x, int y, int rot);
BuildResult world_remove(World *w, int x, int y);
void world_rotate(World *w, int x, int y, int rot);

/* Set the item a sorter lets through (ITEM_NONE: send everything aside). */
void world_configure(World *w, int x, int y, ItemId item);

/* Conveyor autotiling, as Autotiler.buildBlending() in the original:
 * returns which conveyor sprite to use (0 straight, 1 curve, 2 T with back
 * input, 3 inputs on all sides, 4 inputs on both sides but not the back)
 * and whether it must be mirrored across the belt (*flip). */
int world_conveyor_blend(World *w, int x, int y, int *flip);

/* Is the graphite press with origin (x,y) crafting right now? */
int world_press_working(const World *w, int x, int y);

/* Advance the simulation by one tick (1/60 s). */
void world_update(World *w);

const char *build_result_text(BuildResult r);

#endif
