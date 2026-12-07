/*
 * Mindustry DSi - the planet Serpulo on the sector screen (see planetview.h).
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include "planetview.h"
#include "font.h"
#include "sector.h"
#include "sprites.h"
#include "trig.h"

#include <stdlib.h>
#include <string.h>

#define W PLANET_VIEW_W
#define H PLANET_VIEW_H
#define CX (W / 2)
#define CY (H / 2)
#define LEVELS 16        /* light levels: brightness level / 12 (up to 1.25) */
#define OFF 0xffff        /* off the sphere */
#define NO_SECTOR 0xffff
#define RIM 0x80
#define STEPS 4          /* steps of the pulses */
#define DAY (24 * 60 * 60)   /* Planet.rotateTime: 24 minutes, in ticks */

/* zoom 2, 1.5, 1, 0.75, 0.5 */
const int planet_zoom_radius[PLANET_ZOOMS] = { 42, 56, 84, 112, 168 };

/* overlays over a colour already drawn (PlanetDialog.renderSectors) */
enum {
    TINT_SHADOW,      /* shadowColor: the sectors that cannot be chosen */
    TINT_RIM,         /* the edge, seen through the atmosphere (atmosphereColor) */
    TINT_GRID,        /* the sector grid in Pal.accent, fading away from the cursor: STEPS */
    TINT_BORDER = TINT_GRID + STEPS,   /* drawBorders: Pal.accent, alpha 0.6 + absin(5, 0.3): STEPS */
    TINTS = TINT_BORDER + STEPS
};

static uint16_t pal_rgb[256], spr_rgb[256];
static uint8_t *memo;                                /* [32768] nearest() per RGB555, +1 */
static uint8_t base_lut[PLANET_COLORS][16][LEVELS];  /* colour, light colour, level */
static uint8_t tint_lut[TINTS][256];
static uint8_t cloud_lut[2][LEVELS][256];
static uint8_t ring_selected, ring_captured, ring_locked, ring_enemy, ring_open[STEPS];
static uint8_t glow_lut[8], star_lut[3], black;
static int8_t preset_of[PLANET_GRID_SECTORS];        /* SectorId of each sector, -1 */
static int pow40[257];                               /* (i / 256)^40 x4096 */

/* per pixel of the view: what the sphere shows there (for one tilt and zoom) */
/* (the big tables are allocated by planet_init: as static data they would
 * not fit in the DS's RAM beside the rest of the game) */
static uint16_t *geo_lon;  /* [W * H] longitude at turn 0, OFF = off the planet */
static uint8_t *geo_row;   /* [W * H] texture row | RIM */
static uint8_t *back;      /* [W * H] the stars and the atmosphere's glow (for one zoom) */
static int cached_tilt = -1, cached_zoom = -1, back_radius = -1;

/* the clouds (zoom 0 only): two shells over the planet (HexSkyMesh radius) */
#define CLOUD_SIDE 104
static const int cloud_height[2] = { 1130, 1160 };   /* 1 + radius, x1000 */
#define CLOUD_N (CLOUD_SIDE * CLOUD_SIDE)
static int cloud_r[2];
static int16_t cloud_nx[2][CLOUD_SIDE / 2], cloud_ny[2][CLOUD_SIDE];   /* the shells' normals, x127 */

/* per frame */
static uint8_t hex_idx[PLANET_HEXES];
static int sel_x0, sel_x1, sel_y0, sel_y1;   /* the chosen sector's box on the screen */
/* the sector under each pixel (zoom > 0), or the clouds' shells (zoom 0):
 * never needed together, so they share the memory */
typedef union {
    uint16_t sec[W * H];
    struct {
        uint16_t lon[2][CLOUD_N];   /* as geo_lon */
        uint8_t row[2][CLOUD_N];
        uint8_t nz[2][CLOUD_N];     /* the shell's normal toward the camera, x127 */
    } cloud;
} Share;
static Share *share_mem;
#define share (*share_mem)
#define sec_of share.sec
_Static_assert(sizeof(((Share *)0)->cloud) <= sizeof(((Share *)0)->sec), "the clouds take more than the sectors");

/* ---------------------------------------------------------------- colours */

/* the closest colour of a palette (from index `first`), 0..255 per channel */
static int closest(const uint16_t *p, uint8_t *cache, int first, int r, int g, int b) {
    r = r < 0 ? 0 : r > 255 ? 255 : r;
    g = g < 0 ? 0 : g > 255 ? 255 : g;
    b = b < 0 ? 0 : b > 255 ? 255 : b;
    int key = (r >> 3) | (g >> 3) << 5 | (b >> 3) << 10;
    if (cache && cache[key]) return cache[key] - 1;
    int best = first, bd = 1 << 30;
    for (int i = first; i < 256; i++) {
        int c = p[i];
        int dr = ((c & 31) << 3) - r, dg = (((c >> 5) & 31) << 3) - g, db = (((c >> 10) & 31) << 3) - b;
        int d = dr * dr * 3 + dg * dg * 4 + db * db * 2;
        if (d < bd) { bd = d; best = i; }
    }
    if (cache) cache[key] = (uint8_t)(best + 1);
    return best;
}

/* the view's colours (index 0 is black: the backdrop shows through) */
static int nearest(int r, int g, int b) { return closest(pal_rgb, memo, 0, r, g, b); }
/* the sprites' (index 0 is clear) */
static int nearest_spr(int r, int g, int b) { return closest(spr_rgb, NULL, 1, r, g, b); }

#define R5(c) (((c) & 31) << 3)
#define G5(c) ((((c) >> 5) & 31) << 3)
#define B5(c) ((((c) >> 10) & 31) << 3)

/* palette colour i blended toward (r, g, b) by a/256 */
static uint8_t blend(int i, int r, int g, int b, int a) {
    int c = pal_rgb[i];
    return (uint8_t)nearest(R5(c) + (r - R5(c)) * a / 256, G5(c) + (g - G5(c)) * a / 256,
                            B5(c) + (b - B5(c)) * a / 256);
}

int planet_init(const uint16_t pal[256]) {
    if (!memo) {
        memo = malloc(32768);
        geo_lon = malloc(W * H * sizeof(*geo_lon));
        geo_row = malloc(W * H);
        back = malloc(W * H);
        share_mem = malloc(sizeof(Share));
        if (!memo || !geo_lon || !geo_row || !back || !share_mem) {
            free(memo); free(geo_lon); free(geo_row); free(back); free(share_mem);
            memo = NULL;
            return 0;
        }
    }
    for (int i = 0; i < 256; i++) {
        pal_rgb[i] = planet_palette[i] & 0x7fff;
        spr_rgb[i] = pal[i] & 0x7fff;
    }
    memset(memo, 0, 32768);
    black = (uint8_t)nearest(0, 0, 0);
    for (int i = 0; i <= 256; i++) {
        int v = 4096;
        for (int k = 0; k < 40; k++) v = v * i / 256;
        pow40[i] = v;
    }

    /* planet.vert: final = mix(colour, emissive, e) * mix(light, 1, e), with
     * e = min(((1 - light) * 1.2)^3, 1.1): the lights glow where it is dark */
    for (int l = 0; l < LEVELS; l++) {
        int light = l * 4096 / 12;                              /* x4096 */
        int t = (4096 - light) * 12 / 10;
        int e = t <= 0 ? 0 : t * t / 4096 * t / 4096;
        if (e > 4505) e = 4505;
        int lit = light + (4096 - light) * e / 4096;
        for (int c = 0; c < PLANET_COLORS; c++)
            for (int k = 0; k < 16; k++) {
                int col = planet_colors[c], ek = k ? e : 0, lk = k ? lit : light;
                int em = planet_light_colors[k];
                int r = R5(col) + (R5(em) - R5(col)) * ek / 4096;
                int g = G5(col) + (G5(em) - G5(col)) * ek / 4096;
                int b = B5(col) + (B5(em) - B5(col)) * ek / 4096;
                base_lut[c][k][l] = (uint8_t)nearest(r * lk / 4096, g * lk / 4096, b * lk / 4096);
            }
    }
    for (int i = 0; i < 256; i++) {
        tint_lut[TINT_SHADOW][i] = blend(i, 0, 0, 0, 179);                 /* black, alpha 0.7 */
        tint_lut[TINT_RIM][i] = blend(i, 0x3c * 2, 0x1b * 2, 0x8f * 2, 64);
        for (int s = 0; s < STEPS; s++) {
            tint_lut[TINT_GRID + s][i] = blend(i, 0xff, 0xd3, 0x7f, 40 * (s + 1));
            tint_lut[TINT_BORDER + s][i] = blend(i, 0xff, 0xd3, 0x7f, 154 + 77 * s / (STEPS - 1));
        }
        /* the clouds: Pal.spore x0.9 and white.lerp(Pal.spore, 0.55), alpha 0.75, lit */
        for (int l = 0; l < LEVELS; l++) {
            int light = l * 256 / (LEVELS - 1);
            cloud_lut[0][l][i] = blend(i, 0x74 * 9 / 10 * light / 256, 0x57 * 9 / 10 * light / 256,
                                       0xce * 9 / 10 * light / 256, 192);
            cloud_lut[1][l][i] = blend(i, 178 * light / 256, 162 * light / 256, 228 * light / 256, 192);
        }
    }
    /* the rings: Team.sharded x0.8 (captured), Color.gray x0.8 (locked) and
     * Team.derelict to white (can be played), drawn over the light */
    ring_selected = (uint8_t)nearest(0xff, 0xd3, 0x7f);
    ring_captured = (uint8_t)nearest(0xff * 8 / 10, 0xd3 * 8 / 10, 0x7f * 8 / 10);
    ring_enemy = (uint8_t)nearest(0xf2 * 8 / 10, 0x55 * 8 / 10, 0x55 * 8 / 10);
    ring_locked = (uint8_t)nearest(0x7f * 8 / 10, 0x7f * 8 / 10, 0x7f * 8 / 10);
    for (int s = 0; s < STEPS; s++) {
        int a = s * 256 / (STEPS - 1);
        ring_open[s] = (uint8_t)nearest((0x4d + (255 - 0x4d) * a / 256) * 8 / 10,
                                        (0x4e + (255 - 0x4e) * a / 256) * 8 / 10,
                                        (0x58 + (255 - 0x58) * a / 256) * 8 / 10);
    }
    for (int l = 0; l < 8; l++) {
        /* atmosphereColor 3c1b8f fading out */
        int a = (8 - l) * (8 - l) * 150 / 64;
        glow_lut[l] = (uint8_t)nearest(0x3c * a / 256, 0x1b * a / 256, 0x8f * a / 256);
    }
    star_lut[0] = (uint8_t)nearest(90, 90, 110);
    star_lut[1] = (uint8_t)nearest(170, 170, 190);
    star_lut[2] = (uint8_t)nearest(255, 255, 255);

    memset(preset_of, -1, sizeof(preset_of));
    for (int s = 0; s < SECTOR_COUNT; s++) preset_of[planet_sectors[s].sector] = (int8_t)s;
    cached_tilt = cached_zoom = back_radius = -1;
    return 1;
}

/* -------------------------------------------------------------- geometry */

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
static int cos8192(int a) { return sin8192(a + 2048); }

/* the point of the planet (texture row and longitude at turn 0) under a
 * view normal: tilted about x, the middle of the view shows height sin(tilt) */
static void locate(int nx, int ny, int nz, int s, int c, uint16_t *lon, uint8_t *row) {
    int py = (ny * c + nz * s) / 4096, pz = (nz * c - ny * s) / 4096;
    int r = (4096 - py) >> 6;
    *row = (uint8_t)(r < 0 ? 0 : r > PLANET_TEX_H - 1 ? PLANET_TEX_H - 1 : r);
    /* the middle (x 0, z > 0) is a quarter turn: centred at turn 0 */
    *lon = (uint16_t)((atan8192(pz, nx) - 2048) & 8191);
}

static void back_table(int r) {
    int glow = r * 3 / 10;   /* atmosphereRadOut 0.3 */
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int i = y * W + x, dx = 2 * (x - CX) + 1, dy = 2 * (y - CY) + 1;
            int d = (int)isqrt((uint32_t)(dx * dx + dy * dy)) / 2 - r;
            if (d < glow) {
                back[i] = glow_lut[d < 0 ? 0 : d * 8 / glow];
            } else {
                uint32_t h = (uint32_t)i * 2654435761u;
                h ^= h >> 15;
                h *= 2246822519u;
                h ^= h >> 13;
                back[i] = (h & 1023) < 6 ? star_lut[h >> 10 & 1 ? 1 : (h >> 11 & 3) ? 0 : 2] : black;
            }
        }
    back_radius = r;
}

/* each row's span of the sphere (for one zoom): x0 <= x < x1, empty if x0 = x1 */
static uint16_t span_x0[H], span_x1[H];

/* The geometry is symmetric about the middle column (x and W - 1 - x, or
 * the clouds' x and CLOUD_SIDE - 1 - x, have opposite nx): the right half
 * is worked out and the left half mirrored, longitude -lon. */
static void tilt_table(int tilt, int zoom) {
    int r = planet_zoom_radius[zoom], s = sin8192(tilt), c = cos8192(tilt);
    if (back_radius != r) back_table(r);
    if (zoom != cached_zoom && zoom > 0)
        for (int i = 0; i < W * H; i++) sec_of[i] = NO_SECTOR;   /* off the sphere: never written again */
    static int16_t nx_of[W / 2];
    for (int x = CX; x < W; x++) nx_of[x - CX] = (int16_t)((2 * (x - CX) + 1) * 4096 / (2 * r));
    for (int y = 0; y < H; y++) {
        uint16_t *lon = geo_lon + y * W;
        uint8_t *row = geo_row + y * W;
        int dy = 2 * (y - CY) + 1, x1 = CX;
        if (dy * dy < 4 * r * r) {
            int ny = -dy * 4096 / (2 * r);
            for (int x = CX; x < W; x++) {
                int dx = 2 * (x - CX) + 1;
                if (dx * dx + dy * dy >= 4 * r * r) break;
                int nx = nx_of[x - CX];
                int nz = (int)isqrt((uint32_t)(4096 * 4096 - nx * nx - ny * ny));
                locate(nx, ny, nz, s, c, &lon[x], &row[x]);
                if (nz < 1200) row[x] |= RIM;
                lon[W - 1 - x] = (uint16_t)(-lon[x] & 8191);
                row[W - 1 - x] = row[x];
                x1 = x + 1;
            }
        }
        span_x0[y] = (uint16_t)(W - x1);
        span_x1[y] = (uint16_t)x1;
        for (int x = 0; x < W - x1; x++) lon[x] = lon[W - 1 - x] = OFF;
    }
    /* the clouds' shells, seen from the front */
    if (zoom == 0)
        for (int l = 0; l < 2; l++) {
            int cr = r * cloud_height[l] / 1000, half = CLOUD_SIDE / 2;
            cloud_r[l] = cr;
            for (int x = half; x < CLOUD_SIDE; x++)
                cloud_nx[l][x - half] = (int16_t)((2 * (x - half) + 1) * 127 / (2 * cr));
            for (int y = 0; y < CLOUD_SIDE; y++) {
                int dy = 2 * (y - half) + 1, ny = -dy * 4096 / (2 * cr);
                cloud_ny[l][y] = (int16_t)(-dy * 127 / (2 * cr));
                for (int x = half; x < CLOUD_SIDE; x++) {
                    int j = y * CLOUD_SIDE + x, m = y * CLOUD_SIDE + CLOUD_SIDE - 1 - x;
                    int dx = 2 * (x - half) + 1;
                    if (dx * dx + dy * dy >= 4 * cr * cr) {
                        for (; x < CLOUD_SIDE; x++)
                            share.cloud.lon[l][y * CLOUD_SIDE + x] = share.cloud.lon[l][y * CLOUD_SIDE + CLOUD_SIDE - 1 - x] = OFF;
                        break;
                    }
                    int nx = dx * 4096 / (2 * cr);
                    int nz = (int)isqrt((uint32_t)(4096 * 4096 - nx * nx - ny * ny));
                    locate(nx, ny, nz, s, c, &share.cloud.lon[l][j], &share.cloud.row[l][j]);
                    share.cloud.nz[l][j] = share.cloud.nz[l][m] = (uint8_t)(nz * 127 / 4096);
                    share.cloud.lon[l][m] = (uint16_t)(-share.cloud.lon[l][j] & 8191);
                    share.cloud.row[l][m] = share.cloud.row[l][j];
                }
            }
        }
    cached_tilt = tilt;
    cached_zoom = zoom;
}

void planet_target(int s, int *turn, int *tilt) {
    const PlanetSector *p = &planet_sectors[s];
    *turn = p->col * (PLANET_TURN / PLANET_TEX_W) + PLANET_TURN / PLANET_TEX_W / 2;
    int y = p->y;
    *tilt = atan8192(y, (int)isqrt((uint32_t)(4096 * 4096 - y * y)));
}

/* ----------------------------------------------------------------- render */

/* absin(time, scl, 1) of the original (|sin(time / scl)|), as 0..256 */
static int absin(uint32_t time, int scl) {
    int v = trig_sin((int)((time * 4074u / (uint32_t)scl / 100u) & 255));
    return (v < 0 ? -v : v) * 256 / 4096;
}

/* the sun's longitude seen from the planet: it turns once a day */
static int sun_angle(uint32_t time) {
    return (int)(time % DAY * 8192u / DAY);
}

uint32_t planet_morning(int turn) {
    /* the sun a little to the left of the middle of the view */
    return (uint32_t)(((turn - 700) & 8191) * (DAY / 64) / 128);
}

/* each hex's colour this frame: the sun on its relief (planet.vert) */
static void light_hexes(const PlanetView *v) {
    int a = sun_angle(v->time), s = sin8192(v->tilt), c = cos8192(v->tilt);
    /* the sun's direction and the camera's, in the planet's space, x4096 */
    const int L[3] = { cos8192(a), 0, sin8192(a) };
    const int E[3] = { cos8192(v->turn) * c / 4096, s, sin8192(v->turn) * c / 4096 };
    for (int h = 0; h < PLANET_HEXES; h++) {
        const int8_t *n = planet_hex_normal[h];
        int col = planet_hex_color[h];
        int nl = (n[0] * L[0] + n[1] * L[1] + n[2] * L[2]) / 127;     /* x4096 */
        /* (ambient + specular) * (0.01 + clamp((n.L + 1) / 2)) */
        int b = 41 + (nl + 4096) / 2 * 99 / 100;
        if (planet_albedo[col]) {
            int rx = 2 * nl * n[0] / 127 - L[0], ry = 2 * nl * n[1] / 127 - L[1], rz = 2 * nl * n[2] / 127 - L[2];
            int re = (rx * E[0] + ry * E[1] + rz * E[2]) / 4096;
            if (re > 4096) re = 4096;   /* rounding can pass 1 */
            if (re > 0) b += b * (pow40[re >> 4] * planet_albedo[col] / 255) / 4096;
        }
        int level = (b * 12 + 2048) / 4096;
        if (level >= LEVELS) level = LEVELS - 1;
        /* the enemy bases' lights, or the team's once its sector is captured */
        int lights = planet_hex_light[h], k = lights & 15;
        if (!k) {
            int sec = (lights >> 8) & 7;
            if (sec && v->captured[sec - 1]) k = (lights >> 4) & 15;
        }
        hex_idx[h] = base_lut[col][k][level];
    }
}

static inline int differs(int i, int d, int s) {
    int o = sec_of[i + d];
    return o != NO_SECTOR && o != s;
}

/* where sector k's centre is on the screen; 0 when it faces away */
static int project(const PlanetView *v, int k, int *sx, int *sy, int *depth) {
    int r = planet_zoom_radius[v->zoom], s = sin8192(v->tilt), c = cos8192(v->tilt);
    const PlanetSector *p = &planet_sectors[k];
    int lon = p->col * (PLANET_TURN / PLANET_TEX_W) + PLANET_TURN / PLANET_TEX_W / 2;
    int hor = (int)isqrt((uint32_t)(4096 * 4096 - p->y * p->y));
    int a = lon - v->turn + 2048;
    int px = hor * cos8192(a) / 4096, pz = hor * sin8192(a) / 4096, py = p->y;
    int ny = (py * c - pz * s) / 4096;
    *depth = (py * s + pz * c) / 4096;
    *sx = CX + px * r / 4096;
    *sy = CY - ny * r / 4096;
    return *depth > 0;
}

/* PlanetDialog.canSelect / Sector.unlocked in the port: its sectors once
 * open or captured, or once the one before is captured (the tech tree's
 * parent), and the sectors next to a captured one */
static int can_select(const PlanetView *v, int sec) {
    int p = preset_of[sec];
    if (p >= 0)
        return v->open[p] || v->captured[p] || sector_defs[p].after < 0 || v->captured[sector_defs[p].after];
    for (int k = 0; k < SECTOR_COUNT; k++)
        if (v->captured[k] && planet_sector_flags[sec] & (2 << k)) return 1;
    return 0;
}

static void draw_overlays(uint8_t *fb, const PlanetView *v) {
    int r = planet_zoom_radius[v->zoom];
    int sel = v->selected >= 0 ? planet_sectors[v->selected].sector : -1;
    int k_ring = (r * 26 + 500) / 1000, k_sel = (r * 40 + 500) / 1000, kb = r / 42;
    if (k_ring < 1) k_ring = 1;
    if (k_sel < 2) k_sel = 2;
    if (kb < 1) kb = 1;
    int border_tint = TINT_BORDER + (absin(v->time, 5) * (STEPS - 1) + 128) / 256;
    int open_step = (absin(v->time, 10) * (STEPS - 1) + 128) / 256;
    /* what each sector looks like (renderSectors): 0 plain, 1 shadow, or a ring colour + 2 */
    static int look[PLANET_GRID_SECTORS];
    for (int s = 0; s < PLANET_GRID_SECTORS; s++) {
        int p = preset_of[s];
        if (s == sel) look[s] = ring_selected + 2;
        else if (!can_select(v, s)) look[s] = 1;
        else if (p >= 0)
            look[s] = 2 + (v->captured[p] ? ring_captured : v->open[p] ? ring_open[open_step] : ring_locked);
        else look[s] = planet_sector_flags[s] & 1 ? ring_enemy + 2 : 0;
    }
    /* the grid shows around the cursor (planetgrid.frag: alpha 1 - distance),
     * here the chosen sector: step STEPS - 1 - k while k^2 <= d^2 STEPS^2 / far^2 */
    int mx = CX, my = CY, depth, far2 = r * 117 / 100;
    if (v->selected >= 0) project(v, v->selected, &mx, &my, &depth);
    far2 *= far2;
    int grid_k2[STEPS + 1];
    for (int k = 0; k <= STEPS; k++) grid_k2[k] = k * k * far2;
    /* drawBorders only near the chosen sector (its box, found as it was drawn) */
    int bx0 = sel_x0 - kb, bx1 = sel_x1 + kb, by0 = sel_y0 - kb, by1 = sel_y1 + kb;
    for (int y = 0; y < H; y++) {
        int near_y = sel >= 0 && y >= by0 && y <= by1;
        for (int x = span_x0[y]; x < span_x1[y]; x++) {
            int i = y * W + x, s = sec_of[i];
            if (s == NO_SECTOR) continue;
            int c = fb[i], l = look[s];
            int border = l <= 1 && near_y && x >= bx0 && x <= bx1 &&
                         ((x >= kb && sec_of[i - kb] == sel) || (x + kb < W && sec_of[i + kb] == sel) ||
                          (y >= kb && sec_of[i - kb * W] == sel) || (y + kb < H && sec_of[i + kb * W] == sel));
            if (l == 1) {
                c = tint_lut[TINT_SHADOW][c];
                /* drawBorders: the chosen sector's walls, just outside it */
                if (border) c = tint_lut[border_tint][c];
            } else if (l > 1) {
                /* drawSelection: a ring just inside the sector's edge */
                int k = s == sel ? k_sel : k_ring;
                if ((x >= k && differs(i, -k, s)) || (x + k < W && differs(i, k, s)) ||
                    (y >= k && differs(i, -k * W, s)) || (y + k < H && differs(i, k * W, s)))
                    c = l - 2;
            } else if (border) {
                c = tint_lut[border_tint][c];
            }
            if ((x > 0 && differs(i, -1, s)) || (y > 0 && differs(i, -W, s))) {
                int dx = x - mx, dy = y - my, d2 = dx * dx + dy * dy;
                if (d2 < far2) {
                    int e = d2 * STEPS * STEPS, k = 0;
                    while (k < STEPS && grid_k2[k + 1] <= e) k++;
                    if (k < STEPS) c = tint_lut[TINT_GRID + STEPS - 1 - k][c];
                }
            }
            fb[i] = (uint8_t)c;
        }
    }
}

/* a cloud's light level from n.L (x127 x4096), as (ambient + diffuse) / 1.25 */
static int cloud_level(int d) {
    d /= 127;
    int level = (41 + (d + 4096) / 2 * 99 / 100) * (LEVELS - 1) / 4096;
    return level > LEVELS - 1 ? LEVELS - 1 : level < 0 ? 0 : level;
}

static void draw_clouds(uint8_t *fb, const PlanetView *v) {
    /* the sun in the view's space (lights each cloud by its shell's normal) */
    int a = sun_angle(v->time) - v->turn + 2048, s = sin8192(v->tilt), c = cos8192(v->tilt);
    int pz = sin8192(a);
    const int L[3] = { cos8192(a), -pz * s / 4096, pz * c / 4096 };
    static const uint32_t speed[2] = { 15, 60 };   /* x100 */
    for (int l = 0; l < 2; l++) {
        /* relRot = Time.globalTime * speed / 40 degrees */
        int rot = (int)((uint64_t)v->time * speed[l] * 8192u / (40u * 360u * 100u) & 8191);
        int cr = cloud_r[l], lo = CLOUD_SIDE / 2 - cr - 1, hi = CLOUD_SIDE / 2 + cr;
        if (lo < 0) lo = 0;
        if (hi > CLOUD_SIDE - 1) hi = CLOUD_SIDE - 1;
        for (int y = lo; y <= hi; y++) {
            int sy = CY + y - CLOUD_SIDE / 2;
            if (sy < 0 || sy >= H) continue;
            int ny = cloud_ny[l][y];
            for (int x = lo; x <= hi; x++) {
                int sx = CX + x - CLOUD_SIDE / 2, j = y * CLOUD_SIDE + x;
                int lon = share.cloud.lon[l][j];
                if (lon == OFF || sx < 0 || sx >= W) continue;
                uint32_t t = planet_tex[share.cloud.row[l][j]][((lon + v->turn + rot) >> 4) & (PLANET_TEX_W - 1)];
                if (!(t >> (22 + l) & 1)) continue;
                /* the shell's normal: x and y from where it is, z kept */
                int nx = x >= CLOUD_SIDE / 2 ? cloud_nx[l][x - CLOUD_SIDE / 2] : -cloud_nx[l][CLOUD_SIDE / 2 - 1 - x];
                int d = nx * L[0] + ny * L[1] + share.cloud.nz[l][j] * L[2];   /* x127 x4096 */
                int i = sy * W + sx;
                fb[i] = cloud_lut[l][cloud_level(d)][fb[i]];
            }
        }
    }
}

void planet_render(uint8_t *fb, const PlanetView *v) {
    int tilt = v->tilt & 8191;
    if (tilt != cached_tilt || v->zoom != cached_zoom) tilt_table(tilt, v->zoom);
    light_hexes(v);
    int ui = v->zoom > 0;
    /* the turn: an offset in the texture's columns (16 longitude units each) */
    int turn = v->turn;
    int sel = ui && v->selected >= 0 ? planet_sectors[v->selected].sector : -1;
    sel_x0 = sel_y0 = W;
    sel_x1 = sel_y1 = -1;
    for (int y = 0; y < H; y++) {
        int x0 = span_x0[y], x1 = span_x1[y], i0 = y * W;
        if (x0 >= x1) {
            memcpy(fb + i0, back + i0, W);
            continue;
        }
        memcpy(fb + i0, back + i0, x0);
        memcpy(fb + i0 + x1, back + i0 + x1, W - x1);
        const uint16_t *lon = geo_lon + i0;
        const uint8_t *row = geo_row + i0;
        uint8_t *out = fb + i0;
        uint16_t *sec = ui ? sec_of + i0 : NULL;
        for (int x = x0; x < x1; x++) {
            int g = row[x];
            uint32_t t = planet_tex[g & 127][((lon[x] + turn) >> 4) & (PLANET_TEX_W - 1)];
            if (sec) {
                int k = (t >> 13) & 511;
                sec[x] = (uint16_t)k;
                if (k == sel) {
                    if (x < sel_x0) sel_x0 = x;
                    if (x > sel_x1) sel_x1 = x;
                    if (y < sel_y0) sel_y0 = y;
                    sel_y1 = y;
                }
            }
            int c = hex_idx[t & 8191];
            out[x] = g & RIM ? tint_lut[TINT_RIM][c] : (uint8_t)c;
        }
    }
    /* PlanetDialog: up close the sectors, from afar the clouds (uiAlpha) */
    if (v->zoom > 0) draw_overlays(fb, v);
    else draw_clouds(fb, v);
}

void planet_to_tiles(const uint8_t *fb, uint8_t *tiles) {
    for (int ty = 0; ty < H / 8; ty++)
        for (int tx = 0; tx < W / 8; tx++)
            for (int y = 0; y < 8; y++)
                memcpy(tiles + ((ty * (W / 8) + tx) * 8 + y) * 8, fb + (ty * 8 + y) * W + tx * 8, 8);
}

/* ---------------------------------------------------------------- sprites */

int planet_marks(const PlanetView *v, PlanetMark marks[SECTOR_COUNT]) {
    if (v->zoom == 0) return 0;
    int n = 0;
    for (int k = 0; k < SECTOR_COUNT; k++) {
        /* renderProjections: a sector's icon once it is open, a lock while
         * only its parent is */
        int icon, x, y, depth;
        if (v->open[k] || v->captured[k]) icon = k;
        else if (sector_defs[k].after < 0 || v->captured[sector_defs[k].after]) icon = PLANET_ICON_LOCK;
        else continue;
        if (!project(v, k, &x, &y, &depth) || depth < 800) continue;   /* behind, or at the edge */
        if (x < -8 || y < -8 || x >= W + 8 || y >= H + 8) continue;
        marks[n].x = (int16_t)x;
        marks[n].y = (int16_t)y;
        marks[n].icon = (uint8_t)icon;
        marks[n].selected = k == v->selected;
        n++;
    }
    return n;
}

void planet_icon(int icon, int tint, uint8_t out[256]) {
    /* white.lerp(Pal.accent, tint) multiplies the icon */
    int tr = 255, tg = 255 + (0xd3 - 255) * tint / 256, tb = 255 + (0x7f - 255) * tint / 256;
    for (int i = 0; i < 256; i++) {
        int c;
        if (icon == PLANET_ICON_LOCK) {
            if (!spr_ui_icons[SPR_UI_LOCK][i]) { out[i] = 0; continue; }
            c = 0x7fff;
        } else {
            c = planet_sector_icons[icon][i];
            if (!(c & 0x8000)) { out[i] = 0; continue; }
        }
        out[i] = (uint8_t)nearest_spr(R5(c) * tr / 248, G5(c) * tg / 248, B5(c) * tb / 248);
    }
}

int planet_icon_pulse(uint32_t time) {
    return absin(time, 5);
}

int planet_label(const char *text, uint8_t *out) {
    memset(out, 0, PLANET_LABEL_W * PLANET_LABEL_H);
    int n = (int)strlen(text);
    if (n > PLANET_LABEL_W / 8 - 1) n = PLANET_LABEL_W / 8 - 1;
    int w = n * 8 + 8;
    /* Styles.black6 behind the name, in Pal.accent */
    uint8_t box = (uint8_t)nearest_spr(24, 24, 28), ink[16];
    for (int k = 1; k < 16; k++) {
        int c = font_palette[k];
        ink[k] = (uint8_t)nearest_spr(k == 1 ? 0 : R5(c) * 0xff / 248, k == 1 ? 0 : G5(c) * 0xd3 / 248,
                                      k == 1 ? 0 : B5(c) * 0x7f / 248);
    }
    for (int y = 0; y < PLANET_LABEL_H; y++)
        for (int x = 0; x < w; x++) out[y * PLANET_LABEL_W + x] = box;
    for (int k = 0; k < n; k++) {
        int ch = (unsigned char)text[k] - FONT_FIRST_CHAR;
        if (ch < 0 || ch >= FONT_CHARS) continue;
        for (int y = 0; y < 8; y++)
            for (int x = 0; x < 8; x++) {
                int px = font_tiles[ch][y * 4 + x / 2] >> ((x & 1) * 4) & 15;
                if (px) out[(y + 4) * PLANET_LABEL_W + 4 + k * 8 + x] = ink[px];
            }
    }
    return w;
}

void planet_sprite_tiles(const uint8_t *src, int w, int h, uint8_t *dst) {
    for (int ty = 0; ty < h / 8; ty++)
        for (int tx = 0; tx < w / 8; tx++)
            for (int y = 0; y < 8; y++)
                memcpy(dst + ((ty * (w / 8) + tx) * 8 + y) * 8, src + (ty * 8 + y) * w + tx * 8, 8);
}
