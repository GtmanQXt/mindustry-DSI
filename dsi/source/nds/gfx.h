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
 * gfx_build_tiles() draws every gfx into one buffer in RAM. Four ranges:
 *   - the fixed block set (top screen BG0): GFX_EMPTY up to GFX_FLOOR_SET:
 *     what is always in VRAM (rocks, the animated conveyors and drills);
 *   - the floor set (top screen BG1 floor, BG2 decals, BG3 items strip):
 *     GFX_FLOOR_SET up to GFX_BAR, at most 512 tiles;
 *   - the interface set (bottom screen): GFX_STRIP up to GFX_SUB_END;
 *   - virtual gfx (GFX_VIRT up to GFX_COUNT): the other blocks and the
 *     toolbar icons, only in RAM. main.c copies the ones on screen into
 *     free slots of the block set (after the fixed part) or into the icon
 *     slots of the interface set.
 * A gfx value can carry an extended palette number in bits 12..15 (drills:
 * the item they mine; toolbar icons: ICON_*). */
#define STRIP_TILES (ITEM_COUNT + 10 + 3)
#define STRIP_GFX   ((STRIP_TILES + 3) / 4)
/* the HUD's buttons (GFX_HUD + n); swap: the game to the other screen */
enum { HUD_ICON_MENU = 0, HUD_ICON_PAUSE, HUD_ICON_PLAY, HUD_ICON_TREE, HUD_ICON_SWAP, HUD_ICON_ROTATE,
       HUD_ICON_UNDO, HUD_ICON_CANCEL, HUD_ICON_INFO, HUD_ICONS };
#define GFX_ICON_SLOTS (ICON_SLOTS_HUD + 1)   /* the panel's blocks and the chosen one */
#define ICON_SLOTS_HUD 20
enum {
    GFX_EMPTY = 0,
    GFX_ROCK,                          /* + style (ROCK_*) * 2 + variant (2) */
    GFX_DARK = GFX_ROCK + ROCK_STYLES * 2,           /* inside of a rock mass, like the original darkness */
    GFX_CONVEYOR,                      /* + shape * 4 + rotation; animated */
    GFX_TICONVEYOR = GFX_CONVEYOR + SPR_CONVEYOR_SHAPES * 4,   /* titanium conveyor, the same */
    GFX_DRILL_IDLE = GFX_TICONVEYOR + SPR_CONVEYOR_SHAPES * 4, /* + kind (mechanical, pneumatic) * 4 + part */
    GFX_DRILL_SPIN = GFX_DRILL_IDLE + 8,   /* same, animated rotator */
    GFX_LASER_DRILL_IDLE = GFX_DRILL_SPIN + 8,  /* + part (9) */
    GFX_LASER_DRILL_SPIN = GFX_LASER_DRILL_IDLE + 9,

    GFX_FLOOR_SET = GFX_LASER_DRILL_SPIN + 9,   /* transparent */
    GFX_FLOOR,                         /* + (floor * variants + variant) * ORE_COUNT + ore */
    GFX_FLOOR_LIQUID = GFX_FLOOR + FLOOR_ORE_COUNT * SPR_FLOOR_VARIANTS * ORE_COUNT,   /* + floor - FLOOR_ORE_COUNT */
    GFX_FLOOR_DARK = GFX_FLOOR_LIQUID + SPR_LIQUID_FLOORS,
    GFX_FLOOR_HOT,                     /* + (floor - FLOOR_BASALT) * variants + variant */
    GFX_RUBBLE1 = GFX_FLOOR_HOT + SPR_HOT_FLOORS * SPR_FLOOR_VARIANTS,                       /* 2x2 pieces of 16 px (32x32 decal) */
    GFX_RUBBLE2 = GFX_RUBBLE1 + 4,     /* 2x2 */
    GFX_RUBBLE3 = GFX_RUBBLE2 + 4,     /* 3x3 */
    GFX_STRIP = GFX_RUBBLE3 + 9,       /* 8x8 tiles on both screens, see STRIP_* */

    GFX_HUD = GFX_STRIP + STRIP_GFX,   /* + HUD_ICON_*: the HUD's buttons, white on black (both screens) */
    GFX_BAR = GFX_HUD + HUD_ICONS,     /* panel background */
    GFX_TAB,                           /* + category * 2 + selected: category button */
    GFX_ROTATE = GFX_TAB + CAT_COUNT * 2,   /* rotate button */
    GFX_MENU_ICON,                     /* + MENU_ICON_* * 2 + selected: title menu buttons */
    GFX_ICON_SLOT = GFX_MENU_ICON + 6 * 2,  /* + n: toolbar icons copied by main.c */
    GFX_SIDEBAR = GFX_ICON_SLOT + GFX_ICON_SLOTS,   /* the ship's health bars: SIDEBAR_TILE */
    GFX_SHIP = GFX_SIDEBAR + 9,        /* the player's ship's icon (gfx_ship_icon) */
    GFX_SUB_END,

    GFX_VIRT = GFX_SUB_END,
    GFX_ROUTER = GFX_VIRT,
    GFX_JUNCTION,
    GFX_SORTER,                        /* + filter item (0 = none) */
    GFX_PRESS = GFX_SORTER + SPR_ITEMS + 1, /* + part (4) */
    GFX_WALL_COPPER = GFX_PRESS + 4,
    GFX_CORE,                          /* + part (9) */
    GFX_TURRET1 = GFX_CORE + CORE_SIZE * CORE_SIZE,  /* turret bases block-1, -2, -3, -4 (+part) */
    GFX_TURRET2,
    GFX_TURRET3 = GFX_TURRET2 + 4,
    GFX_TURRET4 = GFX_TURRET3 + 9,
    GFX_SPAWN = GFX_TURRET4 + 16,
    GFX_WALL_COPPER_LARGE,             /* + part (4) */
    GFX_BRIDGE = GFX_WALL_COPPER_LARGE + 4, /* 0 alone, 1 + dir: end piece towards dir */
    GFX_OVERFLOW = GFX_BRIDGE + 5,
    GFX_UNDERFLOW,
    GFX_POWER_NODE,
    GFX_SMELTER,                       /* + working * 4 + part */
    GFX_GENERATOR = GFX_SMELTER + 8,   /* + working */
    GFX_MIXER = GFX_GENERATOR + 2,     /* + part */
    GFX_COMPRESSOR = GFX_MIXER + 4,    /* + working * 4 + part */
    GFX_WEAVER = GFX_COMPRESSOR + 8,   /* + part */
    GFX_GENERIC = GFX_WEAVER + 4,      /* + SPR_GEN_*: blocks straight from their sprites */
    GFX_ICON = GFX_GENERIC + SPR_GENERIC,   /* gfx_icon(): buildable block icons */
    GFX_COUNT = GFX_ICON + BUILDABLE_COUNT
};
_Static_assert(GFX_COUNT < 4096, "gfx numbers have 12 bits");

#define GFX_PAL(n)    ((n) << 12)
/* extended palettes of the construction system (items no drill mines):
 * sites (the unbuilt part), build plans and plans to take a block down */
#define GFX_PAL_GHOST 15
#define GFX_PAL_PLAN  14
#define GFX_PAL_BREAK 12
/* shades of rock walls deep in a rock mass (items no drill mines either) */
#define GFX_PAL_SHADE1 9
#define GFX_PAL_SHADE2 10
#define GFX_PAL_SHADE3 11
#define GFX_EXT_PALS  16
#define GFX_ID(g)     ((g) & 0xfff)
#define GFX_PAL_OF(g) (((g) >> 12) & 15)

/* Map entry of part k (0..3) of a gfx on the top screen (block or floor
 * set) and on the bottom screen (interface set), with its palette. */
static inline uint16_t gfx_main_entry(int g, int k) {
    int id = GFX_ID(g);
    if (id >= GFX_FLOOR_SET) id -= GFX_FLOOR_SET;   /* floor set; virtual gfx: main.c maps them */
    return (uint16_t)((id * 4 + k) | (g & 0xf000));
}
/* a map entry of the block layer (BG0): its own tile set, so gfx ids
 * (fixed ones and the slots of virtual gfx) are tile numbers / 4 as they
 * are. gfx_main_entry is for the layers on the floor set. */
static inline uint16_t gfx_block_entry(int g, int k) {
    return (uint16_t)((GFX_ID(g) * 4 + k) | (g & 0xf000));
}
/* slots of the block set for virtual gfx */
/* the block set from gfx 128 on; gfx GFX_FLOOR_SET..127 of it are tile
 * numbers 512.. of the floor layer, where main.c keeps floor edges */
#define GFX_BLOCK_SLOT0 128
#define GFX_BLOCK_SLOTS (256 - GFX_BLOCK_SLOT0)
_Static_assert(GFX_FLOOR_SET < GFX_BLOCK_SLOT0, "no room for floor edges in the block set");
_Static_assert((GFX_BAR - GFX_FLOOR_SET) * 4 <= 512, "the floor set overflows its 32 KB");
static inline uint16_t gfx_sub_entry(int g, int k) {
    return (uint16_t)(((GFX_ID(g) - GFX_STRIP) * 4 + k) | (g & 0xf000));
}

/* toolbar icon states: the extended palette of the icon */
enum { ICON_NORMAL = 0, ICON_LOCKED, ICON_SELECTED, ICON_STATES };
/* gfx of a buildable block's toolbar icon in a state (ICON_*) (virtual:
 * copy it to a GFX_ICON_SLOT to show it) */
int gfx_icon(BlockId b, int state);
enum { MENU_ICON_PLAY = 0, MENU_ICON_NEW, MENU_ICON_CAMPAIGN, MENU_ICON_SETTINGS, MENU_ICON_ABOUT, MENU_ICON_EXIT };

/* 8x8 tiles inside GFX_STRIP: the resource strip of the top screen (item
 * icons and digits) and lines and buttons of the bottom screen. All opaque
 * on the panel colour. STRIP_FIRST_TILE numbers them in the whole buffer,
 * STRIP_MAIN / STRIP_SUB in the top and bottom screen tile sets. */
#define STRIP_FIRST_TILE (GFX_STRIP * 4)
#define STRIP_MAIN(s)    ((uint16_t)((GFX_STRIP - GFX_FLOOR_SET) * 4 + (s)))
#define STRIP_SUB(s)     ((uint16_t)(s))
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
/* Extended palettes: on the top screen's block layer, palette n is the
 * shared one with the marker colour turned into item n's (drills), and
 * GFX_PAL_GHOST the plan look of construction sites; on the
 * bottom screen, palette ICON_* colours a toolbar icon (locked: darker;
 * selected: on the lighter button colour). */
void gfx_ext_palette_main(uint16_t *pal, int item);

/* Floor edges (Floor.drawEdges): a neighbour floor of a higher blend id
 * spills a ragged border over the tile. gfx_floor_edge() gives the key of
 * quarter q (0..3: TL, TR, BL, BR, one 8x8 hardware tile) of floor gfx
 * `base` at (x, y), 0 when it has no edge; gfx_floor_edge_tile() draws
 * the quarter of that key (64 bytes) from the gfx in `tiles`. The same
 * keys carry the ores over floors without baked ores (snow, ice, moss...)
 * and the soft shadow blocks cast on the floor next to them
 * (BlockRenderer.drawShadows). */
uint32_t gfx_floor_edge(World *w, int x, int y, int base, int q);
void gfx_floor_edge_tile(const uint8_t *tiles, uint32_t key, uint8_t *out);
extern const uint8_t edge_stencil[48][6];

/* Lighting (LightRenderer): the ambient darkness of the sector (x256) and
 * the light level (0 lit .. 3 dark) of each tile of a view of tw x th
 * tiles from (tx0, ty0), with the lights of the core, units, working
 * generators and smelters and hot rocks. Returns 0 when nothing is dark. */
int gfx_ambient_dark(const World *w);
int gfx_light_levels(World *w, int tx0, int ty0, int tw, int th, uint8_t *lvl);
/* The smooth darkness over rock walls: the key of the darkened picture of
 * the rock at (x, y) (bit 31 set), 0 when it has none (lit, or all dark:
 * gfx_block_at gives GFX_DARK); gfx_wall_shade_tile() draws the gfx of a
 * key (GFX_BYTES) from the gfx in `tiles`. */
uint32_t gfx_wall_shade(World *w, int x, int y);
void gfx_wall_shade_tile(const uint8_t *tiles, uint32_t key, uint8_t *out);
/* A tile of a logic display (part_x, part_y of the block, gfx `g`) with
 * its picture (`px`: res x res RGB332, row 0 at the top) drawn inside its
 * frame, `inset` px wide; into `out` (GFX_BYTES). */
void gfx_display_tile(const uint8_t *tiles, int g, const uint8_t *px, int res, int inset,
                      int part_x, int part_y, uint8_t *out);
/* a gfx darkened to a light level (the GFX_PAL_SHADE* palettes) */
int gfx_shade(int g, int level);

void gfx_ext_palette_sub(uint16_t *pal, int state);
/* the shared palette's closest entry to colour `idx` of an extended
 * palette (sub = 0: top screen), for the PC previews */
uint8_t gfx_ext_index(int sub, int pal, uint8_t idx);

/* Draw every background gfx into `out` (GFX_COUNT * GFX_BYTES bytes). */
void gfx_build_tiles(uint8_t *out);
/* The core's items strip under the world (STRIP_* tiles). */
void gfx_fill_strip(const World *w, uint8_t out[32]);

/* The HUD's wave box: the player's ship between two health bars, as
 * HudFragment's SideBars (Pal.health, filled from the bottom). Each bar is
 * 4 tiles tall: tile `cell` (0 top .. 3) with n (0..8) rows filled, in the
 * bottom screen's tile numbers; the right bar is the left one flipped. */
#define SIDEBAR_CELLS 4
#define SIDEBAR_PX (SIDEBAR_CELLS * 8)
#define SIDEBAR_TILE(cell, n) ((GFX_SIDEBAR - GFX_STRIP) * 4 + (cell) * 9 + (n))
static inline int sidebar_fill(int cell, int px) {
    int n = px - (SIDEBAR_CELLS - 1 - cell) * 8;
    return n < 0 ? 0 : n > 8 ? 8 : n;
}
/* the ship's health in bar pixels (0 while it is dead) */
int gfx_ship_health_px(const World *w);
/* the ship's icon, 16x16 as a gfx (four 8x8 tiles), from its sprite */
void gfx_ship_icon(int unit_type, uint8_t out[256]);

/* Animation: frame index for a tick, and the data to copy over the animated
 * slots. Both are contiguous, 4-byte aligned blocks. */
#define GFX_CONVEYOR_ANIM_BYTES (SPR_CONVEYOR_SHAPES * 4 * GFX_BYTES)
#define GFX_DRILL_KINDS 3   /* mechanical, pneumatic, laser */
int gfx_conveyor_frame(uint32_t tick);
int gfx_drill_frame(uint32_t tick);
const uint8_t *gfx_conveyor_data(int frame);
int gfx_ticonveyor_frame(uint32_t tick);
const uint8_t *gfx_ticonveyor_data(int frame);
/* the animated rotator slot of a drill kind: first gfx and size in bytes */
int gfx_drill_slot(int kind, int *bytes);
const uint8_t *gfx_drill_data(int kind, int frame);

/* Which gfx to show for the floor and block layers at a world tile. */
int gfx_floor_at(World *w, int x, int y);
int gfx_block_at(World *w, int x, int y);
/* The ship's plans over a view of tw x th tiles from (x0,y0): the plan
 * index + 1 of each tile (0 = none), in row order. Then the block layer of
 * a tile with that plan over it (Block.drawPlan, drawBreaking). */
void gfx_plan_map(World *w, int x0, int y0, int tw, int th, uint16_t *out);
int gfx_block_planned(World *w, int x, int y, int plan);

/* Minimap: palette entry for a world tile, and team colours for units. */
uint8_t gfx_minimap_color(World *w, int x, int y);
/* a pixel of the minimap: `scale` x `scale` tiles from (x, y), a building's
 * colour if one is there; outside the map, dark */
uint8_t gfx_minimap_pixel(World *w, int x, int y, int scale);
uint8_t gfx_team_color(int team);

/* Sprites: 8x8 item icons and square cursors (16 or 32 px). */
const uint8_t *gfx_item_sprite(ItemId item);

/* Piece drawn (as a 16x16 sprite) on the tiles between two linked bridges:
 * vertical = 0 for left/right links, 1 for up/down. */
/* the piece between two linked bridges: kind 0 bridge conveyor, 1 bridge
 * conduit, 2 phase conduit, 3 phase conveyor (gfx_bridge_kind(block), -1
 * for other blocks) */
#define GFX_BRIDGE_KINDS 4
int gfx_bridge_kind(int block);
const uint8_t *gfx_bridge_segment(int kind, int vertical);
/* liquid icons: 16x16 in 8x8 tiles, and 8x8 */
const uint8_t *gfx_liquid_icon(int liquid);
const uint8_t *gfx_liquid_small(int liquid);

/* Rotated sprites (art faces up): units (*size_px: 32 or 64, square, in
 * the sharded colours), SPR_UNIT_PX square for turret heads, SPR_BULLET_PX
 * square for bullets. */
const uint8_t *gfx_unit_sprite(int unit_type, int *size_px);
/* extended sprite palettes: normal, crux units, the white hit flash */
enum { GFX_SPR_PAL_NORMAL = 0, GFX_SPR_PAL_CRUX, GFX_SPR_PAL_WHITE, GFX_SPR_PAL_SHADOW, GFX_SPR_PALS };
/* UnitType.drawShadow: a flying unit's shadow at (shadowTX, shadowTY) =
 * (-12, -13) world units, in Pal.shadow (black at 0.22): drawn in black
 * (GFX_SPR_PAL_SHADOW) as semi-transparent sprites, the floor keeping
 * GFX_SHADOW_KEEP / 16 of its light */
#define GFX_SHADOW_DX (-24)
#define GFX_SHADOW_DY 26
#define GFX_SHADOW_KEEP 12
/* a palette colour as it looks under a shadow */
uint8_t gfx_shadow_index(uint8_t c);
/* boulder props: the one on a tile (or -1) and its 32x32 sprite, drawn
 * centred on the tile */
#define GFX_BOULDERS 8
int gfx_boulder(World *w, int x, int y);
const uint8_t *gfx_boulder_sprite(int b);
void gfx_sprite_ext_palette(uint16_t *pal, int slot);
/* a pixel of a unit sprite as a team shows it (for drawing without the
 * extended palettes) */
uint8_t gfx_team_index(uint8_t c, int team);
/* the rotating head of a turret block (art faces up), NULL for others;
 * *size_px: 32 or 64 */
const uint8_t *gfx_turret_head_sprite(int block, int *size_px);
/* a 32 px piece of a beam (BeamKind), vertical */
const uint8_t *gfx_beam_sprite(int kind);
/* how many frames a beam of each kind stays on screen */
extern const uint8_t gfx_beam_life[BEAM_KINDS];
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
/* the panel frame's inner black; the lit background of selected buttons */
uint8_t gfx_lit_color(void);
/* palette entries: panels, and the black of the frames */
uint8_t gfx_panel_color(void);
uint8_t gfx_black(void);

/* Rotation matrices: angles are quantised to GFX_ROTATIONS steps, one DS
 * affine matrix each. gfx_rotation_index() maps a facing angle (binary
 * degrees, 64 = up) to a matrix; gfx_affine() gives that matrix in 8.8 fixed
 * point, mapping screen offsets to texture offsets:
 *   tex_x = pa*X + pb*Y, tex_y = pc*X + pd*Y */
#define GFX_ROTATIONS 32
void gfx_quarter_offset(int angle, int quarter, int *dx, int *dy);
int gfx_rotation_index(int angle);
void gfx_affine(int index, int *pa, int *pb, int *pc, int *pd);
void gfx_build_cursor(uint8_t *out, int size_px, int valid);
/* Placement.drawArrow: the place-arrow over the block to place, 32x32
 * (sprite tiles), pointing up (vertical) or right, in Pal.accent over
 * Pal.accentBack, or Pal.remove where it cannot go */
void gfx_build_arrow(uint8_t *out, int vertical, int valid);
/* the block about to be placed, drawn like a plan under the cursor by
 * gfx_plan_map / gfx_block_planned (block 0: none) */
#define GFX_PREVIEW_PLAN 0xfffe
void gfx_set_preview(int block, int x, int y, int rot, int valid);

/* The description of a block, item or liquid (the original's
 * `*.description`, descriptions.c) in a box across the top of the top
 * screen: a frame, the name in Pal.accent and the text in light gray,
 * wrapped at DESC_TEXT_W characters. gfx_desc_layout() fills a cell grid
 * with DESC_* codes and returns its rows (0: nothing to show); the codes
 * are the tiles of gfx_build_desc_tiles(), with DESC_ACCENT for the second
 * palette of gfx_desc_ext_palette(). */
#define DESC_COLS       32
#define DESC_TEXT_W     (DESC_COLS - 2)
#define DESC_MAX_LINES  12
#define DESC_MAX_ROWS   (DESC_MAX_LINES + 3)
#define DESC_FRAME      0         /* + 0..8: the frame's parts */
#define DESC_GLYPH      9         /* + character - 32 */
#define DESC_TILES      (DESC_GLYPH + 96)
#define DESC_ACCENT     0x8000
#define DESC_NONE       0xffff
void gfx_build_desc_tiles(uint8_t out[DESC_TILES * GFX_TILE_BYTES]);
void gfx_desc_ext_palette(uint16_t out[256], int accent);
int gfx_desc_layout(TechContent c, uint16_t cells[DESC_MAX_ROWS][DESC_COLS]);
const char *gfx_description(TechContent c);

/* `label` in at most `width` columns (out: width + 1 bytes): the longer
 * words shortened to 4 letters and a dot, from the first, until it fits
 * ("Extractor petroleo" -> "Extr. petroleo"); cut only if that is not
 * enough */
void gfx_short_label(const char *label, int width, char *out);

#endif
