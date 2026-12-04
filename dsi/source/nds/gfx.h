/*
 * Mindustry DSi - procedurally generated graphics.
 *
 * The original game loads its sprites from a texture atlas
 * (core/assets-raw/sprites). Until those are converted for the DS with grit,
 * this module draws simple 16x16 placeholders in code so the port has no
 * asset dependencies.
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#ifndef MDSI_GFX_H
#define MDSI_GFX_H

#include <stdint.h>
#include "content.h"

/* One "gfx" = a 16x16 picture = four 8x8 hardware tiles (TL, TR, BL, BR). */
enum {
    GFX_EMPTY = 0,
    GFX_FLOOR = 1,                                   /* + floor*ORE_COUNT + ore */
    GFX_ROCK  = GFX_FLOOR + FLOOR_COUNT * ORE_COUNT,
    GFX_CONVEYOR,                                    /* + rotation (4) */
    GFX_ROUTER = GFX_CONVEYOR + 4,
    GFX_DRILL,
    GFX_WALL_COPPER,
    GFX_CORE,                                        /* + part (9) */
    GFX_COUNT = GFX_CORE + CORE_SIZE * CORE_SIZE
};

#define GFX_TILE_BYTES 64                 /* 8x8 at 8 bits per pixel */
#define GFX_BYTES      (4 * GFX_TILE_BYTES)

/* Fill `pal` (256 BGR15 entries) with the shared palette. */
void gfx_palette(uint16_t *pal);

/* Draw every background gfx into `out` (GFX_COUNT * GFX_BYTES bytes). */
void gfx_build_tiles(uint8_t *out);

/* Sprites: 8x8 item icons and 16x16 cursors, same tile layout as above. */
void gfx_build_item_sprite(uint8_t *out64, ItemId item);
void gfx_build_cursor(uint8_t *out256, int valid);

#endif
