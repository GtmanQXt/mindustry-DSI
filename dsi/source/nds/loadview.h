/*
 * Mindustry DSi - the loading screen shown when the game starts, before
 * the title menu.
 *
 * The original's LoadRenderer (https://github.com/Anuken/Mindustry, GPLv3):
 * a black screen with an orange glow and a grid of diamonds, two diamonds
 * round the middle, four panels in the corners (the assets loaded, a few
 * bars about the system, the time each frame took and a wireframe planet)
 * and across the middle a band whose chevrons light up from the outside in
 * as the loading goes on, with the stage being loaded above it. It is drawn
 * as the original lays it out on a 4:3 screen (1440x1080), scaled down to
 * the DS's 256x192; the bloom is left out.
 *
 * Pure C (no libnds): the preview tool draws it on a PC too.
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#ifndef MDSI_LOADVIEW_H
#define MDSI_LOADVIEW_H

#include <stdint.h>

#define LOAD_W 256
#define LOAD_H 192
#define LOAD_PROGRESS_MAX 1024

/* the colours it uses, from index 0 (the rest of the 256 black) */
void load_palette(uint16_t pal[256]);

/* the parts that never change (glow, grid, the panels' shapes); 0 without
 * the memory for them */
int load_init(void);
void load_free(void);

/* how long the last frame took (any unit): the bars of the third panel */
void load_frame_time(uint32_t t);

/* the screen at `progress` (0..LOAD_PROGRESS_MAX) while loading `stage`
 * ("system", "content", "map", "sound", "image"...), in 8 bits per pixel,
 * rows of LOAD_W */
void load_render(uint8_t *fb, int progress, const char *stage, const char *version);

#endif
