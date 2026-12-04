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
    GFX_CONVEYOR,                      /* + shape * 4 + rotation; animated */
    GFX_ROUTER = GFX_CONVEYOR + SPR_CONVEYOR_SHAPES * 4,
    GFX_JUNCTION,
    GFX_SORTER,                        /* + filter item (0 = none) */
    GFX_PRESS = GFX_SORTER + SPR_ITEMS + 1, /* + part (4) */
    GFX_WALL_COPPER = GFX_PRESS + 4,
    GFX_DRILL_IDLE,                    /* + (item - 1) * 4 + part */
    GFX_DRILL_SPIN = GFX_DRILL_IDLE + SPR_MINABLE * 4, /* same, animated rotator */
    GFX_CORE = GFX_DRILL_SPIN + SPR_MINABLE * 4,       /* + part (9) */
    GFX_DUO_BASE = GFX_CORE + CORE_SIZE * CORE_SIZE,  /* head is a rotated sprite */
    GFX_SPAWN,
    GFX_WALL_COPPER_LARGE,             /* + part (4) */
    GFX_BRIDGE = GFX_WALL_COPPER_LARGE + 4, /* 0 alone, 1 + dir: end piece towards dir */
    GFX_OVERFLOW = GFX_BRIDGE + 5,
    GFX_UNDERFLOW,
    GFX_POWER_NODE,
    GFX_SMELTER,                       /* + working * 4 + part */
    GFX_GENERATOR = GFX_SMELTER + 8,   /* + working */
    GFX_SCATTER_BASE = GFX_GENERATOR + 2, /* + part (4); head is a rotated sprite */
    GFX_HAIL_BASE = GFX_SCATTER_BASE + 4,
    GFX_RUBBLE1,                       /* 2x2 pieces of 16 px (32x32 decal) */
    GFX_RUBBLE2 = GFX_RUBBLE1 + 4,     /* 2x2 */
    GFX_RUBBLE3 = GFX_RUBBLE2 + 4,     /* 3x3 */
    /* interface, opaque: */
    GFX_BAR = GFX_RUBBLE3 + 9,         /* panel background */
    GFX_ICON,                          /* gfx_icon(): buildable block icons, 3 each */
    GFX_TAB = GFX_ICON + BUILDABLE_COUNT * 3,   /* + category * 2 + selected: category button */
    GFX_ROTATE = GFX_TAB + CAT_COUNT * 2,   /* rotate button */
    GFX_TREE,                          /* tech tree icon, on the button colour */
    GFX_MENU_ICON,                     /* + MENU_ICON_* * 2 + selected: title menu buttons */
    GFX_STRIP = GFX_MENU_ICON + 6 * 2, /* 8x8 tiles, see STRIP_* */
    GFX_COUNT = GFX_STRIP + 5
};

enum { ICON_NORMAL = 0, ICON_SELECTED, ICON_LOCKED };
/* gfx of a buildable block's toolbar icon in a state (ICON_*) */
int gfx_icon(BlockId b, int state);
enum { MENU_ICON_PLAY = 0, MENU_ICON_NEW, MENU_ICON_LOAD, MENU_ICON_SETTINGS, MENU_ICON_ABOUT, MENU_ICON_EXIT };

/* 8x8 tiles inside GFX_STRIP, numbered from STRIP_FIRST_TILE: the resource
 * strip of the top screen (item icons and digits) and lines and buttons of
 * the bottom screen. All opaque on the panel colour. */
#define STRIP_FIRST_TILE (GFX_STRIP * 4)
enum {
    STRIP_BLANK = 0,
    STRIP_ITEM = 0,        /* + item (ITEM_COPPER ...) */
    STRIP_DIGIT = ITEM_COUNT, /* + digit */
    STRIP_VLINE = STRIP_DIGIT + 10,
    STRIP_HLINE,
    STRIP_BUTTON,          /* lighter panel colour, behind button labels */
    STRIP_COUNT
};

#define GFX_TILE_BYTES 64                 /* 8x8 at 8 bits per pixel */
#define GFX_BYTES      (4 * GFX_TILE_BYTES)

/* Fill `pal` (256 BGR15 entries) with the shared palette. */
void gfx_palette(uint16_t *pal);

/* Draw every background gfx into `out` (GFX_COUNT * GFX_BYTES bytes). */
void gfx_build_tiles(uint8_t *out);

/* Animation: frame index for a tick, and the data to copy over the animated
 * slots. Both are contiguous, 4-byte aligned blocks. */
#define GFX_CONVEYOR_ANIM_BYTES (SPR_CONVEYOR_SHAPES * 4 * GFX_BYTES)
#define GFX_DRILL_ANIM_BYTES    (4 * GFX_BYTES)   /* per minable item */
int gfx_conveyor_frame(uint32_t tick);
int gfx_drill_frame(uint32_t tick);
const uint8_t *gfx_conveyor_data(int frame);
const uint8_t *gfx_drill_data(int item_index, int frame);

/* Which gfx to show for the floor and block layers at a world tile. */
int gfx_floor_at(World *w, int x, int y);
int gfx_block_at(World *w, int x, int y);

/* Minimap: palette entry for a world tile, and team colours for units. */
uint8_t gfx_minimap_color(World *w, int x, int y);
uint8_t gfx_team_color(int team);

/* Sprites: 8x8 item icons and square cursors (16 or 32 px). */
const uint8_t *gfx_item_sprite(ItemId item);

/* Piece drawn (as a 16x16 sprite) on the tiles between two linked bridges:
 * vertical = 0 for left/right links, 1 for up/down. */
const uint8_t *gfx_bridge_segment(int vertical);

/* Rotated sprites (art faces up): SPR_UNIT_PX square for units and turret
 * heads, SPR_BULLET_PX square for bullets. */
const uint8_t *gfx_unit_sprite(int unit_type);
/* the rotating head of a turret block (art faces up), NULL for others */
const uint8_t *gfx_turret_head_sprite(int block);
const uint8_t *gfx_bullet_sprite(int bullet_type);

/* Tech tree (the original's ResearchDialog), as 8x8 tiles at 8 bits per
 * pixel. A frame is 3x3 tiles in row order (corners, edges, middle) of the
 * original's button textures: Tex.button, buttonOver, buttonRed and
 * buttonDown (sprites.c, spr_frames). */
enum { FRAME_GRAY = 0, FRAME_ACCENT, FRAME_RED, FRAME_DOWN, FRAME_KINDS };
void gfx_build_frame(uint8_t out[9 * GFX_TILE_BYTES], int kind);
/* The middle of a node (2x2 tiles TL, TR, BL, BR) on black: the block's or
 * item's icon, in gray while it is not researched, or Icon.lock in
 * Pal.gray while its objectives are not complete. `tiles` is the
 * gfx_build_tiles() data. */
enum { NODE_ICON_NORMAL = 0, NODE_ICON_GRAY, NODE_ICON_LOCK };
void gfx_build_node_icon(uint8_t out[4 * GFX_TILE_BYTES], const uint8_t *tiles, TechContent c, int mode);
/* One cell of the lines between nodes, on black. Lines (4 px in the
 * original, 2 here) run along cell edges, through the nodes' centres
 * (cell corners): LINE_EDGE_* is a 1 px stripe along that edge, LINE_DOT_*
 * the corner pixel. In gray, and in the accent colour drawn on top. */
enum {
    LINE_EDGE_T = 1, LINE_EDGE_B = 2, LINE_EDGE_L = 4, LINE_EDGE_R = 8,
    LINE_DOT_TL = 16, LINE_DOT_TR = 32, LINE_DOT_BL = 64, LINE_DOT_BR = 128
};
void gfx_build_line(uint8_t out[GFX_TILE_BYTES], int gray, int lit);
/* An item icon on black, for the tech tree's info box. */
void gfx_build_item_on_black(uint8_t out[GFX_TILE_BYTES], ItemId item);
/* palette entries: panels, and the black of the frames */
uint8_t gfx_panel_color(void);
uint8_t gfx_black(void);

/* Rotation matrices: angles are quantised to GFX_ROTATIONS steps, one DS
 * affine matrix each. gfx_rotation_index() maps a facing angle (binary
 * degrees, 64 = up) to a matrix; gfx_affine() gives that matrix in 8.8 fixed
 * point, mapping screen offsets to texture offsets:
 *   tex_x = pa*X + pb*Y, tex_y = pc*X + pd*Y */
#define GFX_ROTATIONS 32
int gfx_rotation_index(int angle);
void gfx_affine(int index, int *pa, int *pb, int *pc, int *pd);
void gfx_build_cursor(uint8_t *out, int size_px, int valid);

#endif
