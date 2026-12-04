/*
 * Mindustry DSi - graphics: VRAM tile layout and sprite selection.
 *
 * Pixel data comes from the original Mindustry sprites, converted by
 * dsi/tools/convert_sprites.py into sprites.c (see that script).
 * Original project: https://github.com/Anuken/Mindustry (GPLv3).
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#ifndef MDSI_GFX_H
#define MDSI_GFX_H

#include <stdint.h>
#include "content.h"
#include "world.h"
#include "sprites.h"

/* One "gfx" = a 16x16 picture = four 8x8 hardware tiles (TL, TR, BL, BR).
 * Layout of the shared background tile set in VRAM: */
enum {
    GFX_EMPTY = 0,
    GFX_FLOOR = 1,     /* + (floor * variants + variant) * ORE_COUNT + ore */
    GFX_ROCK  = GFX_FLOOR + FLOOR_COUNT * SPR_FLOOR_VARIANTS * ORE_COUNT, /* + variant (2) */
    GFX_DARK  = GFX_ROCK + 2,          /* inside of a rock mass, like the original darkness */
    GFX_CONVEYOR,                      /* + rotation (4); animated */
    GFX_ROUTER = GFX_CONVEYOR + 4,
    GFX_WALL_COPPER,
    GFX_DRILL_IDLE,                    /* + (item - 1) * 4 + part */
    GFX_DRILL_SPIN = GFX_DRILL_IDLE + SPR_ITEMS * 4, /* same, animated rotator */
    GFX_CORE = GFX_DRILL_SPIN + SPR_ITEMS * 4,       /* + part (9) */
    GFX_COUNT = GFX_CORE + CORE_SIZE * CORE_SIZE
};

#define GFX_TILE_BYTES 64                 /* 8x8 at 8 bits per pixel */
#define GFX_BYTES      (4 * GFX_TILE_BYTES)

/* Fill `pal` (256 BGR15 entries) with the shared palette. */
void gfx_palette(uint16_t *pal);

/* Draw every background gfx into `out` (GFX_COUNT * GFX_BYTES bytes). */
void gfx_build_tiles(uint8_t *out);

/* Animation: frame index for a tick, and the data to copy over the animated
 * slots (GFX_CONVEYOR: 4 gfx; GFX_DRILL_SPIN: SPR_ITEMS * 4 gfx). */
int gfx_conveyor_frame(uint32_t tick);
int gfx_drill_frame(uint32_t tick);
const uint8_t *gfx_conveyor_data(int frame);
void gfx_drill_spin_data(int frame, uint8_t *out);

/* Which gfx to show for the floor and block layers at a world tile. */
int gfx_floor_at(World *w, int x, int y);
int gfx_block_at(World *w, int x, int y);

/* Sprites: 8x8 item icons and square cursors (16 or 32 px). */
const uint8_t *gfx_item_sprite(ItemId item);
void gfx_build_cursor(uint8_t *out, int size_px, int valid);

#endif
