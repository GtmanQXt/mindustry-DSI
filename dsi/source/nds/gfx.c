/*
 * Mindustry DSi - graphics built from the original Mindustry sprites.
 * Original project: https://github.com/Anuken/Mindustry (GPLv3).
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include "gfx.h"
#include "trig.h"

#include <string.h>

_Static_assert(SPR_ITEMS == ITEM_COUNT - 1, "sprites.c is out of date: run convert_sprites.py");
_Static_assert(SPR_MINABLE == ITEM_MINABLE_COUNT, "sprites.c is out of date: run convert_sprites.py");
_Static_assert(BULLET_TYPE_COUNT == sizeof(spr_bullets) / sizeof(spr_bullets[0]),
               "sprites.c is out of date: run convert_sprites.py");
_Static_assert(GFX_COUNT * 4 <= 1024, "too many background tiles for one tile set");

void gfx_palette(uint16_t *pal) {
    memcpy(pal, spr_palette, 256 * sizeof(uint16_t));
}

static void put(uint8_t *out, int gfx, const uint8_t *src) {
    memcpy(out + gfx * GFX_BYTES, src, GFX_BYTES);
}

/* pixel (x, y) of a 16x16 gfx: four 8x8 tiles TL, TR, BL, BR */
static uint8_t *gfx_px(uint8_t *out, int gfx, int x, int y) {
    return out + gfx * GFX_BYTES + ((y / 8) * 2 + x / 8) * GFX_TILE_BYTES + (y % 8) * 8 + x % 8;
}

/* the palette entry closest to a BGR15 colour */
static uint8_t nearest(int r, int g, int b) {
    int best = 1 << 30;
    uint8_t idx = SPR_PAL_WHITE;
    for (int i = SPR_PAL_WHITE; i < 256; i++) {
        uint16_t c = spr_palette[i];
        int dr = (c & 31) - r, dg = ((c >> 5) & 31) - g, db = ((c >> 10) & 31) - b;
        int d = dr * dr + dg * dg + db * db;
        if (d < best) { best = d; idx = (uint8_t)i; }
    }
    return idx;
}

/* gfx (top-left part) that shows a block in the toolbar */
static int icon_source(BlockId b) {
    switch (b) {
        case BLOCK_CONVEYOR:       return GFX_CONVEYOR;      /* straight, right */
        case BLOCK_JUNCTION:       return GFX_JUNCTION;
        case BLOCK_ROUTER:         return GFX_ROUTER;
        case BLOCK_SORTER:         return GFX_SORTER;
        case BLOCK_BRIDGE:         return GFX_BRIDGE;
        case BLOCK_OVERFLOW_GATE:  return GFX_OVERFLOW;
        case BLOCK_UNDERFLOW_GATE: return GFX_UNDERFLOW;
        case BLOCK_DRILL:          return GFX_DRILL_IDLE;    /* copper */
        case BLOCK_GRAPHITE_PRESS: return GFX_PRESS;
        case BLOCK_SILICON_SMELTER: return GFX_SMELTER;
        case BLOCK_COMBUSTION_GENERATOR: return GFX_GENERATOR;
        case BLOCK_POWER_NODE:     return GFX_POWER_NODE;
        case BLOCK_WALL_COPPER:    return GFX_WALL_COPPER;
        case BLOCK_WALL_COPPER_LARGE: return GFX_WALL_COPPER_LARGE;
        case BLOCK_DUO:            return GFX_DUO_BASE;
        default:                   return GFX_EMPTY;
    }
}

/* Toolbar icons, like the original's block selection table: the block at
 * 16x16 (2x2 blocks halved) on the bar colour; the selected one framed in
 * the cursor colour. Uses gfx already in `out`. */
static void build_toolbar(uint8_t *out) {
    uint8_t bar = nearest(5, 5, 6), lit = nearest(10, 10, 11);
    memset(out + GFX_BAR * GFX_BYTES, bar, GFX_BYTES);
    for (int b = 0; b < BLOCK_COUNT; b++)
        for (int sel = 0; sel < 2; sel++) {
            int g = GFX_ICON + b * 2 + sel, src = icon_source((BlockId)b);
            int size = block_defs[b].size;
            for (int y = 0; y < 16; y++)
                for (int x = 0; x < 16; x++) {
                    uint8_t c = 0;
                    if (src != GFX_EMPTY && size == 2) {
                        /* 32x32 from the four parts, one pixel of each 2x2 */
                        static const int8_t pick[4][2] = { {0, 0}, {1, 1}, {1, 0}, {0, 1} };
                        for (int k = 0; k < 4 && !c; k++) {
                            int X = x * 2 + pick[k][0], Y = y * 2 + pick[k][1];
                            c = *gfx_px(out, src + (Y / 16) * 2 + X / 16, X % 16, Y % 16);
                        }
                    } else if (src != GFX_EMPTY) {
                        c = *gfx_px(out, src, x, y);
                    }
                    if (b == BLOCK_DUO) {
                        /* the turret head (a 32x32 sprite in 8x8 tiles) over the base */
                        int X = x + 8, Y = y + 8;
                        uint8_t h = spr_duo_head[((Y / 8) * 4 + X / 8) * 64 + (Y % 8) * 8 + X % 8];
                        if (h) c = h;
                    }
                    int edge = x == 0 || y == 0 || x == 15 || y == 15;
                    if (sel && edge) c = SPR_PAL_CURSOR_OK;
                    else if (x == 15) c = bar;   /* gap between icons */
                    else if (!c) c = sel ? lit : bar;
                    *gfx_px(out, g, x, y) = c;
                }
        }
    /* rotate button: an arrow pointing right, turned for each rotation */
    for (int d = 0; d < 4; d++)
        for (int y = 0; y < 16; y++)
            for (int x = 0; x < 16; x++) {
                int rx = d == 0 ? x : d == 1 ? 15 - y : d == 2 ? 15 - x : y;
                int ry = d == 0 || d == 2 ? y : x;
                int dy2 = 2 * ry - 15;   /* twice the distance to the middle line */
                if (dy2 < 0) dy2 = -dy2;
                int shaft = rx >= 2 && rx <= 9 && dy2 <= 1;
                int head = rx >= 8 && rx <= 13 && dy2 <= 2 * (13 - rx) + 1;
                *gfx_px(out, GFX_ARROW + d, x, y) = shaft || head ? SPR_PAL_WHITE : bar;
            }
}

void gfx_build_tiles(uint8_t *out) {
    memset(out, 0, GFX_COUNT * GFX_BYTES);  /* GFX_EMPTY stays transparent */

    for (int f = 0; f < FLOOR_COUNT; f++)
        for (int v = 0; v < SPR_FLOOR_VARIANTS; v++)
            for (int o = 0; o < ORE_COUNT; o++)
                put(out, GFX_FLOOR + (f * SPR_FLOOR_VARIANTS + v) * ORE_COUNT + o, spr_floor[f][v][o]);

    put(out, GFX_ROCK, spr_rock[0]);
    put(out, GFX_ROCK + 1, spr_rock[1]);

    /* darkness inside rock masses: the darkest colour of the palette */
    uint8_t dark = SPR_PAL_WHITE;
    int best = 3 * 31 + 1;
    for (int i = SPR_PAL_WHITE + 1; i < 256; i++) {
        uint16_t c = spr_palette[i];
        int lum = (c & 31) + ((c >> 5) & 31) + ((c >> 10) & 31);
        if (lum < best) { best = lum; dark = (uint8_t)i; }
    }
    memset(out + GFX_DARK * GFX_BYTES, dark, GFX_BYTES);

    memcpy(out + GFX_CONVEYOR * GFX_BYTES, spr_conveyor[0], GFX_CONVEYOR_ANIM_BYTES);
    put(out, GFX_ROUTER, spr_router);
    put(out, GFX_JUNCTION, spr_junction);
    for (int i = 0; i <= SPR_ITEMS; i++) put(out, GFX_SORTER + i, spr_sorter[i]);
    for (int p = 0; p < 4; p++) put(out, GFX_PRESS + p, spr_press[p]);
    put(out, GFX_WALL_COPPER, spr_wall_copper);
    for (int i = 0; i < SPR_MINABLE; i++)
        for (int p = 0; p < 4; p++) {
            put(out, GFX_DRILL_IDLE + i * 4 + p, spr_drill[i][0][p]);
            put(out, GFX_DRILL_SPIN + i * 4 + p, spr_drill[i][0][p]);
        }
    for (int p = 0; p < CORE_SIZE * CORE_SIZE; p++) put(out, GFX_CORE + p, spr_core[p]);
    put(out, GFX_DUO_BASE, spr_duo_base);
    put(out, GFX_SPAWN, spr_spawn);
    for (int p = 0; p < 4; p++) put(out, GFX_WALL_COPPER_LARGE + p, spr_wall_copper_large[p]);
    for (int i = 0; i < 5; i++) put(out, GFX_BRIDGE + i, spr_bridge[i]);
    put(out, GFX_OVERFLOW, spr_overflow);
    put(out, GFX_UNDERFLOW, spr_underflow);
    put(out, GFX_POWER_NODE, spr_power_node);
    for (int on = 0; on < 2; on++)
        for (int p = 0; p < 4; p++) put(out, GFX_SMELTER + on * 4 + p, spr_smelter[on][p]);
    put(out, GFX_GENERATOR, spr_generator[0]);
    put(out, GFX_GENERATOR + 1, spr_generator[1]);
    for (int p = 0; p < 4; p++) put(out, GFX_RUBBLE1 + p, spr_rubble1[p]);
    for (int p = 0; p < 4; p++) put(out, GFX_RUBBLE2 + p, spr_rubble2[p]);
    for (int p = 0; p < 9; p++) put(out, GFX_RUBBLE3 + p, spr_rubble3[p]);
    build_toolbar(out);
}

/* Conveyor.draw(): frame = time * speed * 8 % 4, speed = 0.035 */
int gfx_conveyor_frame(uint32_t tick) { return (int)((tick * 28 / 100) % SPR_CONVEYOR_FRAMES); }

/* Drill rotator turns at rotateSpeed = 2 degrees per tick; the sprite repeats
 * every 90 degrees, split into SPR_DRILL_FRAMES steps. */
int gfx_drill_frame(uint32_t tick) {
    return (int)((tick * 2 * SPR_DRILL_FRAMES / 90) % SPR_DRILL_FRAMES);
}

const uint8_t *gfx_conveyor_data(int frame) { return spr_conveyor[frame][0][0]; }

const uint8_t *gfx_drill_data(int item_index, int frame) { return spr_drill[item_index][frame][0]; }

static uint32_t tile_hash(int x, int y) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

static int is_rock(World *w, int x, int y) {
    Tile *t = world_tile(w, x, y);
    return !t || t->block == BLOCK_ROCK;
}

int gfx_floor_at(World *w, int x, int y) {
    Tile *t = world_tile(w, x, y);
    if (!t) return GFX_DARK;
    int v = (int)(tile_hash(x, y) % SPR_FLOOR_VARIANTS);
    return GFX_FLOOR + (t->floor * SPR_FLOOR_VARIANTS + v) * ORE_COUNT + t->ore;
}

int gfx_block_at(World *w, int x, int y) {
    Tile *t = world_tile(w, x, y);
    if (!t) return GFX_EMPTY;
    switch (t->block) {
        case BLOCK_ROCK:
            if (is_rock(w, x + 1, y) && is_rock(w, x - 1, y) &&
                is_rock(w, x, y + 1) && is_rock(w, x, y - 1))
                return GFX_DARK;
            return GFX_ROCK + (int)(tile_hash(x, y) & 1);
        case BLOCK_CONVEYOR: {
            /* sprite (0..4) + mirror -> index in CONVEYOR_SHAPES of the converter */
            static const uint8_t shape_of[5][2] = { {0, 0}, {1, 2}, {3, 4}, {5, 5}, {6, 6} };
            int flip, type = world_conveyor_blend(w, x, y, &flip);
            return GFX_CONVEYOR + shape_of[type][flip] * 4 + t->rot;
        }
        case BLOCK_ROUTER:      return GFX_ROUTER;
        case BLOCK_JUNCTION:    return GFX_JUNCTION;
        case BLOCK_SORTER:      return GFX_SORTER + t->aux;
        case BLOCK_GRAPHITE_PRESS: return GFX_PRESS + t->part;
        case BLOCK_DUO:         return GFX_DUO_BASE;
        case BLOCK_SPAWN:       return GFX_SPAWN;
        case BLOCK_WALL_COPPER: return GFX_WALL_COPPER;
        case BLOCK_WALL_COPPER_LARGE: return GFX_WALL_COPPER_LARGE + t->part;
        case BLOCK_OVERFLOW_GATE:  return GFX_OVERFLOW;
        case BLOCK_UNDERFLOW_GATE: return GFX_UNDERFLOW;
        case BLOCK_POWER_NODE:     return GFX_POWER_NODE;
        case BLOCK_COMBUSTION_GENERATOR: return GFX_GENERATOR + world_generator_working(w, x, y);
        case BLOCK_SILICON_SMELTER: {
            int ox, oy;
            world_origin(w, x, y, &ox, &oy);
            return GFX_SMELTER + world_smelter_working(w, ox, oy) * 4 + t->part;
        }
        case BLOCK_BRIDGE: {
            /* the end piece points along the link, or back at the bridge
             * that feeds this one */
            int lx, ly;
            if (world_bridge_link(w, x, y, &lx, &ly)) return GFX_BRIDGE + 1 + t->rot;
            for (int d = 0; d < 4; d++)
                for (int k = 1; k <= BRIDGE_RANGE; k++) {
                    int bx = x + dir_dx[d] * k, by = y + dir_dy[d] * k;
                    if (world_bridge_link(w, bx, by, &lx, &ly) && lx == x && ly == y) return GFX_BRIDGE + 1 + d;
                }
            return GFX_BRIDGE;
        }
        case BLOCK_CORE:        return GFX_CORE + t->part;
        case BLOCK_DRILL: {
            int ox, oy;
            world_origin(w, x, y, &ox, &oy);
            Tile *o = world_tile(w, ox, oy);
            if (!o->item) return GFX_EMPTY;
            /* the rotator only spins while the drill is working */
            int base = o->progress < DRILL_CAPACITY ? GFX_DRILL_SPIN : GFX_DRILL_IDLE;
            return base + (o->item - 1) * 4 + t->part;
        }
        default:
            return GFX_EMPTY;
    }
}

const uint8_t *gfx_item_sprite(ItemId item) { return spr_items[item - 1]; }

const uint8_t *gfx_bridge_segment(int vertical) { return spr_bridge_seg[vertical ? 1 : 0]; }

const uint8_t *gfx_unit_sprite(int unit_type) {
    switch (unit_type) {
        case UNIT_CRAWLER: return spr_crawler;
        case UNIT_FLARE:   return spr_flare;
        case UNIT_ALPHA:   return spr_alpha;
        default:           return spr_dagger;
    }
}
const uint8_t *gfx_duo_head_sprite(void) { return spr_duo_head; }
const uint8_t *gfx_bullet_sprite(int bullet_type) { return spr_bullets[bullet_type]; }

int gfx_rotation_index(int angle) {
    return ((angle + 256 / GFX_ROTATIONS / 2) & 255) * GFX_ROTATIONS / 256;
}

/* The art faces up (angle 64); rotating it counter-clockwise by
 * theta = angle - 64 needs the inverse map screen -> texture:
 *   [ cos  -sin ]
 *   [ sin   cos ]   (screen y grows downwards) */
void gfx_affine(int index, int *pa, int *pb, int *pc, int *pd) {
    int theta = index * 256 / GFX_ROTATIONS - 64;
    int c = trig_cos(theta) / 16, s = trig_sin(theta) / 16;   /* 4096 -> 256 */
    *pa = c;
    *pb = -s;
    *pc = s;
    *pd = c;
}

/* Corner brackets like the original placement cursor. `out` receives
 * (size_px/8)^2 tiles in 1D sprite order (row by row of 8x8 tiles). */
void gfx_build_cursor(uint8_t *out, int size_px, int valid) {
    uint8_t col = valid ? SPR_PAL_CURSOR_OK : SPR_PAL_CURSOR_BAD;
    int n = size_px / 8, len = size_px / 3, last = size_px - 1;
    memset(out, 0, (size_t)(size_px * size_px));
    for (int y = 0; y < size_px; y++)
        for (int x = 0; x < size_px; x++) {
            int edge_x = x < 2 || x > last - 2, edge_y = y < 2 || y > last - 2;
            int near_x = x < len || x > last - len, near_y = y < len || y > last - len;
            if ((edge_x && near_y) || (edge_y && near_x)) {
                int tile = (y / 8) * n + x / 8;
                out[tile * 64 + (y % 8) * 8 + x % 8] = col;
            }
        }
}
