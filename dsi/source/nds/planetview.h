/*
 * Mindustry DSi - the planet Serpulo on the top screen of the sector screen.
 *
 * Plays the role of PlanetDialog / PlanetRenderer of the original
 * (https://github.com/Anuken/Mindustry, GPLv3): the planet as a sphere of
 * hexes (HexMesh, coloured by SerpuloPlanetGenerator, baked by
 * tools/convert_planet.py into planet_data.c) with its relief, lit by the
 * sun as it turns (planet.vert: diffuse light, the shine of water and ice,
 * the lights of the bases glowing on the night side), its two layers of
 * clouds (HexSkyMesh, seen from afar), the atmosphere and the stars, and the
 * sector overlays of PlanetDialog.renderSectors: the sectors that cannot be
 * chosen in shadow, a ring for the chosen one, the captured ones and those
 * that can be played, and icons over them (renderProjections). The zoom
 * works as the original's: from afar the clouds show and the overlays hide.
 *
 * The DS has no room for the original's meshes and shaders, so the sphere
 * is drawn in software from a texture: each pixel of the view knows which
 * point of the planet it shows (recomputed only when the tilt or the zoom
 * change); turning the planet is only an offset in the texture, and the
 * light is worked out once per hex.
 *
 * Pure C (no libnds): the preview tool draws it on a PC too.
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#ifndef MDSI_PLANETVIEW_H
#define MDSI_PLANETVIEW_H

#include <stdint.h>
#include "content.h"

#define PLANET_TEX_W 512     /* longitude */
#define PLANET_TEX_H 128     /* height on the axis (equal-area rows) */
#define PLANET_COLORS 32
#define PLANET_HEXES 7292    /* HexMesh(serpulo, 6): PlanetGrid size 6 */
#define PLANET_GRID_SECTORS 272   /* PlanetGrid size 3: the sectors */

/* the whole top screen */
#define PLANET_VIEW_W 256
#define PLANET_VIEW_H 192
#define PLANET_TURN 8192     /* angles (turn, tilt) in 1/8192 of a turn */

/* PlanetDialog's zoom, 2 (far) to 0.5 (near), as the planet's radius in
 * pixels. At zoom 0 (uiAlpha 0) the clouds show and the overlays and
 * icons hide. */
#define PLANET_ZOOMS 5
#define PLANET_ZOOM_DEFAULT 2
extern const int planet_zoom_radius[PLANET_ZOOMS];

typedef struct {
    uint16_t sector;   /* PlanetGrid size 3 tile (planets/serpulo.json) */
    uint16_t col;      /* texture column of its centre */
    int16_t y;         /* height of its centre on the axis, x4096 */
} PlanetSector;

extern const uint16_t planet_palette[256];   /* the view's own colours (BG0 extended palette) */
extern const uint16_t planet_colors[PLANET_COLORS];
extern const uint8_t planet_albedo[PLANET_COLORS];
extern const uint16_t planet_light_colors[16];
extern const uint8_t planet_hex_color[PLANET_HEXES];
extern const int8_t planet_hex_normal[PLANET_HEXES][3];
extern const uint16_t planet_hex_light[PLANET_HEXES];
extern const uint8_t planet_sector_flags[PLANET_GRID_SECTORS];   /* enemy base, next to sector k */
extern const PlanetSector planet_sectors[SECTOR_COUNT];
extern const uint16_t planet_sector_icons[SECTOR_COUNT][256];
extern const uint16_t planet_atan[257];
/* hex | sector << 13 | cloud layer 1 << 22 | cloud layer 2 << 23 */
extern const uint32_t planet_tex[PLANET_TEX_H][PLANET_TEX_W];

/* what to draw */
typedef struct {
    int turn, tilt, zoom;
    uint32_t time;               /* ticks (60 a second): the sun, the clouds, the pulses */
    int selected;                /* SectorId, -1 = none */
    const uint8_t *captured;     /* per SectorId */
    const uint8_t *open;         /* per SectorId: can be played */
} PlanetView;

/* Colour tables (once): the view is drawn in planet_palette, the sprites
 * in pal, the shared 256-colour palette. Allocates the view's tables:
 * 0 if there is no memory for them (then nothing else may be called). */
int planet_init(const uint16_t pal[256]);

/* The turn and tilt that bring sector s to the middle of the view. */
void planet_target(int s, int *turn, int *tilt);

/* A time when the sun lights the side of the planet seen at `turn`. */
uint32_t planet_morning(int turn);

/* Draws the planet into fb (PLANET_VIEW_W x PLANET_VIEW_H indices of
 * planet_palette, row after row). */
void planet_render(uint8_t *fb, const PlanetView *v);

/* fb in the DS order of 8x8 tiles (left to right, then down), for VRAM */
void planet_to_tiles(const uint8_t *fb, uint8_t *tiles);

/* The icons over the sectors (renderProjections): where they go on the
 * screen, which one (SectorId, or PLANET_ICON_LOCK for a sector whose
 * previous one is captured but that is not open yet) and whether it is the
 * chosen one, which pulses. None at zoom 0. */
#define PLANET_ICON_LOCK SECTOR_COUNT
#define PLANET_ICONS (SECTOR_COUNT + 1)
typedef struct {
    int16_t x, y;      /* centre */
    uint8_t icon, selected;
} PlanetMark;
int planet_marks(const PlanetView *v, PlanetMark marks[SECTOR_COUNT]);

/* The icons as 16x16 sprites (indices of the shared palette, 0 = clear, row after row),
 * tinted from white (0) to Pal.accent (256), and the chosen one's tint at a
 * given time (absin(Time.time, 5, 1)). */
void planet_icon(int icon, int tint, uint8_t out[256]);
int planet_icon_pulse(uint32_t time);

/* The chosen sector's name in a dark box, PLANET_LABEL_W x PLANET_LABEL_H
 * pixels row after row (0 = clear); returns the box's width. */
#define PLANET_LABEL_W 192
#define PLANET_LABEL_H 16
int planet_label(const char *text, uint8_t *out);

/* w x h pixels row after row -> 8x8 tiles row after row (1D sprites) */
void planet_sprite_tiles(const uint8_t *src, int w, int h, uint8_t *dst);

#endif
