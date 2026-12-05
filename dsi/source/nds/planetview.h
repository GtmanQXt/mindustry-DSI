/*
 * Mindustry DSi - the planet Serpulo on the top screen of the sector screen.
 *
 * Plays the role of PlanetDialog / PlanetRenderer of the original
 * (https://github.com/Anuken/Mindustry, GPLv3): the planet as a lit sphere
 * of hexes (HexMesh, coloured by SerpuloPlanetGenerator, baked by
 * tools/convert_planet.py into planet_data.c), its sector grid, the chosen
 * sector outlined, the captured ones in the team colour, the atmosphere and
 * the stars. The DS has no room for the original's meshes and shaders, so
 * the sphere is drawn in software from a texture: each pixel of the view
 * knows which point of the planet it shows (recomputed only when the tilt
 * changes); turning the planet is only an offset in the texture.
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

/* the view: 24x22 tiles of 8 px, the planet in the middle */
#define PLANET_VIEW_W 192
#define PLANET_VIEW_H 176
#define PLANET_RADIUS 72
#define PLANET_TURN 8192     /* angles (turn, tilt) in 1/8192 of a turn */

typedef struct {
    uint16_t sector;   /* PlanetGrid size 3 tile, as SectorPreset ids */
    uint16_t col;      /* texture column of its centre */
    int16_t y;         /* height of its centre on the axis, x4096 */
} PlanetSector;

extern const uint16_t planet_colors[PLANET_COLORS];
extern const PlanetSector planet_sectors[SECTOR_COUNT];
extern const uint16_t planet_atan[257];
extern const uint16_t planet_tex[PLANET_TEX_H][PLANET_TEX_W];

/* Colour tables against the shared 256-colour palette (once). */
void planet_init(const uint16_t pal[256]);

/* The turn and tilt that bring sector s to the middle of the view. */
void planet_target(int s, int *turn, int *tilt);

/* Draws the planet into fb (PLANET_VIEW_W x PLANET_VIEW_H palette indices,
 * row after row): turned by `turn`, tilted by `tilt`, sector `selected`
 * (SectorId, -1 = none) outlined, `captured` and `open` per SectorId. */
void planet_render(uint8_t *fb, int turn, int tilt, int selected, const uint8_t captured[SECTOR_COUNT],
                   const uint8_t open[SECTOR_COUNT]);

/* fb in the DS order of 8x8 tiles (left to right, then down), for VRAM */
void planet_to_tiles(const uint8_t *fb, uint8_t *tiles);

/* Background tiles for the rest of the screen: k = 0 black, 1..3 stars */
#define PLANET_SPACE_TILES 4
void planet_space_tile(int k, uint8_t out[64]);
/* which of them goes at screen tile (col, row), outside the planet's view */
int planet_space_at(int col, int row);
/* where the view goes on the 32x24-tile screen */
#define PLANET_VIEW_COL 4
#define PLANET_VIEW_ROW 1

#endif
