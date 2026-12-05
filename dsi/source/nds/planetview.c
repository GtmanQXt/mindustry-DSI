/*
 * Mindustry DSi - the planet Serpulo on the sector screen (see planetview.h).
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include "planetview.h"
#include "trig.h"

#include <string.h>

#define W PLANET_VIEW_W
#define H PLANET_VIEW_H
#define R PLANET_RADIUS
#define GLOW 14          /* atmosphereRadOut, in pixels past the edge */
#define LEVELS 8         /* light levels */
#define SECTORS 272      /* PlanetGrid size 3 tiles */

/* the colours the planet is drawn with (PlanetDialog / PlanetRenderer) */
enum {
    TINT_PLAIN,        /* the hexes */
    TINT_GRID,         /* sector borders: faint dark lines */
    TINT_SEL_FILL,     /* the chosen sector, lighter */
    TINT_SEL_LINE,     /* its outline: white */
    TINT_BASE_FILL,    /* captured: the team's colour (Team.sharded, Pal.accent) */
    TINT_OPEN_LINE,    /* can be played: outlined in the team's colour */
    TINT_RIM,          /* the edge, seen through the atmosphere (atmosphereColor) */
    TINTS
};

static uint8_t lut[TINTS][PLANET_COLORS][LEVELS];
static uint8_t glow_lut[LEVELS], star_lut[3], black;
static int8_t preset_of[SECTORS];          /* SectorId of each grid tile, -1 */

/* per pixel of the view: what the sphere shows there */
static int16_t nz_of[W * H];               /* view normal z (x4096), -1 = off the planet */
static uint8_t shade_of[W * H];            /* light level, or background index off the planet */
static uint16_t lon_of[W * H];             /* longitude at turn 0 (1/8192 turn) */
static uint8_t row_of[W * H];              /* texture row */
static int cached_tilt = -1;

static uint16_t pal_rgb[256];

static int nearest(int r, int g, int b) {   /* 0..255 per channel */
    int best = 1, bd = 1 << 30;
    for (int i = 1; i < 256; i++) {
        int c = pal_rgb[i];
        int dr = ((c & 31) << 3) - r, dg = (((c >> 5) & 31) << 3) - g, db = (((c >> 10) & 31) << 3) - b;
        int d = dr * dr * 3 + dg * dg * 4 + db * db * 2;
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

/* rgb blended toward (tr, tg, tb) by a/256, then times light */
static int mix(int c, int tr, int tg, int tb, int a, int light) {
    int r = (c & 31) << 3, g = ((c >> 5) & 31) << 3, b = ((c >> 10) & 31) << 3;
    r += (tr - r) * a / 256; g += (tg - g) * a / 256; b += (tb - b) * a / 256;
    return nearest(r * light / 256, g * light / 256, b * light / 256);
}

void planet_init(const uint16_t pal[256]) {
    memcpy(pal_rgb, pal, sizeof(pal_rgb));
    for (int i = 0; i < 256; i++) pal_rgb[i] &= 0x7fff;
    black = (uint8_t)nearest(0, 0, 0);
    for (int l = 0; l < LEVELS; l++) {
        /* the night side keeps some light, like the original's ambient */
        int light = 96 + 176 * l / (LEVELS - 1);
        for (int c = 0; c < PLANET_COLORS; c++) {
            int col = planet_colors[c];
            lut[TINT_PLAIN][c][l]     = (uint8_t)mix(col, 0, 0, 0, 0, light);
            lut[TINT_GRID][c][l]      = (uint8_t)mix(col, 0, 0, 0, 90, light);
            lut[TINT_SEL_FILL][c][l]  = (uint8_t)mix(col, 255, 255, 255, 70, light);
            lut[TINT_SEL_LINE][c][l]  = (uint8_t)mix(col, 255, 255, 255, 256, 128 + light / 2);
            lut[TINT_BASE_FILL][c][l] = (uint8_t)mix(col, 0xff, 0xd3, 0x7f, 110, light);
            lut[TINT_OPEN_LINE][c][l] = (uint8_t)mix(col, 0xff, 0xd3, 0x7f, 200, 128 + light / 2);
            lut[TINT_RIM][c][l]       = (uint8_t)mix(col, 0x3c * 2, 0x1b * 2, 0x8f * 2, 110, light);
        }
        /* atmosphereColor 3c1b8f fading out */
        int a = (LEVELS - l) * (LEVELS - l) * 240 / (LEVELS * LEVELS);
        glow_lut[l] = (uint8_t)nearest(0x3c * a / 256, 0x1b * a / 256, 0x8f * a / 256);
    }
    star_lut[0] = (uint8_t)nearest(90, 90, 110);
    star_lut[1] = (uint8_t)nearest(170, 170, 190);
    star_lut[2] = (uint8_t)nearest(255, 255, 255);

    memset(preset_of, -1, sizeof(preset_of));
    for (int s = 0; s < SECTOR_COUNT; s++) preset_of[planet_sectors[s].sector] = (int8_t)s;

    /* the sphere seen from the front; light from the upper left */
    const int lx = -1300, ly = 1500, lz = 3600;   /* x4096, length ~4.1k */
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int i = y * W + x;
            int dx = 2 * (x - W / 2) + 1, dy = 2 * (y - H / 2) + 1;   /* half pixels */
            int d2 = dx * dx + dy * dy, r2 = 4 * R * R;
            if (d2 < r2) {
                int nx = dx * 4096 / (2 * R), ny = -dy * 4096 / (2 * R);
                int nz = isqrt((uint32_t)(4096 * 4096 - nx * nx - ny * ny));
                nz_of[i] = (int16_t)nz;
                int dot = (nx * lx + ny * ly + nz * lz) / 4096;   /* x4096 */
                int lvl = dot <= 0 ? 0 : dot * LEVELS / 4096;
                shade_of[i] = (uint8_t)(lvl >= LEVELS ? LEVELS - 1 : lvl);
            } else {
                nz_of[i] = -1;
                /* the atmosphere's glow, then stars */
                int d = isqrt((uint32_t)d2) / 2 - R;
                if (d < GLOW) {
                    shade_of[i] = glow_lut[d * LEVELS / GLOW];
                } else {
                    uint32_t h = (uint32_t)i * 2654435761u;
                    h ^= h >> 15;
                    h *= 2246822519u;
                    h ^= h >> 13;
                    shade_of[i] = (h & 1023) < 6 ? star_lut[h >> 10 & 1 ? 1 : (h >> 11 & 3) ? 0 : 2] : black;
                }
            }
        }
    cached_tilt = -1;
}

/* atan2 in 1/8192 of a turn, from the table */
static int atan8192(int y, int x) {
    if (!x && !y) return 0;
    int ax = x < 0 ? -x : x, ay = y < 0 ? -y : y, a;
    int lo = ax < ay ? ax : ay, hi = ax < ay ? ay : ax;
    /* lo <= hi <= 4096: fits in 32 bits (no 64-bit division on the DS) */
    int v = (lo << 16) / hi, k = v >> 8, f = v & 255;
    a = planet_atan[k] + (k < 256 ? (planet_atan[k + 1] - planet_atan[k]) * f / 256 : 0);
    if (ay > ax) a = 2048 - a;
    if (x < 0) a = 4096 - a;
    if (y < 0) a = 8192 - a;
    return a & 8191;
}

/* sin and cos of an angle in 1/8192 turn (x4096), between trig's steps */
static int sin8192(int a) {
    int k = (a >> 5) & 255, f = a & 31;
    return trig_sin(k) + (trig_sin(k + 1) - trig_sin(k)) * f / 32;
}

static void tilt_table(int tilt) {
    int s = sin8192(tilt), c = sin8192(tilt + 2048);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int i = y * W + x, nz = nz_of[i];
            if (nz < 0) continue;
            int nx = (2 * (x - W / 2) + 1) * 4096 / (2 * R), ny = -(2 * (y - H / 2) + 1) * 4096 / (2 * R);
            /* tilted about x: the middle of the view shows height sin(tilt) */
            int py = (ny * c + nz * s) / 4096, pz = (nz * c - ny * s) / 4096;
            int row = (4096 - py) >> 6;
            row_of[i] = (uint8_t)(row < 0 ? 0 : row > PLANET_TEX_H - 1 ? PLANET_TEX_H - 1 : row);
            /* the middle (x 0, z > 0) is a quarter turn: centred at turn 0 */
            lon_of[i] = (uint16_t)((atan8192(pz, nx) - 2048) & 8191);
        }
    cached_tilt = tilt;
}

void planet_target(int s, int *turn, int *tilt) {
    const PlanetSector *p = &planet_sectors[s];
    *turn = p->col * (PLANET_TURN / PLANET_TEX_W) + PLANET_TURN / PLANET_TEX_W / 2;
    int y = p->y;
    *tilt = atan8192(y, isqrt((uint32_t)(4096 * 4096 - y * y)));
}

void planet_render(uint8_t *fb, int turn, int tilt, int selected, const uint8_t captured[SECTOR_COUNT],
                   const uint8_t open[SECTOR_COUNT]) {
    tilt &= 8191;
    if (tilt != cached_tilt) tilt_table(tilt);
    /* first the sector and colour of every pixel, then the lines between sectors */
    static uint16_t tex[W * H];
    for (int i = 0; i < W * H; i++)
        tex[i] = nz_of[i] < 0 ? 0xffff : planet_tex[row_of[i]][((lon_of[i] + turn) >> 4) & (PLANET_TEX_W - 1)];
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int i = y * W + x, t = tex[i];
            if (t == 0xffff) {
                fb[i] = shade_of[i];
                continue;
            }
            int sid = t >> 5, c = t & 31;
            /* the grid: a line where the sector changes to the left or above */
            int line = (x > 0 && tex[i - 1] != 0xffff && tex[i - 1] >> 5 != sid) ||
                       (y > 0 && tex[i - W] != 0xffff && tex[i - W] >> 5 != sid);
            int p = sid < SECTORS ? preset_of[sid] : -1, tint;
            if (p >= 0 && p == selected) {
                /* the chosen one: 2 px outline (also where it changes right or below) */
                line |= (x + 1 < W && tex[i + 1] != 0xffff && tex[i + 1] >> 5 != sid) ||
                        (y + 1 < H && tex[i + W] != 0xffff && tex[i + W] >> 5 != sid);
                tint = line ? TINT_SEL_LINE : TINT_SEL_FILL;
            } else if (p >= 0 && captured[p]) tint = line ? TINT_OPEN_LINE : TINT_BASE_FILL;
            else if (p >= 0 && open[p]) tint = line ? TINT_OPEN_LINE : TINT_PLAIN;
            else tint = line ? TINT_GRID : nz_of[i] < 1200 ? TINT_RIM : TINT_PLAIN;
            fb[i] = lut[tint][c][shade_of[i]];
        }
}

void planet_to_tiles(const uint8_t *fb, uint8_t *tiles) {
    for (int ty = 0; ty < H / 8; ty++)
        for (int tx = 0; tx < W / 8; tx++)
            for (int y = 0; y < 8; y++)
                memcpy(tiles + ((ty * (W / 8) + tx) * 8 + y) * 8, fb + (ty * 8 + y) * W + tx * 8, 8);
}

void planet_space_tile(int k, uint8_t out[64]) {
    memset(out, black, 64);
    static const uint8_t at[PLANET_SPACE_TILES] = { 0, 19, 44, 13 };
    if (k > 0) out[at[k]] = star_lut[k - 1];
}

int planet_space_at(int col, int row) {
    uint32_t h = (uint32_t)(col * 73 + row * 151) * 2654435761u;
    h ^= h >> 16;
    return h % 7 < 3 ? (int)(h % 7) + 1 : 0;
}
