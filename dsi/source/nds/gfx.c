/*
 * Mindustry DSi - procedurally generated placeholder graphics.
 * Colours approximate the original sprites/palette of
 * https://github.com/Anuken/Mindustry (GPLv3).
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include "gfx.h"

#include <string.h>

/* Palette indices. 0 is transparent. */
enum {
    C_CLEAR = 0,
    C_STONE, C_STONE_D, C_STONE_L,
    C_SAND, C_SAND_D, C_SAND_L,
    C_DSAND, C_DSAND_D, C_DSAND_L,
    C_COPPER, C_COPPER_D, C_COPPER_L,
    C_LEAD, C_LEAD_D, C_LEAD_L,
    C_ROCK, C_ROCK_D, C_ROCK_L,
    C_METAL, C_METAL_D, C_METAL_L,
    C_BELT, C_ARROW,
    C_ACCENT, C_ACCENT_D,
    C_CORE, C_CORE_D,
    C_ITEM_SAND,
    C_OUTLINE,
    C_OK, C_BAD, C_WHITE,
    C_COUNT
};

static const uint32_t palette_rgb[C_COUNT] = {
    [C_CLEAR]  = 0x000000,
    [C_STONE]  = 0x55565e, [C_STONE_D]  = 0x47474f, [C_STONE_L]  = 0x63646d,
    [C_SAND]   = 0xc79e6c, [C_SAND_D]   = 0xb08a5b, [C_SAND_L]   = 0xd8b27f,
    [C_DSAND]  = 0x6e5a4a, [C_DSAND_D]  = 0x5d4b3d, [C_DSAND_L]  = 0x7d6857,
    [C_COPPER] = 0xd99d73, [C_COPPER_D] = 0xa8724f, [C_COPPER_L] = 0xf0c3a0,
    [C_LEAD]   = 0x8c7fa9, [C_LEAD_D]   = 0x6b5f88, [C_LEAD_L]   = 0xb0a6cc,
    [C_ROCK]   = 0x3b3b41, [C_ROCK_D]   = 0x2b2b30, [C_ROCK_L]   = 0x4d4d55,
    [C_METAL]  = 0x8a8b97, [C_METAL_D]  = 0x55565f, [C_METAL_L]  = 0xc4c5d0,
    [C_BELT]   = 0x2c2d33, [C_ARROW]    = 0x9a9ca8,
    [C_ACCENT] = 0xffd37f, [C_ACCENT_D] = 0xd39d43,
    [C_CORE]   = 0x5e5f66, [C_CORE_D]   = 0x3c3d42,
    [C_ITEM_SAND] = 0xf7cba4,
    [C_OUTLINE] = 0x1c1c20,
    [C_OK] = 0x7cf27c, [C_BAD] = 0xff5555, [C_WHITE] = 0xffffff,
};

void gfx_palette(uint16_t *pal) {
    memset(pal, 0, 256 * sizeof(uint16_t));
    for (int i = 0; i < C_COUNT; i++) {
        uint32_t c = palette_rgb[i];
        unsigned r = (c >> 16) & 0xff, g = (c >> 8) & 0xff, b = c & 0xff;
        pal[i] = (uint16_t)((r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10));
    }
}

/* ------------------------------------------------------------------ */
/* 16x16 canvas helpers                                                */
/* ------------------------------------------------------------------ */

typedef uint8_t Canvas[16][16];

static void fill(Canvas c, uint8_t col) { memset(c, col, sizeof(Canvas)); }

static void rect(Canvas c, int x0, int y0, int x1, int y1, uint8_t col) {
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++)
            if (x >= 0 && y >= 0 && x < 16 && y < 16) c[y][x] = col;
}

static void outline(Canvas c, int x0, int y0, int x1, int y1, uint8_t col) {
    rect(c, x0, y0, x1, y0, col);
    rect(c, x0, y1, x1, y1, col);
    rect(c, x0, y0, x0, y1, col);
    rect(c, x1, y0, x1, y1, col);
}

static uint32_t hash(uint32_t a) {
    a ^= a >> 16; a *= 0x7feb352du;
    a ^= a >> 15; a *= 0x846ca68bu;
    a ^= a >> 16;
    return a;
}

/* Floor texture: base colour with darker and lighter speckles. */
static void speckle(Canvas c, uint8_t base, uint8_t dark, uint8_t light, uint32_t seed) {
    fill(c, base);
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            uint32_t h = hash(seed * 977u + (uint32_t)(y * 16 + x)) & 15;
            if (h == 0) c[y][x] = dark;
            else if (h == 1) c[y][x] = light;
        }
}

/* Ore overlay: a few small pebbles, like the original ore sprites. */
static void ore_pebbles(Canvas c, uint8_t col, uint8_t dark, uint8_t light) {
    static const int8_t pos[][2] = { {2, 3}, {9, 2}, {5, 8}, {11, 9}, {3, 12}, {10, 13} };
    for (unsigned i = 0; i < sizeof(pos) / sizeof(pos[0]); i++) {
        int x = pos[i][0], y = pos[i][1];
        rect(c, x, y, x + 2, y + 1, col);
        rect(c, x, y + 2, x + 2, y + 2, dark);
        c[y][x] = light;
    }
}

/* dst = src rotated 90 degrees counter-clockwise (right -> up). */
static void rotate_ccw(Canvas dst, Canvas src) {
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++)
            dst[y][x] = src[x][15 - y];
}

/* Store a 16x16 canvas as four 8x8 8bpp tiles: TL, TR, BL, BR. */
static void emit(uint8_t *out, Canvas c) {
    for (int t = 0; t < 4; t++) {
        int ox = (t & 1) * 8, oy = (t >> 1) * 8;
        for (int y = 0; y < 8; y++)
            for (int x = 0; x < 8; x++)
                out[t * 64 + y * 8 + x] = c[oy + y][ox + x];
    }
}

/* ------------------------------------------------------------------ */
/* Individual pictures                                                 */
/* ------------------------------------------------------------------ */

static void draw_floor(Canvas c, FloorId f, OreId o) {
    switch (f) {
        case FLOOR_SAND:     speckle(c, C_SAND, C_SAND_D, C_SAND_L, 2); break;
        case FLOOR_DARKSAND: speckle(c, C_DSAND, C_DSAND_D, C_DSAND_L, 3); break;
        default:             speckle(c, C_STONE, C_STONE_D, C_STONE_L, 1); break;
    }
    if (o == ORE_COPPER) ore_pebbles(c, C_COPPER, C_COPPER_D, C_COPPER_L);
    if (o == ORE_LEAD)   ore_pebbles(c, C_LEAD, C_LEAD_D, C_LEAD_L);
}

static void draw_rock(Canvas c) {
    speckle(c, C_ROCK, C_ROCK_D, C_ROCK_L, 7);
    rect(c, 0, 15, 15, 15, C_ROCK_D);
    rect(c, 15, 0, 15, 15, C_ROCK_D);
    rect(c, 0, 0, 15, 0, C_ROCK_L);
}

static void draw_conveyor_right(Canvas c) {
    fill(c, C_BELT);
    rect(c, 0, 0, 15, 1, C_METAL_D);
    rect(c, 0, 14, 15, 15, C_METAL_D);
    rect(c, 0, 2, 15, 2, C_METAL);
    rect(c, 0, 13, 15, 13, C_METAL);
    /* chevron pointing right */
    for (int i = 0; i < 4; i++) {
        c[4 + i][6 + i] = C_ARROW;
        c[11 - i][6 + i] = C_ARROW;
    }
}

static void draw_router(Canvas c) {
    fill(c, C_METAL_D);
    rect(c, 1, 1, 14, 14, C_METAL);
    rect(c, 4, 4, 11, 11, C_METAL_D);
    rect(c, 6, 6, 9, 9, C_ACCENT);
    rect(c, 7, 1, 8, 3, C_METAL_L);
    rect(c, 7, 12, 8, 14, C_METAL_L);
    rect(c, 1, 7, 3, 8, C_METAL_L);
    rect(c, 12, 7, 14, 8, C_METAL_L);
}

static void draw_drill(Canvas c) {
    fill(c, C_METAL_D);
    rect(c, 1, 1, 14, 14, C_METAL);
    outline(c, 3, 3, 12, 12, C_METAL_D);
    rect(c, 5, 5, 10, 10, C_METAL_L);
    rect(c, 7, 2, 8, 13, C_METAL_D);
    rect(c, 2, 7, 13, 8, C_METAL_D);
}

static void draw_wall(Canvas c) {
    fill(c, C_COPPER);
    outline(c, 0, 0, 15, 15, C_COPPER_D);
    rect(c, 1, 1, 14, 1, C_COPPER_L);
    rect(c, 1, 1, 1, 14, C_COPPER_L);
    rect(c, 4, 4, 11, 11, C_COPPER_D);
    rect(c, 5, 5, 10, 10, C_COPPER);
}

/* The core shard is 3x3 tiles: draw a 48x48 picture and split it. */
static void draw_core_part(Canvas c, int part) {
    int px = (part % CORE_SIZE) * 16, py = (part / CORE_SIZE) * 16;
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            int X = px + x, Y = py + y;
            uint8_t col = C_CORE;
            if (X < 2 || Y < 2 || X > 45 || Y > 45) col = C_CORE_D;
            else if (X < 4 || Y < 4 || X > 43 || Y > 43) col = C_METAL;
            int dx = X - 24, dy = Y - 24;
            int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
            if (ax + ay < 14) col = C_ACCENT_D;
            if (ax + ay < 11) col = C_ACCENT;
            if (ax + ay < 5)  col = C_WHITE;
            /* corner bolts */
            if ((X == 7 || X == 40) && (Y == 7 || Y == 40)) col = C_ACCENT;
            c[y][x] = col;
        }
}

void gfx_build_tiles(uint8_t *out) {
    Canvas c, r;
    memset(out, 0, GFX_COUNT * GFX_BYTES);  /* GFX_EMPTY stays transparent */

    for (int f = 0; f < FLOOR_COUNT; f++)
        for (int o = 0; o < ORE_COUNT; o++) {
            draw_floor(c, (FloorId)f, (OreId)o);
            emit(out + (GFX_FLOOR + f * ORE_COUNT + o) * GFX_BYTES, c);
        }

    draw_rock(c);
    emit(out + GFX_ROCK * GFX_BYTES, c);

    draw_conveyor_right(c);
    for (int rot = 0; rot < 4; rot++) {
        emit(out + (GFX_CONVEYOR + rot) * GFX_BYTES, c);
        rotate_ccw(r, c);
        memcpy(c, r, sizeof(Canvas));
    }

    draw_router(c);
    emit(out + GFX_ROUTER * GFX_BYTES, c);
    draw_drill(c);
    emit(out + GFX_DRILL * GFX_BYTES, c);
    draw_wall(c);
    emit(out + GFX_WALL_COPPER * GFX_BYTES, c);

    for (int p = 0; p < CORE_SIZE * CORE_SIZE; p++) {
        draw_core_part(c, p);
        emit(out + (GFX_CORE + p) * GFX_BYTES, c);
    }
}

void gfx_build_item_sprite(uint8_t *out64, ItemId item) {
    uint8_t col = C_COPPER, dark = C_COPPER_D, light = C_COPPER_L;
    if (item == ITEM_LEAD) { col = C_LEAD; dark = C_LEAD_D; light = C_LEAD_L; }
    if (item == ITEM_SAND) { col = C_ITEM_SAND; dark = C_SAND; light = C_WHITE; }
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++) {
            uint8_t v = C_CLEAR;
            int corner = (x == 0 || x == 7) && (y == 0 || y == 7);
            if (!corner) {
                if (x == 0 || y == 0 || x == 7 || y == 7) v = C_OUTLINE;
                else if (x >= 5 || y >= 5) v = dark;
                else v = col;
            }
            out64[y * 8 + x] = v;
        }
    out64[2 * 8 + 2] = light;
}

void gfx_build_cursor(uint8_t *out256, int valid) {
    Canvas c;
    uint8_t col = valid ? C_OK : C_BAD;
    fill(c, C_CLEAR);
    /* corner brackets, like the original placement cursor */
    rect(c, 0, 0, 4, 1, col);   rect(c, 0, 0, 1, 4, col);
    rect(c, 11, 0, 15, 1, col); rect(c, 14, 0, 15, 4, col);
    rect(c, 0, 14, 4, 15, col); rect(c, 0, 11, 1, 15, col);
    rect(c, 11, 14, 15, 15, col); rect(c, 14, 11, 15, 15, col);
    emit(out256, c);
}
