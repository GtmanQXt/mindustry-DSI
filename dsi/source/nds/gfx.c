/*
 * Mindustry DSi - graphics built from the original Mindustry sprites.
 * Original project: https://github.com/Anuken/Mindustry (GPLv3).
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include "gfx.h"
#include "trig.h"
#include "font.h"
#include "descriptions.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(SPR_ITEMS == ITEM_COUNT - 1, "sprites.c is out of date: run convert_sprites.py");
_Static_assert(SPR_LIQUIDS == LIQUID_COUNT - 1 && SPR_LIQUID_FLOORS + SPR_HOT_FLOORS == FLOOR_COUNT - FLOOR_ORE_COUNT &&
               FLOOR_BASALT == FLOOR_ORE_COUNT + SPR_LIQUID_FLOORS,
               "sprites.c is out of date: run convert_sprites.py");
_Static_assert(BULLET_TYPE_COUNT == sizeof(spr_bullets) / sizeof(spr_bullets[0]),
               "sprites.c is out of date: run convert_sprites.py");
_Static_assert(GFX_FLOOR_SET * 4 <= 1024, "too many tiles in the block set");
_Static_assert((GFX_BAR - GFX_FLOOR_SET) * 4 <= 512, "too many tiles in the floor set");
_Static_assert(STRIP_COUNT == STRIP_TILES, "strip tiles do not fit in GFX_STRIP");
_Static_assert(ITEM_SCRAP < 16 && ITEM_THORIUM < 16, "one extended palette per minable item");
_Static_assert(SPR_ITEMS == sizeof(spr_item_icons) / sizeof(spr_item_icons[0]), "sprites.c is out of date");
_Static_assert(BEAM_KINDS == sizeof(spr_beams) / sizeof(spr_beams[0]), "sprites.c is out of date: run convert_sprites.py");
_Static_assert(FRAME_KINDS == sizeof(spr_frames) / sizeof(spr_frames[0]), "sprites.c is out of date: run convert_sprites.py");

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

/* the block about to be placed (gfx_set_preview) */
static int preview_block, preview_x, preview_y, preview_rot, preview_valid;

void gfx_set_preview(int block, int x, int y, int rot, int valid) {
    preview_block = block;
    preview_x = x;
    preview_y = y;
    preview_rot = rot;
    preview_valid = valid;
}

/* the palette entry closest to a BGR15 colour */
static uint8_t nearest(int r, int g, int b) {
    int best = 1 << 30;
    uint8_t idx = SPR_PAL_WHITE;
    for (int i = SPR_PAL_WHITE; i < 256; i++) {
        if (i == SPR_PAL_WHITE + 1) i = SPR_PAL_FIRST;   /* skip the marker and icon entries */
        uint16_t c = spr_palette[i];
        int dr = (c & 31) - r, dg = ((c >> 5) & 31) - g, db = ((c >> 10) & 31) - b;
        int d = dr * dr + dg * dg + db * db;
        if (d < best) { best = d; idx = (uint8_t)i; }
    }
    return idx;
}

/* Blocks drawn straight from their sprites (convert_sprites.py, GENERIC):
 * first part in spr_generic and number of variants */
typedef struct { uint8_t block; uint16_t first; uint8_t variants; } GenericBlock;
#define GEN(name) { BLOCK_##name, SPR_GEN_##name, SPR_GEN_##name##_VARIANTS }
static const GenericBlock generic_blocks[] = {
    GEN(TITANIUM_WALL), GEN(TITANIUM_WALL_LARGE), GEN(PLASTANIUM_WALL), GEN(PLASTANIUM_WALL_LARGE),
    GEN(THORIUM_WALL), GEN(THORIUM_WALL_LARGE), GEN(PHASE_WALL), GEN(PHASE_WALL_LARGE),
    GEN(SURGE_WALL), GEN(SURGE_WALL_LARGE), GEN(DOOR), GEN(DOOR_LARGE),
    GEN(MENDER), GEN(MEND_PROJECTOR), GEN(OVERDRIVE_PROJECTOR), GEN(FORCE_PROJECTOR), GEN(SHOCK_MINE),
    GEN(CONTAINER), GEN(VAULT), GEN(UNLOADER), GEN(INVERTED_SORTER),
    GEN(KILN), GEN(PULVERIZER), GEN(SURGE_SMELTER), GEN(BLAST_MIXER), GEN(INCINERATOR), GEN(SILICON_CRUCIBLE),
    GEN(SOLAR_PANEL), GEN(LARGE_SOLAR_PANEL), GEN(BATTERY), GEN(BATTERY_LARGE),
    GEN(POWER_NODE_LARGE), GEN(SURGE_TOWER), GEN(RTG_GENERATOR),
    GEN(MECHANICAL_PUMP), GEN(ROTARY_PUMP), GEN(IMPULSE_PUMP), GEN(CONDUIT), GEN(PULSE_CONDUIT), GEN(PLATED_CONDUIT),
    GEN(LIQUID_ROUTER), GEN(LIQUID_CONTAINER), GEN(LIQUID_TANK), GEN(LIQUID_JUNCTION), GEN(BRIDGE_CONDUIT),
    GEN(PHASE_CONDUIT), GEN(WATER_EXTRACTOR), GEN(CULTIVATOR), GEN(OIL_EXTRACTOR), GEN(SPORE_PRESS), GEN(MELTER),
    GEN(SEPARATOR), GEN(DISASSEMBLER), GEN(CRYOFLUID_MIXER), GEN(COAL_CENTRIFUGE), GEN(STEAM_GENERATOR),
    GEN(DIFFERENTIAL_GENERATOR), GEN(THORIUM_REACTOR),
    GEN(GROUND_FACTORY), GEN(AIR_FACTORY), GEN(ADDITIVE_RECONSTRUCTOR), GEN(MULTIPLICATIVE_RECONSTRUCTOR),
    GEN(DISTRIBUTOR), GEN(ARMORED_CONVEYOR), GEN(PHASE_CONVEYOR), GEN(MULTI_PRESS), GEN(OVERDRIVE_DOME),
    GEN(BLAST_DRILL), GEN(IMPACT_REACTOR), GEN(REPAIR_POINT), GEN(DIODE),
    GEN(PLASTANIUM_CONVEYOR), GEN(MASS_DRIVER), GEN(CORE_FOUNDATION), GEN(CORE_NUCLEUS),
    GEN(THERMAL_GENERATOR), GEN(SCRAP_WALL), GEN(SCRAP_WALL_LARGE), GEN(SCRAP_WALL_HUGE), GEN(SCRAP_WALL_GIGANTIC),
    GEN(EXPONENTIAL_RECONSTRUCTOR), GEN(TETRATIVE_RECONSTRUCTOR), GEN(NAVAL_FACTORY),
    GEN(PAYLOAD_CONVEYOR), GEN(PAYLOAD_ROUTER), GEN(ADVANCED_LAUNCH_PAD), GEN(LANDING_PAD),
    GEN(INTERPLANETARY_ACCELERATOR),
    GEN(MESSAGE), GEN(SWITCH), GEN(MICRO_PROCESSOR), GEN(LOGIC_PROCESSOR), GEN(HYPER_PROCESSOR),
    GEN(MEMORY_CELL), GEN(MEMORY_BANK), GEN(LOGIC_DISPLAY), GEN(LARGE_LOGIC_DISPLAY), GEN(TILE_LOGIC_DISPLAY),
    GEN(ILLUMINATOR),
};
#undef GEN

/* looked up for every block on screen each frame: a table by block id
 * (index + 1, 0 = none) instead of a search through the list */
static const GenericBlock *generic_block(int block) {
    static uint8_t index[BLOCK_COUNT];
    static int ready;
    _Static_assert(sizeof(generic_blocks) / sizeof(generic_blocks[0]) < 255, "generic index in a byte");
    if (!ready) {
        for (unsigned i = sizeof(generic_blocks) / sizeof(generic_blocks[0]); i-- > 0;)
            index[generic_blocks[i].block] = (uint8_t)(i + 1);
        ready = 1;
    }
    if (block < 0 || block >= BLOCK_COUNT || !index[block]) return 0;
    return &generic_blocks[index[block] - 1];
}

/* gfx (top-left part) that shows a block in the toolbar */
/* the turret base (BaseTurret.baseRegion "block-" + size), first part */
static int turret_base(int size) {
    return size == 1 ? GFX_TURRET1 : size == 2 ? GFX_TURRET2 : size == 3 ? GFX_TURRET3 : GFX_TURRET4;
}

static int icon_source(BlockId b) {
    const GenericBlock *g = generic_block(b);
    if (g) return GFX_GENERIC + g->first;
    switch (b) {
        case BLOCK_CONVEYOR:       return GFX_CONVEYOR;      /* straight, right */
        case BLOCK_TITANIUM_CONVEYOR: return GFX_TICONVEYOR;
        case BLOCK_JUNCTION:       return GFX_JUNCTION;
        case BLOCK_ROUTER:         return GFX_ROUTER;
        case BLOCK_SORTER:         return GFX_SORTER;
        case BLOCK_BRIDGE:         return GFX_BRIDGE;
        case BLOCK_OVERFLOW_GATE:  return GFX_OVERFLOW;
        case BLOCK_UNDERFLOW_GATE: return GFX_UNDERFLOW;
        case BLOCK_DRILL:          return GFX_DRILL_IDLE;
        case BLOCK_PNEUMATIC_DRILL: return GFX_DRILL_IDLE + 4;
        case BLOCK_LASER_DRILL:    return GFX_LASER_DRILL_IDLE;
        case BLOCK_PYRATITE_MIXER: return GFX_MIXER;
        case BLOCK_PLASTANIUM_COMPRESSOR: return GFX_COMPRESSOR;
        case BLOCK_PHASE_WEAVER:   return GFX_WEAVER;
        case BLOCK_GRAPHITE_PRESS: return GFX_PRESS;
        case BLOCK_SILICON_SMELTER: return GFX_SMELTER;
        case BLOCK_COMBUSTION_GENERATOR: return GFX_GENERATOR;
        case BLOCK_POWER_NODE:     return GFX_POWER_NODE;
        case BLOCK_WALL_COPPER:    return GFX_WALL_COPPER;
        case BLOCK_WALL_COPPER_LARGE: return GFX_WALL_COPPER_LARGE;
        case BLOCK_REPAIR_TURRET:  return GFX_TURRET2;   /* no "-base": block-2 */
        default:
            if (turret_def(b)) return turret_base(block_defs[b].size);
            return GFX_EMPTY;
    }
}

/* Pixel (x, y) of a block's 16x16 icon (0 = transparent): the block's
 * picture, 2x2 blocks halved and the core (3x3) a third, the duo with its
 * head. Uses gfx already in `out`. */
static uint8_t icon_px(const uint8_t *out, BlockId b, int x, int y) {
    uint8_t c = 0;
    int size = block_defs[b].size;
    int src = b == BLOCK_CORE ? GFX_CORE : icon_source(b);
    if (src == GFX_EMPTY) return 0;
    if (size >= 2) {
        /* one pixel of each 2x2 (3x3) square, the first that is not empty */
        static const int8_t pick[4][2] = { {0, 0}, {1, 1}, {1, 0}, {0, 1} };
        for (int k = 0; k < 4 && !c; k++) {
            int X = x * size + pick[k][0] + (size == 3), Y = y * size + pick[k][1] + (size == 3);
            c = *gfx_px((uint8_t *)out, src + (Y / 16) * size + X / 16, X % 16, Y % 16);
        }
    } else {
        c = *gfx_px((uint8_t *)out, src, x, y);
    }
    int hpx;
    const uint8_t *head = gfx_turret_head_sprite(b, &hpx);
    if (head) {
        /* the turret head (a sprite in 8x8 tiles, the block centred in it)
         * over the base, scaled like the base */
        static const int8_t pick[4][2] = { {0, 0}, {1, 1}, {1, 0}, {0, 1} };
        int off = (hpx - size * 16) / 2;
        uint8_t h = 0;
        for (int k = 0; k < (size >= 2 ? 4 : 1) && !h; k++) {
            int X = x * size + off + (size >= 2 ? pick[k][0] : 0), Y = y * size + off + (size >= 2 ? pick[k][1] : 0);
            h = head[((Y / 8) * (hpx / 8) + X / 8) * 64 + (Y % 8) * 8 + X % 8];
        }
        if (h) c = h;
    }
    return c;
}

/* a block as a construction site shows it: its first look, turned */
static int construct_gfx(int b, int rot, int part) {
    int src = icon_source((BlockId)b);
    if (src == GFX_EMPTY) return GFX_EMPTY;
    int size = block_defs[b].size;
    switch (b) {
        case BLOCK_CONVEYOR: case BLOCK_TITANIUM_CONVEYOR: return src + (rot & 3);
        case BLOCK_PLASTANIUM_CONVEYOR: return src + (rot & 3) * 16;
        case BLOCK_ARMORED_CONVEYOR: case BLOCK_DIODE: case BLOCK_CONDUIT: case BLOCK_PULSE_CONDUIT:
        case BLOCK_PLATED_CONDUIT: case BLOCK_GROUND_FACTORY: case BLOCK_AIR_FACTORY: case BLOCK_NAVAL_FACTORY:
        case BLOCK_ADDITIVE_RECONSTRUCTOR: case BLOCK_MULTIPLICATIVE_RECONSTRUCTOR:
        case BLOCK_EXPONENTIAL_RECONSTRUCTOR: case BLOCK_TETRATIVE_RECONSTRUCTOR:
        case BLOCK_PAYLOAD_CONVEYOR: case BLOCK_PAYLOAD_ROUTER:
            return src + (rot & 3) * size * size + part;
        default: return src + part;
    }
}

int gfx_icon(BlockId b, int state) {
    int n = 0;
    for (int i = 0; i < (int)b; i++) n += block_defs[i].buildable;
    return (GFX_ICON + n) | GFX_PAL(state);
}

static uint16_t bar_bgr, lit_bgr;

void gfx_ext_palette_main(uint16_t *pal, int item) {
    memcpy(pal, spr_palette, 256 * sizeof(uint16_t));
    if (item == GFX_PAL_PLAN || item == GFX_PAL_BREAK) {
        /* drawPlan: the block faded and whitened; drawBreaking: in Pal.remove (e55454) */
        for (int i = 1; i < 256; i++) {
            uint16_t v = pal[i];
            int r = v & 31, g = (v >> 5) & 31, b = (v >> 10) & 31;
            if (item == GFX_PAL_PLAN) { r = (r + 2 * 24) / 3; g = (g + 2 * 24) / 3; b = (b + 2 * 26) / 3; }
            else { r = (r + 28) / 2; g = (g + 10) / 2; b = (b + 10) / 2; }
            pal[i] = (uint16_t)(r | (g << 5) | (b << 10));
        }
        return;
    }
    if (item == GFX_PAL_GHOST) {
        /* ConstructBlock's look: the block dimmed into the team colour
         * (Pal.accent ffd37f), as the build shader shows the unbuilt part */
        for (int i = 1; i < 256; i++) {
            uint16_t v = pal[i];
            int l = ((v & 31) * 3 + ((v >> 5) & 31) * 6 + ((v >> 10) & 31)) / 10;   /* 0..31 */
            int f = 6 + l * 20 / 31;                                                  /* 6..26 */
            pal[i] = (uint16_t)((31 * f / 31) | ((26 * f / 31) << 5) | ((15 * f / 31) << 10));
        }
        return;
    }
    if (item == GFX_PAL_SHADE1 || item == GFX_PAL_SHADE2 || item == GFX_PAL_SHADE3) {
        /* the darkness over walls inside a rock mass: 3/4, 1/2, 1/4 of the light */
        int keep = item == GFX_PAL_SHADE1 ? 3 : item == GFX_PAL_SHADE2 ? 2 : 1;
        for (int i = 1; i < 256; i++) {
            uint16_t v = pal[i];
            int r = (v & 31) * keep / 4, g = ((v >> 5) & 31) * keep / 4, b = ((v >> 10) & 31) * keep / 4;
            pal[i] = (uint16_t)(r | (g << 5) | (b << 10));
        }
        return;
    }
    if (item > ITEM_NONE && item < ITEM_COUNT) {
        uint32_t c = item_defs[item].color;
        pal[SPR_PAL_MARKER] = (uint16_t)(((c >> 19) & 31) | (((c >> 11) & 31) << 5) | (((c >> 3) & 31) << 10));
    }
}

void gfx_ext_palette_sub(uint16_t *pal, int state) {
    memcpy(pal, spr_palette, 256 * sizeof(uint16_t));
    if (state == ICON_LOCKED)
        for (int i = 1; i < 256; i++) {
            uint16_t v = pal[i];
            pal[i] = (uint16_t)(((v & 31) / 2) | ((((v >> 5) & 31) / 2) << 5) | ((((v >> 10) & 31) / 2) << 10));
        }
    /* the HUD's panels are black (Styles.black6); a chosen block is lit */
    uint16_t black = spr_palette[gfx_black()];
    pal[SPR_PAL_ICON_BG] = state == ICON_SELECTED ? lit_bgr : black;
    pal[SPR_PAL_ICON_EDGE] = state == ICON_SELECTED ? spr_palette[SPR_PAL_WHITE] : black;
}

uint8_t gfx_ext_index(int sub, int pal, uint8_t idx) {
    if (!idx) return 0;
    uint16_t p[256];
    if (sub) gfx_ext_palette_sub(p, pal);
    else gfx_ext_palette_main(p, pal);
    uint16_t v = p[idx];
    if (v == spr_palette[idx] && idx >= SPR_PAL_FIRST) return idx;
    return nearest(v & 31, (v >> 5) & 31, (v >> 10) & 31);
}

static uint8_t dim_color(uint8_t c) {
    uint16_t v = spr_palette[c];
    return nearest((v & 31) / 2, ((v >> 5) & 31) / 2, ((v >> 10) & 31) / 2);
}

/* Toolbar icons, like the original's block selection table: the block at
 * 16x16 (2x2 blocks halved) on the bar colour; the selected one framed in
 * the cursor colour. Uses gfx already in `out`. */
static void build_toolbar(uint8_t *out) {
    uint8_t bar = nearest(5, 5, 6), lit = nearest(10, 10, 11);
    bar_bgr = spr_palette[bar];
    lit_bgr = spr_palette[lit];
    memset(out + GFX_BAR * GFX_BYTES, bar, GFX_BYTES);
    /* the icons are drawn on SPR_PAL_ICON_BG; their extended palette
     * (gfx_ext_palette_sub) darkens locked ones and lights selected ones */
    for (int b = 0; b < BLOCK_COUNT; b++) {
        if (!block_defs[b].buildable) continue;
        int g = GFX_ID(gfx_icon((BlockId)b, ICON_NORMAL));
        for (int y = 0; y < 16; y++)
            for (int x = 0; x < 16; x++) {
                uint8_t c = icon_px(out, (BlockId)b, x, y);
                if (x == 15) c = bar;   /* gap between icons */
                else if (!c) c = SPR_PAL_ICON_BG;
                *gfx_px(out, g, x, y) = c;
            }
    }
    /* the original's UI icons, on the black of the HUD: category buttons
     * (the chosen one lit, with the icon in the accent colour), rotate,
     * and the top-left buttons */
    uint8_t gray = nearest(22, 22, 23), accent = nearest(31, 26, 15), black = gfx_black();
    static const uint8_t cat_icon[CAT_COUNT] = {
        SPR_UI_TURRET, SPR_UI_PRODUCTION, SPR_UI_DISTRIBUTION, SPR_UI_LIQUID, SPR_UI_POWER, SPR_UI_DEFENSE,
        SPR_UI_CRAFTING, SPR_UI_UNITS, SPR_UI_EFFECT, SPR_UI_LOGIC
    };
    for (int cat = 0; cat < CAT_COUNT; cat++)
        for (int sel = 0; sel < 2; sel++)
            for (int y = 0; y < 16; y++)
                for (int x = 0; x < 16; x++) {
                    int on = spr_ui_icons[cat_icon[cat]][y * 16 + x];
                    *gfx_px(out, GFX_TAB + cat * 2 + sel, x, y) =
                        on ? (sel ? accent : SPR_PAL_WHITE) : sel ? lit : black;
                }
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            *gfx_px(out, GFX_ROTATE, x, y) = spr_ui_icons[SPR_UI_ROTATE][y * 16 + x] ? SPR_PAL_WHITE : black;
        }
    static const uint8_t hud_icon[HUD_ICONS] = { SPR_UI_MENU, SPR_UI_PAUSE, SPR_UI_PLAY, SPR_UI_TREE, SPR_UI_TERRAIN,
                                                  SPR_UI_ROTATE, SPR_UI_UNDO, SPR_UI_CANCEL, SPR_UI_INFO };
    for (int i = 0; i < HUD_ICONS; i++)
        for (int y = 0; y < 16; y++)
            for (int x = 0; x < 16; x++)
                *gfx_px(out, GFX_HUD + i, x, y) = spr_ui_icons[hud_icon[i]][y * 16 + x] ? SPR_PAL_WHITE : black;
    (void)gray;
    static const uint8_t menu_icon[6] = {
        SPR_UI_PLAY, SPR_UI_TERRAIN, SPR_UI_PLANET, SPR_UI_SETTINGS, SPR_UI_INFO, SPR_UI_EXIT
    };
    for (int i = 0; i < 6; i++)
        for (int sel = 0; sel < 2; sel++)
            for (int y = 0; y < 16; y++)
                for (int x = 0; x < 16; x++)
                    *gfx_px(out, GFX_MENU_ICON + i * 2 + sel, x, y) =
                        spr_ui_icons[menu_icon[i]][y * 16 + x] ? (sel ? accent : SPR_PAL_WHITE) : lit;

    /* strip tiles */
    uint8_t *strip = out + STRIP_FIRST_TILE * GFX_TILE_BYTES;
    memset(strip, bar, STRIP_GFX * 4 * GFX_TILE_BYTES);
    /* the items strip is lighter, so coal's dark icon shows */
    memset(strip, lit, STRIP_VLINE * GFX_TILE_BYTES);
    for (int i = ITEM_COPPER; i < ITEM_COUNT; i++)
        for (int p = 0; p < 64; p++) {
            uint8_t c = spr_items[i - 1][p];
            if (c) strip[(STRIP_ITEM + i) * 64 + p] = c;
        }
    /* digits in the game's font (font.c), its grays matched to the palette */
    uint8_t font_col[16];
    for (int v = 1; v < 16; v++) {
        uint16_t c = font_palette[v];
        font_col[v] = nearest(c & 31, (c >> 5) & 31, (c >> 10) & 31);
    }
    for (int d = 0; d < 10; d++)
        for (int p = 0; p < 64; p++) {
            int v = (font_tiles['0' + d - FONT_FIRST_CHAR][p / 2] >> ((p & 1) * 4)) & 15;
            if (v) strip[(STRIP_DIGIT + d) * 64 + p] = font_col[v];
        }
    for (int k = 0; k < 8; k++) {
        strip[STRIP_VLINE * 64 + k * 8 + 3] = lit;
        strip[STRIP_HLINE * 64 + 3 * 8 + k] = lit;
    }
    memset(strip + STRIP_BUTTON * 64, lit, 64);
    /* the ship's health bars: a narrow bar bent like "<" (SideBar), filled
     * from the bottom in Pal.health (ff341c), the rest dark */
    uint8_t health = nearest(0xff >> 3, 0x34 >> 3, 0x1c >> 3), empty = nearest(7, 7, 8);
    uint8_t *sbar = out + GFX_SIDEBAR * GFX_BYTES;
    memset(sbar, 0, 9 * GFX_BYTES);
    for (int cell = 0; cell < SIDEBAR_CELLS; cell++)
        for (int n = 0; n <= 8; n++)
            for (int r = 0; r < 8; r++) {
                int y = cell * 8 + r, d = 2 * y - (SIDEBAR_PX - 1);
                d = d < 0 ? -d : d;
                /* straight in the middle, bent inward over the last 8 px */
                int x0 = d > SIDEBAR_PX / 2 ? (d - SIDEBAR_PX / 2) * 3 / (SIDEBAR_PX / 2 - 1) : 0;
                for (int x = x0; x < x0 + 2; x++)
                    sbar[(cell * 9 + n) * 64 + r * 8 + x] = r >= 8 - n ? health : empty;
            }
    gfx_ship_icon(UNIT_ALPHA, out + GFX_SHIP * GFX_BYTES);
}

void gfx_fill_strip(const World *w, uint8_t out[32]) {
    for (int c = 0; c < 32; c++) out[c] = STRIP_BLANK;
    /* the items the core has, as many as fit */
    int col = 1;
    for (int i = ITEM_COPPER; i < ITEM_COUNT; i++) {
        if (!w->core_items[i]) continue;
        unsigned n = w->core_items[i] > 9999 ? 9999 : (unsigned)w->core_items[i];
        char digits[8];
        int len = snprintf(digits, sizeof(digits), "%u", n);
        if (col + 1 + len > 32) break;
        out[col] = (uint8_t)(STRIP_ITEM + i);
        for (int k = 0; k < len; k++) out[col + 1 + k] = (uint8_t)(STRIP_DIGIT + digits[k] - '0');
        col += len + 2;
    }
}

int gfx_ship_health_px(const World *w) {
    const Unit *u = world_player(w);
    if (!u || u->health <= 0) return 0;
    int max = unit_defs[u->type].health, px = (u->health * SIDEBAR_PX + max - 1) / max;
    return px > SIDEBAR_PX ? SIDEBAR_PX : px;
}

void gfx_ship_icon(int unit_type, uint8_t out[256]) {
    /* the sprite (art faces up) shrunk to 16 px: the first coloured pixel of each square */
    int size;
    const uint8_t *spr = gfx_unit_sprite(unit_type, &size);
    int step = size / 16;
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            uint8_t c = 0;
            for (int k = 0; k < step * step && !c; k++) {
                /* the sprite is in 8x8 tiles, row after row (1D sprite VRAM) */
                int sx = x * step + k % step, sy = y * step + k / step;
                c = spr[((sy / 8) * (size / 8) + sx / 8) * 64 + (sy % 8) * 8 + sx % 8];
            }
            /* the icon replaces the panel's tile: its background is the panel's colour */
            out[((y / 8) * 2 + x / 8) * 64 + (y % 8) * 8 + x % 8] = c ? c : gfx_black();
        }
}

/* Minimap colours, like MinimapRenderer: the block's colour, the team's
 * for buildings, otherwise the floor's or the ore's. */
uint8_t gfx_minimap_pixel(World *w, int x, int y, int scale) {
    if (x >= world_map_w(w) || y >= world_map_h(w)) return gfx_minimap_color(w, -1, -1);
    /* the core, a little larger than it is so it shows at this scale */
    if (x + scale > w->core_x - 3 && x <= w->core_x + 3 && y + scale > w->core_y - 3 && y <= w->core_y + 3) {
        const Tile *core = world_tile(w, w->core_x, w->core_y);
        if (core && block_is_core(core->block)) return gfx_minimap_color(w, w->core_x, w->core_y);
    }
    for (int dy = 0; dy < scale; dy++)
        for (int dx = 0; dx < scale; dx++) {
            const Tile *t = world_tile(w, x + dx, y + dy);
            if (t && t->block != BLOCK_AIR && t->block != BLOCK_ROCK) return gfx_minimap_color(w, x + dx, y + dy);
        }
    return gfx_minimap_color(w, x, y);
}

uint8_t gfx_minimap_color(World *w, int x, int y) {
    static uint8_t lut[8];
    static int ready;
    enum { C_STONE, C_SAND, C_DARKSAND, C_ROCK, C_TEAM, C_CORE, C_SPAWN, C_DARK };
    static uint8_t liquid_lut[FLOOR_COUNT];
    if (!ready) {
        /* the floors' map colours (Floor.mapColor, from their sprites) */
        static const uint8_t rgb[FLOOR_COUNT - FLOOR_ORE_COUNT][3] = {
            { 11, 13, 23 }, { 8, 9, 18 }, { 4, 5, 4 }, { 18, 16, 19 }, { 8, 9, 13 },
            { 8, 7, 7 }, { 13, 9, 7 }, { 20, 12, 7 },  /* basalt, hot rock, magma rock */
            { 28, 28, 30 }, { 18, 21, 27 }, { 11, 15, 8 }   /* snow, ice, moss */
        };
        for (int f = FLOOR_ORE_COUNT; f < FLOOR_COUNT; f++)
            liquid_lut[f] = nearest(rgb[f - FLOOR_ORE_COUNT][0], rgb[f - FLOOR_ORE_COUNT][1], rgb[f - FLOOR_ORE_COUNT][2]);
        lut[C_STONE] = nearest(10, 10, 11);     /* 52535b-ish */
        lut[C_SAND] = nearest(27, 21, 15);
        lut[C_DARKSAND] = nearest(16, 13, 11);
        lut[C_ROCK] = nearest(6, 6, 7);
        lut[C_TEAM] = nearest(31, 26, 15);       /* sharded: ffd37f */
        lut[C_CORE] = nearest(31, 20, 6);        /* the team's colour, brighter: shows on snow */
        lut[C_SPAWN] = nearest(30, 10, 10);      /* crux: f25555 */
        lut[C_DARK] = nearest(1, 1, 1);
        ready = 1;
    }
    Tile *t = world_tile(w, x, y);
    if (!t) return lut[C_DARK];
    switch (t->block) {
        case BLOCK_AIR: break;
        case BLOCK_ROCK: return lut[C_ROCK];
        case BLOCK_CORE:
        case BLOCK_CORE_FOUNDATION:
        case BLOCK_CORE_NUCLEUS: return lut[C_CORE];
        case BLOCK_SPAWN: return lut[C_SPAWN];
        default: return lut[C_TEAM];
    }
    if (t->ore) {
        static uint8_t ore_lut[ORE_COUNT];
        ItemId item = content_drop(FLOOR_STONE, (OreId)t->ore);
        if (!ore_lut[t->ore]) {
            uint32_t c = item_defs[item].color;
            ore_lut[t->ore] = nearest((int)((c >> 19) & 31), (int)((c >> 11) & 31), (int)((c >> 3) & 31));
        }
        return ore_lut[t->ore];
    }
    if (t->floor >= FLOOR_ORE_COUNT) return liquid_lut[t->floor];
    return lut[t->floor == FLOOR_SAND ? C_SAND : t->floor == FLOOR_DARKSAND ? C_DARKSAND : C_STONE];
}

uint8_t gfx_team_color(int team) {
    return team == TEAM_SHARDED ? nearest(31, 26, 15) : nearest(30, 10, 10);
}

void gfx_build_tiles(uint8_t *out) {
    memset(out, 0, GFX_COUNT * GFX_BYTES);  /* GFX_EMPTY stays transparent */

    for (int f = 0; f < FLOOR_ORE_COUNT; f++)
        for (int v = 0; v < SPR_FLOOR_VARIANTS; v++)
            for (int o = 0; o < ORE_COUNT; o++)
                put(out, GFX_FLOOR + (f * SPR_FLOOR_VARIANTS + v) * ORE_COUNT + o, spr_floor[f][v][o]);
    for (int f = 0; f < SPR_LIQUID_FLOORS; f++) put(out, GFX_FLOOR_LIQUID + f, spr_liquid_floor[f]);
    for (int f = 0; f < SPR_HOT_FLOORS; f++)
        for (int v = 0; v < SPR_FLOOR_VARIANTS; v++)
            put(out, GFX_FLOOR_HOT + f * SPR_FLOOR_VARIANTS + v, spr_hot_floor[f][v]);

    for (int r = 0; r < ROCK_STYLES; r++) {
        put(out, GFX_ROCK + r * 2, spr_rock[r][0]);
        put(out, GFX_ROCK + r * 2 + 1, spr_rock[r][1]);
    }

    /* darkness inside rock masses: black, like the original */
    uint8_t dark = nearest(0, 0, 0);
    memset(out + GFX_DARK * GFX_BYTES, dark, GFX_BYTES);
    memset(out + GFX_FLOOR_DARK * GFX_BYTES, dark, GFX_BYTES);

    memcpy(out + GFX_CONVEYOR * GFX_BYTES, spr_conveyor[0], GFX_CONVEYOR_ANIM_BYTES);
    memcpy(out + GFX_TICONVEYOR * GFX_BYTES, spr_ticonveyor[0], GFX_CONVEYOR_ANIM_BYTES);
    memcpy(out + GFX_GENERIC * GFX_BYTES, spr_generic, sizeof(spr_generic));
    put(out, GFX_ROUTER, spr_router);
    put(out, GFX_JUNCTION, spr_junction);
    for (int i = 0; i <= SPR_ITEMS; i++) put(out, GFX_SORTER + i, spr_sorter[i]);
    for (int p = 0; p < 4; p++) put(out, GFX_PRESS + p, spr_press[p]);
    put(out, GFX_WALL_COPPER, spr_wall_copper);
    for (int k = 0; k < 2; k++)
        for (int p = 0; p < 4; p++) {
            put(out, GFX_DRILL_IDLE + k * 4 + p, spr_drill2[k][0][p]);
            put(out, GFX_DRILL_SPIN + k * 4 + p, spr_drill2[k][0][p]);
        }
    for (int p = 0; p < 9; p++) {
        put(out, GFX_LASER_DRILL_IDLE + p, spr_drill3[0][p]);
        put(out, GFX_LASER_DRILL_SPIN + p, spr_drill3[0][p]);
    }
    for (int p = 0; p < 4; p++) {
        put(out, GFX_MIXER + p, spr_mixer[p]);
        put(out, GFX_COMPRESSOR + p, spr_compressor[0][p]);
        put(out, GFX_COMPRESSOR + 4 + p, spr_compressor[1][p]);
        put(out, GFX_WEAVER + p, spr_weaver[p]);
    }
    for (int p = 0; p < CORE_SIZE * CORE_SIZE; p++) put(out, GFX_CORE + p, spr_core[p]);
    put(out, GFX_TURRET1, spr_turret_base1);
    for (int p = 0; p < 4; p++) put(out, GFX_TURRET2 + p, spr_turret_base2[p]);
    for (int p = 0; p < 9; p++) put(out, GFX_TURRET3 + p, spr_turret_base3[p]);
    for (int p = 0; p < 16; p++) put(out, GFX_TURRET4 + p, spr_turret_base4[p]);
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

/* the titanium conveyor: speed 0.08 */
int gfx_ticonveyor_frame(uint32_t tick) { return (int)((tick * 64 / 100) % SPR_CONVEYOR_FRAMES); }
const uint8_t *gfx_ticonveyor_data(int frame) { return spr_ticonveyor[frame][0][0]; }

int gfx_drill_slot(int kind, int *bytes) {
    *bytes = (kind == 2 ? 9 : 4) * GFX_BYTES;
    return kind == 2 ? GFX_LASER_DRILL_SPIN : GFX_DRILL_SPIN + kind * 4;
}

const uint8_t *gfx_drill_data(int kind, int frame) {
    return kind == 2 ? spr_drill3[frame][0] : spr_drill2[kind][frame][0];
}

static uint32_t tile_hash(int x, int y) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

/* boulders (Prop, scattered by the maps' generator filters): which one
 * stands on a tile, by its floor like the original's (snow-boulder on snow
 * and ice, sand-boulder on the sands, basalt-boulder on the basalts),
 * 0..GFX_BOULDERS-1, or -1 */
int gfx_boulder(World *w, int x, int y) {
    const Tile *t = world_tile(w, x, y);
    if (!t || !(t->flags & TILE_BOULDER) || t->block != BLOCK_AIR) return -1;
    int kind;
    switch (t->floor) {
        case FLOOR_SNOW: case FLOOR_ICE: kind = 1; break;
        case FLOOR_SAND: case FLOOR_DARKSAND: kind = 2; break;
        case FLOOR_BASALT: case FLOOR_HOTROCK: case FLOOR_MAGMAROCK: kind = 3; break;
        default: kind = 0;
    }
    return kind * 2 + (int)(tile_hash(x, y) & 1);
}

const uint8_t *gfx_boulder_sprite(int b) { return spr_boulder[b / 2][b % 2]; }

static int is_rock(World *w, int x, int y) {
    Tile *t = world_tile(w, x, y);
    return !t || t->block == BLOCK_ROCK;
}

/* Darkness of static walls (World.getDarkness / BlockRenderer): a rock is
 * drawn as a wall up to ROCK_DEPTH_DARK - 1 tiles into a rock mass, darker
 * the deeper it lies, and as plain darkness beyond. rock_depth holds the
 * distance (4 neighbours, like getWallDarkness's Manhattan distance) to
 * the nearest open tile, capped; it is rebuilt
 * when the terrain may have changed (world_terrain_gen: not for every
 * building, it reads the whole map). */
#define ROCK_DEPTH_DARK 5
static uint8_t *rock_depth;
static uint32_t depth_gen;
static const World *depth_world;

static void rock_depth_refresh(World *w) {
    uint32_t gen = world_terrain_gen();
    if (rock_depth && depth_world == w && depth_gen == gen) return;
    if (!rock_depth && !(rock_depth = malloc(WORLD_W * WORLD_H))) return;
    depth_world = w;
    depth_gen = gen;
    uint8_t *d = rock_depth;
    /* two passes of a city-block distance transform */
    for (int y = 0; y < WORLD_H; y++)
        for (int x = 0; x < WORLD_W; x++) {
            int i = y * WORLD_W + x;
            if (w->tiles[i].block != BLOCK_ROCK) { d[i] = 0; continue; }
            int m = ROCK_DEPTH_DARK;
            if (x > 0 && d[i - 1] < m) m = d[i - 1];
            if (y > 0 && d[i - WORLD_W] < m) m = d[i - WORLD_W];
            d[i] = (uint8_t)(m < ROCK_DEPTH_DARK ? m + 1 : ROCK_DEPTH_DARK);
        }
    for (int y = WORLD_H - 1; y >= 0; y--)
        for (int x = WORLD_W - 1; x >= 0; x--) {
            int i = y * WORLD_W + x;
            if (!d[i]) continue;
            int m = d[i] - 1;
            if (x < WORLD_W - 1 && d[i + 1] < m) m = d[i + 1];
            if (y < WORLD_H - 1 && d[i + WORLD_W] < m) m = d[i + WORLD_W];
            d[i] = (uint8_t)(m + 1);
        }
}

static int powered(const World *w, int ox, int oy);

/* palette colours darkened by k / DARK_STEPS (k = DARK_STEPS: black) */
#define DARK_STEPS 16
static uint8_t (*dark_luts(void))[256] {
    static uint8_t lut[DARK_STEPS + 1][256];
    static int ready;
    if (!ready) {
        for (int k = 0; k <= DARK_STEPS; k++)
            for (int i = 0; i < 256; i++) {
                uint16_t v = spr_palette[i];
                int m = DARK_STEPS - k;
                lut[k][i] = !i ? 0 : k == 0 ? (uint8_t)i
                          : nearest((v & 31) * m / DARK_STEPS, ((v >> 5) & 31) * m / DARK_STEPS, ((v >> 10) & 31) * m / DARK_STEPS);
            }
        ready = 1;
    }
    return lut;
}
static const uint8_t *dark_lut(int k) { return dark_luts()[k]; }

/* ------------------------------------------------------------------ */
/* Floor edges (Floor.drawEdges)                                       */
/* ------------------------------------------------------------------ */

/* the blend id order of the original (Blocks: the order the floors are
 * made in; hot rock and magma rock blend as basalt) and the cache layer:
 * only floors of one layer blend (water, tar, the rest) */
static const uint8_t floor_rank[FLOOR_COUNT] = {
    [FLOOR_DEEP_WATER] = 0, [FLOOR_SHALLOW_WATER] = 1, [FLOOR_SAND_WATER] = 2, [FLOOR_DARKSAND_WATER] = 3,
    [FLOOR_TAR] = 4, [FLOOR_STONE] = 5, [FLOOR_BASALT] = 6, [FLOOR_HOTROCK] = 6, [FLOOR_MAGMAROCK] = 6,
    [FLOOR_SAND] = 7, [FLOOR_DARKSAND] = 8, [FLOOR_SNOW] = 9, [FLOOR_ICE] = 10, [FLOOR_MOSS] = 11,
};
static const uint8_t floor_layer[FLOOR_COUNT] = {
    [FLOOR_DEEP_WATER] = 1, [FLOOR_SHALLOW_WATER] = 1, [FLOOR_SAND_WATER] = 1, [FLOOR_DARKSAND_WATER] = 1,
    [FLOOR_TAR] = 2,
};

/* the picture a floor spills over its neighbours: its blend group's first
 * variant, without ore */
static int edge_source(int f) {
    if (f == FLOOR_HOTROCK || f == FLOOR_MAGMAROCK) f = FLOOR_BASALT;
    if (f >= FLOOR_BASALT) return GFX_FLOOR_HOT + (f - FLOOR_BASALT) * SPR_FLOOR_VARIANTS;
    if (f >= FLOOR_ORE_COUNT) return GFX_FLOOR_LIQUID + f - FLOOR_ORE_COUNT;
    return GFX_FLOOR + f * SPR_FLOOR_VARIANTS * ORE_COUNT;
}

static int stencil_at(int sx, int sy) {
    if (sx < 0 || sy < 0 || sx >= 48 || sy >= 48) return 0;
    return edge_stencil[sy][sx >> 3] >> (7 - (sx & 7)) & 1;
}

/* does the stencil of a neighbour at (dx, dy) reach into quarter q? */
static int edge_reaches(int dx, int dy, int q) {
    static int8_t reach[3][3][4];
    static int ready;
    if (!ready) {
        for (int ey = -1; ey <= 1; ey++)
            for (int ex = -1; ex <= 1; ex++)
                for (int k = 0; k < 4; k++) {
                    int any = 0;
                    for (int p = 0; p < 64 && !any; p++)
                        any = stencil_at(16 - ex * 16 + (k & 1) * 8 + p % 8, 16 - ey * 16 + (k >> 1) * 8 + p / 8);
                    reach[ey + 1][ex + 1][k] = (int8_t)any;
                }
        ready = 1;
    }
    return reach[dy + 1][dx + 1][q];
}

/* the key of a floor quarter: bits 0..6 its picture (from GFX_FLOOR_SET),
 * 7..8 the quarter, 9..20 the three neighbours' floors spilling in (+1),
 * 21..23 an ore over it, 24..25 that floor's variant, 26..28 the blocks
 * on the three neighbours that shade it */
#define EK_Q 7
#define EK_EDGE 9
#define EK_ORE 21
#define EK_VAR 24
#define EK_SHADOW 26
_Static_assert(GFX_BAR - GFX_FLOOR_SET <= 128, "floor pictures in 7 bits of the key");

uint32_t gfx_floor_edge(World *w, int x, int y, int base, int q) {
    const Tile *t = world_tile(w, x, y);
    if (!t || t->block == BLOCK_ROCK) return 0;   /* hidden under the rock */
    int f = t->floor, sx = (q & 1) ? 1 : -1, sy = (q & 2) ? 1 : -1;
    static const int8_t dirs[3][2] = { { 1, 0 }, { 0, 1 }, { 1, 1 } };
    uint32_t key = 0;
    for (int i = 0; i < 3; i++) {
        int dx = dirs[i][0] * sx, dy = dirs[i][1] * sy;
        const Tile *n = world_tile(w, x + dx, y + dy);
        /* BlockRenderer's shadows: every block darkens the floor around it
         * (the map's edge too, all rock) */
        if ((!n || n->block != BLOCK_AIR) && t->block == BLOCK_AIR) key |= 1u << (EK_SHADOW + i);
        if (!n || n->block == BLOCK_ROCK) continue;
        int nf = n->floor;
        if (floor_layer[nf] != floor_layer[f] || floor_rank[nf] <= floor_rank[f] || !edge_reaches(dx, dy, q)) continue;
        key |= (uint32_t)(nf + 1) << (EK_EDGE + 4 * i);
    }
    /* an ore over a floor without baked ores: drawn over it, with the
     * floor's variant */
    int id = GFX_ID(base);
    if (id < GFX_FLOOR_SET || id >= GFX_BAR) return 0;
    if (t->ore && f >= FLOOR_BASALT && id >= GFX_FLOOR_HOT && id < GFX_FLOOR_HOT + SPR_HOT_FLOORS * SPR_FLOOR_VARIANTS)
        key |= (uint32_t)t->ore << EK_ORE | (uint32_t)((id - GFX_FLOOR_HOT) % SPR_FLOOR_VARIANTS) << EK_VAR;
    return key ? key | (uint32_t)q << EK_Q | (uint32_t)(id - GFX_FLOOR_SET) : 0;
}

void gfx_floor_edge_tile(const uint8_t *tiles, uint32_t key, uint8_t *out) {
    int q = (int)(key >> EK_Q) & 3, base = GFX_FLOOR_SET + (int)(key & 0x7f);
    int sx = (q & 1) ? 1 : -1, sy = (q & 2) ? 1 : -1;
    static const int8_t dirs[3][2] = { { 1, 0 }, { 0, 1 }, { 1, 1 } };
    memcpy(out, tiles + base * GFX_BYTES + q * 64, 64);
    /* the neighbours from the lowest blend id up: the higher ones on top */
    int order[3], n = 0;
#define EDGE_FLOOR(i) ((int)(key >> (EK_EDGE + 4 * (i)) & 15))
    for (int i = 0; i < 3; i++)
        if (EDGE_FLOOR(i)) order[n++] = i;
    for (int a = 1; a < n; a++)
        for (int b = a; b > 0; b--) {
            int fa = EDGE_FLOOR(order[b]) - 1, fb = EDGE_FLOOR(order[b - 1]) - 1;
            if (floor_rank[fa] >= floor_rank[fb]) break;
            int tmp = order[b]; order[b] = order[b - 1]; order[b - 1] = tmp;
        }
    for (int k = 0; k < n; k++) {
        int i = order[k], dx = dirs[i][0] * sx, dy = dirs[i][1] * sy;
        int src = edge_source(EDGE_FLOOR(i) - 1);
        for (int p = 0; p < 64; p++) {
            int X = (q & 1) * 8 + p % 8, Y = (q >> 1) * 8 + p / 8;
            if (!stencil_at(16 - dx * 16 + X, 16 - dy * 16 + Y)) continue;
            uint8_t c = tiles[src * GFX_BYTES + ((Y / 8) * 2 + X / 8) * 64 + (Y % 8) * 8 + X % 8];
            if (c) out[p] = c;
        }
    }
#undef EDGE_FLOOR
    /* the ore on top (OreBlock: an overlay), its shadow darkening the floor */
    int ore = (int)(key >> EK_ORE & 7), v = (int)(key >> EK_VAR & 3);
    if (ore) {
        const uint8_t *chunk = spr_ore[ore - 1][v] + q * 64, *shadow = spr_ore_shadow[ore - 1][v] + q * 64;
        const uint8_t *dark = dark_lut(5);   /* black at 0.3 */
        for (int p = 0; p < 64; p++)
            if (chunk[p]) out[p] = chunk[p];
            else if (shadow[p]) out[p] = dark[out[p]];
    }
    /* the blocks' shadows: a texture of one texel per tile (black at 0.71
     * under each block) stretched over the world with linear filtering, so
     * the floor darkens towards a block over the half tile next to it */
    int sh = (int)(key >> EK_SHADOW & 7);
    if (sh) {
        uint8_t (*lut)[256] = dark_luts();
        static const uint8_t bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
        int h = sh & 1, vt = sh >> 1 & 1, d = sh >> 2 & 1;
        for (int p = 0; p < 64; p++) {
            int X = (q & 1) * 8 + p % 8, Y = (q >> 1) * 8 + p / 8;
            /* how far towards the neighbours, in 32nds of a tile (0..16) */
            int u = sx > 0 ? 2 * X + 1 - 16 : 16 - 2 * X - 1, t = sy > 0 ? 2 * Y + 1 - 16 : 16 - 2 * Y - 1;
            int wsum = h * u * (32 - t) + vt * (32 - u) * t + d * u * t;   /* x 1024 */
            /* 0.71 of it, in DARK_STEPS steps x 16, dithered */
            int s = (wsum * 727 / 1024 * DARK_STEPS / 64 + bayer[Y & 3][X & 3]) / 16;
            if (s > DARK_STEPS) s = DARK_STEPS;
            if (s) out[p] = lut[s][out[p]];
        }
    }
}

/* ------------------------------------------------------------------ */
/* Lighting (LightRenderer)                                            */
/* ------------------------------------------------------------------ */

/* Universe/Planet: a sector's ambient darkness follows the sun on it,
 * a day of Planet.rotateTime (24 minutes); a game starts in the morning.
 * alpha = clamp(map(light, 0, 0.8, 0.2, 1)), darkness = 1 - alpha.
 * Ground Zero (noLighting) and free games are never dark. */
#define DAY_TICKS (24 * 60 * 60)
int gfx_ambient_dark(const World *w) {
    if (!w->sector.id || w->sector.id - 1 == SECTOR_GROUND_ZERO) return 0;
    uint32_t t = (w->tick + DAY_TICKS - DAY_TICKS / 6) % DAY_TICKS;   /* 0 = noon */
    int light = (trig_cos((int)(t * 256u / DAY_TICKS)) + 4096) / 2;    /* 0..4096 */
    int alpha = 51 + light * 205 / 3277;                                /* x256 */
    return alpha >= 256 ? 0 : 256 - alpha;
}

#define LIGHT_MARGIN 16   /* tiles: lights further off the view are left out */
#define LIGHT_MAX_TILES (32 * 32)
static int16_t light_acc[LIGHT_MAX_TILES];
static int light_x0, light_y0, light_w, light_h;

/* Drawf.light: a soft circle of radius r (sub), alpha x256 at its middle */
static void add_light(int cx, int cy, int r, int alpha) {
    if (r <= 0 || alpha <= 0) return;
    int x0 = (cx - r) / SUB_PER_TILE, x1 = (cx + r) / SUB_PER_TILE;
    int y0 = (cy - r) / SUB_PER_TILE, y1 = (cy + r) / SUB_PER_TILE;
    if (x0 < light_x0) x0 = light_x0;
    if (y0 < light_y0) y0 = light_y0;
    if (x1 >= light_x0 + light_w) x1 = light_x0 + light_w - 1;
    if (y1 >= light_y0 + light_h) y1 = light_y0 + light_h - 1;
    int64_t r2 = (int64_t)r * r;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            int64_t dx = x * SUB_PER_TILE + SUB_PER_TILE / 2 - cx, dy = y * SUB_PER_TILE + SUB_PER_TILE / 2 - cy;
            int64_t d2 = dx * dx + dy * dy;
            if (d2 >= r2) continue;
            int16_t *a = &light_acc[(y - light_y0) * light_w + x - light_x0];
            int v = *a + (int)(alpha * (r2 - d2) / r2);
            *a = (int16_t)(v > 4096 ? 4096 : v);
        }
}


/* the light a building gives (drawLight of its class), radius in sub */
static void building_light(World *w, const Tile *o, int ox, int oy) {
    int size = block_defs[o->block].size;
    int cx = ox * SUB_PER_TILE + size * SUB_PER_TILE / 2, cy = oy * SUB_PER_TILE + size * SUB_PER_TILE / 2;
    switch (o->block) {
        case BLOCK_CORE: case BLOCK_CORE_FOUNDATION: case BLOCK_CORE_NUCLEUS:
            add_light(cx, cy, WU(30 + 20 * size), 166); break;
        case BLOCK_COMBUSTION_GENERATOR:
            if (world_generator_working(w, ox, oy)) add_light(cx, cy, WU(60 * size), 128);
            break;
        case BLOCK_RTG_GENERATOR:
            if (world_rtg_working(w, ox, oy)) add_light(cx, cy, WU(60 * size), 128);
            break;
        case BLOCK_STEAM_GENERATOR: case BLOCK_DIFFERENTIAL_GENERATOR:
            if (o->timer > 0 && o->liquid_amount > 0) add_light(cx, cy, WU(60 * size), 128);
            break;
        case BLOCK_THERMAL_GENERATOR:
            add_light(cx, cy, WU(40 * size), 102); break;
        case BLOCK_ILLUMINATOR:   /* LightBlock: radius 140, its colour's alpha */
            if (world_illuminator_lit(w, ox, oy)) add_light(cx, cy, WU(140), 204);
            break;
        case BLOCK_THORIUM_REACTOR:
            if (o->progress > 0) add_light(cx, cy, WU(90), 154);
            break;
        case BLOCK_SILICON_SMELTER:
            if (world_smelter_working(w, ox, oy)) add_light(cx, cy, WU(60 * size), 166);
            break;
        case BLOCK_KILN: case BLOCK_SURGE_SMELTER: case BLOCK_SILICON_CRUCIBLE:
            if (world_crafter_working(w, ox, oy)) add_light(cx, cy, WU(60 * size), 166);
            break;
        case BLOCK_MENDER: case BLOCK_MEND_PROJECTOR:
            if (powered(w, ox, oy)) add_light(cx, cy, WU(60), 179);
            break;
        case BLOCK_OVERDRIVE_PROJECTOR: case BLOCK_OVERDRIVE_DOME:
            if (o->aux) add_light(cx, cy, WU(60), 179);
            break;
        default: break;
    }
}

int gfx_light_levels(World *w, int tx0, int ty0, int tw, int th, uint8_t *lvl) {
    int dark = gfx_ambient_dark(w);
    memset(lvl, 0, (size_t)(tw * th));
    if (dark < 32 || tw * th > LIGHT_MAX_TILES) return 0;   /* nothing would be darker */
    light_x0 = tx0; light_y0 = ty0; light_w = tw; light_h = th;
    memset(light_acc, 0, sizeof(int16_t) * (size_t)(tw * th));
    for (int y = ty0 - LIGHT_MARGIN; y < ty0 + th + LIGHT_MARGIN; y++)
        for (int x = tx0 - LIGHT_MARGIN; x < tx0 + tw + LIGHT_MARGIN; x++) {
            const Tile *t = world_tile(w, x, y);
            if (!t) continue;
            /* Floor.emitLight: hot rock, magma rock */
            if (t->block != BLOCK_ROCK) {
                if (t->floor == FLOOR_HOTROCK) add_light(x * SUB_PER_TILE + 128, y * SUB_PER_TILE + 128, WU(30), 38);
                else if (t->floor == FLOOR_MAGMAROCK) add_light(x * SUB_PER_TILE + 128, y * SUB_PER_TILE + 128, WU(50), 77);
            }
            if (t->part == 0 && t->block != BLOCK_AIR && t->block != BLOCK_ROCK) building_light(w, t, x, y);
        }
    /* UnitType: rules.unitLight, radius max(60, hitSize * 2.3), opacity 0.6 */
    for (int i = 0; i < MAX_UNITS; i++) {
        const Unit *u = &w->units[i];
        if (!u->alive) continue;
        int r = unit_defs[u->type].hit_size * 23 / 10;
        if (r < WU(60)) r = WU(60);
        add_light(u->x, u->y, r, 154);
    }
    for (int i = 0; i < tw * th; i++) {
        int d = dark - light_acc[i];
        int b = 256 - (d > 0 ? d : 0);
        lvl[i] = (uint8_t)(b > 224 ? 0 : b > 160 ? 1 : b > 96 ? 2 : 3);
    }
    return 1;
}

int gfx_shade(int g, int level) {
    static const uint8_t shade_pal[4] = { 0, GFX_PAL_SHADE1, GFX_PAL_SHADE2, GFX_PAL_SHADE3 };
    if (level <= 0 || GFX_ID(g) == GFX_EMPTY || GFX_ID(g) == GFX_DARK) return g;
    int pal = GFX_PAL_OF(g), have = 0;
    if (pal == GFX_PAL_SHADE1) have = 1;
    else if (pal == GFX_PAL_SHADE2) have = 2;
    else if (pal == GFX_PAL_SHADE3) have = 3;
    else if (pal) return g;   /* drills, plans and sites keep their own palette */
    if (level <= have) return g;
    return GFX_ID(g) | GFX_PAL(shade_pal[level]);
}

static int rock_gfx(World *w, const Tile *t, int x, int y) {
    /* extended palettes 0 (lit edge) and the three shades */
    static const uint8_t shade[ROCK_DEPTH_DARK] = { 0, 0, GFX_PAL_SHADE1, GFX_PAL_SHADE2, GFX_PAL_SHADE3 };
    int depth;
    rock_depth_refresh(w);
    if (rock_depth) depth = rock_depth[y * WORLD_W + x];
    else depth = is_rock(w, x + 1, y) && is_rock(w, x - 1, y) &&
                 is_rock(w, x, y + 1) && is_rock(w, x, y - 1) ? ROCK_DEPTH_DARK : 1;
    if (depth >= ROCK_DEPTH_DARK) return GFX_DARK;
    int g = GFX_ROCK + (t->aux < ROCK_STYLES ? t->aux : 0) * 2 + (int)(tile_hash(x, y) & 1);
    return g | GFX_PAL(shade[depth]);
}

/* Smooth darkness over walls, as the original blurs its darkness texture:
 * each rock tile has a darkness of 0..16 by its depth (the first row, by
 * the open ground, stays fully lit), the corners of a
 * tile average the four tiles around them and each pixel mixes its tile's
 * corners, darkened through a table of palette colours (with an ordered
 * dither between steps). */
static int wall_dark(int x, int y) {
    static const uint8_t by_depth[ROCK_DEPTH_DARK + 1] = { 0, 0, 6, 10, 14, 16 };   /* (d + 0.5) / 4 */
    if (x < 0 || y < 0 || x >= WORLD_W || y >= WORLD_H) return 16;
    return by_depth[rock_depth[y * WORLD_W + x]];
}

uint32_t gfx_wall_shade(World *w, int x, int y) {
    const Tile *t = world_tile(w, x, y);
    if (!t || t->block != BLOCK_ROCK) return 0;
    rock_depth_refresh(w);
    if (!rock_depth || rock_depth[y * WORLD_W + x] >= ROCK_DEPTH_DARK) return 0;
    uint32_t c[4];
    for (int k = 0; k < 4; k++) {
        int cx = x + (k & 1), cy = y + (k >> 1);   /* the corner between cx-1..cx, cy-1..cy */
        c[k] = (uint32_t)(wall_dark(cx - 1, cy - 1) + wall_dark(cx, cy - 1) +
                          wall_dark(cx - 1, cy) + wall_dark(cx, cy) + 2) / 4;
        /* in steps of 4 (5 levels): fewer kinds of shaded rock, so a busy
         * screen fits in the 128 block slots (up to 110 kinds per screen
         * otherwise, 77 like this) */
        c[k] = (c[k] + 2) / 4 * 4;
    }
    if (!(c[0] | c[1] | c[2] | c[3])) return 0;
    int g = GFX_ROCK + (t->aux < ROCK_STYLES ? t->aux : 0) * 2 + (int)(tile_hash(x, y) & 1);
    return 0x80000000u | (uint32_t)(g - GFX_ROCK) << 20 | c[0] | c[1] << 5 | c[2] << 10 | c[3] << 15;
}

void gfx_wall_shade_tile(const uint8_t *tiles, uint32_t key, uint8_t *out) {
    uint8_t (*lut)[256] = dark_luts();
    static const uint8_t bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    const uint8_t *src = tiles + (GFX_ROCK + (int)(key >> 20 & 0x7ff)) * GFX_BYTES;
    int c0 = (int)(key & 31), c1 = (int)(key >> 5 & 31), c2 = (int)(key >> 10 & 31), c3 = (int)(key >> 15 & 31);
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            int fx = 2 * x + 1, fy = 2 * y + 1;   /* /32 */
            int top = c0 * (32 - fx) + c1 * fx, bot = c2 * (32 - fx) + c3 * fx;
            int d = top * (32 - fy) + bot * fy;   /* darkness x 16 x 1024 */
            /* steps of 16384 * 16 / DARK_STEPS, dithered */
            int s = (d * DARK_STEPS / 1024 + bayer[y & 3][x & 3]) / 16;
            if (s > DARK_STEPS) s = DARK_STEPS;
            int i = ((y / 8) * 2 + x / 8) * 64 + (y % 8) * 8 + x % 8;
            out[i] = lut[s][src[i]];
        }
}

int gfx_floor_at(World *w, int x, int y) {
    Tile *t = world_tile(w, x, y);
    if (!t) return GFX_FLOOR_DARK;
    int v = (int)(tile_hash(x, y) % SPR_FLOOR_VARIANTS);
    if (t->floor >= FLOOR_BASALT) return GFX_FLOOR_HOT + (t->floor - FLOOR_BASALT) * SPR_FLOOR_VARIANTS + v;
    if (t->floor >= FLOOR_ORE_COUNT) return GFX_FLOOR_LIQUID + t->floor - FLOOR_ORE_COUNT;
    return GFX_FLOOR + (t->floor * SPR_FLOOR_VARIANTS + v) * ORE_COUNT + t->ore;
}

static int powered(const World *w, int ox, int oy) {
    return world_powered_at(w, oy * WORLD_W + ox);
}

/* which picture of a generic block: open doors, working machines, the
 * item of sorters and unloaders, charged batteries */
/* the end piece of a bridge points along its link, or back at the
 * bridge that feeds it: 0 none, 1 + direction */
static int bridge_end(World *w, int x, int y) {
    Tile *t = world_tile(w, x, y);
    int lx, ly;
    if (world_bridge_link(w, x, y, &lx, &ly)) return 1 + t->rot;
    for (int d = 0; d < 4; d++)
        for (int k = 1; k <= MAX_BRIDGE_RANGE; k++) {
            int bx = x + dir_dx[d] * k, by = y + dir_dy[d] * k;
            Tile *b = world_tile(w, bx, by);
            if (b && b->block == t->block && world_bridge_link(w, bx, by, &lx, &ly) && lx == x && ly == y) return 1 + d;
        }
    return 0;
}

static int generic_variant(World *w, const Tile *t, int x, int y) {
    int ox, oy;
    world_origin(w, x, y, &ox, &oy);
    const Tile *o = world_tile(w, ox, oy);
    switch (t->block) {
        case BLOCK_DOOR: case BLOCK_DOOR_LARGE: return o->aux != 0;
        case BLOCK_MENDER: case BLOCK_MEND_PROJECTOR: return powered(w, ox, oy);
        case BLOCK_OVERDRIVE_PROJECTOR: case BLOCK_OVERDRIVE_DOME: return o->aux != 0;
        case BLOCK_IMPACT_REACTOR: return world_impact_warmup(w, ox, oy) >= 30;
        case BLOCK_DIODE: return o->rot & 3;
        /* Wall.variants: Mathf.randomSeed(tile.pos()) */
        case BLOCK_SCRAP_WALL:       return (int)(tile_hash(ox, oy) % SPR_GEN_SCRAP_WALL_VARIANTS);
        case BLOCK_SCRAP_WALL_LARGE: return (int)(tile_hash(ox, oy) % SPR_GEN_SCRAP_WALL_LARGE_VARIANTS);
        case BLOCK_SCRAP_WALL_HUGE:  return (int)(tile_hash(ox, oy) % SPR_GEN_SCRAP_WALL_HUGE_VARIANTS);
        case BLOCK_PLASTANIUM_CONVEYOR: {
            int joined, state = world_stack_state(w, x, y, &joined);
            return (state * 4 + (t->rot & 3)) * 16 + joined;
        }
        case BLOCK_MASS_DRIVER: {
            /* the head's angle, in steps from up (the first variant) */
            int angle;
            world_driver_info(w, x, y, 0, 0, 0, 0, &angle);
            return ((angle - 16384 + 32768 / SPR_GEN_MASS_DRIVER_VARIANTS) & 0xffff) * SPR_GEN_MASS_DRIVER_VARIANTS / 65536;
        }
        case BLOCK_ARMORED_CONVEYOR: {
            static const uint8_t shape_of[5][2] = { {0, 0}, {1, 2}, {3, 4}, {5, 5}, {6, 6} };
            int flip, type = world_conveyor_blend(w, x, y, &flip);
            return shape_of[type][flip] * 4 + t->rot;
        }
        case BLOCK_FORCE_PROJECTOR: return o->slot_item[0] && !o->aux;
        case BLOCK_KILN: case BLOCK_SURGE_SMELTER: case BLOCK_SILICON_CRUCIBLE:
            return world_crafter_working(w, ox, oy);
        case BLOCK_BATTERY: case BLOCK_BATTERY_LARGE: return world_battery_percent(w, ox, oy) >= 50;
        case BLOCK_RTG_GENERATOR: return world_rtg_working(w, ox, oy);
        case BLOCK_UNLOADER: case BLOCK_INVERTED_SORTER: return o->aux;
        /* liquids: the one held (0 = empty) */
        case BLOCK_MECHANICAL_PUMP: case BLOCK_ROTARY_PUMP: case BLOCK_IMPULSE_PUMP:
        case BLOCK_LIQUID_ROUTER: case BLOCK_LIQUID_CONTAINER: case BLOCK_LIQUID_TANK:
            return o->liquid_amount ? o->liquid : 0;
        case BLOCK_CONDUIT: case BLOCK_PULSE_CONDUIT: case BLOCK_PLATED_CONDUIT:
            return (o->liquid_amount ? o->liquid : 0) * 4 + o->rot;
        case BLOCK_BRIDGE_CONDUIT: case BLOCK_PHASE_CONDUIT: case BLOCK_PHASE_CONVEYOR: return bridge_end(w, x, y);
        case BLOCK_CULTIVATOR: case BLOCK_OIL_EXTRACTOR: case BLOCK_SPORE_PRESS: case BLOCK_MELTER:
        case BLOCK_CRYOFLUID_MIXER:
            return world_crafter_working(w, ox, oy);
        case BLOCK_WATER_EXTRACTOR: case BLOCK_SEPARATOR: case BLOCK_DISASSEMBLER:
            return o->liquid_amount > 0;
        case BLOCK_STEAM_GENERATOR: case BLOCK_DIFFERENTIAL_GENERATOR:
            return o->timer > 0 && o->liquid_amount > 0;
        case BLOCK_THORIUM_REACTOR:
            return (o->liquid_amount > 0) + 2 * (world_reactor_heat(w, ox, oy) >= 50);
        /* unit blocks: the side the unit leaves by */
        case BLOCK_GROUND_FACTORY: case BLOCK_AIR_FACTORY: case BLOCK_NAVAL_FACTORY:
        case BLOCK_ADDITIVE_RECONSTRUCTOR: case BLOCK_MULTIPLICATIVE_RECONSTRUCTOR:
        case BLOCK_EXPONENTIAL_RECONSTRUCTOR: case BLOCK_TETRATIVE_RECONSTRUCTOR:
        case BLOCK_PAYLOAD_CONVEYOR: case BLOCK_PAYLOAD_ROUTER:
            return o->rot & 3;
        /* the pod sits on the pad, except while it flies off */
        case BLOCK_ADVANCED_LAUNCH_PAD: return !o->slot_item[2];
        case BLOCK_SWITCH: return o->aux != 0;
        case BLOCK_ILLUMINATOR: return world_illuminator_lit(w, ox, oy);
        default: return 0;
    }
}

int gfx_block_at(World *w, int x, int y) {
    Tile *t = world_tile(w, x, y);
    if (!t) return GFX_EMPTY;
    if (block_is_construct(t->block)) {
        /* the build shader fills the block from the bottom up: here, row
         * by row; the rest in the plan colours */
        int ox, oy, b, pct, breaking;
        world_origin(w, x, y, &ox, &oy);
        world_construct_info(w, x, y, &b, &pct, &breaking);
        int size = block_defs[b].size, row = size - 1 - t->part / size;
        int g = construct_gfx(b, world_tile(w, ox, oy)->rot, t->part);
        if (pct * size < (row + 1) * 100) return g | GFX_PAL(GFX_PAL_GHOST);
        int count;
        if (drill_def(b)) return g | GFX_PAL(world_drill_ore_tier(w, ox, oy, size, drill_def(b)->tier, &count));
        return g;
    }
    switch (t->block) {
        case BLOCK_ROCK: return rock_gfx(w, t, x, y);
        case BLOCK_CONVEYOR:
        case BLOCK_TITANIUM_CONVEYOR: {
            /* sprite (0..4) + mirror -> index in CONVEYOR_SHAPES of the converter */
            static const uint8_t shape_of[5][2] = { {0, 0}, {1, 2}, {3, 4}, {5, 5}, {6, 6} };
            int flip, type = world_conveyor_blend(w, x, y, &flip);
            return (t->block == BLOCK_CONVEYOR ? GFX_CONVEYOR : GFX_TICONVEYOR) + shape_of[type][flip] * 4 + t->rot;
        }
        case BLOCK_ROUTER:      return GFX_ROUTER;
        case BLOCK_JUNCTION:    return GFX_JUNCTION;
        case BLOCK_SORTER:      return GFX_SORTER + t->aux;
        case BLOCK_GRAPHITE_PRESS: return GFX_PRESS + t->part;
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
        case BLOCK_BRIDGE: return GFX_BRIDGE + bridge_end(w, x, y);
        case BLOCK_CORE:        return GFX_CORE + t->part;
        case BLOCK_DRILL:
        case BLOCK_PNEUMATIC_DRILL:
        case BLOCK_LASER_DRILL: {
            int ox, oy;
            world_origin(w, x, y, &ox, &oy);
            Tile *o = world_tile(w, ox, oy);
            if (!o->item) return GFX_EMPTY;
            /* the rotator only spins while the drill is working; the item
             * region takes the item's colour from its extended palette */
            int spin = o->progress < DRILL_CAPACITY;
            int base = t->block == BLOCK_LASER_DRILL ? (spin ? GFX_LASER_DRILL_SPIN : GFX_LASER_DRILL_IDLE)
                     : (spin ? GFX_DRILL_SPIN : GFX_DRILL_IDLE) + (t->block == BLOCK_PNEUMATIC_DRILL) * 4;
            return (base + t->part) | GFX_PAL(o->item);
        }
        case BLOCK_PYRATITE_MIXER: return GFX_MIXER + t->part;
        case BLOCK_PHASE_WEAVER:   return GFX_WEAVER + t->part;
        case BLOCK_PLASTANIUM_COMPRESSOR: {
            int ox, oy;
            world_origin(w, x, y, &ox, &oy);
            return GFX_COMPRESSOR + world_crafter_working(w, ox, oy) * 4 + t->part;
        }
        case BLOCK_REPAIR_TURRET: return GFX_TURRET2 + t->part;
        case BLOCK_BLAST_DRILL: {
            /* like the other drills: the item region in the item's colour */
            int ox, oy;
            world_origin(w, x, y, &ox, &oy);
            Tile *o = world_tile(w, ox, oy);
            if (!o->item) return GFX_EMPTY;
            return (GFX_GENERIC + SPR_GEN_BLAST_DRILL + t->part) | GFX_PAL(o->item);
        }
        default: {
            if (turret_def(t->block)) {
                return turret_base(block_defs[t->block].size) + t->part;
            }
            const GenericBlock *g = generic_block(t->block);
            if (!g) return GFX_EMPTY;
            int size = block_defs[t->block].size, v = generic_variant(w, t, x, y);
            if (v >= g->variants) v = 0;
            return GFX_GENERIC + g->first + v * size * size + t->part;
        }
    }
}

void gfx_plan_map(World *w, int x0, int y0, int tw, int th, uint16_t *out) {
    memset(out, 0, (size_t)(tw * th) * sizeof(*out));
    for (int i = 0; i < w->plan_count; i++) {
        const BuildPlan *p = &w->plans[i];
        /* most of a long queue is off the screen */
        if (p->x + MAX_BLOCK_SIZE <= x0 || p->y + MAX_BLOCK_SIZE <= y0 || p->x >= x0 + tw || p->y >= y0 + th) continue;
        const Tile *t = world_tile(w, p->x, p->y);
        int size = (p->flags & PLAN_BREAKING) ? (t ? block_defs[t->block].size : 1) : block_defs[p->block].size;
        for (int dy = 0; dy < size; dy++)
            for (int dx = 0; dx < size; dx++) {
                int x = p->x + dx - x0, y = p->y + dy - y0;
                if (x >= 0 && y >= 0 && x < tw && y < th) out[y * tw + x] = (uint16_t)(i + 1);
            }
    }
    if (preview_block) {
        int size = block_defs[preview_block].size;
        for (int dy = 0; dy < size; dy++)
            for (int dx = 0; dx < size; dx++) {
                int x = preview_x + dx - x0, y = preview_y + dy - y0;
                if (x >= 0 && y >= 0 && x < tw && y < th) out[y * tw + x] = GFX_PREVIEW_PLAN + 1;
            }
    }
}

int gfx_block_planned(World *w, int x, int y, int plan) {
    int g = gfx_block_at(w, x, y);
    if (plan == GFX_PREVIEW_PLAN && preview_block) {
        /* the block about to be placed: like a plan, red where it cannot go */
        int size = block_defs[preview_block].size;
        int part = (y - preview_y) * size + (x - preview_x);
        int pg = construct_gfx(preview_block, preview_rot, part);
        return pg == GFX_EMPTY ? g : pg | GFX_PAL(preview_valid ? GFX_PAL_PLAN : GFX_PAL_BREAK);
    }
    if (plan < 0 || plan >= w->plan_count) return g;
    const BuildPlan *p = &w->plans[plan];
    const Tile *t = world_tile(w, x, y);
    if (!t) return g;
    if (p->flags & PLAN_BREAKING) return g ? GFX_ID(g) | GFX_PAL(GFX_PAL_BREAK) : g;
    if (block_is_construct(t->block)) return g;   /* the site shows its progress */
    int size = block_defs[p->block].size;
    int part = (y - p->y) * size + (x - p->x);
    return construct_gfx(p->block, p->flags & PLAN_ROT, part) | GFX_PAL(GFX_PAL_PLAN);
}

const uint8_t *gfx_item_sprite(ItemId item) { return spr_items[item - 1]; }

int gfx_bridge_kind(int block) {
    switch (block) {
        case BLOCK_BRIDGE:          return 0;
        case BLOCK_BRIDGE_CONDUIT:  return 1;
        case BLOCK_PHASE_CONDUIT:   return 2;
        case BLOCK_PHASE_CONVEYOR:  return 3;
        default:                    return -1;
    }
}

const uint8_t *gfx_bridge_segment(int kind, int vertical) {
    return kind == 0 ? spr_bridge_seg[vertical ? 1 : 0] : spr_lbridge_seg[kind - 1][vertical ? 1 : 0];
}

const uint8_t *gfx_liquid_icon(int liquid) { return spr_liquid_icons[liquid - 1]; }
const uint8_t *gfx_liquid_small(int liquid) { return spr_liquid_small[liquid - 1]; }

static const uint8_t unit_px[] = SPR_UNIT_PX_LIST;
_Static_assert(sizeof(unit_px) == UNIT_TYPE_COUNT, "sprites.c is out of date: run convert_sprites.py");

const uint8_t *gfx_unit_sprite(int unit_type, int *size_px) {
    static const uint8_t index[UNIT_TYPE_COUNT] = {
        SPR_UNIT_DAGGER, SPR_UNIT_CRAWLER, SPR_UNIT_FLARE, SPR_UNIT_ALPHA, SPR_UNIT_MACE, SPR_UNIT_FORTRESS,
        SPR_UNIT_NOVA, SPR_UNIT_PULSAR, SPR_UNIT_QUASAR, SPR_UNIT_ATRAX, SPR_UNIT_SPIROCT, SPR_UNIT_HORIZON,
        SPR_UNIT_ZENITH, SPR_UNIT_MONO, SPR_UNIT_POLY, SPR_UNIT_MEGA, SPR_UNIT_BETA, SPR_UNIT_GAMMA,
        SPR_UNIT_SCEPTER, SPR_UNIT_VELA, SPR_UNIT_ARKYID, SPR_UNIT_ANTUMBRA, SPR_UNIT_QUAD,
        SPR_UNIT_REIGN, SPR_UNIT_CORVUS, SPR_UNIT_TOXOPID, SPR_UNIT_ECLIPSE, SPR_UNIT_OCT,
    };
    if (size_px) *size_px = unit_px[unit_type];
    /* 128 px: four 64x64 quarters one after the other */
    if (unit_px[unit_type] == 128) return spr_units128[index[unit_type]][0];
    return unit_px[unit_type] == 64 ? spr_units64[index[unit_type]] : spr_units32[index[unit_type]];
}

void gfx_sprite_ext_palette(uint16_t *pal, int slot) {
    static const uint16_t crux[4] = SPR_TEAM_CRUX_COLORS;
    memcpy(pal, spr_palette, 256 * sizeof(uint16_t));
    if (slot == GFX_SPR_PAL_CRUX)
        for (int i = 0; i < 4; i++) pal[SPR_PAL_TEAM + i] = crux[i];
    if (slot == GFX_SPR_PAL_WHITE)
        for (int i = 1; i < 256; i++) pal[i] = 0x7fff;
    if (slot == GFX_SPR_PAL_SHADOW)
        for (int i = 1; i < 256; i++) pal[i] = 0;
}

uint8_t gfx_shadow_index(uint8_t c) { return dark_lut((16 - GFX_SHADOW_KEEP) * DARK_STEPS / 16)[c]; }

uint8_t gfx_team_index(uint8_t c, int team) {
    static const uint16_t crux[4] = SPR_TEAM_CRUX_COLORS;
    if (team != TEAM_CRUX || c < SPR_PAL_TEAM || c >= SPR_PAL_TEAM + 4) return c;
    uint16_t v = crux[c - SPR_PAL_TEAM];
    return nearest(v & 31, (v >> 5) & 31, (v >> 10) & 31);
}
const uint8_t *gfx_turret_head_sprite(int block, int *size_px) {
    int h32 = -1, h64 = -1;
    switch (block) {
        case BLOCK_DUO:      h32 = SPR_HEAD32_DUO; break;
        case BLOCK_SCATTER:  h32 = SPR_HEAD32_SCATTER; break;
        case BLOCK_HAIL:     h32 = SPR_HEAD32_HAIL; break;
        case BLOCK_SCORCH:   h32 = SPR_HEAD32_SCORCH; break;
        case BLOCK_ARC:      h32 = SPR_HEAD32_ARC; break;
        case BLOCK_LANCER:   h32 = SPR_HEAD32_LANCER; break;
        case BLOCK_PARALLAX: h32 = SPR_HEAD32_PARALLAX; break;
        case BLOCK_SEGMENT:  h32 = SPR_HEAD32_SEGMENT; break;
        case BLOCK_SALVO:    h32 = SPR_HEAD32_SALVO; break;
        case BLOCK_SWARMER:  h32 = SPR_HEAD32_SWARMER; break;
        case BLOCK_WAVE:     h32 = SPR_HEAD32_WAVE; break;
        case BLOCK_TSUNAMI:  h64 = SPR_HEAD64_TSUNAMI; break;
        case BLOCK_RIPPLE:   h64 = SPR_HEAD64_RIPPLE; break;
        case BLOCK_FUSE:     h64 = SPR_HEAD64_FUSE; break;
        case BLOCK_CYCLONE:  h64 = SPR_HEAD64_CYCLONE; break;
        case BLOCK_SPECTRE:  h64 = SPR_HEAD64_SPECTRE; break;
        case BLOCK_MELTDOWN: h64 = SPR_HEAD64_MELTDOWN; break;
        case BLOCK_FORESHADOW: h64 = SPR_HEAD64_FORESHADOW; break;
        case BLOCK_REPAIR_POINT:  h32 = SPR_HEAD32_REPAIR_POINT; break;
        case BLOCK_REPAIR_TURRET: h32 = SPR_HEAD32_REPAIR_TURRET; break;
        default:             return 0;
    }
    if (size_px) *size_px = h64 >= 0 ? 64 : 32;
    return h64 >= 0 ? spr_heads64[h64] : spr_heads32[h32];
}

const uint8_t *gfx_beam_sprite(int kind) { return spr_beams[kind]; }

const uint8_t gfx_beam_life[BEAM_KINDS] = {
    [BEAM_LIGHTNING] = 10, [BEAM_LASER] = 16, [BEAM_SHRAPNEL] = 10, [BEAM_TRACTOR] = 2, [BEAM_POINT] = 6,
    [BEAM_SAP] = 10, [BEAM_HEAL_LASER] = 16, [BEAM_HEAL_LIGHTNING] = 10,
    [BEAM_MELTDOWN] = 6, [BEAM_RAIL] = 24, [BEAM_REPAIR] = 7, [BEAM_BUILD] = 7,   /* emitted every 6 ticks: a steady laser */
};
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

/* A 128 px unit is four 64x64 quarters (q: TL, TR, BL, BR), each an
 * affine sprite of double size; turned with the unit, a quarter's centre
 * moves from (+-32, +-32) to (dx, dy) from the unit's centre. The inverse
 * of gfx_affine()'s matrix maps the texture offset to the screen. */
void gfx_quarter_offset(int angle, int q, int *dx, int *dy) {
    int theta = gfx_rotation_index(angle) * 256 / GFX_ROTATIONS - 64;
    int c = trig_cos(theta), s = trig_sin(theta);
    int tx = q & 1 ? 32 : -32, ty = q & 2 ? 32 : -32;
    *dx = (c * tx + s * ty) / TRIG_ONE;
    *dy = (-s * tx + c * ty) / TRIG_ONE;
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

void gfx_build_arrow(uint8_t *out, int vertical, int valid) {
    uint8_t front = valid ? nearest(31, 26, 15) : nearest(28, 10, 10);   /* Pal.accent ffd37f, Pal.remove e55454 */
    uint8_t back = valid ? nearest(26, 16, 13) : nearest(20, 7, 7);      /* Pal.accentBack d4816b, Pal.removeBack a73e3e */
    memset(out, 0, 32 * 32);
    for (int pass = 0; pass < 2; pass++)   /* the back one pixel lower, then the arrow */
        for (int y = 0; y < 32; y++)
            for (int x = 0; x < 32; x++) {
                /* up: as stored; right: turned a quarter clockwise */
                int yy = y - (pass == 0);
                int sx = vertical ? x : yy, sy = vertical ? yy : 31 - x;
                if (sx < 0 || sy < 0 || sx > 31 || sy > 31) continue;
                int m = spr_place_arrow[sy * 32 + sx];
                if (!m) continue;
                out[((y / 8) * 4 + x / 8) * 64 + (y % 8) * 8 + x % 8] = pass == 0 ? back : front;
            }
}

/* ------------------------------------------------------------------ */
/* Tech tree                                                           */
/* ------------------------------------------------------------------ */

uint8_t gfx_panel_color(void) { return nearest(5, 5, 6); }
uint8_t gfx_lit_color(void) { return nearest(10, 10, 11); }
uint8_t gfx_black(void) { return spr_frames[FRAME_GRAY][4 * GFX_TILE_BYTES]; }   /* inside of a button */

void gfx_build_frame(uint8_t out[9 * GFX_TILE_BYTES], int kind) {
    memcpy(out, spr_frames[kind], 9 * GFX_TILE_BYTES);
}

void gfx_build_node_icon(uint8_t out[4 * GFX_TILE_BYTES], const uint8_t *tiles, TechContent content, int mode) {
    uint8_t black = gfx_black(), lock = nearest(8, 8, 8);   /* Pal.gray */
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            int at = ((y / 8) * 2 + x / 8) * GFX_TILE_BYTES + (y % 8) * 8 + x % 8;
            uint8_t c;
            if (mode == NODE_ICON_LOCK) c = spr_ui_icons[SPR_UI_LOCK][y * 16 + x] ? lock : 0;
            else if (TECH_IS_LIQUID(content)) c = spr_liquid_icons[content - TECH_LIQUID - 1][at];
            else if (TECH_IS_ITEM(content)) c = spr_item_icons[content - TECH_ITEM - 1][at];
            else c = icon_px(tiles, (BlockId)content, x, y);
            if (c && mode == NODE_ICON_GRAY) c = dim_color(c);   /* Color.gray */
            out[at] = c ? c : black;
        }
}

void gfx_build_line(uint8_t out[GFX_TILE_BYTES], int gray, int lit) {
    uint8_t col[2] = { nearest(8, 8, 8), nearest(31, 26, 15) };   /* Pal.gray, Pal.accent */
    memset(out, gfx_black(), GFX_TILE_BYTES);
    for (int pass = 0; pass < 2; pass++) {
        int m = pass ? lit : gray;
        for (int y = 0; y < 8; y++)
            for (int x = 0; x < 8; x++) {
                int on = (y == 0 && (m & LINE_EDGE_T)) || (y == 7 && (m & LINE_EDGE_B)) ||
                         (x == 0 && (m & LINE_EDGE_L)) || (x == 7 && (m & LINE_EDGE_R)) ||
                         (x == 0 && y == 0 && (m & LINE_DOT_TL)) || (x == 7 && y == 0 && (m & LINE_DOT_TR)) ||
                         (x == 0 && y == 7 && (m & LINE_DOT_BL)) || (x == 7 && y == 7 && (m & LINE_DOT_BR));
                if (on) out[y * 8 + x] = col[pass];
            }
    }
}

void gfx_build_item_on_black(uint8_t out[GFX_TILE_BYTES], ItemId item) {
    const uint8_t *src = gfx_item_sprite(item);
    for (int p = 0; p < GFX_TILE_BYTES; p++) out[p] = src[p] ? src[p] : gfx_black();
}

void gfx_display_tile(const uint8_t *tiles, int g, const uint8_t *px, int res, int inset,
                      int part_x, int part_y, uint8_t *out) {
    static uint8_t lut[256];
    static int lut_ready;
    if (!lut_ready) {
        for (int c = 0; c < 256; c++)
            lut[c] = nearest((c >> 5) * 31 / 7, ((c >> 2) & 7) * 31 / 7, (c & 3) * 31 / 3);
        lut_ready = 1;
    }
    memcpy(out, tiles + GFX_ID(g) * GFX_BYTES, GFX_BYTES);
    int inner = res - 2 * inset;
    if (inner <= 0) return;
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            int X = part_x * 16 + x - inset, Y = part_y * 16 + y - inset;
            if (X < 0 || Y < 0 || X >= inner || Y >= inner) continue;
            *gfx_px(out, 0, x, y) = lut[px[(Y * res / inner) * res + X * res / inner]];
        }
}

/* ------------------------------------------------------------------ */
/* Descriptions                                                       */
/* ------------------------------------------------------------------ */

/* the font's grays (1 shadow .. 15 white) times Color.lightGray, as
 * palette entries; the accent palette turns them Pal.accent */
static uint8_t desc_gray(int v) {
    uint16_t c = font_palette[v];
    return nearest((c & 31) * 24 / 31, ((c >> 5) & 31) * 24 / 31, ((c >> 10) & 31) * 24 / 31);
}

void gfx_build_desc_tiles(uint8_t out[DESC_TILES * GFX_TILE_BYTES]) {
    memcpy(out + DESC_FRAME * GFX_TILE_BYTES, spr_frames[FRAME_GRAY], 9 * GFX_TILE_BYTES);
    uint8_t lut[16];
    lut[0] = gfx_black();
    for (int v = 1; v < 16; v++) lut[v] = desc_gray(v);
    for (int ch = 0; ch < 96; ch++) {
        uint8_t *t = out + (DESC_GLYPH + ch) * GFX_TILE_BYTES;
        for (int i = 0; i < 64; i++) {
            uint8_t b = font_tiles[ch][i / 2];
            t[i] = lut[i & 1 ? b >> 4 : b & 15];
        }
    }
}

void gfx_desc_ext_palette(uint16_t out[256], int accent) {
    memcpy(out, spr_palette, 256 * sizeof(uint16_t));
    if (!accent) return;
    for (int v = 1; v < 16; v++) {   /* Pal.accent ffd37f */
        uint16_t c = font_palette[v];
        int l = c & 31;
        out[desc_gray(v)] = (uint16_t)(l | ((l * 26 / 31) << 5) | ((l * 15 / 31) << 10));
    }
}

const char *gfx_description(TechContent c) {
    if (TECH_IS_LIQUID(c)) return c - TECH_LIQUID < LIQUID_COUNT ? liquid_descriptions[c - TECH_LIQUID] : NULL;
    if (TECH_IS_ITEM(c)) return c - TECH_ITEM < ITEM_COUNT ? item_descriptions[c - TECH_ITEM] : NULL;
    return c < BLOCK_COUNT ? block_descriptions[c] : NULL;
}

int gfx_desc_layout(TechContent c, uint16_t cells[DESC_MAX_ROWS][DESC_COLS]) {
    const char *text = gfx_description(c);
    if (!text || !*text) return 0;
    for (int r = 0; r < DESC_MAX_ROWS; r++)
        for (int k = 0; k < DESC_COLS; k++) cells[r][k] = DESC_NONE;
    /* the name, then the text: whole words to a line, a word longer than
     * a line cut */
    const char *name = c == BLOCK_CORE ? "Nucleo: Shard" : tech_label(c);
    for (int k = 0; name[k] && k < DESC_TEXT_W; k++)
        cells[1][1 + k] = (uint16_t)((DESC_GLYPH + ((unsigned char)name[k] & 127) - 32) | DESC_ACCENT);
    int lines = 0;
    const char *p = text;
    while (*p && lines < DESC_MAX_LINES) {
        while (*p == ' ') p++;
        if (!*p) break;
        int len = 0, fit = 0;
        while (p[len] && len < DESC_TEXT_W) {
            if (p[len] == ' ') fit = len;
            len++;
        }
        if (!p[len] || p[len] == ' ') fit = len;   /* to the end of a word */
        else if (!fit) fit = DESC_TEXT_W;           /* one long word */
        for (int k = 0; k < fit; k++) {
            int ch = (unsigned char)p[k];
            cells[2 + lines][1 + k] = (uint16_t)(DESC_GLYPH + (ch >= 32 && ch < 128 ? ch - 32 : 0));
        }
        p += fit;
        lines++;
    }
    int rows = lines + 3;
    for (int r = 0; r < rows; r++)
        for (int k = 0; k < DESC_COLS; k++) {
            if (cells[r][k] != DESC_NONE) continue;
            int kx = k == 0 ? 0 : k == DESC_COLS - 1 ? 2 : 1, ky = r == 0 ? 0 : r == rows - 1 ? 2 : 1;
            cells[r][k] = (uint16_t)(DESC_FRAME + ky * 3 + kx);
        }
    return rows;
}

void gfx_short_label(const char *label, int width, char *out) {
    char buf[64];
    snprintf(buf, sizeof(buf), "%s", label);
    for (int round = 0; round < 4 && (int)strlen(buf) > width; round++) {
        /* the longest word (its letters, without a dot at its end) is cut
         * to what is too much, and a dot */
        int excess = (int)strlen(buf) - width, best = 0;
        char *bw = NULL;
        for (char *w = buf; *w;) {
            char *e = w;
            while (*e && *e != ' ') e++;
            int letters = (int)(e - w) - (e[-1] == '.');
            if (letters > best) { best = letters; bw = w; }
            w = *e ? e + 1 : e;
        }
        if (!bw) break;
        int keep = best - excess - (bw[best] != '.');
        if (keep < 3) keep = 3;
        if (keep >= best) break;
        char *e = bw;
        while (*e && *e != ' ') e++;
        bw[keep] = '.';
        memmove(bw + keep + 1, e, strlen(e) + 1);
    }
    snprintf(out, (size_t)width + 1, "%s", buf);
}
