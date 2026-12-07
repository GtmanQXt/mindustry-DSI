/*
 * Mindustry DSi - the loading screen (LoadRenderer). See loadview.h.
 *
 * Everything is placed with the original's numbers (Scl 1, a 1440x1080
 * screen, y up, the panels in a 1440x742 viewport across the middle) and
 * scaled to the DS's pixels; its 5 px lines are 1 px here.
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include "loadview.h"
#include "font.h"
#include "trig.h"

#include <stdlib.h>
#include <string.h>

/* the original's screen and the viewport of the panels (Scaling.fit of
 * an aspect of 1.94: 1440x742, from y 168) */
#define OW 1440.0f
#define OH 1080.0f
#define VPW 1440.0f
#define VPH 742.0f
#define VPY 168.0f
#define K (LOAD_W / OW)

enum {
    C_BLACK, C_COLOR, C_RED, C_GRID, C_DIM,
    C_FADE0,              /* C_FADE0 + k: black to the colour, k / 8 (1..7) */
    C_GLOW0 = C_FADE0 + 7, /* C_GLOW0 + g: the glow, g / 3 of it (1..3) */
    C_COUNT = C_GLOW0 + 3
};

static void rgb(uint16_t *p, int r, int g, int b) {
    *p = (uint16_t)(((r * 31 + 127) / 255) | ((g * 31 + 127) / 255) << 5 | ((b * 31 + 127) / 255) << 10);
}

/* LoadRenderer.color: Pal.accent (ffd37f) half way to black; colorRed:
 * Pal.breakInvalid (d44b3d) 0.3 of the way */
#define COLOR_R 0x7f
#define COLOR_G 0x69
#define COLOR_B 0x3f

void load_palette(uint16_t pal[256]) {
    memset(pal, 0, 256 * sizeof(*pal));
    rgb(&pal[C_COLOR], COLOR_R, COLOR_G, COLOR_B);
    rgb(&pal[C_RED], 0x94, 0x34, 0x2a);
    rgb(&pal[C_GRID], 0x19, 0x15, 0x0c);                                  /* accent, 0.9 to black */
    rgb(&pal[C_DIM], COLOR_R * 3 / 10, COLOR_G * 3 / 10, COLOR_B * 3 / 10); /* color, 0.7 to black */
    for (int k = 1; k < 8; k++) rgb(&pal[C_FADE0 + k - 1], COLOR_R * k / 8, COLOR_G * k / 8, COLOR_B * k / 8);
    /* Fill.light: the colour at 0.15 in the middle */
    for (int g = 1; g <= 3; g++)
        rgb(&pal[C_GLOW0 + g - 1], COLOR_R * 15 * g / 300, COLOR_G * 15 * g / 300, COLOR_B * 15 * g / 300);
}

/* ------------------------------------------------------------ raster */

static uint8_t *fb;              /* what is drawn on */
static uint8_t *mask;            /* [LOAD_W * LOAD_H]: panel + 1 under each pixel */
static uint8_t *background;      /* the parts that never change */
static int clip;                 /* only on pixels of this panel + 1; 0: anywhere */
static float oy;                 /* y of the drawing's origin: 0 or the viewport's */

static int ifloor(float v) { int i = (int)v; return v < (float)i ? i - 1 : i; }
static int iceil(float v) { return -ifloor(-v); }

static void plot(int x, int y, int c) {
    if ((unsigned)x >= LOAD_W || (unsigned)y >= LOAD_H) return;
    int i = y * LOAD_W + x;
    if (clip && mask[i] != clip) return;
    fb[i] = (uint8_t)c;
}

/* the original's coordinates (y up, from oy) to the DS's pixels */
static float px_x(float x) { return x * K; }
static float px_y(float y) { return (OH - (y + oy)) * K; }

/* a convex polygon: the pixels whose middle is inside */
static void fill(int n, const float *xy, int c) {
    float x[8], y[8], ymin = 1e9f, ymax = -1e9f;
    if (n > 8) n = 8;
    for (int i = 0; i < n; i++) {
        x[i] = px_x(xy[2 * i]);
        y[i] = px_y(xy[2 * i + 1]);
        if (y[i] < ymin) ymin = y[i];
        if (y[i] > ymax) ymax = y[i];
    }
    int r0 = iceil(ymin - 0.5f), r1 = iceil(ymax - 0.5f);
    if (r0 < 0) r0 = 0;
    if (r1 > LOAD_H) r1 = LOAD_H;
    for (int r = r0; r < r1; r++) {
        float yc = (float)r + 0.5f, xl = 1e9f, xr = -1e9f;
        for (int i = 0, j = n - 1; i < n; j = i++) {
            if ((y[i] <= yc && yc < y[j]) || (y[j] <= yc && yc < y[i])) {
                float xi = x[i] + (yc - y[i]) * (x[j] - x[i]) / (y[j] - y[i]);
                if (xi < xl) xl = xi;
                if (xi > xr) xr = xi;
            }
        }
        int c0 = iceil(xl - 0.5f), c1 = iceil(xr - 0.5f);
        if (c0 < 0) c0 = 0;
        if (c1 > LOAD_W) c1 = LOAD_W;
        for (int col = c0; col < c1; col++) plot(col, r, c);
    }
}

static void quad(float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4, int c) {
    const float xy[8] = { x1, y1, x2, y2, x3, y3, x4, y4 };
    fill(4, xy, c);
}

/* Fill.rect: centred */
static void rect(float cx, float cy, float w, float h, int c) {
    quad(cx - w / 2, cy - h / 2, cx + w / 2, cy - h / 2, cx + w / 2, cy + h / 2, cx - w / 2, cy + h / 2, c);
}

/* Fill.rects: a parallelogram leaning by `skew` at the top */
static void rects(float x, float y, float w, float h, float skew, int c) {
    quad(x, y, x + w, y, x + w + skew, y + h, x + skew, y + h, c);
}

/* Fill.square: half size `rad`, turned by `rot` degrees */
static float cosd(float deg) { return (float)trig_cos(ifloor(deg * 256 / 360 + 0.5f)) / TRIG_ONE; }
static float sind(float deg) { return (float)trig_sin(ifloor(deg * 256 / 360 + 0.5f)) / TRIG_ONE; }

#define MAX_SIDES 32   /* outline_circle's */

static void poly_points(float cx, float cy, int sides, float r, float rot, float *xy) {
    if (sides > MAX_SIDES) sides = MAX_SIDES;
    for (int i = 0; i < sides; i++) {
        float a = rot + 360.0f * (float)i / (float)sides;
        xy[2 * i] = cx + cosd(a) * r;
        xy[2 * i + 1] = cy + sind(a) * r;
    }
}

static void square(float cx, float cy, float rad, float rot, int c) {
    float xy[8];
    poly_points(cx, cy, 4, rad * 1.41421356f, rot + 45, xy);
    fill(4, xy, c);
}

/* Fill.poly */
static void fill_poly(float cx, float cy, int sides, float r, float rot, int c) {
    float xy[2 * MAX_SIDES];
    if (sides > MAX_SIDES) sides = MAX_SIDES;
    poly_points(cx, cy, sides, r, rot, xy);
    fill(sides, xy, c);
}

/* a 1 px line between pixel positions, in 16.16 steps */
static void line_px(float ax, float ay, float bx, float by, int c) {
    int32_t x = (int32_t)(ax * 65536), y = (int32_t)(ay * 65536);
    int32_t dx = (int32_t)((bx - ax) * 65536), dy = (int32_t)((by - ay) * 65536);
    int32_t adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
    int n = (int)((adx > ady ? adx : ady) >> 16) + 1;
    dx /= n;
    dy /= n;
    for (int k = 0; k <= n; k++, x += dx, y += dy) plot(x >> 16, y >> 16, c);
}

static void line(float x1, float y1, float x2, float y2, int c) {
    line_px(px_x(x1), px_y(y1), px_x(x2), px_y(y2), c);
}

static void polyline(int n, const float *xy, int c) {
    for (int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        line(xy[2 * i], xy[2 * i + 1], xy[2 * j], xy[2 * j + 1], c);
    }
}

/* Lines.poly */
static void outline_poly(float cx, float cy, int sides, float r, float rot, int c) {
    /* a circle is a 32-gon: 64 values (this was 16, and the loading
     * screen's circle wrote past it, over the stack: a crash on the DS) */
    float xy[2 * MAX_SIDES];
    if (sides > MAX_SIDES) sides = MAX_SIDES;
    poly_points(cx, cy, sides, r, rot, xy);
    polyline(sides, xy, c);
}

/* Lines.square: half size `rad` */
static void outline_square(float cx, float cy, float rad, int c) {
    outline_poly(cx, cy, 4, rad * 1.41421356f, 45, c);
}

static void outline_circle(float cx, float cy, float r, int c) {
    outline_poly(cx, cy, 32, r, 0, c);
}

/* ------------------------------------------------------------- text */

/* the font's glyphs (font.h: 8x8, 4 bits a pixel) at pixel positions */
static void text8(int x, int y, const char *s, int c) {
    for (; *s; s++, x += 8) {
        int ch = (uint8_t)*s - FONT_FIRST_CHAR;
        if (ch < 0 || ch >= FONT_CHARS) continue;
        for (int p = 0; p < 64; p++) {
            int v = font_tiles[ch][p / 2] >> ((p & 1) * 4) & 15;
            if (v) plot(x + p % 8, y + p / 8, v == 1 ? C_BLACK : c);
        }
    }
}

/* The tech font of the panels is a few pixels tall at the DS's scale:
 * the glyphs shrunk to 3x4 (a pixel where its part of the glyph has ink). */
#define MICRO_W 4    /* advance */
#define MICRO_H 5    /* line height */
static uint8_t micro[FONT_CHARS][4];   /* rows, 3 bits each */

static void micro_init(void) {
    static const uint8_t x0[4] = { 0, 3, 5, 8 };
    for (int ch = 0; ch < FONT_CHARS; ch++)
        for (int gy = 0; gy < 4; gy++) {
            micro[ch][gy] = 0;
            for (int gx = 0; gx < 3; gx++) {
                int ink = 0;
                for (int y = gy * 2; y < gy * 2 + 2; y++)
                    for (int x = x0[gx]; x < x0[gx + 1]; x++)
                        ink += (font_tiles[ch][(y * 8 + x) / 2] >> ((x & 1) * 4) & 15) >= 6;
                if (ink >= 2) micro[ch][gy] |= (uint8_t)(1 << gx);
            }
        }
}

/* returns the x after the text */
static int text_micro(int x, int y, const char *s, int c) {
    for (; *s; s++, x += MICRO_W) {
        int ch = (uint8_t)*s - FONT_FIRST_CHAR;
        if (ch < 0 || ch >= FONT_CHARS) continue;
        for (int gy = 0; gy < 4; gy++)
            for (int gx = 0; gx < 3; gx++)
                if (micro[ch][gy] >> gx & 1) plot(x + gx, y + gy, c);
    }
    return x;
}

/* Mathf.randomSeed: a number in [0, 1) for a seed */
static float random_seed(uint32_t s) {
    s ^= s >> 16;
    s *= 0x7feb352du;
    s ^= s >> 15;
    s *= 0x846ca68bu;
    s ^= s >> 16;
    return (float)(s >> 8) / 16777216.0f;
}

/* ------------------------------------------------------------ layout */

/* LoadRenderer.draw with Scl 1: the corner panels in the viewport */
#define RADS 110.0f
#define EPAD 60.0f
#define MPAD 100.0f
static float rad, rad2;
static float panel[4][8];   /* each panel's 4 points, in the order of the original's `floats` */
static float pmin_x[4], pmin_y[4], pmax_x[4], pmax_y[4];

static void layout(void) {
    float w = VPW, h = VPH;
    float m = w < h ? w : h;
    rad = m / 3.1f < m / 2 - RADS ? m / 3.1f : m / 2 - RADS;
    rad2 = rad + RADS;
    int k = 0;
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sy = -1; sy <= 1; sy += 2, k++) {
            float y1 = h / 2 + (float)sy * rad2, y2 = h / 2 + (float)sy * 120;
            float dy = y2 - y1 < 0 ? y1 - y2 : y2 - y1;
            float *f = panel[k];
            f[0] = w / 2 + (float)sx * MPAD;                 f[1] = y1;
            f[2] = w / 2 + (w / 2 - EPAD) * (float)sx;      f[3] = y1;
            f[4] = w / 2 + (w / 2 - EPAD) * (float)sx;      f[5] = y2;
            f[6] = w / 2 + (float)sx * MPAD + (float)sx * dy; f[7] = y2;
            pmin_x[k] = pmin_y[k] = 1e9f;
            pmax_x[k] = pmax_y[k] = -1e9f;
            for (int i = 0; i < 4; i++) {
                if (f[2 * i] < pmin_x[k]) pmin_x[k] = f[2 * i];
                if (f[2 * i] > pmax_x[k]) pmax_x[k] = f[2 * i];
                if (f[2 * i + 1] < pmin_y[k]) pmin_y[k] = f[2 * i + 1];
                if (f[2 * i + 1] > pmax_y[k]) pmax_y[k] = f[2 * i + 1];
            }
        }
}

/* ------------------------------------------------------------ panels */

static const char *const assets[][2] = {
    { "fonts::font.woff", "Font" },             { "fonts::icon.ttf", "Font" },
    { "fonts::tech.ttf", "Font" },              { "sprites::sprites.aatls", "TextureAtlas" },
    { "sprites::blocks.png", "Texture" },       { "sprites::units.png", "Texture" },
    { "sprites::effects.png", "Texture" },      { "palettes::extended.pal", "Palette" },
    { "audio::shoot.wav", "Sound" },            { "audio::place.wav", "Sound" },
    { "audio::remove.wav", "Sound" },           { "audio::wave.wav", "Sound" },
    { "audio::explosion.wav", "Sound" },        { "music::menu.ima", "Music" },
    { "music::game1.ima", "Music" },            { "music::game2.ima", "Music" },
    { "music::game3.ima", "Music" },            { "music::game4.ima", "Music" },
    { "music::game5.ima", "Music" },            { "music::game6.ima", "Music" },
    { "maps::groundZero.msav", "Map" },          { "maps::frozenForest.msav", "Map" },
    { "maps::craters.msav", "Map" },             { "maps::biomassFacility.msav", "Map" },
    { "planets::serpulo.hex", "Planet" },        { "bundles::bundle_es", "I18NBundle" },
    { "sd::mindustry-dsi.cfg", "Settings" },     { "sd::mindustry-dsi.sav", "SaveSlot" },
    { "sd::mindustry-dsi.cam", "Campaign" },
};
#define ASSETS ((int)(sizeof(assets) / sizeof(assets[0])))

/* panel 0: the names of the assets loaded so far, the last ones in view */
static void panel_assets(float p) {
    int n = 1 + (int)(p * (float)(ASSETS - 1));
    int x = (int)px_x(pmin_x[0] + 4), top = (int)px_y(pmax_y[0] - 4);
    int height = (int)((pmax_y[0] - pmin_y[0]) * K);
    if (n * MICRO_H > height) top -= n * MICRO_H - height;
    for (int i = 0; i < n; i++) {
        int y = top + i * MICRO_H;
        int c = strstr(assets[i][0], "mod") || strstr(assets[i][0], "preview") ? C_RED : C_COLOR;
        int x2 = text_micro(x, y, assets[i][0], c);
        x2 = text_micro(x2, y, "::", C_RED);
        text_micro(x2, y, assets[i][1], c);
    }
}

/* panel 1: bars about the system (the original's are about the PC's) */
static void panel_bars(float p) {
    struct { const char *text; float value; int red; } bars[] = {
        { "s_proc#", 2 / 16.0f, 1 },       /* two processors */
        { "c_aprog", p, 0 },
        { "g_vtype", 0.5f, 1 },            /* no OpenGL */
        { "s_mem#", 16 / 200.0f, 0 },      /* 16 MB */
        { "v_ver#", 0.3f, 1 },
        { "s_osv", 0.2f, 0 },
        { "v_worlds#", 1 / 30.0f, 0 },
        { "c_datas#", 6 / 50.0f, 0 },
        { "v_alterc", 1 / 6.0f, 0 },
        { "g_vcomp#", 0.2f, 1 },
    };
    float minx = pmin_x[1], maxx = pmax_x[1], miny = pmin_y[1], maxy = pmax_y[1];
    float height = maxy - miny, barpad = 8;
    int used = (int)((height - barpad) / (20 * 1.4f));   /* the tech font's lines */
    if (used > (int)(sizeof(bars) / sizeof(bars[0]))) used = (int)(sizeof(bars) / sizeof(bars[0]));
    float barspace = (height - barpad) / (float)used, bh = barspace * 0.8f;
    for (int i = 0; i < used; i++) {
        int c = bars[i].red ? C_RED : C_COLOR;
        float y = maxy - (float)i * barspace - barpad - bh;
        float width = bars[i].value < 0 ? 0 : bars[i].value > 1 ? 1 : bars[i].value;
        float bw = (maxx - minx) - (maxy - y) - barpad * 2 - 4;
        float cx = minx + barpad, top = y + bh, bot = y;
        outline_square(cx + bh / 2, bot + bh / 2, bh / 2, c);
        quad(cx + bh, y, cx + bh, top, cx + width * bw + bh, top, cx + width * bw, bot, c);
        quad(cx + width * bw + bh, top, cx + width * bw, bot, cx + bw, bot, cx + bw + bh, top, C_BLACK);
        text_micro((int)px_x(cx + bh * 1.5f), (int)px_y(bot + bh / 2) - 2, bars[i].text, C_BLACK);
    }
}

/* panel 2: how long each frame took (a WindowedMean of 20) */
#define TIMES 20
static uint32_t times[TIMES];
static int times_added;

void load_frame_time(uint32_t t) {
    times[times_added % TIMES] = t;
    times_added++;
}

static void panel_times(void) {
    float minx = pmin_x[2], maxx = pmax_x[2], miny = pmin_y[2], maxy = pmax_y[2];
    float barw = 30, barspace = 40, barpad = 10;
    int barmax = (int)((maxy - miny) / barspace);
    float mean = 0;
    for (int i = 0; i < TIMES; i++) mean += (float)times[i];
    mean /= TIMES;
    for (int i = 0;; i++) {
        float cx = maxx - barw / 2 - barpad - (float)i * barspace;
        if (cx < minx - barw) break;
        float scale = times_added < TIMES || mean <= 0 ? random_seed((uint32_t)i)
                    : (float)times[i % TIMES] / mean - 0.5f;
        if (scale < 0) scale = 0;
        if (scale > 1) scale = 1;
        int dst = scale > 0.8f ? C_RED : C_COLOR;
        int h = (int)(scale * (float)barmax);
        if (h < 1) h = 1;
        for (int j = 0; j < barmax; j++)
            square(cx, miny + (float)j * barspace + barw / 2 + barpad, barw / 2, 0, j >= h ? C_DIM : dst);
    }
}

#include "loadview_mesh.inc"

/* panel 3: the planet, and squares that turn from red as it loads */
static void panel_planet(float p) {
    const float *f = panel[3];
    float vx = f[6], vy = f[7], vw = pmax_x[3] - vx, vh = pmax_y[3] - vy;
    float cx = vx + vw / 2, cy = vy + vh / 2, vpad = 30;
    float vcont = vw < vh ? vw : vh, vsize = vcont - vpad * 2, vrad = vsize / 2 + vpad;
    outline_circle(cx, cy, vsize / 2, C_COLOR);
    float r = vsize / 2 / 100;
    for (int i = 0; i < LOAD_MESH_LINES; i++)
        line(cx + load_mesh[i][0] * r, cy + load_mesh[i][1] * r, cx + load_mesh[i][2] * r, cy + load_mesh[i][3] * r,
             C_RED);
    for (int i = 0; i < 4; i++) {
        float ang = (float)i * 90 + 45;
        fill_poly(cx + cosd(ang) * vrad, cy + sind(ang) * vrad, 3, 20, ang, C_COLOR);
    }
    /* "<<ready>>" on black; the letters touch, as small as they go */
    static const char ready[] = "<<ready>>";
    int tw = (int)sizeof(ready) - 1, x = (int)px_x(cx) - tw * 3 / 2, y = (int)px_y(cy) - 2;
    for (int yy = y - 1; yy < y + 5; yy++)
        for (int xx = x - 1; xx < x + tw * 3 + 1; xx++) plot(xx, yy, C_BLACK);
    for (int i = 0; i < tw; i++) {
        char s[2] = { ready[i], 0 };
        text_micro(x + i * 3, y, s, C_COLOR);
    }
    outline_square(cx, cy, vcont / 2, C_COLOR);
    line(vx, vy, vx, vy + vh, C_COLOR);
    /* the stripes beside it */
    float pspace = 70, pw = (vw - vcont) / 2, slope = pw / 2;
    int pcount = (int)(vh / pspace / 2) + 2;
    for (int i = -1; i <= 1; i += 2) {
        float px = cx + (float)i * (vcont / 2 + pw / 2), xl = px - pw / 2, xr = px + pw / 2;
        for (int j = -2; j < pcount * 2; j++) {
            float py = vy + (float)j * pspace * 2, ybot = py - slope, ytop = py + slope;
            quad(xl, ybot, xl, ybot + pspace, xr, ytop + pspace, xr, ytop, C_COLOR);
        }
    }
    /* the triangle left of it */
    float trispace = 70, tpad = 5;
    int tris = (int)(vh / trispace) + 1;
    for (int tx = 0; tx < tris; tx++)
        for (int ty = 0; ty < tris; ty++) {
            float trix = vx - trispace / 2 - trispace * (float)tx - tpad;
            float triy = vy + vh - trispace / 2 - trispace * (float)ty - tpad;
            int red = random_seed((uint32_t)(tx + 91) << 16 | (uint32_t)(ty + 55)) < 0.5f * (1 - p);
            square(trix, triy, trispace / 2.5f, 0, red ? C_RED : C_COLOR);
            square(trix, triy, trispace / 2.5f / 1.41421356f, 0, C_BLACK);
        }
}

/* ------------------------------------------------------------ screen */

int load_init(void) {
    if (background) return 1;
    background = malloc(LOAD_W * LOAD_H);
    mask = malloc(LOAD_W * LOAD_H);
    if (!background || !mask) {
        load_free();
        return 0;
    }
    micro_init();
    layout();
    /* the panels' shapes (their stencil) */
    fb = mask;
    memset(mask, 0, LOAD_W * LOAD_H);
    clip = 0;
    oy = VPY;
    for (int k = 0; k < 4; k++) fill(4, panel[k], k + 1);
    /* Fill.light: the colour at 0.15 in the middle, to nothing at 0.6 of
     * the screen's width, dithered between the steps */
    fb = background;
    static const uint8_t bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    int radius = (int)(OW * 0.6f * K);   /* px */
    for (int y = 0; y < LOAD_H; y++)
        for (int x = 0; x < LOAD_W; x++) {
            int dx = 2 * x + 1 - LOAD_W, dy = 2 * y + 1 - LOAD_H;   /* half pixels */
            int d = (int)isqrt((uint32_t)(dx * dx + dy * dy)) / 2;
            int v = d >= radius ? 0 : ((radius - d) * 3 * 16 / radius + bayer[y & 3][x & 3]) / 16;
            background[y * LOAD_W + x] = (uint8_t)(v ? C_GLOW0 + (v > 3 ? 3 : v) - 1 : C_BLACK);
        }
    /* the square matrix */
    oy = 0;
    float space = 60;
    int dotw = (int)(OW / space) / 2 + 1, doth = (int)(OH / space) / 2 + 1;
    for (int cx = -dotw; cx <= dotw; cx++)
        for (int cy = -doth; cy <= doth; cy++)
            outline_poly((float)cx * space + OW / 2, (float)cy * space + OH / 2, 4, space / 2, 0, C_GRID);
    /* the diamonds round the middle */
    oy = VPY;
    outline_poly(VPW / 2, VPH / 2, 4, rad, 0, C_COLOR);
    outline_poly(VPW / 2, VPH / 2, 4, rad2, 0, C_COLOR);
    return 1;
}

void load_free(void) {
    free(background);
    free(mask);
    background = mask = NULL;
}

static int fade(float alpha) {
    int k = (int)(alpha * 8 + 0.5f);
    return k <= 0 ? C_BLACK : k >= 8 ? C_COLOR : C_FADE0 + k - 1;
}

void load_render(uint8_t *out, int progress, const char *stage, const char *version) {
    if (!background && !load_init()) {
        memset(out, 0, LOAD_W * LOAD_H);
        return;
    }
    fb = out;
    memcpy(fb, background, LOAD_W * LOAD_H);
    float p = (float)progress / LOAD_PROGRESS_MAX;
    if (p < 0) p = 0;
    if (p > 1) p = 1;

    oy = VPY;
    clip = 1; panel_assets(p);
    clip = 2; panel_bars(p);
    clip = 3; panel_times();
    clip = 4; panel_planet(p);
    clip = 0;
    for (int k = 0; k < 4; k++) polyline(4, panel[k], C_COLOR);

    /* the middle: a band whose chevrons light up from the outside in */
    oy = 0;
    float bspace = 100, bsize = 80, barscale = 1.5f;
    int bars = (int)(OW / bspace / 2) + 1;
    float pscale = 1.0f / (float)bars;
    rect(OW / 2, OH / 2, OW, bsize * barscale, C_BLACK);
    line(0, OH / 2 - bsize * barscale / 2, OW, OH / 2 - bsize * barscale / 2, C_COLOR);
    line(0, OH / 2 + bsize * barscale / 2, OW, OH / 2 + bsize * barscale / 2, C_COLOR);
    for (int i = 1; i < bars; i++) {
        float cx = (float)i * bspace, fract = 1 - (float)(i - 1) / (float)(bars - 1);
        float a = p >= fract ? 1 : (pscale - (fract - p)) / pscale;
        int c = fade(a < 0 ? 0 : a);
        for (int dir = -1; dir <= 1; dir += 2) {
            float width = bsize / 1.7f, skew = bsize / 2;
            float v = OW / 2 + cx * (float)dir - width / 2;
            rects(v + (float)dir * skew, OH / 2, width, bsize / 2, -(float)dir * skew, c);
            rects(v, OH / 2 - bsize / 2, width, bsize / 2, (float)dir * skew, c);
        }
    }
    float fract = 1 + 1.0f / (float)(bars - 1), a = p >= fract ? 1 : (pscale - (fract - p)) / pscale;
    square(OW / 2, OH / 2, bsize / 3, 45, fade(a < 0 ? 0 : a));

    /* "[[ stage ]]" and the version above it */
    char l1[40], l2[48];
    int n1 = 0, n2 = 0;
    for (const char *s = "[[ "; *s; s++) l1[n1++] = *s;
    for (const char *s = stage; *s && n1 < 34; s++) l1[n1++] = *s;
    for (const char *s = " ]]"; *s; s++) l1[n1++] = *s;
    l1[n1] = 0;
    for (const char *s = "<dsi  "; *s; s++) l2[n2++] = *s;
    for (const char *s = version; *s && n2 < 44; s++) l2[n2++] = *s;
    l2[n2++] = '>';
    l2[n2] = 0;
    int band_top = (int)px_y(OH / 2 + bsize * barscale / 2);
    text8(LOAD_W / 2 - n1 * 4, band_top - 19, l1, C_RED);
    text8(LOAD_W / 2 - n2 * 4, band_top - 10, l2, C_COLOR);
}
