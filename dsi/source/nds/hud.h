/*
 * Mindustry DSi - layout of the bottom screen during a game, in 8x8 cells
 * (32 x 24), after the original's HUD (HudFragment, PlacementFragment):
 *
 *   left:  the top-left buttons (menu, pause, tech tree), the wave box
 *          ("Oleada N", time to the next one, enemies left, the skip-wave
 *          button, the core), the minimap;
 *   right: the block panel: on top the chosen block (icon, name, cost),
 *          below it the blocks of the category in rows of 4 (rowWidth = 4)
 *          and the category buttons in two columns at their right.
 *
 * Shared by main.c and the PC preview (tests/preview.c).
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#ifndef MDSI_HUD_H
#define MDSI_HUD_H

/* top-left buttons, 2x2 cells each */
#define HUD_BAR_ROW    0
#define HUD_MENU_COL   0
#define HUD_PAUSE_COL  2
#define HUD_TREE_COL   4
#define HUD_BAR_COLS   6

/* wave box: a frame, four lines of text (wave, next, enemies, core), the
 * skip-wave button */
#define HUD_WAVE_ROW   2
#define HUD_WAVE_H     6
#define HUD_WAVE_W     17
#define HUD_SKIP_COL   14
#define HUD_SKIP_ROW   3

/* minimap: 2 px per world tile, 16 x 16 cells */
#define MINI_COL       0
#define MINI_ROW       8
#define MINI_PX        2
#define MINI_CELLS     16

/* block panel */
#define HUD_PANEL_COL  17
#define HUD_PANEL_W    15
#define HUD_INFO_ROW   0      /* frame of the chosen block: rows 0..6 */
#define HUD_INFO_H     7
#define HUD_GRID_ROW   7      /* frame of the blocks and categories: rows 7..17 */
#define HUD_GRID_H     11
#define ICON_COL       18     /* the blocks: 4 per row, 2 cells apart */
#define ICON_ROW       8
#define ICON_COLS      4
#define ICON_ROWS      4
#define ICON_PITCH     2
#define ICON_SLOTS     (ICON_COLS * ICON_ROWS)
#define HUD_CAT_COL    27     /* categories: 2 per row, bottom aligned */
#define HUD_CAT_ROW    (ICON_ROW + ICON_ROWS * ICON_PITCH - 6)
#define HUD_ROTATE_COL 27
#define HUD_ROTATE_ROW ICON_ROW
#define HUD_TEXT_COL   18     /* text inside the panel: 13 columns */
#define HUD_TEXT_W     13
#define HUD_CURSOR_ROW 18     /* the block under the cursor: 3 lines */
#define HUD_MSG_ROW    21     /* messages: 2 lines */
#define HUD_HELP_ROW   23     /* the ship, what it carries, or FPS */

#endif
