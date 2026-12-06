/*
 * Mindustry DSi - layout of the bottom screen during a game, in 8x8 cells
 * (32 x 24), after the original's HUD (HudFragment, PlacementFragment):
 *
 *   left:  the top-left buttons (menu, pause, tech tree, rotate), the wave box
 *          ("Oleada N", time to the next one, enemies left, the skip-wave
 *          button, the core), the minimap;
 *   right: the block panel: on top the chosen block (icon, name, cost),
 *          below it the blocks of the category in rows of 4 (rowWidth = 4)
 *          and the 9 category buttons in two columns at their right.
 *
 * Shared by main.c and the PC preview (tests/preview.c).
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#ifndef MDSI_HUD_H
#define MDSI_HUD_H

#include "content.h"

/* top-left buttons, 2x2 cells each */
#define HUD_BAR_ROW    0
#define HUD_MENU_COL   0
#define HUD_PAUSE_COL  2
#define HUD_TREE_COL   4
#define HUD_SWAP_COL   6      /* the game to the touch screen and back */
#define HUD_UNDO_COL   8      /* the last plan out of the queue */
#define HUD_CANCEL_COL 10     /* every plan out */
#define HUD_INFO_COL   12     /* the chosen block's information (infoview.h) */
#define HUD_BAR_COLS   14

/* with the game on the touch screen: buttons over the world's top-left
 * corner (2x2 cells each): the menu, pause, rotate, undo, cancel the plans,
 * the chosen block's information
 * and the game back up (HUD_ICON_* of gfx.h) */
#define TOUCH_BTN_ROW  0
#define TOUCH_BTNS     7
static const int touch_btn_icon[TOUCH_BTNS] = { 0 /* MENU */, 1 /* PAUSE */, 5 /* ROTATE */, 6 /* UNDO */,
                                                7 /* CANCEL */, 8 /* INFO */, 4 /* SWAP */ };

/* wave box: a frame; at the left the player's ship between its two health
 * bars (HudFragment), then four lines of text (wave, next, enemies, core)
 * and the skip-wave button */
#define HUD_WAVE_ROW   2
#define HUD_WAVE_H     6
#define HUD_WAVE_W     17
#define HUD_SHIP_COL   1      /* the bars: 2 columns, 4 rows; the icon over the middle 2 */
#define HUD_SHIP_ROW   (HUD_WAVE_ROW + 1)
#define HUD_WAVE_TEXT  3      /* the text's column */
#define HUD_SKIP_COL   14
#define HUD_SKIP_ROW   (HUD_WAVE_ROW + 3)

/* minimap: the whole world, 1 px per 2 x 2 tiles, 16 x 16 cells */
#define MINI_COL       0
#define MINI_ROW       8
#define MINI_SCALE     2      /* world tiles per pixel */
#define MINI_CELLS     16
#define MINI_SIZE      (MINI_CELLS * 8)

/* block panel */
#define HUD_PANEL_COL  17
#define HUD_PANEL_W    15
#define HUD_INFO_ROW   0      /* frame of the chosen block: rows 0..6 */
#define HUD_INFO_H     7
#define HUD_COST_PITCH 5      /* the cost: 2 per row, an item icon and 4 digits */
#define HUD_ROTATE_COL 29     /* rotate button: under the cost, at the frame's right */
#define HUD_ROTATE_ROW (HUD_INFO_ROW + 4)
#define HUD_STATE_W    11     /* the line under the cost, left of the button */
#define HUD_GRID_ROW   7      /* frame of the blocks and categories: rows 7..18 */
#define HUD_GRID_H     12
#define ICON_COL       18     /* the blocks: 4 per row, 2 cells apart */
#define ICON_ROW       8
#define ICON_COLS      4
#define ICON_ROWS      5
#define ICON_PITCH     2
#define ICON_SLOTS     (ICON_COLS * ICON_ROWS)
#define HUD_CAT_COL    27     /* categories: 2 per row */
#define HUD_CAT_ROW    ICON_ROW
#define HUD_TEXT_COL   18     /* text inside the panel: 13 columns */
#define HUD_TEXT_W     13
#define HUD_CURSOR_ROW 19     /* the block under the cursor: 3 lines */
#define HUD_MSG_ROW    22     /* messages: 2 lines, for a few seconds */
#define HUD_HELP_ROW   23     /* otherwise: the ship, what it carries, or FPS */

/* every buildable block, by category in the original's order (X/Y go
 * through this list); the panel shows the blocks of one category */
static const BlockId build_menu[] = {
    BLOCK_DUO, BLOCK_SCATTER, BLOCK_SCORCH, BLOCK_HAIL, BLOCK_WAVE, BLOCK_LANCER, BLOCK_ARC, BLOCK_PARALLAX,
    BLOCK_SWARMER, BLOCK_SALVO, BLOCK_SEGMENT, BLOCK_TSUNAMI, BLOCK_FUSE, BLOCK_RIPPLE, BLOCK_CYCLONE,
    BLOCK_FORESHADOW, BLOCK_SPECTRE, BLOCK_MELTDOWN,
    BLOCK_DRILL, BLOCK_PNEUMATIC_DRILL, BLOCK_LASER_DRILL, BLOCK_BLAST_DRILL, BLOCK_WATER_EXTRACTOR, BLOCK_CULTIVATOR,
    BLOCK_OIL_EXTRACTOR,
    BLOCK_CONVEYOR, BLOCK_TITANIUM_CONVEYOR, BLOCK_PLASTANIUM_CONVEYOR, BLOCK_ARMORED_CONVEYOR, BLOCK_JUNCTION, BLOCK_ROUTER,
    BLOCK_DISTRIBUTOR, BLOCK_SORTER, BLOCK_INVERTED_SORTER, BLOCK_BRIDGE, BLOCK_PHASE_CONVEYOR, BLOCK_OVERFLOW_GATE, BLOCK_UNDERFLOW_GATE, BLOCK_UNLOADER,
    BLOCK_MASS_DRIVER,
    BLOCK_MECHANICAL_PUMP, BLOCK_ROTARY_PUMP, BLOCK_IMPULSE_PUMP, BLOCK_CONDUIT, BLOCK_PULSE_CONDUIT,
    BLOCK_PLATED_CONDUIT, BLOCK_LIQUID_ROUTER, BLOCK_LIQUID_CONTAINER, BLOCK_LIQUID_TANK, BLOCK_LIQUID_JUNCTION,
    BLOCK_BRIDGE_CONDUIT, BLOCK_PHASE_CONDUIT,
    BLOCK_COMBUSTION_GENERATOR, BLOCK_THERMAL_GENERATOR, BLOCK_STEAM_GENERATOR, BLOCK_DIFFERENTIAL_GENERATOR,
    BLOCK_POWER_NODE, BLOCK_POWER_NODE_LARGE, BLOCK_SURGE_TOWER, BLOCK_DIODE,
    BLOCK_BATTERY, BLOCK_BATTERY_LARGE, BLOCK_SOLAR_PANEL, BLOCK_LARGE_SOLAR_PANEL, BLOCK_RTG_GENERATOR,
    BLOCK_THORIUM_REACTOR, BLOCK_IMPACT_REACTOR,
    BLOCK_WALL_COPPER, BLOCK_WALL_COPPER_LARGE, BLOCK_TITANIUM_WALL, BLOCK_TITANIUM_WALL_LARGE,
    BLOCK_SCRAP_WALL, BLOCK_SCRAP_WALL_LARGE, BLOCK_SCRAP_WALL_HUGE, BLOCK_SCRAP_WALL_GIGANTIC,
    BLOCK_PLASTANIUM_WALL, BLOCK_PLASTANIUM_WALL_LARGE, BLOCK_THORIUM_WALL, BLOCK_THORIUM_WALL_LARGE,
    BLOCK_PHASE_WALL, BLOCK_PHASE_WALL_LARGE, BLOCK_SURGE_WALL, BLOCK_SURGE_WALL_LARGE,
    BLOCK_DOOR, BLOCK_DOOR_LARGE,
    BLOCK_GRAPHITE_PRESS, BLOCK_MULTI_PRESS, BLOCK_SILICON_SMELTER, BLOCK_SILICON_CRUCIBLE, BLOCK_KILN, BLOCK_PLASTANIUM_COMPRESSOR,
    BLOCK_PHASE_WEAVER, BLOCK_SURGE_SMELTER, BLOCK_CRYOFLUID_MIXER, BLOCK_PYRATITE_MIXER, BLOCK_BLAST_MIXER,
    BLOCK_MELTER, BLOCK_SEPARATOR, BLOCK_DISASSEMBLER, BLOCK_SPORE_PRESS, BLOCK_PULVERIZER,
    BLOCK_COAL_CENTRIFUGE, BLOCK_INCINERATOR,
    BLOCK_GROUND_FACTORY, BLOCK_AIR_FACTORY, BLOCK_NAVAL_FACTORY, BLOCK_ADDITIVE_RECONSTRUCTOR, BLOCK_MULTIPLICATIVE_RECONSTRUCTOR,
    BLOCK_EXPONENTIAL_RECONSTRUCTOR, BLOCK_TETRATIVE_RECONSTRUCTOR, BLOCK_PAYLOAD_CONVEYOR, BLOCK_PAYLOAD_ROUTER,
    BLOCK_REPAIR_POINT, BLOCK_REPAIR_TURRET,
    BLOCK_MENDER, BLOCK_MEND_PROJECTOR, BLOCK_OVERDRIVE_PROJECTOR, BLOCK_OVERDRIVE_DOME, BLOCK_FORCE_PROJECTOR,
    BLOCK_SHOCK_MINE, BLOCK_CORE_FOUNDATION, BLOCK_CORE_NUCLEUS, BLOCK_CONTAINER, BLOCK_VAULT,
    BLOCK_ADVANCED_LAUNCH_PAD, BLOCK_LANDING_PAD, BLOCK_INTERPLANETARY_ACCELERATOR,
    BLOCK_MESSAGE, BLOCK_SWITCH, BLOCK_MICRO_PROCESSOR, BLOCK_LOGIC_PROCESSOR, BLOCK_HYPER_PROCESSOR,
    BLOCK_MEMORY_CELL, BLOCK_MEMORY_BANK, BLOCK_LOGIC_DISPLAY, BLOCK_LARGE_LOGIC_DISPLAY,
    BLOCK_TILE_LOGIC_DISPLAY, BLOCK_ILLUMINATOR,
};

#endif
