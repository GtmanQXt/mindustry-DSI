/*
 * Mindustry DSi - Nintendo DS(i) front end.
 *
 * Top screen (main engine):   the world (tiled backgrounds + sprites) and,
 *                             along its lower edge, the core's items.
 * Bottom screen (sub engine): minimap on the left, block panel on the right,
 *                             the tech tree button and the status below. The
 *                             tech tree and the pause menu replace it when open.
 *   BG0: text (the console, in the game's font)
 *   BG1: panels; the tech tree on a 512x512 plane that scrolls
 *   BG2: the tech tree's fixed parts (items, info box, back button)
 *
 * Port of Mindustry (https://github.com/Anuken/Mindustry, GPLv3).
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include <nds.h>
#include <fat.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "world.h"
#include "gfx.h"
#include "trig.h"
#include "save.h"
#include "sector.h"
#include "planetview.h"
#include "fx.h"
#include "font.h"
#include "techview.h"
#include "hud.h"
#include "logicview.h"
#include "infoview.h"
#include "music.h"
#include "loadview.h"

#define SCREEN_W 256
#define SCREEN_H 192
#define TILE_PX  16
#define VIEW_TW  (SCREEN_W / TILE_PX + 1)   /* 17 columns incl. partial */
#define VIEW_TH  (SCREEN_H / TILE_PX + 1)   /* 13 rows incl. partial */
#define MAX_SPRITES 128
#define STRIP_H  8                          /* items strip at the bottom of the top screen */
#define MAP_H    (SCREEN_H - STRIP_H)       /* visible part of the world */
#define STRIP_ROW (MAP_H / 8)

/* Bottom screen layout: hud.h */
_Static_assert(MINI_SIZE * MINI_SCALE == WORLD_W && WORLD_H == WORLD_W, "the minimap does not show the whole world");
_Static_assert(CAT_COUNT <= 10, "category buttons do not fit (2 columns, 5 rows)");
_Static_assert(ICON_SLOTS == ICON_SLOTS_HUD, "gfx.h and hud.h disagree on the panel's icons");

/* the world: 1.6 MB with the original maps' size, so it is allocated (the
 * DSi's 16 MB; it does not fit beside the rest in a DS's 4 MB) */
static World *world_mem;
#define world (*world_mem)

/* Top screen backgrounds (main engine, mode 0): BG1 = floor, BG2 = decals
 * (rubble), BG0 = blocks, BG3 = items strip. The strip has priority 0 and
 * the world's sprites priority 1, so it covers them. */
static int bg_floor, bg_block, bg_decal, bg_ui;
static u16 *map_floor, *map_block, *map_ui;
/* BG3's tiles: the block set ends at 112 KB (gfx 255), so BG3 starts at
 * 64 KB and uses tiles 768.. (112..128 KB): the items strip, the HUD's
 * buttons and the description box (gfx_desc_layout) */
#define UI_TILE0       768
#define UI_STRIP(s)    ((u16)(UI_TILE0 + (s)))
#define UI_HUD(icon, k) ((u16)(UI_TILE0 + (GFX_HUD - GFX_STRIP) * 4 + (icon) * 4 + (k)))
#define UI_DESC0       (UI_TILE0 + (GFX_HUD + HUD_ICONS - GFX_STRIP) * 4)
#define UI_BLANK       ((u16)(UI_DESC0 + DESC_TILES))   /* clear: the world shows through */
_Static_assert(UI_BLANK + 1 <= 1024, "the top screen's interface tiles do not fit");

/* Bottom screen (sub engine): BG0 = text console (4bpp), BG1 = panel,
 * icons and minimap (8bpp, with the sprites' palette as an extended
 * palette so it does not clash with the console's colours). Sprites: the
 * units and the camera's view on the minimap. */
static PrintConsole bottom_console;
static int bg_sub, bg_over;
static u16 *map_sub, *map_over, *sub_tiles;
#define SUB_TILE(gfx, k) gfx_sub_entry(gfx, k)   /* interface gfx in the sub tile set */
#define SUB_STRIP(k)     STRIP_SUB(k)
#define MAP_FLIP_H       (1 << 10)   /* map entry: the tile mirrored */
#define SUB_MINI_TILE0   ((GFX_SUB_END - GFX_STRIP) * 4)
/* after the minimap: the tech tree's frames, a clear tile, item icons on
 * black, node pictures and the line pieces in use */
#define SUB_FRAME_TILE0  (SUB_MINI_TILE0 + MINI_CELLS * MINI_CELLS)
#define SUB_FRAME(kind, k) ((u16)(SUB_FRAME_TILE0 + (kind) * 9 + (k)))
#define SUB_CLEAR_TILE   ((u16)(SUB_FRAME_TILE0 + FRAME_KINDS * 9))
#define SUB_ITEM_TILE0   (SUB_CLEAR_TILE + 1)
/* node icons (4 tiles each): the first ones in the minimap's tiles (the
 * minimap is not drawn while the tree is open), the rest after the items */
#define SUB_MINI_NODES   (MINI_CELLS * MINI_CELLS / 4)
/* the next ones in the toolbar's icon slots (not drawn either while the
 * tree is open: draw_game recopies them), the rest after the items */
#define SUB_SLOT_NODES   GFX_ICON_SLOTS
#define SUB_SLOT_TILE0   ((GFX_ICON_SLOT - GFX_STRIP) * 4)
#define SUB_NODE_TILE1   (SUB_ITEM_TILE0 + ITEM_COUNT)
#define SUB_NODE_TILE(i) ((i) < SUB_MINI_NODES ? SUB_MINI_TILE0 + (i) * 4 \
                          : (i) < SUB_MINI_NODES + SUB_SLOT_NODES ? SUB_SLOT_TILE0 + ((i) - SUB_MINI_NODES) * 4 \
                          : SUB_NODE_TILE1 + ((i) - SUB_MINI_NODES - SUB_SLOT_NODES) * 4)
#define SUB_LINE_TILE0   (SUB_NODE_TILE1 + (TECH_NODE_COUNT - SUB_MINI_NODES - SUB_SLOT_NODES) * 4)
#define SUB_BLACK        SUB_FRAME(FRAME_GRAY, 4)       /* inside of a frame */
#define SUB_LINE_TILES   64
_Static_assert(SUB_LINE_TILE0 + SUB_LINE_TILES <= 1024, "bottom screen tiles do not fit");
static u16 *sub_dot[3], *sub_frame;   /* dots: ours, enemy, the player's ship */
static u16 *sub_select;               /* frame around the selected toolbar icon */
static int select_col = -1, select_row;   /* its cell, -1 = hidden */
static int minimap_row;               /* next world row to refresh */

/* Sprite graphics in VRAM. */
static u16 *spr_item[ITEM_COUNT];
static u16 *spr_cursor[2][2];     /* [size 1 or 2 tiles][valid] */
#define BIG_SLOTS 6
static u16 *vram_big[BIG_SLOTS][4];
static int big_type[BIG_SLOTS];
static uint32_t big_used[BIG_SLOTS];
static u16 *vram_boulder[GFX_BOULDERS];
static u16 *vram_unit[UNIT_TYPE_COUNT], *vram_head[BLOCK_COUNT], *vram_bullet[BULLET_TYPE_COUNT];
static u16 *vram_bridge_seg[GFX_BRIDGE_KINDS][2];
static u16 *vram_stack;   /* the plastanium conveyor's stack */
static u16 *vram_shield;           /* a dot of the force projector's ring */
static uint32_t seed = 0x4d494e44u;  /* "MIND" */
static uint32_t frame;

/* Background tile set in VRAM and the animation frames currently shown. */
static u16 *bg_tiles;
static u16 *floor_tiles;   /* the floor layer's tile set (BG1, at 16 KB) */
static int conveyor_frame = -1, ticonveyor_frame = -1, drill_frame = -1;

/* Player state. */
static int cur_x, cur_y;          /* cursor, in tiles */
static int cam_x, cam_y;          /* camera, in pixels */
static int rotation;              /* 0 right, 1 up, 2 left, 3 down */
static int selected;              /* index into build_menu */
static const char *message = "Bienvenido";
static int ui_dirty = 1;

/* Saving: the file goes next to the ROM (fatInitDefault() makes that the
 * working directory) or to the root of the card. */
#define SAVE_PATH "mindustry-dsi.sav"
#define CAMPAIGN_PATH "mindustry-dsi.cam"   /* captured sectors and the shared research */
static Campaign campaign;
static int storage_ok;            /* the SD/flashcard could be mounted */
static int saved_wave = -1;       /* wave of the last autosave */
#define AUTOSAVE_STEP (128 * 1024)  /* bytes of the world packed per frame */

/* What the bottom screen shows. */
enum { SCREEN_GAME, SCREEN_TECH, SCREEN_PAUSE, SCREEN_TITLE, SCREEN_OPTIONS, SCREEN_ABOUT, SCREEN_SECTORS, SCREEN_LOGIC,
       SCREEN_INFO };
static LogicView logic_view;   /* the processor / message editor, open over the game */

/* What the program is doing: the title menu (the original's MenuFragment)
 * and its dialogs, or playing. */
enum { ST_TITLE, ST_OPTIONS, ST_ABOUT, ST_GAME, ST_SECTORS };
static int app_state = ST_TITLE;
static int has_game;              /* there is a game to continue */

/* Options (the original's settings dialog), saved in SETTINGS_PATH */
typedef struct {
    int sfx_volume;               /* percent, steps of 10 */
    int autosave;                 /* save when each wave arrives */
    int swap_screens;             /* the game on the touch screen */
    int show_fps;
    int cursor_speed;             /* key repeat: 0 slow, 1 normal, 2 fast */
    int music_volume;             /* percent, steps of 10 */
} Options;
static const Options default_options = { 100, 1, 1, 0, 1, 70 };
static Options opt = { 100, 1, 1, 0, 1, 70 };
static int fps = 60;

static u16 *spr_arrow[2][2];       /* the place arrow: [vertical][valid] */
static u16 *vram_logo[4];         /* title logo, four 64x32 sprites */
static uint32_t menu_frames;      /* drives the title's camera */

static void draw_title_layer(void);
static void draw_options_layer(void);
static void draw_title(void);
static void draw_options(void);
static void draw_about(void);
static void draw_sectors_layer(void);
static void draw_sectors(void);
/* what the explosions' VRAM holds: the explosions, the title logo, or the planet's sprites */
enum { SPRITES_GAME, SPRITES_LOGO, SPRITES_PLANET };
static void planet_sprites_load(void);
static void planet_sprites(void);
static int screens_swapped(void);
static int shown_screen = -1;     /* the one the console holds now */

/* Pause menu (START), like the original's pause dialog. */
static int paused, pause_sel;
static int sim_paused;            /* the HUD's pause button: the game stops, no menu */
enum { PAUSE_RESUME, PAUSE_TECH, PAUSE_WAVE, PAUSE_SAVE, PAUSE_LOAD, PAUSE_OPTIONS, PAUSE_QUIT, PAUSE_COUNT };
static const char *pause_items[PAUSE_COUNT] = {
    "Continuar", "Rama de tecnologia", "Llamar oleada ahora", "Guardar partida", "Cargar partida",
    "Opciones", "Guardar y salir al menu"
};
#define PAUSE_ROW 3

/* Tech tree screen (the original's ResearchDialog). The game waits while
 * it is open. */
static int tech_open;
/* the chosen block's information (infoview.h), over the bottom screen */
static int info_open;
static InfoText info_text;
static int info_scroll;                  /* first line shown */
static int info_drag_y, info_drag_scroll, info_dragging;
#define INFO_TOP   4                     /* rows of the lines: INFO_TOP.. */
#define INFO_ROWS  (TECH_BACK_ROW - INFO_TOP)
static TechView tech_view;
static int tech_sel = -1;                 /* node with the info box, -1 none */
static int tech_scroll_x, tech_scroll_y;  /* BG1 scroll over the tree's plane, px */
static int tech_target_x, tech_target_y;  /* where the scroll eases to */
static int tech_touch, tech_drag;         /* stylus down / dragging the tree */
static int touch_x0, touch_y0, scroll_x0, scroll_y0, touch_last_x, touch_last_y;
static int tech_ready;                    /* tech_view laid out */
static TechInfo box_info;
static int box_shown, box_col, box_row;   /* info box, in cells */
static TechItems tech_items;              /* the items box (ItemsDisplay) */
static int items_collapsed;

static ItemId sorter_filter = ITEM_COPPER; /* item for new/configured sorters */

/* build_menu: hud.h */
#define MENU_COUNT ((int)(sizeof(build_menu) / sizeof(build_menu[0])))
_Static_assert(MENU_COUNT == BUILDABLE_COUNT, "a buildable block is missing from the build menu");
static int cat_last[CAT_COUNT] = { [0 ... CAT_COUNT - 1] = -1 };   /* last block chosen in each category */

static int current_category(void) { return block_category[build_menu[selected]]; }

/* index in build_menu of the n-th block of a category, or -1 */
static int category_block(int cat, int n) {
    for (int i = 0; i < MENU_COUNT; i++)
        if (block_category[build_menu[i]] == cat && n-- == 0) return i;
    return -1;
}

static void select_block(int index) {
    selected = index;
    cat_last[current_category()] = index;
    ui_dirty = 1;
}

static void select_category(int cat) {
    int i = cat_last[cat] >= 0 ? cat_last[cat] : category_block(cat, 0);
    if (i >= 0) select_block(i);
    else message = "Aun no hay bloques de esta categoria";
    ui_dirty = 1;
}
_Static_assert(PAUSE_ROW + PAUSE_COUNT * 2 <= 18, "pause menu does not fit");

/* ------------------------------------------------------------------ */
/* Video setup                                                         */
/* ------------------------------------------------------------------ */

/* VRAM only accepts 16/32-bit writes, so copy in halfwords. */
static void vram_copy(u16 *dst, const u8 *src, int bytes) {
    for (int i = 0; i < bytes / 2; i++) dst[i] = (u16)(src[2 * i] | (src[2 * i + 1] << 8));
}

/* DMA from a buffer the CPU just wrote: the data cache holds the new
 * bytes until flushed, and DMA reads main RAM, so without the flush the
 * DSi gets the old contents (palettes with stray colours; emulators
 * have no cache and show it right) */
static void dma_copy_ram(const void *src, void *dst, u32 bytes) {
    DC_FlushRange(src, bytes);
    dmaCopy(src, dst, bytes);
}

static u8 tiles[GFX_COUNT * GFX_BYTES];
static u16 pal[256];

static void video_init_sub(void) {
    videoSetModeSub(MODE_0_2D);
    vramSetBankC(VRAM_C_SUB_BG);
    /* the bottom screen's few sprites fit in VRAM I (16 KB): D is the top
     * screen's background, so that A and B hold its sprites */
    vramSetBankI(VRAM_I_SUB_SPRITE);

    /* console: map at 0 KB, font from 16 KB */
    consoleInit(&bottom_console, 0, BgType_Text4bpp, BgSize_T_256x256, 0, 1, false, true);
    bgSetPriority(bottom_console.bgId, 0);
    /* the game's font (font.c) over the default one, and its colours in
     * every 16-colour bank (only the console uses this palette) */
    u16 *glyphs = bottom_console.fontBgGfx + bottom_console.fontCharOffset * 16;
    for (int c = FONT_FIRST_CHAR; c < FONT_FIRST_CHAR + FONT_CHARS; c++) {
        int idx = c - bottom_console.font.asciiOffset;
        if (idx >= 0 && idx < bottom_console.font.numChars)
            vram_copy(glyphs + idx * 16, font_tiles[c - FONT_FIRST_CHAR], 32);
    }
    /* the original's icons (Icon.left, Icon.ok...) after ASCII */
    for (int i = 0; i < FONT_ICONS; i++) {
        int idx = FONT_ICON_FIRST + i - bottom_console.font.asciiOffset;
        if (idx >= 0 && idx < bottom_console.font.numChars) vram_copy(glyphs + idx * 16, font_icons[i], 32);
    }
    for (int bank = 0; bank < 16; bank++)
        for (int v = 1; v < 16; v++) BG_PALETTE_SUB[bank * 16 + v] = font_palette[v];

    /* text colours of the tech tree (console escapes 37, 30;1, 31, 33):
     * the font's grays times Color.lightGray, gray, scarlet and Pal.accent */
    static const u8 tint[4][4] = { { 7, 24, 24, 24 }, { 8, 16, 16, 16 }, { 1, 31, 6, 3 }, { 3, 31, 26, 15 } };
    for (int t = 0; t < 4; t++)
        for (int v = 2; v < 16; v++) {
            u16 c = font_palette[v];
            int r = (c & 31) * tint[t][1] / 31, g = ((c >> 5) & 31) * tint[t][2] / 31,
                b = ((c >> 10) & 31) * tint[t][3] / 31;
            BG_PALETTE_SUB[tint[t][0] * 16 + v] = (u16)(r | (g << 5) | (b << 10));
        }
    /* the backdrop: black, like the research dialog's background */
    BG_PALETTE_SUB[0] = pal[gfx_black()];

    /* panel layer: 512x512 map at 2 KB (only its first 256x256 block
     * outside the tech tree), tiles from 32 KB */
    bg_sub = bgInitSub(1, BgType_Text8bpp, BgSize_T_512x512, 1, 2);
    bgSetPriority(bg_sub, 2);
    map_sub = bgGetMapPtr(bg_sub);
    sub_tiles = bgGetGfxPtr(bg_sub);
    vram_copy(sub_tiles, tiles + GFX_STRIP * GFX_BYTES, (GFX_SUB_END - GFX_STRIP) * GFX_BYTES);
    dmaFillHalfWords(0, sub_tiles + SUB_MINI_TILE0 * 32, MINI_CELLS * MINI_CELLS * 64);
    static u8 tbuf[9 * 64];
    for (int k = 0; k < FRAME_KINDS; k++) {
        gfx_build_frame(tbuf, k);
        vram_copy(sub_tiles + SUB_FRAME(k, 0) * 32, tbuf, 9 * 64);
    }
    dmaFillHalfWords(0, sub_tiles + SUB_CLEAR_TILE * 32, 64);
    for (int i = ITEM_COPPER; i < ITEM_COUNT; i++) {
        gfx_build_item_on_black(tbuf, (ItemId)i);
        vram_copy(sub_tiles + (SUB_ITEM_TILE0 + i) * 32, tbuf, 64);
    }

    /* fixed layer of the tech tree: 256x256 map at 10 KB, the same tiles */
    bg_over = bgInitSub(2, BgType_Text8bpp, BgSize_T_256x256, 5, 2);
    bgSetPriority(bg_over, 1);
    map_over = bgGetMapPtr(bg_over);
    dmaFillHalfWords(SUB_CLEAR_TILE, map_over, 32 * 32 * 2);

    /* BG1 and BG2 take their colours from extended palette slots 1 and 2:
     * palette ICON_* for the toolbar icons */
    vramSetBankH(VRAM_H_LCD);
    static u16 ext[256];
    for (int st = 0; st < ICON_STATES; st++) {
        gfx_ext_palette_sub(ext, st);
        dma_copy_ram(ext, VRAM_H_EXT_PALETTE[1][st], sizeof(ext));
        dma_copy_ram(ext, VRAM_H_EXT_PALETTE[2][st], sizeof(ext));
    }
    vramSetBankH(VRAM_H_SUB_BG_EXT_PALETTE);
    bgExtPaletteEnableSub();

    oamInit(&oamSub, SpriteMapping_1D_32, false);
    dma_copy_ram(pal, SPRITE_PALETTE_SUB, sizeof(pal));
    static u8 buf[32 * 32];
    u8 colour[3] = { gfx_team_color(TEAM_SHARDED), gfx_team_color(TEAM_CRUX), SPR_PAL_WHITE };
    for (int i = 0; i < 3; i++) {
        /* a 2x2 dot (3x3 for the player's ship) in the corner of an 8x8 tile */
        memset(buf, 0, 64);
        int n = i == 2 ? 3 : 2;
        for (int y = 0; y < n; y++)
            for (int x = 0; x < n; x++) buf[y * 8 + x] = colour[i];
        sub_dot[i] = oamAllocateGfx(&oamSub, SpriteSize_8x8, SpriteColorFormat_256Color);
        vram_copy(sub_dot[i], buf, 64);
    }
    /* the camera's view on the minimap: 8 x 6 px */
    int fw = SCREEN_W / (TILE_PX * MINI_SCALE), fh = (MAP_H + TILE_PX * MINI_SCALE - 1) / (TILE_PX * MINI_SCALE);
    memset(buf, 0, 64);
    for (int y = 0; y < fh; y++)
        for (int x = 0; x < fw; x++)
            if (x == 0 || y == 0 || x == fw - 1 || y == fh - 1) buf[y * 8 + x] = SPR_PAL_WHITE;
    sub_frame = oamAllocateGfx(&oamSub, SpriteSize_8x8, SpriteColorFormat_256Color);
    vram_copy(sub_frame, buf, 64);
    /* the selected icon's frame: its 16x16 edge in the cursor colour */
    memset(buf, 0, 256);
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++)
            if (x == 0 || y == 0 || x == 15 || y == 15)
                buf[((y / 8) * 2 + x / 8) * 64 + (y % 8) * 8 + x % 8] = SPR_PAL_WHITE;
    sub_select = oamAllocateGfx(&oamSub, SpriteSize_16x16, SpriteColorFormat_256Color);
    vram_copy(sub_select, buf, 256);
}

static void video_init(void) {
    videoSetMode(MODE_0_2D);
    /* background in VRAM D; sprites in A and B: 256 KB */
    vramSetBankD(VRAM_D_MAIN_BG_0x06000000);
    vramSetBankB(VRAM_B_MAIN_SPRITE_0x06400000);
    vramSetBankA(VRAM_A_MAIN_SPRITE_0x06420000);
    lcdMainOnTop();   /* the world on the top screen */

    /* 512x256 maps so a 17x13-tile view can scroll with wrap-around. */
    /* tile sets: the floor set at 16 KB (floor, decals, items strip), the
     * block set at 48 KB */
    bg_block = bgInit(0, BgType_Text8bpp, BgSize_T_512x256, 0, 3);
    bg_floor = bgInit(1, BgType_Text8bpp, BgSize_T_512x256, 2, 1);
    bg_decal = bgInit(2, BgType_Text8bpp, BgSize_T_512x256, 4, 1);
    bg_ui = bgInit(3, BgType_Text8bpp, BgSize_T_256x256, 6, 4);
    bgSetPriority(bg_ui, 0);
    map_ui = bgGetMapPtr(bg_ui);
    dmaFillHalfWords(UI_BLANK, map_ui, 32 * 32 * 2);
    bgSetPriority(bg_block, 1);
    bgSetPriority(bg_decal, 2);
    bgSetPriority(bg_floor, 3);
    /* the shadows of flying units: semi-transparent black sprites over
     * the world layers, which keep GFX_SHADOW_KEEP / 16 of their light */
    REG_BLDCNT = BLEND_ALPHA | BLEND_DST_BG0 | BLEND_DST_BG1 | BLEND_DST_BG2;
    REG_BLDALPHA = 0 | (GFX_SHADOW_KEEP << 8);
    map_block = bgGetMapPtr(bg_block);
    map_floor = bgGetMapPtr(bg_floor);

    gfx_palette(pal);
    dma_copy_ram(pal, BG_PALETTE, sizeof(pal));
    dma_copy_ram(pal, SPRITE_PALETTE, sizeof(pal));
    /* extended palettes (VRAM E): BG0 (blocks) has one per item, for the
     * item region of drills, and the construction sites' one; the other
     * layers use the shared palette */
    vramSetBankE(VRAM_E_LCD);
    static u16 ext[256];
    for (int i = 0; i < GFX_EXT_PALS; i++) {
        gfx_ext_palette_main(ext, i);
        dma_copy_ram(ext, VRAM_E_EXT_PALETTE[0][i], sizeof(ext));
    }
    /* the floor and decal layers: the shades of the lighting (gfx_shade) */
    for (int slot = 1; slot < 3; slot++)
        for (int i = 0; i < GFX_EXT_PALS; i++) {
            gfx_ext_palette_main(ext, i);
            dma_copy_ram(ext, VRAM_E_EXT_PALETTE[slot][i], sizeof(ext));
        }
    /* BG3: the shared palette, and the description's name in Pal.accent */
    for (int i = 0; i < 2; i++) {
        gfx_desc_ext_palette(ext, i);
        dma_copy_ram(ext, VRAM_E_EXT_PALETTE[3][i], sizeof(ext));
    }
    vramSetBankE(VRAM_E_BG_EXT_PALETTE);
    bgExtPaletteEnable();

    gfx_build_tiles(tiles);
    bg_tiles = bgGetGfxPtr(bg_block);
    vram_copy(bg_tiles, tiles, GFX_FLOOR_SET * GFX_BYTES);
    floor_tiles = bgGetGfxPtr(bg_floor);
    vram_copy(floor_tiles, tiles + GFX_FLOOR_SET * GFX_BYTES, (GFX_BAR - GFX_FLOOR_SET) * GFX_BYTES);
    u16 *ui_tiles = (u16 *)bgGetGfxPtr(bg_ui) + UI_TILE0 * 32;
    vram_copy(ui_tiles, tiles + GFX_STRIP * GFX_BYTES, (GFX_HUD + HUD_ICONS - GFX_STRIP) * GFX_BYTES);
    {
        static u8 desc_tiles[DESC_TILES * GFX_TILE_BYTES];
        gfx_build_desc_tiles(desc_tiles);
        vram_copy(ui_tiles + (UI_DESC0 - UI_TILE0) * 32, desc_tiles, sizeof(desc_tiles));
        dmaFillHalfWords(0, ui_tiles + (UI_BLANK - UI_TILE0) * 32, GFX_TILE_BYTES);
    }

    /* extended sprite palettes (VRAM F): the normal one, crux units (team
     * colours swapped) and white for the hit flash; every sprite picks one */
    vramSetBankF(VRAM_F_LCD);
    for (int slot = 0; slot < GFX_SPR_PALS; slot++) {
        gfx_sprite_ext_palette(ext, slot);
        dma_copy_ram(ext, VRAM_F_EXT_SPR_PALETTE[slot], sizeof(ext));
    }
    vramSetBankF(VRAM_F_SPRITE_EXT_PALETTE);

    /* 1D mapping with 256-byte steps: up to 256 KB of sprite graphics */
    oamInit(&oamMain, SpriteMapping_1D_256, true);
    for (int i = ITEM_COPPER; i < ITEM_COUNT; i++) {
        spr_item[i] = oamAllocateGfx(&oamMain, SpriteSize_8x8, SpriteColorFormat_256Color);
        vram_copy(spr_item[i], gfx_item_sprite((ItemId)i), 64);
    }
    static u8 buf[32 * 32];
    for (int valid = 0; valid < 2; valid++) {
        spr_cursor[0][valid] = oamAllocateGfx(&oamMain, SpriteSize_16x16, SpriteColorFormat_256Color);
        gfx_build_cursor(buf, 16, valid);
        vram_copy(spr_cursor[0][valid], buf, 16 * 16);
        spr_cursor[1][valid] = oamAllocateGfx(&oamMain, SpriteSize_32x32, SpriteColorFormat_256Color);
        gfx_build_cursor(buf, 32, valid);
        vram_copy(spr_cursor[1][valid], buf, 32 * 32);
    }
    for (int vertical = 0; vertical < 2; vertical++)
        for (int valid = 0; valid < 2; valid++) {
            spr_arrow[vertical][valid] = oamAllocateGfx(&oamMain, SpriteSize_32x32, SpriteColorFormat_256Color);
            gfx_build_arrow(buf, vertical, valid);
            vram_copy(spr_arrow[vertical][valid], buf, 32 * 32);
        }
    for (int i = 0; i < UNIT_TYPE_COUNT; i++) {
        int px;
        const uint8_t *spr = gfx_unit_sprite(i, &px);
        /* the core's ships (only the player's, one at a time) share a slot:
         * draw_units() copies the right one in */
        if (i == UNIT_BETA || i == UNIT_GAMMA) { vram_unit[i] = vram_unit[UNIT_ALPHA]; continue; }
        if (px == 128) continue;   /* the big ones: vram_big[] */
        vram_unit[i] = oamAllocateGfx(&oamMain, px == 64 ? SpriteSize_64x64 : SpriteSize_32x32, SpriteColorFormat_256Color);
        vram_copy(vram_unit[i], spr, px * px);
    }
    for (int b = 0; b < BLOCK_COUNT; b++) {
        int px;
        const uint8_t *head = gfx_turret_head_sprite(b, &px);
        if (!head) continue;
        vram_head[b] = oamAllocateGfx(&oamMain, px == 64 ? SpriteSize_64x64 : SpriteSize_32x32, SpriteColorFormat_256Color);
        vram_copy(vram_head[b], head, px * px);
    }
    for (int k = 0; k < GFX_BRIDGE_KINDS; k++)
        for (int i = 0; i < 2; i++) {
            vram_bridge_seg[k][i] = oamAllocateGfx(&oamMain, SpriteSize_16x16, SpriteColorFormat_256Color);
            vram_copy(vram_bridge_seg[k][i], gfx_bridge_segment(k, i), 16 * 16);
        }
    for (int b = 0; b < GFX_BOULDERS; b++) {
        vram_boulder[b] = oamAllocateGfx(&oamMain, SpriteSize_32x32, SpriteColorFormat_256Color);
        vram_copy(vram_boulder[b], gfx_boulder_sprite(b), 32 * 32);
    }
    vram_stack = oamAllocateGfx(&oamMain, SpriteSize_16x16, SpriteColorFormat_256Color);
    vram_copy(vram_stack, spr_stack, 16 * 16);
    memset(buf, 0, 64);
    for (int y = 3; y < 5; y++)
        for (int x = 3; x < 5; x++) buf[y * 8 + x] = gfx_team_color(TEAM_SHARDED);
    vram_shield = oamAllocateGfx(&oamMain, SpriteSize_8x8, SpriteColorFormat_256Color);
    vram_copy(vram_shield, buf, 64);
    /* bullets that look the same share their graphics */
    for (int i = 0; i < BULLET_TYPE_COUNT; i++) {
        for (int j = 0; j < i && !vram_bullet[i]; j++)
            if (!memcmp(gfx_bullet_sprite(i), gfx_bullet_sprite(j), SPR_BULLET_PX * SPR_BULLET_PX))
                vram_bullet[i] = vram_bullet[j];
        if (vram_bullet[i]) continue;
        vram_bullet[i] = oamAllocateGfx(&oamMain, SpriteSize_16x16, SpriteColorFormat_256Color);
        vram_copy(vram_bullet[i], gfx_bullet_sprite(i), SPR_BULLET_PX * SPR_BULLET_PX);
    }

    for (int s = 0; s < BIG_SLOTS; s++) {
        for (int q = 0; q < 4; q++) vram_big[s][q] = oamAllocateGfx(&oamMain, SpriteSize_64x64, SpriteColorFormat_256Color);
        big_type[s] = -1;
    }

    fx_init(bgGetMapPtr(bg_decal));
    /* the title logo borrows the explosion frames (see draw_sprites) */
    for (int i = 0; i < 4; i++) vram_logo[i] = fx_explosion_vram(i / 2) + (i % 2) * (64 * 32 / 2);
    video_init_sub();
}

/* ------------------------------------------------------------------ */
/* Rendering: top screen                                               */
/* ------------------------------------------------------------------ */

static inline int map_index(int hx, int hy) {
    hx &= 63; hy &= 31;
    return ((hx >> 5) << 10) + (hy << 5) + (hx & 31);
}

/* Virtual gfx (gfx.h) on the block layer: each one shown gets a slot of
 * the block set, the least recently drawn one is reused. draw_map draws
 * the whole view every frame, so a slot not stamped this frame is free. */
static u8 virt_slot[GFX_COUNT - GFX_VIRT];      /* slot + 1, 0 = not in VRAM */
static u32 slot_key[GFX_BLOCK_SLOTS];           /* a virtual gfx, or a wall's darkness key (bit 31); 0 = none */
static u32 slot_stamp[GFX_BLOCK_SLOTS];
static u8 wall_hash[256];                       /* darkness key hash -> slot + 1, a hint */
_Static_assert(GFX_BLOCK_SLOTS < 256, "slot numbers are bytes");

/* the least recently drawn slot for `key`, its old content forgotten; -1
 * when every slot is in use this frame */
static int slot_take(u32 key) {
    int best = 0;
    for (int i = 1; i < GFX_BLOCK_SLOTS; i++)
        if (slot_stamp[i] < slot_stamp[best]) best = i;
    if (slot_key[best] && slot_stamp[best] == frame + 1) return -1;   /* too many kinds on screen */
    if (slot_key[best] && !(slot_key[best] & 0x80000000u)) virt_slot[slot_key[best] - GFX_VIRT] = 0;
    slot_key[best] = key;
    return best;
}

static int block_gfx(int g) {
    int id = GFX_ID(g);
    if (id < GFX_VIRT) return g;
    int s = virt_slot[id - GFX_VIRT] - 1;
    if (s < 0) {
        if ((s = slot_take((u32)id)) < 0) return GFX_EMPTY;
        virt_slot[id - GFX_VIRT] = (u8)(s + 1);
        vram_copy(bg_tiles + (GFX_BLOCK_SLOT0 + s) * GFX_BYTES / 2, tiles + id * GFX_BYTES, GFX_BYTES);
    }
    slot_stamp[s] = frame + 1;
    return (GFX_BLOCK_SLOT0 + s) | (g & 0xf000);
}

/* a rock with the smooth darkness of walls (gfx_wall_shade), made into a
 * slot; `g` (the rock shaded by steps) when no slot is free */
static int wall_gfx(u32 key, int g) {
    int h = (int)((key * 2654435761u) >> 24), s = wall_hash[h] - 1;
    if (s < 0 || slot_key[s] != key) {
        for (s = 0; s < GFX_BLOCK_SLOTS && slot_key[s] != key; s++) {}
        if (s == GFX_BLOCK_SLOTS) {
            if ((s = slot_take(key)) < 0) return g;
            static u8 buf[GFX_BYTES] __attribute__((aligned(4)));
            gfx_wall_shade_tile(tiles, key, buf);
            vram_copy(bg_tiles + (GFX_BLOCK_SLOT0 + s) * GFX_BYTES / 2, buf, GFX_BYTES);
        }
        wall_hash[h] = (u8)(s + 1);
    }
    slot_stamp[s] = frame + 1;
    return (GFX_BLOCK_SLOT0 + s) | (g & 0xf000);
}

/* A tile of a logic display with its picture, made into a slot (key bits
 * 31 and 30; the picture's version in the key, so an old one ages out);
 * `g` (the bare block) when there is no picture or no free slot. */
static int display_gfx(int tx, int ty, int g) {
    const Tile *t = world_tile(&world, tx, ty);
    if (!t || !block_is_display(t->block)) return g;
    int ox, oy, res, version;
    world_origin(&world, tx, ty, &ox, &oy);
    const uint8_t *px = logic_display_pixels(&world, ox, oy, &res, &version);
    if (!px) return g;
    u32 key = 0xC0000000u | (u32)((oy * WORLD_W + ox) & 0xffff) << 14 | (u32)(t->part & 63) << 8 | (u32)(version & 255);
    int s;
    for (s = 0; s < GFX_BLOCK_SLOTS && slot_key[s] != key; s++) {}
    if (s == GFX_BLOCK_SLOTS) {
        if ((s = slot_take(key)) < 0) return g;
        static u8 buf[GFX_BYTES] __attribute__((aligned(4)));
        int size = block_defs[t->block].size;
        /* LogicDisplay draws its buffer at Draw.scl: displaySize / 4 world
         * units, the rest of the block a frame */
        int inset = size * 8 - logic_display_size(t->block) / 4;
        gfx_display_tile(tiles, g, px, res, inset, t->part % size, t->part / size, buf);
        vram_copy(bg_tiles + (GFX_BLOCK_SLOT0 + s) * GFX_BYTES / 2, buf, GFX_BYTES);
    }
    slot_stamp[s] = frame + 1;
    return (GFX_BLOCK_SLOT0 + s) | (g & 0xf000);
}

/* Floor edges (gfx_floor_edge): quarters of floor tiles with a neighbour's
 * border drawn in, made on demand into free tiles of the floor layer: the
 * 40 after the floor set and the 104 of the block set it reaches (gfx
 * GFX_FLOOR_SET..127). Like the block slots, one not used this frame is free. */
#define EDGE_LOW0   ((GFX_BAR - GFX_FLOOR_SET) * 4)
#define EDGE_LOW    (512 - EDGE_LOW0)
#define EDGE_TILES  (EDGE_LOW + (GFX_BLOCK_SLOT0 - GFX_FLOOR_SET) * 4)
static u32 edge_key[EDGE_TILES], edge_stamp[EDGE_TILES];
static u8 edge_hash[256];   /* key hash -> slot + 1, a hint */

static int edge_slot_used;   /* the slot edge_tile gave last */

static int edge_tile(u32 key) {
    int h = (int)((key * 2654435761u) >> 24), s = edge_hash[h] - 1;
    if (s < 0 || edge_key[s] != key) {
        for (s = 0; s < EDGE_TILES && edge_key[s] != key; s++) {}
        if (s == EDGE_TILES) {
            int best = 0;
            for (int i = 1; i < EDGE_TILES; i++)
                if (edge_stamp[i] < edge_stamp[best]) best = i;
            if (edge_key[best] && edge_stamp[best] == frame + 1) return -1;   /* all in use */
            s = best;
            edge_key[s] = key;
            static u8 buf[64] __attribute__((aligned(4)));
            gfx_floor_edge_tile(tiles, key, buf);
            int idx = s < EDGE_LOW ? EDGE_LOW0 + s : 512 + GFX_FLOOR_SET * 4 + s - EDGE_LOW;
            vram_copy(floor_tiles + idx * 32, buf, 64);
        }
        edge_hash[h] = (u8)(s + 1);
    }
    edge_stamp[s] = frame + 1;
    edge_slot_used = s;
    return s < EDGE_LOW ? EDGE_LOW0 + s : 512 + GFX_FLOOR_SET * 4 + s - EDGE_LOW;
}

/* The floor layer only changes when the view moves to other tiles, the
 * terrain or a building changes (the blocks' shadows on the floor) or the
 * light does: otherwise draw_map keeps it and only stamps the edge tiles
 * it uses, so they are not given to others. Making it again every frame
 * (four edge keys per tile, each looked up) was much of the DS's frame. */
static struct {
    int valid, tx0, ty0;
    u32 gen;
    uint8_t light[VIEW_TH * VIEW_TW];
    u16 edges[VIEW_TH * VIEW_TW * 4];   /* edge tiles in use */
    int edge_count;
} floor_kept;

static void edges_forget(void) {
    floor_kept.valid = 0;
    memset(edge_key, 0, sizeof(edge_key));
    memset(edge_stamp, 0, sizeof(edge_stamp));
    memset(edge_hash, 0, sizeof(edge_hash));
}

static void put_floor(int tx, int ty, int gfx) {
    int hx = tx * 2, hy = ty * 2;
    for (int k = 0; k < 4; k++) {
        u32 key = gfx_floor_edge(&world, tx, ty, gfx, k);
        int idx = key ? edge_tile(key) : -1;
        if (idx >= 0 && floor_kept.edge_count < VIEW_TH * VIEW_TW * 4)
            floor_kept.edges[floor_kept.edge_count++] = (u16)edge_slot_used;
        map_floor[map_index(hx + (k & 1), hy + (k >> 1))] =
            idx >= 0 ? (u16)(idx | (gfx & 0xf000)) : gfx_main_entry(gfx, k);
    }
}

/* a block (or rock) on BG0: virtual gfx into a slot first. Slot gfx
 * (GFX_BLOCK_SLOT0..255) are tiles of the block set: gfx_main_entry would
 * take them for floor set gfx and point at the wrong tiles. */
static void put_block(int tx, int ty, int gfx) {
    gfx = block_gfx(gfx);
    int hx = tx * 2, hy = ty * 2;
    map_block[map_index(hx, hy)]         = gfx_block_entry(gfx, 0);
    map_block[map_index(hx + 1, hy)]     = gfx_block_entry(gfx, 1);
    map_block[map_index(hx, hy + 1)]     = gfx_block_entry(gfx, 2);
    map_block[map_index(hx + 1, hy + 1)] = gfx_block_entry(gfx, 3);
}

/* Swap the animated tiles (conveyor belts, drill rotators) when their
 * frame changes: every map entry using them animates at once. */
static void animate_tiles(void) {
    /* the frame data is constant and 4-byte aligned, so DMA it directly */
    int f = gfx_conveyor_frame(world.tick);
    if (f != conveyor_frame) {
        conveyor_frame = f;
        dmaCopy(gfx_conveyor_data(f), bg_tiles + GFX_CONVEYOR * GFX_BYTES / 2,
                GFX_CONVEYOR_ANIM_BYTES);
    }
    f = gfx_ticonveyor_frame(world.tick);
    if (f != ticonveyor_frame) {
        ticonveyor_frame = f;
        dmaCopy(gfx_ticonveyor_data(f), bg_tiles + GFX_TICONVEYOR * GFX_BYTES / 2,
                GFX_CONVEYOR_ANIM_BYTES);
    }
    f = gfx_drill_frame(world.tick);
    if (f != drill_frame) {
        drill_frame = f;
        for (int k = 0; k < GFX_DRILL_KINDS; k++) {
            int bytes, slot = gfx_drill_slot(k, &bytes);
            dmaCopy(gfx_drill_data(k, f), bg_tiles + slot * GFX_BYTES / 2, bytes);
        }
    }
}

/* Rewrite the visible part of both maps. ~1800 halfword writes. */
static void draw_map(void) {
    int tx0 = cam_x / TILE_PX, ty0 = cam_y / TILE_PX;
    static uint16_t plans[VIEW_TH * VIEW_TW];
    static uint8_t light[VIEW_TH * VIEW_TW];
    /* the chosen block under the cursor, like a plan (red if it cannot go
     * there); not over buildings, which it would hide */
    BlockId sel = build_menu[selected];
    int show = app_state == ST_GAME && !paused && !tech_open && !logic_view.open && !info_open && !world.game_over &&
               !(keysHeld() & KEY_B);
    for (int dy = 0; show && dy < block_defs[sel].size; dy++)
        for (int dx = 0; dx < block_defs[sel].size; dx++) {
            const Tile *t = world_tile(&world, cur_x + dx, cur_y + dy);
            if (!t || t->block != BLOCK_AIR) show = 0;
        }
    gfx_set_preview(show ? sel : 0, cur_x, cur_y, rotation,
                    show && world_can_plan(&world, sel, cur_x, cur_y) == BUILD_OK && world_unlocked(&world, sel));
    gfx_plan_map(&world, tx0, ty0, VIEW_TW, VIEW_TH, plans);
    /* the light changes slowly (the day) or with the units: 15 times a
     * second is enough, and new tiles in view get theirs at once */
    static int light_tx0 = -1, light_ty0 = -1;
    if (tx0 != light_tx0 || ty0 != light_ty0 || frame % 4 == 0) {
        gfx_light_levels(&world, tx0, ty0, VIEW_TW, VIEW_TH, light);
        light_tx0 = tx0;
        light_ty0 = ty0;
    }
    u32 gen = world_blocks_gen();
    if (floor_kept.valid && floor_kept.tx0 == tx0 && floor_kept.ty0 == ty0 && floor_kept.gen == gen &&
        !memcmp(floor_kept.light, light, sizeof(light))) {
        for (int k = 0; k < floor_kept.edge_count; k++) edge_stamp[floor_kept.edges[k]] = frame + 1;
    } else {
        floor_kept.edge_count = 0;
        for (int ty = ty0; ty < ty0 + VIEW_TH; ty++)
            for (int tx = tx0; tx < tx0 + VIEW_TW; tx++)
                put_floor(tx, ty, gfx_shade(gfx_floor_at(&world, tx, ty), light[(ty - ty0) * VIEW_TW + tx - tx0]));
        floor_kept.valid = 1;
        floor_kept.tx0 = tx0;
        floor_kept.ty0 = ty0;
        floor_kept.gen = gen;
        memcpy(floor_kept.light, light, sizeof(light));
    }
    for (int ty = ty0; ty < ty0 + VIEW_TH; ty++)
        for (int tx = tx0; tx < tx0 + VIEW_TW; tx++) {
            int i = (ty - ty0) * VIEW_TW + tx - tx0;
            /* abandoned buildings a shade darker */
            int level = world_derelict(&world, tx, ty) && light[i] < 2 ? 2 : light[i];
            int g = gfx_shade(gfx_block_planned(&world, tx, ty, plans[i] - 1), level);
            u32 wall = GFX_ID(g) >= GFX_ROCK && GFX_ID(g) < GFX_DARK ? gfx_wall_shade(&world, tx, ty) : 0;
            /* the smooth darkness is in the slot's picture: only the
             * light's shade on top, not the steps of rock_gfx as well */
            if (wall) g = wall_gfx(wall, gfx_shade(GFX_ID(g), light[i]));
            else if (GFX_ID(g) >= GFX_VIRT) g = display_gfx(tx, ty, g);
            put_block(tx, ty, g);
        }
    fx_draw_decals(cam_x, cam_y);
    bgSetScroll(bg_floor, cam_x, cam_y);
    bgSetScroll(bg_block, cam_x, cam_y);
    bgSetScroll(bg_decal, cam_x, cam_y);
}


/* The description over the top of the top screen (the original's
 * `*.description`): no longer shown by itself, neither on choosing a block
 * nor a node of the tech tree (it covered the map, and the original shows
 * it only in its information dialog): it is in the block's information
 * (the "i" button, or touching the chosen block's panel). The box is kept
 * for that use: -1 is "nothing". */
static int desc_content(void) { return -1; }

static int desc_shown = -1;   /* content in the box, -1 none; -2 draw it again */

static void draw_description(void) {
    static uint16_t cells[DESC_MAX_ROWS][DESC_COLS];
    static int rows;
    int c = screens_swapped() ? -1 : desc_content();
    if (c == desc_shown) return;
    for (int r = 0; r < rows; r++)
        for (int k = 0; k < DESC_COLS; k++) map_ui[r * 32 + k] = UI_BLANK;
    desc_shown = c;
    rows = c >= 0 ? gfx_desc_layout((TechContent)c, cells) : 0;
    for (int r = 0; r < rows; r++)
        for (int k = 0; k < DESC_COLS; k++)
            map_ui[r * 32 + k] = (u16)((UI_DESC0 + (cells[r][k] & ~DESC_ACCENT)) | (cells[r][k] & DESC_ACCENT ? 1 << 12 : 0));
}

/* The core's items along the bottom of the top screen (icon and up to 4
 * digits for each item), the touch screen's buttons and the description. */
static void draw_strip(void) {
    u16 *row = map_ui + STRIP_ROW * 32;
    /* the game on the touch screen: its buttons over the world */
    static int buttons_shown;
    int swapped = app_state == ST_GAME && screens_swapped();
    draw_description();
    if (swapped || buttons_shown) {
        buttons_shown = swapped;
        for (int b = 0; b < TOUCH_BTNS; b++)
            for (int k = 0; k < 4; k++) {
                int icon = touch_btn_icon[b] == HUD_ICON_PAUSE && sim_paused ? HUD_ICON_PLAY : touch_btn_icon[b];
                map_ui[(TOUCH_BTN_ROW + k / 2) * 32 + b * 2 + k % 2] = swapped ? UI_HUD(icon, k) : UI_BLANK;
            }
        if (!swapped) {   /* the buttons were over its rows */
            desc_shown = -2;
            draw_description();
        }
    }
    if (app_state != ST_GAME) {   /* the title shows the whole world */
        for (int c = 0; c < 32; c++) row[c] = UI_BLANK;
        return;
    }
    /* the core's items, and the ship's health bar at the right */
    uint8_t strip[32];
    gfx_fill_strip(&world, strip);
    for (int c = 0; c < 32; c++) row[c] = UI_STRIP(strip[c]);
}

/* The 32 hardware rotation matrices share memory with the sprite
 * attributes, so set them again after clearing the OAM copy. */
static void set_rotation_matrices(void) {
    for (int i = 0; i < GFX_ROTATIONS; i++) {
        int pa, pb, pc, pd;
        gfx_affine(i, &pa, &pb, &pc, &pd);
        /* libnds names: hdx = PA, vdx = PB, hdy = PC, vdy = PD */
        oamAffineTransformation(&oamMain, i, pa, pc, pb, pd);
    }
}

static int sprite_id;

/* a rotated sprite centred on a world position in pixels, with one of the
 * extended palettes (GFX_SPR_PAL_*) */
static void put_rotated_pal(u16 *gfx, int size_px, int px, int py, int angle, int priority, int pal) {
    int sx = px - cam_x - size_px / 2, sy = py - cam_y - size_px / 2;
    if (sprite_id >= MAX_SPRITES || sx < -size_px || sy < -size_px || sx >= SCREEN_W || sy >= MAP_H)
        return;
    oamSet(&oamMain, sprite_id++, sx, sy, priority, pal,
           size_px == 64 ? SpriteSize_64x64 : size_px == 32 ? SpriteSize_32x32 : SpriteSize_16x16,
           SpriteColorFormat_256Color,
           gfx, gfx_rotation_index(angle), false, false, false, false, false);
}

/* 128 px units (tier 4 and up): BIG_SLOTS of them at a time in VRAM,
 * copied in when a type comes into view (the least recently drawn goes) */
static int big_slot(int type) {
    static uint32_t frame;
    int free_slot = -1;
    frame++;
    for (int s = 0; s < BIG_SLOTS; s++) {
        if (big_type[s] == type) { big_used[s] = frame; return s; }
        if (big_used[s] + 1 < frame && (free_slot < 0 || big_used[s] < big_used[free_slot])) free_slot = s;
    }
    if (free_slot < 0) return -1;   /* all in use this frame */
    const uint8_t *spr = gfx_unit_sprite(type, NULL);
    for (int q = 0; q < 4; q++) vram_copy(vram_big[free_slot][q], spr + q * 64 * 64, 64 * 64);
    big_type[free_slot] = type;
    big_used[free_slot] = frame;
    return free_slot;
}

/* four 64x64 affine sprites of double size, one per quarter */
static void put_big(int type, int px, int py, int angle, int priority, int pal) {
    int cx = px - cam_x, cy = py - cam_y;
    if (cx < -96 || cy < -96 || cx >= SCREEN_W + 96 || cy >= MAP_H + 96) return;
    int s = big_slot(type);
    if (s < 0) return;
    for (int q = 0; q < 4 && sprite_id < MAX_SPRITES; q++) {
        int dx, dy;
        gfx_quarter_offset(angle, q, &dx, &dy);
        int sx = cx + dx - 64, sy = cy + dy - 64;
        if (sx <= -128 || sy <= -128 || sx >= SCREEN_W || sy >= MAP_H) continue;
        oamSet(&oamMain, sprite_id++, sx, sy, priority, pal, SpriteSize_64x64, SpriteColorFormat_256Color,
               vram_big[s][q], gfx_rotation_index(angle), true, false, false, false, false);
    }
}

static void put_rotated(u16 *gfx, int size_px, int px, int py, int angle, int priority) {
    put_rotated_pal(gfx, size_px, px, py, angle, priority, GFX_SPR_PAL_NORMAL);
}

static void draw_sprites(void) {
    oamClear(&oamMain, 0, 128);
    set_rotation_matrices();

    /* the logo and the explosions share their graphics: the menus show only
     * the logo, the game only the explosions */
    static int sprite_set = SPRITES_GAME;
    int want = app_state == ST_GAME ? SPRITES_GAME : app_state == ST_SECTORS ? SPRITES_PLANET : SPRITES_LOGO;
    if (want != sprite_set) {
        if (sprite_set == SPRITES_GAME) fx_clear();
        if (want == SPRITES_GAME) fx_restore_vram();
        else if (want == SPRITES_LOGO) for (int i = 0; i < 4; i++) vram_copy(vram_logo[i], spr_logo[i], 64 * 32);
        else planet_sprites_load();
        sprite_set = want;
    }
    if (app_state == ST_SECTORS) {
        /* the planet's icons and the chosen sector's name */
        sprite_id = 0;
        planet_sprites();
        return;
    }
    if (app_state != ST_GAME) {
        /* the title: the Mindustry logo over the world */
        for (int i = 0; i < 4; i++)
            oamSet(&oamMain, i, i * 64, 28, 0, 0, SpriteSize_64x32, SpriteColorFormat_256Color,
                   vram_logo[i], -1, false, false, false, false, false);
        sprite_id = 4;
        return;
    }
    BlockId sel = build_menu[selected];
    int big = block_defs[sel].size > 1;
    int valid = world_can_plan(&world, sel, cur_x, cur_y) == BUILD_OK;
    oamSet(&oamMain, 0, cur_x * TILE_PX - cam_x, cur_y * TILE_PX - cam_y, 1, 0,
           big ? SpriteSize_32x32 : SpriteSize_16x16, SpriteColorFormat_256Color,
           spr_cursor[big][valid], -1, false, false, false, false, false);
    int first = 1;
    if (block_defs[sel].rotatable && !(keysHeld() & KEY_B)) {
        /* where the block will point (Placement.drawArrow), over its middle */
        int half = block_defs[sel].size * TILE_PX / 2;
        int vertical = rotation & 1;
        oamSet(&oamMain, first++, cur_x * TILE_PX + half - 16 - cam_x, cur_y * TILE_PX + half - 16 - cam_y, 1, 0,
               SpriteSize_32x32, SpriteColorFormat_256Color, spr_arrow[vertical][valid], -1, false, false,
               rotation == 2, rotation == 3, false);
    }

    /* lower OAM index = drawn on top: bullets, units, turret heads, items.
     * World sub units -> pixels: 256 sub per 16 px tile. */
    sprite_id = fx_draw(first, MAX_SPRITES, cam_x, cam_y);   /* effects on top */
    /* force projector shields: a ring of dots that turns slowly */
    for (int i = 0, sx, sy; world_shield_at(i, &sx, &sy); i++) {
        int r = world_shield_radius(&world, sx, sy) / 16;
        if (!r) continue;
        int cx = sx * TILE_PX + 3 * TILE_PX / 2, cy = sy * TILE_PX + 3 * TILE_PX / 2;
        for (int k = 0; k < 32 && sprite_id < MAX_SPRITES; k++) {
            int a = k * 8 + (int)(frame / 4);
            int px = cx + trig_cos(a) * r / TRIG_ONE - cam_x - 4, py = cy - trig_sin(a) * r / TRIG_ONE - cam_y - 4;
            if (px < -8 || py < -8 || px >= SCREEN_W || py >= MAP_H) continue;
            oamSet(&oamMain, sprite_id++, px, py, 1, 0, SpriteSize_8x8, SpriteColorFormat_256Color,
                   vram_shield, -1, false, false, false, false, false);
        }
    }
    for (int i = 0; i < MAX_BULLETS; i++) {
        Bullet *b = &world.bullets[i];
        if (b->alive)
            put_rotated(vram_bullet[b->type], SPR_BULLET_PX, b->x / 16, b->y / 16,
                        trig_atan2(-b->vy, b->vx), 1);
    }
    /* the player's ship in the slot alpha, beta and gamma share */
    static int ship_loaded = UNIT_ALPHA;
    int ship = world.units[0].type;
    if ((ship == UNIT_ALPHA || ship == UNIT_BETA || ship == UNIT_GAMMA) && ship != ship_loaded) {
        vram_copy(vram_unit[UNIT_ALPHA], gfx_unit_sprite(ship, NULL), 32 * 32);
        ship_loaded = ship;
    }
    /* units carried by payload conveyors and routers, under the others */
    {
        int bx0 = cam_x / TILE_PX - 2, by0 = cam_y / TILE_PX - 2;
        for (int ty = by0; ty < by0 + VIEW_TH + 3; ty++)
            for (int tx = bx0; tx < bx0 + VIEW_TW + 3; tx++) {
                int32_t ux, uy;
                int angle, type = world_payload(&world, tx, ty, &ux, &uy, &angle);
                if (type < 0) continue;
                int px;
                gfx_unit_sprite(type, &px);
                if (px == 128) put_big(type, ux / 16, uy / 16, angle, 1, GFX_SPR_PAL_NORMAL);
                else put_rotated_pal(vram_unit[type], px, ux / 16, uy / 16, angle, 1, GFX_SPR_PAL_NORMAL);
            }
    }
    /* flying units over ground units; the player's ship (units[0]) on top */
    for (int air = 1; air >= 0; air--)
        for (int i = 0; i < MAX_UNITS; i++) {
            Unit *u = &world.units[i];
            if (!u->alive || unit_defs[u->type].flying != air) continue;
            int px;
            gfx_unit_sprite(u->type, &px);
            int pal = fx_unit_flash(i) ? GFX_SPR_PAL_WHITE : u->team == TEAM_CRUX ? GFX_SPR_PAL_CRUX : GFX_SPR_PAL_NORMAL;
            if (px == 128) put_big(u->type, u->x / 16, u->y / 16, u->angle, 1, pal);
            else put_rotated_pal(vram_unit[u->type], px, u->x / 16, u->y / 16, u->angle, 1, pal);
        }
    /* the boulders, under the units (they hide the flying units' shadows:
     * a blended sprite only mixes with the backgrounds) */
    {
        int bx0 = cam_x / TILE_PX - 1, by0 = cam_y / TILE_PX - 1;
        for (int ty = by0; ty < by0 + VIEW_TH + 2; ty++)
            for (int tx = bx0; tx < bx0 + VIEW_TW + 2 && sprite_id < MAX_SPRITES; tx++) {
                int b = gfx_boulder(&world, tx, ty);
                if (b < 0) continue;
                int sx = tx * TILE_PX + TILE_PX / 2 - 16 - cam_x, sy = ty * TILE_PX + TILE_PX / 2 - 16 - cam_y;
                if (sx <= -32 || sy <= -32 || sx >= SCREEN_W || sy >= MAP_H) continue;
                oamSet(&oamMain, sprite_id++, sx, sy, 1, GFX_SPR_PAL_NORMAL, SpriteSize_32x32,
                       SpriteColorFormat_256Color, vram_boulder[b], -1, false, false, false, false, false);
            }
    }
    /* under them all, the flying units' shadows */
    int first_shadow = sprite_id;
    for (int i = 0; i < MAX_UNITS; i++) {
        Unit *u = &world.units[i];
        if (!u->alive || !unit_defs[u->type].flying) continue;
        int px, x = u->x / 16 + GFX_SHADOW_DX, y = u->y / 16 + GFX_SHADOW_DY;
        gfx_unit_sprite(u->type, &px);
        if (px == 128) put_big(u->type, x, y, u->angle, 1, GFX_SPR_PAL_SHADOW);
        else put_rotated_pal(vram_unit[u->type], px, x, y, u->angle, 1, GFX_SPR_PAL_SHADOW);
    }
    for (int k = first_shadow; k < sprite_id; k++) oamMain.oamMemory[k].blendMode = OBJMODE_BLENDED;
    int tx0 = cam_x / TILE_PX, ty0 = cam_y / TILE_PX;
    /* turret heads, from the origin tile (2x2 turrets start off screen) */
    for (int ty = ty0 - 2; ty < ty0 + VIEW_TH; ty++)
        for (int tx = tx0 - 2; tx < tx0 + VIEW_TW; tx++) {
            Tile *t = world_tile(&world, tx, ty);
            if (!t || t->part || !vram_head[t->block]) continue;
            int half = block_defs[t->block].size * TILE_PX / 2;
            put_rotated(vram_head[t->block], block_defs[t->block].size == 3 ? 64 : SPR_UNIT_PX,
                        tx * TILE_PX + half, ty * TILE_PX + half, t->rot, 1);
        }

    /* the bridge between two linked bridge conveyors (over other blocks);
     * links that start just off screen are found by looking further back */
    for (int ty = ty0 - MAX_BRIDGE_RANGE; ty < ty0 + VIEW_TH; ty++)
        for (int tx = tx0 - MAX_BRIDGE_RANGE; tx < tx0 + VIEW_TW; tx++) {
            int lx, ly;
            if (!world_bridge_link(&world, tx, ty, &lx, &ly)) continue;
            int kind = gfx_bridge_kind(world_tile(&world, tx, ty)->block);
            int sx = lx > tx ? 1 : lx < tx ? -1 : 0, sy = ly > ty ? 1 : ly < ty ? -1 : 0;
            for (int x = tx + sx, y = ty + sy; (x != lx || y != ly) && sprite_id < MAX_SPRITES; x += sx, y += sy) {
                int px = x * TILE_PX - cam_x, py = y * TILE_PX - cam_y;
                if (px <= -TILE_PX || py <= -TILE_PX || px >= SCREEN_W || py >= SCREEN_H) continue;
                oamSet(&oamMain, sprite_id++, px, py, 1, 0, SpriteSize_16x16, SpriteColorFormat_256Color,
                       vram_bridge_seg[kind][sx == 0], -1, false, false, false, false, false);
            }
        }

    /* mining beam: the ore's icon in dots from the ship to the tile */
    const Unit *p = world_player(&world);
    if (p && world.mine_x >= 0 && world.mine_timer > 0) {
        Tile *ore = world_tile(&world, world.mine_x, world.mine_y);
        ItemId item = content_drop((FloorId)ore->floor, (OreId)ore->ore);
        int px = p->x / 16, py = p->y / 16;
        int ex = world.mine_x * TILE_PX + 8, ey = world.mine_y * TILE_PX + 8;
        int phase = (int)(world.tick / 4) % 4;
        for (int k = 1; k <= 4 && sprite_id < MAX_SPRITES; k++) {
            int f = k * 4 - phase;   /* moves towards the ship, like the items mined */
            int bx = ex + (px - ex) * f / 17, by = ey + (py - ey) * f / 17;
            oamSet(&oamMain, sprite_id++, bx - 4 - cam_x, by - 4 - cam_y, 1, 0, SpriteSize_8x8,
                   SpriteColorFormat_256Color, spr_item[item], -1, false, false, false, false, false);
        }
    }

    int id = sprite_id;
    for (int ty = ty0; ty < ty0 + VIEW_TH && id < MAX_SPRITES; ty++)
        for (int tx = tx0; tx < tx0 + VIEW_TW && id < MAX_SPRITES; tx++) {
            Tile *t = world_tile(&world, tx, ty);
            if (!t || t->item == ITEM_NONE) continue;
            int px = tx * TILE_PX + 8, py = ty * TILE_PX + 8; /* tile centre */
            int sdx, sdy, pct;
            if (world_stack_pos(&world, tx, ty, &sdx, &sdy, &pct)) {
                /* StackConveyor.draw(): the stack slides in from the tile it
                 * came from, its item on top */
                if (id + 1 >= MAX_SPRITES) break;
                px += sdx * TILE_PX * (100 - pct) / 100;
                py += sdy * TILE_PX * (100 - pct) / 100;
                oamSet(&oamMain, id++, px - 4 - cam_x, py - 4 - cam_y, 1, 0, SpriteSize_8x8,
                       SpriteColorFormat_256Color, spr_item[t->item], -1, false, false, false, false, false);
                oamSet(&oamMain, id++, px - 8 - cam_x, py - 8 - cam_y, 1, 0, SpriteSize_16x16,
                       SpriteColorFormat_256Color, vram_stack, -1, false, false, false, false, false);
                continue;
            }
            if (block_is_conveyor(t->block)) {
                /* each item slides from the back edge (-8) to the front edge (+8) */
                uint8_t items[CONVEYOR_CAPACITY], pos[CONVEYOR_CAPACITY];
                int n = world_conveyor_items(t, items, pos);
                for (int k = 0; k < n && id < MAX_SPRITES; k++) {
                    int off = pos[k] * TILE_PX / CONVEYOR_ONE - 8;
                    oamSet(&oamMain, id++, px + dir_dx[t->rot] * off - 4 - cam_x,
                           py + dir_dy[t->rot] * off - 4 - cam_y, 1, 0, SpriteSize_8x8,
                           SpriteColorFormat_256Color, spr_item[items[k]], -1, false, false, false, false, false);
                }
                continue;
            } else if (t->block != BLOCK_ROUTER) {
                continue;   /* drills show their ore tint in the block sprite */
            }
            oamSet(&oamMain, id++, px - 4 - cam_x, py - 4 - cam_y, 1, 0,
                   SpriteSize_8x8, SpriteColorFormat_256Color, spr_item[t->item],
                   -1, false, false, false, false, false);
        }
}


/* ------------------------------------------------------------------ */
/* Text                                                                */
/* ------------------------------------------------------------------ */

static const char *rot_text[4] = { "->", "^ ", "<-", "v " };
static const char *item_short[ITEM_COUNT] = {
    "", "Cu", "Pb", "Ar", "Ca", "Gr", "Si", "Ti", "To", "Pl", "Fa", "Pi", "Mv", "Ch", "Es", "Ex", "Sa"
};

/* ------------------------------------------------------------------ */
/* Bottom screen                                                       */
/* ------------------------------------------------------------------ */

static void cell(int row, int col, int width, const char *text) {
    iprintf("\x1b[%d;%dH%-*.*s", row, col, width, width, text);
}

static void line(int row, const char *text) {
    cell(row, 0, 32, text);
}

static void sub_icon(int col, int row, int gfx) {
    for (int k = 0; k < 4; k++) map_sub[(row + k / 2) * 32 + col + k % 2] = SUB_TILE(gfx, k);
}

/* a toolbar icon (a virtual gfx): copied into icon slot n first */
static void sub_icon_slot(int col, int row, int gfx, int n) {
    vram_copy(sub_tiles + (GFX_ICON_SLOT - GFX_STRIP + n) * GFX_BYTES / 2, tiles + GFX_ID(gfx) * GFX_BYTES, GFX_BYTES);
    sub_icon(col, row, (GFX_ICON_SLOT + n) | (gfx & 0xf000));
}

static int icon_state(BlockId b, int is_selected) {
    if (is_selected) return ICON_SELECTED;
    return world_unlocked(&world, b) ? ICON_NORMAL : ICON_LOCKED;
}

/* The panel layer (BG1) of a screen. */
static void draw_tech_plane(void);
static void draw_info_layer(void);
static void draw_tech_layer(void);

static void over_frame(int col, int row, int w, int h, int kind);
/* only the edge of a frame, on BG2: what is inside stays visible */
static void over_border(int col, int row, int w, int h, int kind) {
    for (int r = 0; r < h; r++)
        for (int c = 0; c < w; c++) {
            if (r > 0 && r < h - 1 && c > 0 && c < w - 1) continue;
            int kx = c == 0 ? 0 : c == w - 1 ? 2 : 1, ky = r == 0 ? 0 : r == h - 1 ? 2 : 1;
            map_over[(row + r) * 32 + col + c] = SUB_FRAME(kind, ky * 3 + kx);
        }
}

static int ship_icon_shown = -1;   /* the ship type whose icon is in GFX_SHIP */

static void draw_sub_layer(int screen) {
    if (screen == SCREEN_TECH) {
        draw_tech_plane();
        draw_tech_layer();
        return;
    }
    dmaFillHalfWords(SUB_CLEAR_TILE, map_over, 32 * 24 * 2);
    /* all 32 rows: the title scrolls a little, and the tech tree drew here */
    for (int i = 0; i < 32 * 32; i++) map_sub[i] = SUB_TILE(GFX_BAR, 0);
    /* the title's buttons are 2 rows tall: 4 px up, the label is centred */
    bgSetScroll(bg_sub, 0, screen == SCREEN_TITLE ? 4 : 0);
    if (screen == SCREEN_TITLE) draw_title_layer();
    if (screen == SCREEN_OPTIONS) draw_options_layer();
    if (screen == SCREEN_SECTORS) draw_sectors_layer();
    if (screen == SCREEN_INFO) { draw_info_layer(); return; }
    if (screen >= SCREEN_PAUSE) return;
    /* the game: black panels with the button frame, like the original's HUD */
    for (int i = 0; i < 32 * 32; i++) map_sub[i] = SUB_BLACK;
    sub_icon(HUD_MENU_COL, HUD_BAR_ROW, GFX_HUD + HUD_ICON_MENU);
    sub_icon(HUD_PAUSE_COL, HUD_BAR_ROW, GFX_HUD + (sim_paused ? HUD_ICON_PLAY : HUD_ICON_PAUSE));
    sub_icon(HUD_TREE_COL, HUD_BAR_ROW, GFX_HUD + HUD_ICON_TREE);
    sub_icon(HUD_SWAP_COL, HUD_BAR_ROW, GFX_HUD + HUD_ICON_SWAP);
    sub_icon(HUD_UNDO_COL, HUD_BAR_ROW, GFX_HUD + HUD_ICON_UNDO);
    sub_icon(HUD_CANCEL_COL, HUD_BAR_ROW, GFX_HUD + HUD_ICON_CANCEL);
    sub_icon(HUD_INFO_COL, HUD_BAR_ROW, GFX_HUD + HUD_ICON_INFO);
    over_border(0, HUD_WAVE_ROW, HUD_WAVE_W, HUD_WAVE_H, FRAME_GRAY);
    sub_icon(HUD_SHIP_COL, HUD_SHIP_ROW + 1, GFX_SHIP);
    ship_icon_shown = -1;
    sub_icon(HUD_SKIP_COL, HUD_SKIP_ROW, GFX_HUD + HUD_ICON_PLAY);
    for (int y = 0; y < MINI_CELLS; y++)
        for (int x = 0; x < MINI_CELLS; x++)
            map_sub[(MINI_ROW + y) * 32 + MINI_COL + x] = (u16)(SUB_MINI_TILE0 + y * MINI_CELLS + x);

    /* the chosen block: icon, and its cost as item icons (text: draw_game_text) */
    over_border(HUD_PANEL_COL, HUD_INFO_ROW, HUD_PANEL_W, HUD_INFO_H, FRAME_GRAY);
    BlockId sel = build_menu[selected];
    sub_icon_slot(HUD_TEXT_COL, HUD_INFO_ROW + 1, gfx_icon(sel, world_unlocked(&world, sel) ? ICON_NORMAL : ICON_LOCKED),
                  ICON_SLOTS);
    int k = 0;
    for (int i = ITEM_COPPER; i < ITEM_COUNT && k < 4; i++)
        if (block_defs[sel].cost[i]) {
            map_sub[(HUD_INFO_ROW + 3 + k / 2) * 32 + HUD_TEXT_COL + (k % 2) * HUD_COST_PITCH] = (u16)(SUB_ITEM_TILE0 + i);
            k++;
        }
    if (block_defs[sel].rotatable) sub_icon(HUD_ROTATE_COL, HUD_ROTATE_ROW, GFX_ROTATE);

    /* the blocks of the category in rows of 4, the categories at their right */
    over_border(HUD_PANEL_COL, HUD_GRID_ROW, HUD_PANEL_W, HUD_GRID_H, FRAME_GRAY);
    int cat = current_category();
    for (int c = 0; c < CAT_COUNT; c++)
        sub_icon(HUD_CAT_COL + (c % 2) * 2, HUD_CAT_ROW + (c / 2) * 2, GFX_TAB + c * 2 + (c == cat));
    select_col = -1;
    for (int s = 0; s < ICON_SLOTS; s++) {
        int i = category_block(cat, s);
        if (i < 0) break;
        int col = ICON_COL + (s % ICON_COLS) * ICON_PITCH, row = ICON_ROW + (s / ICON_COLS) * ICON_PITCH;
        BlockId b = build_menu[i];
        sub_icon_slot(col, row, gfx_icon(b, icon_state(b, i == selected)), s);
        if (i == selected) { select_col = col; select_row = row; }
    }
}

/* Refresh some rows of the minimap (all of it every 64 frames, about a
 * second: it changes little, and at 4 rows a frame it was still a quarter
 * of the drawing's time; units and the view are sprites, always current).
 * Rows past the map are all dark. A pixel is MINI_SCALE x MINI_SCALE world
 * tiles; VRAM takes halfwords, two pixels. */
static void update_minimap(void) {
    for (int n = 0; n < MINI_SIZE / 64; n++, minimap_row = (minimap_row + 1) % MINI_SIZE) {
        int py = minimap_row;
        if (py * MINI_SCALE >= world_map_h(&world)) {
            u8 c = gfx_minimap_pixel(&world, 0, py * MINI_SCALE, MINI_SCALE);
            for (int px = 0; px < MINI_SIZE; px += 2) {
                int tile = SUB_MINI_TILE0 + (py / 8) * MINI_CELLS + px / 8;
                sub_tiles[(tile * 64 + (py % 8) * 8 + px % 8) / 2] = (u16)(c | (c << 8));
            }
            continue;
        }
        for (int px = 0; px < MINI_SIZE; px += 2) {
            u8 c0 = gfx_minimap_pixel(&world, px * MINI_SCALE, py * MINI_SCALE, MINI_SCALE);
            u8 c1 = gfx_minimap_pixel(&world, (px + 1) * MINI_SCALE, py * MINI_SCALE, MINI_SCALE);
            int tile = SUB_MINI_TILE0 + (py / 8) * MINI_CELLS + px / 8;
            sub_tiles[(tile * 64 + (py % 8) * 8 + px % 8) / 2] = (u16)(c0 | (c1 << 8));
        }
    }
}

/* Units and the camera's view over the minimap. */
static void draw_sub_sprites(void) {
    oamClear(&oamSub, 0, 128);
    if (paused || tech_open || logic_view.open || info_open || app_state != ST_GAME) return;
    /* priority 2: over the panels (BG1), under a description box (BG2) */
    int id = 0, ox = MINI_COL * 8, oy = MINI_ROW * 8;
    if (select_col >= 0)
        oamSet(&oamSub, id++, select_col * 8, select_row * 8, 2, 0, SpriteSize_16x16, SpriteColorFormat_256Color,
               sub_select, -1, false, false, false, false, false);
    oamSet(&oamSub, id++, ox + cam_x / (TILE_PX * MINI_SCALE), oy + cam_y / (TILE_PX * MINI_SCALE), 2, 0,
           SpriteSize_8x8, SpriteColorFormat_256Color, sub_frame, -1, false, false, false, false, false);
    for (int i = 0; i < MAX_UNITS && id < 128; i++) {
        Unit *u = &world.units[i];
        if (!u->alive) continue;
        int kind = i == PLAYER_UNIT ? 2 : u->team == TEAM_SHARDED ? 0 : 1;
        oamSet(&oamSub, id++, ox + u->x / (SUB_PER_TILE * MINI_SCALE) - 1, oy + u->y / (SUB_PER_TILE * MINI_SCALE) - 1,
               2, 0, SpriteSize_8x8,
               SpriteColorFormat_256Color, sub_dot[kind], -1, false, false, false, false, false);
    }
}

/* What the block under the cursor holds, its health and power: 3 lines. */
static void block_info(char lines[3][24]) {
    for (int i = 0; i < 3; i++) lines[i][0] = 0;
    Tile *t = world_tile(&world, cur_x, cur_y);
    int plan = world_plan_at(&world, cur_x, cur_y);
    if (plan >= 0 && t && !block_is_construct(t->block)) {
        /* a plan (BuildPlan): what it will be, and whether it waits */
        const BuildPlan *p = &world.plans[plan];
        int breaking = p->flags & PLAN_BREAKING;
        gfx_short_label(block_defs[breaking ? t->block : p->block].label, HUD_PANEL_W, lines[0]);
        snprintf(lines[1], 24, "%s", breaking ? "Plan: desmontar" : p->flags & PLAN_STUCK ? "Plan (sin items)" : "Plan");
        return;
    }
    if (!t || t->block == BLOCK_AIR || t->block == BLOCK_ROCK) return;
    int ox, oy;
    world_origin(&world, cur_x, cur_y, &ox, &oy);
    Tile *o = world_tile(&world, ox, oy);
    gfx_short_label(block_defs[t->block].label, HUD_PANEL_W, lines[0]);
    int cb, cpct, cbreak;
    if (world_construct_info(&world, cur_x, cur_y, &cb, &cpct, &cbreak)) {
        /* ConstructBuild: the block, the progress, and whether it waits */
        gfx_short_label(block_defs[cb].label, HUD_PANEL_W, lines[0]);
        int waiting = 0;
        for (int i = 0; i < ITEM_COUNT && !cbreak; i++)
            if (block_defs[cb].cost[i] && !world.core_items[i]) waiting = 1;
        snprintf(lines[1], 24, "%s %d%%%s", cbreak ? "Desmontando" : "Construyendo", cpct,
                 waiting ? " (sin items)" : "");
        return;
    }
    switch (t->block) {
        case BLOCK_PLASTANIUM_CONVEYOR: {
            static const char *state_text[3] = { "", " (carga)", " (descarga)" };
            int joined, state = world_stack_state(&world, cur_x, cur_y, &joined);
            snprintf(lines[1], 24, "%d %s%s", o->progress, o->progress ? item_short[o->item] : "items",
                     state_text[state]);
            break;
        }
        case BLOCK_MASS_DRIVER: {
            int lx, ly, n, state;
            world_driver_info(&world, ox, oy, &lx, &ly, &n, &state, 0);
            snprintf(lines[1], 24, "%d items%s", n, lx < 0 ? " sin enlace" : state == DRIVER_ACCEPTING ? " recibe" : "");
            break;
        }
        case BLOCK_BRIDGE: case BLOCK_PHASE_CONVEYOR: {
            int lx, ly;
            snprintf(lines[1], 24, "%d items%s", world_bridge_items(&world, ox, oy),
                     world_bridge_link(&world, ox, oy, &lx, &ly) ? "" : " final");
            break;
        }
        case BLOCK_SILICON_SMELTER:
            snprintf(lines[1], 24, "Ca%d Ar%d Si%d", o->progress, o->aux, o->item);
            break;
        case BLOCK_COMBUSTION_GENERATOR:
            snprintf(lines[1], 24, "Carbon %d", o->progress);
            break;
        case BLOCK_DUO:
            snprintf(lines[1], 24, "Cu%d Gr%d Si%d", o->slot_item[0], o->slot_item[1], o->slot_item[3]);
            break;
        case BLOCK_SCATTER:
            snprintf(lines[1], 24, "Plomo %d", o->slot_item[0]);
            break;
        case BLOCK_HAIL:
            snprintf(lines[1], 24, "Gr%d Si%d", o->slot_item[1], o->slot_item[3]);
            break;
        case BLOCK_CONTAINER: case BLOCK_VAULT:
            if (world_storage_items(&world, ox, oy) < 0)
                snprintf(lines[1], 24, "Unido al nucleo");
            else
                snprintf(lines[1], 24, "%d/%d items", world_storage_items(&world, ox, oy), storage_capacity(t->block));
            break;
        case BLOCK_BATTERY: case BLOCK_BATTERY_LARGE:
            snprintf(lines[1], 24, "Carga %d%%", world_battery_percent(&world, ox, oy));
            break;
        case BLOCK_DOOR: case BLOCK_DOOR_LARGE:
            snprintf(lines[1], 24, "%s", o->aux ? "Abierta" : "Cerrada");
            break;
        case BLOCK_SORTER: case BLOCK_INVERTED_SORTER: case BLOCK_UNLOADER:
            snprintf(lines[1], 24, "Filtro %s", o->aux ? item_defs[o->aux].label : "ninguno");
            break;
        case BLOCK_RTG_GENERATOR:
            snprintf(lines[1], 24, "To%d Fa%d", o->slot_item[0], o->slot_item[1]);
            break;
        case BLOCK_THERMAL_GENERATOR: {
            /* the efficiency (heat of its tiles) and power per second */
            int p = world_thermal_power(&world, ox, oy);
            snprintf(lines[1], 24, "Calor %d%% %d/s", p * 100 / THERMAL_POWER, p * 60 / 100);
            break;
        }
        case BLOCK_OVERDRIVE_DOME:
            snprintf(lines[1], 24, "Fa%d Si%d", o->slot_item[0], o->slot_item[1]);
            break;
        case BLOCK_IMPACT_REACTOR:
            snprintf(lines[1], 24, "Ex%d %d%% calor", o->progress, world_impact_warmup(&world, ox, oy));
            break;
        case BLOCK_DISTRIBUTOR:
            snprintf(lines[1], 24, "%s", o->item ? item_defs[o->item].label : "Vacio");
            break;
        case BLOCK_FORCE_PROJECTOR:
            snprintf(lines[1], 24, "%s", o->aux ? "Escudo roto" : o->slot_item[0] ? "Escudo activo" : "Sin energia");
            break;
        case BLOCK_GROUND_FACTORY: case BLOCK_AIR_FACTORY: case BLOCK_NAVAL_FACTORY:
        case BLOCK_ADDITIVE_RECONSTRUCTOR: case BLOCK_MULTIPLICATIVE_RECONSTRUCTOR:
        case BLOCK_EXPONENTIAL_RECONSTRUCTOR: case BLOCK_TETRATIVE_RECONSTRUCTOR: {
            /* the unit it makes (or holds) and how far along */
            int unit = world_factory_unit(&world, ox, oy);
            if (unit >= 0) snprintf(lines[1], 24, "%s %d%%", unit_label(unit), world_factory_progress(&world, ox, oy));
            else snprintf(lines[1], 24, "Esperando unidad");
            break;
        }
        case BLOCK_PAYLOAD_CONVEYOR: case BLOCK_PAYLOAD_ROUTER: {
            int32_t px, py;
            int unit = world_payload(&world, ox, oy, &px, &py, 0);
            snprintf(lines[1], 24, "%s", unit >= 0 ? unit_label(unit) : "Vacio");
            break;
        }
        case BLOCK_ADVANCED_LAUNCH_PAD:
            /* the items and where they go */
            snprintf(lines[1], 24, "%s %d -> %s", o->timer ? item_short[o->item] : "", o->timer,
                     world.launch_dest ? sector_defs[world.launch_dest - 1].label : "nada");
            break;
        case BLOCK_LANDING_PAD:
            snprintf(lines[1], 24, "%s: %lu",
                     o->aux ? item_defs[o->aux].label : "sin item", o->aux ? (unsigned long)world.imports[o->aux] : 0ul);
            break;
        case BLOCK_SWITCH:
            snprintf(lines[1], 24, "%s (A cambia)", o->aux ? "Encendido" : "Apagado");
            break;
        case BLOCK_MESSAGE: {
            const char *m = world_message(&world, ox, oy, 0);
            snprintf(lines[1], 24, "%.23s", m && m[0] ? m : "(A escribir)");
            for (char *c = lines[1]; *c; c++) if (*c == '\n') *c = ' ';
            break;
        }
        case BLOCK_MICRO_PROCESSOR: case BLOCK_LOGIC_PROCESSOR: case BLOCK_HYPER_PROCESSOR: {
            const LogicProc *lp = world_logic_proc(&world, ox, oy, 0);
            int32_t links[LOGIC_LINKS];
            int nl = lp ? logic_links(&world, (LogicProc *)lp, links, LOGIC_LINKS) : 0;
            if (!lp || !lp->count) snprintf(lines[1], 24, "Vacio (A editar)");
            else snprintf(lines[1], 24, "%d instr. %d enlaces", lp->count, nl);
            break;
        }
        case BLOCK_MEMORY_CELL: case BLOCK_MEMORY_BANK: {
            int cap = 0;
            double *mem = world_memory(&world, ox, oy, 0, &cap);
            snprintf(lines[1], 24, "%d valores, #0=%g", t->block == BLOCK_MEMORY_BANK ? 512 : 64, mem ? mem[0] : 0.0);
            (void)cap;
            break;
        }
        case BLOCK_ILLUMINATOR:
            snprintf(lines[1], 24, "%s", world_illuminator_lit(&world, ox, oy) ? "Encendido" : o->aux ? "Apagado" : "Sin energia");
            break;
        case BLOCK_INTERPLANETARY_ACCELERATOR:
            if (o->aux) snprintf(lines[1], 24, "Listo: sin planetas");
            else {
                int len = 0, need;
                ItemId it;
                for (int s2 = 0; s2 < 4 && len < 20; s2++) {
                    int have = world_accel_items(&world, ox, oy, s2, &need, &it);
                    if (have >= 0) len += snprintf(lines[1] + len, (size_t)(24 - len), "%s%d ", item_short[it], have * 100 / need);
                }
                if (o->progress) snprintf(lines[1], 24, "Carga %d%%", o->progress);
            }
            break;
        default: {
            const CrafterDef *c = crafter_def(t->block);
            if (c && t->block != BLOCK_SILICON_SMELTER) {
                int len = 0;
                for (int i = 0; i < CRAFTER_INPUTS && c->in_item[i] && len < 18; i++)
                    len += snprintf(lines[1] + len, (size_t)(24 - len), "%s%d ", item_short[c->in_item[i]], o->slot_item[i]);
                if (c->out_item) snprintf(lines[1] + len, (size_t)(24 - len), "%s%d", item_short[c->out_item], o->item);
            }
            break;
        }
    }
    if (t->block == BLOCK_THORIUM_REACTOR) {
        snprintf(lines[1], 24, "Calor %d%% To%d", world_reactor_heat(&world, ox, oy), o->progress);
    } else {
        /* the liquid it holds (the output of blocks with two) */
        int amount, cap, liq = world_liquid_out(&world, ox, oy, &amount, &cap);
        if (!cap) liq = world_liquid(&world, ox, oy, &amount, &cap);
        if (cap && !lines[1][0])
            snprintf(lines[1], 24, "%s %d/%d", liq ? liquid_defs[liq].label : "Vacio", amount / LIQ_UNIT, cap);
    }
    int health = block_is_core(t->block) ? world_core_health(&world) : o->health;
    if (block_defs[t->block].health) snprintf(lines[lines[1][0] ? 2 : 1], 24, "Vida %d", health);
    int made, need, sat = world_power_status(&world, cur_x, cur_y, &made, &need);
    if (sat >= 0) {
        int len = (int)strlen(lines[2]);
        snprintf(lines[2] + len, (size_t)(24 - len), "%sE %d%%", len ? " " : "", sat);
    }
}

static void draw_pause(void) {
    char buf[64];
    snprintf(buf, sizeof(buf), " PAUSA   Oleada %d  Nucleo %d", world.wave + 1, world_core_health(&world));
    line(0, buf);
    line(1, "");
    line(2, "");
    for (int i = 0; i < PAUSE_COUNT; i++) {
        snprintf(buf, sizeof(buf), "   %c %s", i == pause_sel ? '>' : ' ', pause_items[i]);
        line(PAUSE_ROW + i * 2, buf);
        line(PAUSE_ROW + i * 2 + 1, "");
    }
    snprintf(buf, sizeof(buf), " %s", message);
    line(17, buf);
    line(18, storage_ok ? " Archivo: " SAVE_PATH : " Sin tarjeta SD: no se guarda");
    line(19, "");
    line(20, " Cruceta: cursor  A: construir");
    line(21, " B quitar  L/R rotar  X/Y bloque");
    line(22, " SELECT filtro  minimapa: ir ahi");
    line(23, " START / B: volver al juego");
}

/* ------------------------------------------------------------------ */
/* Tech tree                                                           */
/* ------------------------------------------------------------------ */

/* Text with colours: what the console should show, printed where it
 * changed (so moving the info box does not flicker). */
static char tx_text[24][32], tx_shown[24][32];
static u8 tx_color[24][32], tx_shown_color[24][32];

static void tx_reset_shown(void) {   /* after consoleClear() */
    memset(tx_shown, ' ', sizeof(tx_shown));
    memset(tx_shown_color, TEXT_WHITE, sizeof(tx_shown_color));
}

static void tx_put(int row, int col, int color, const char *text) {
    for (; *text && col < 32; text++, col++)
        if (row >= 0 && row < 24 && col >= 0) {
            tx_text[row][col] = *text;
            tx_color[row][col] = (u8)color;
        }
}

static void tx_flush(void) {
    static const char *const esc[] = { "39", "37;0", "30;1", "31;0", "33;0" };
    for (int r = 0; r < 24; r++)
        for (int c = 0; c < 32; c++) {
            if (tx_text[r][c] == tx_shown[r][c] && tx_color[r][c] == tx_shown_color[r][c]) continue;
            iprintf("\x1b[%d;%dH", r, c);
            int color = -1;
            for (; c < 32 && (tx_text[r][c] != tx_shown[r][c] || tx_color[r][c] != tx_shown_color[r][c]); c++) {
                if (tx_color[r][c] != color) {
                    color = tx_color[r][c];
                    iprintf("\x1b[%sm", esc[color]);
                }
                iprintf("%c", tx_text[r][c]);
                tx_shown[r][c] = tx_text[r][c];
                tx_shown_color[r][c] = tx_color[r][c];
            }
            iprintf("\x1b[39m");
        }
}

static inline u16 *plane_entry(int px, int py) {
    px &= TECHVIEW_PLANE - 1;
    py &= TECHVIEW_PLANE - 1;
    return map_sub + ((py / 32) * 2 + px / 32) * 1024 + (py % 32) * 32 + px % 32;
}

/* The tree on BG1: lines, then the nodes over them (the chosen one in
 * Tex.buttonDown). Node icons are rebuilt when they change; line pieces as
 * they are needed. */
static u8 icon_shown[TECH_NODE_COUNT];   /* locked + 1; 0 = not built */

/* BG1 holds the 64x64 cells of the tree from (tech_win_x, tech_win_y): the
 * view with some cells around it */
static int tech_win_x, tech_win_y;
#define TECH_WIN_LEFT 16
#define TECH_WIN_TOP  20

/* whether the view at a scroll (px) is still inside the drawn window */
static int tech_window_holds(int sx, int sy) {
    int cx = sx >> 3, cy = sy >> 3;
    return cx >= tech_win_x && cy >= tech_win_y && cx + SCREEN_W / 8 < tech_win_x + TECHVIEW_PLANE &&
           cy + SCREEN_H / 8 < tech_win_y + TECHVIEW_PLANE;
}

static void draw_tech_plane(void) {
    static u16 line_key[SUB_LINE_TILES];
    static u8 buf[4 * 64];
    int lines = 0;
    tech_win_x = (tech_scroll_x >> 3) - TECH_WIN_LEFT;
    tech_win_y = (tech_scroll_y >> 3) - TECH_WIN_TOP;
    for (int y = tech_win_y; y < tech_win_y + TECHVIEW_PLANE; y++)
        for (int x = tech_win_x; x < tech_win_x + TECHVIEW_PLANE; x++) {
            int in = x >= 0 && y >= 0 && x < TECHVIEW_W && y < TECHVIEW_H;
            int gray = in ? tech_view.gray[y][x] : 0, lit = in ? tech_view.lit[y][x] : 0;
            u16 tile = SUB_BLACK;
            if (gray | lit) {
                u16 key = (u16)(gray | (lit << 8)), k;
                for (k = 0; k < lines && line_key[k] != key; k++) {}
                if (k == lines && lines < SUB_LINE_TILES) {
                    line_key[lines++] = key;
                    gfx_build_line(buf, gray, lit);
                    vram_copy(sub_tiles + (SUB_LINE_TILE0 + k) * 32, buf, 64);
                }
                if (k < lines) tile = (u16)(SUB_LINE_TILE0 + k);
            }
            *plane_entry(x, y) = tile;
        }
    for (int i = 0; i < TECH_NODE_COUNT; i++) {
        if (!tech_view.visible[i]) continue;
        int gx, gy;
        techview_node_cell(&tech_view, i, &gx, &gy);
        if (gx + 2 <= tech_win_x || gy + 2 <= tech_win_y || gx - 2 >= tech_win_x + TECHVIEW_PLANE ||
            gy - 2 >= tech_win_y + TECHVIEW_PLANE)
            continue;
        TechContent c = tech_view.nodes[i].content;
        int mode = techview_node_icon(&world, c);
        int kind = i == tech_sel ? FRAME_DOWN : techview_node_kind(&world, c);
        if (icon_shown[i] != mode + 1) {
            gfx_build_node_icon(buf, tiles, c, mode);
            vram_copy(sub_tiles + SUB_NODE_TILE(i) * 32, buf, 4 * 64);
            icon_shown[i] = (u8)(mode + 1);
        }
        for (int k = 0; k < 16; k++) {
            int kx = k % 4, ky = k / 4, x = gx - 2 + kx, y = gy - 2 + ky;
            /* only the cells in the window: the rest would land on its other side */
            if (x < tech_win_x || y < tech_win_y || x >= tech_win_x + TECHVIEW_PLANE ||
                y >= tech_win_y + TECHVIEW_PLANE)
                continue;
            u16 tile;
            if (kx >= 1 && kx <= 2 && ky >= 1 && ky <= 2)
                tile = (u16)(SUB_NODE_TILE(i) + (ky - 1) * 2 + kx - 1);
            else
                tile = SUB_FRAME(kind, (ky == 0 ? 0 : ky == 3 ? 2 : 1) * 3 + (kx == 0 ? 0 : kx == 3 ? 2 : 1));
            *plane_entry(x, y) = tile;
        }
    }
}

static void over_frame(int col, int row, int w, int h, int kind) {
    for (int r = 0; r < h; r++)
        for (int c = 0; c < w; c++) {
            int kx = c == 0 ? 0 : c == w - 1 ? 2 : 1, ky = r == 0 ? 0 : r == h - 1 ? 2 : 1;
            int x = col + c, y = row + r;
            if (x >= 0 && x < 32 && y >= 0 && y < 24) map_over[y * 32 + x] = SUB_FRAME(kind, ky * 3 + kx);
        }
}

/* The fixed layer (BG2): the items box, the back button and the info box. */
static void draw_tech_layer(void) {
    dmaFillHalfWords(SUB_CLEAR_TILE, map_over, 32 * 24 * 2);
    techview_items(&world, items_collapsed, &tech_items);
    over_frame(0, 0, tech_items.width, tech_items.height, FRAME_GRAY);
    if (!items_collapsed)
        for (int k = 0; k < tech_items.count; k++)
            map_over[(2 + k) * 32 + 2 + tech_items.amount_w] = (u16)(SUB_ITEM_TILE0 + tech_items.item[k]);
    over_frame(TECH_BACK_COL, TECH_BACK_ROW, TECH_BACK_W, 3, FRAME_GRAY);
    if (!box_shown) return;
    over_frame(box_col, box_row, box_info.width, box_info.height, FRAME_GRAY);
    for (int i = 0; i < box_info.count; i++)
        if (box_info.lines[i].item)
            map_over[(box_row + 1 + i) * 32 + box_col + 1] = (u16)(SUB_ITEM_TILE0 + box_info.lines[i].item);
    if (box_info.button >= 0)
        over_frame(box_col + 1, box_row + box_info.button_row, box_info.width - 2, 3,
                   box_info.button ? FRAME_ACCENT : FRAME_GRAY);
}

static void draw_tech(void) {
    memset(tx_text, ' ', sizeof(tx_text));
    memset(tx_color, TEXT_WHITE, sizeof(tx_color));
    /* items: "Recursos totales" and the fold arrow, then amount, icon, name */
    tx_put(1, 1, TEXT_ACCENT, TECH_ITEMS_LABEL);
    tx_put(1, tech_items.width - 2, TEXT_WHITE, items_collapsed ? FONT_ICON_UPOPEN : FONT_ICON_DOWNOPEN);
    if (!items_collapsed)
        for (int k = 0; k < tech_items.count; k++) {
            tx_put(2 + k, 1, TEXT_WHITE, tech_items.amount[k]);
            tx_put(2 + k, 4 + tech_items.amount_w, TEXT_LIGHT, item_defs[tech_items.item[k]].label);
        }
    tx_put(TECH_BACK_ROW + 1, TECH_BACK_COL + (TECH_BACK_W - (int)strlen(TECH_BACK_LABEL)) / 2, TEXT_WHITE,
           TECH_BACK_LABEL);
    if (box_shown) {
        /* the box covers what is under it */
        for (int r = box_row; r < box_row + box_info.height; r++)
            for (int c = box_col; c < box_col + box_info.width && c < 32; c++) tx_text[r][c] = ' ';
        for (int i = 0; i < box_info.count; i++) {
            const TechLine *l = &box_info.lines[i];
            int col = box_col + 1 + (l->item ? 2 : 0);
            tx_put(box_row + 1 + i, col, l->name_color, l->name);
            tx_put(box_row + 1 + i, col + (int)strlen(l->name), l->amount_color, l->amount);
        }
        if (box_info.button >= 0)
            tx_put(box_row + box_info.button_row + 1,
                   box_col + (box_info.width - (int)strlen(TECH_RESEARCH_LABEL)) / 2,
                   box_info.button ? TEXT_WHITE : TEXT_GRAY, TECH_RESEARCH_LABEL);
    }
    tx_flush();
}

/* ------------------------------------------------------------------ */
/* The information of a block (the original's ContentInfoDialog)      */
/* ------------------------------------------------------------------ */

/* the chosen block's icon and name at the top, its lines (infoview.c)
 * scrolling below, the back button at the bottom */
static void draw_info_layer(void) {
    for (int i = 0; i < 32 * 32; i++) map_sub[i] = SUB_BLACK;
    BlockId b = build_menu[selected];
    sub_icon_slot(1, 1, gfx_icon(b, world_unlocked(&world, b) ? ICON_NORMAL : ICON_LOCKED), 0);
    for (int r = 0; r < INFO_ROWS && info_scroll + r < info_text.count; r++) {
        const InfoLine *l = &info_text.lines[info_scroll + r];
        if (l->item) map_sub[(INFO_TOP + r) * 32 + 1 + l->indent] = (u16)(SUB_ITEM_TILE0 + l->item);
    }
    over_frame(TECH_BACK_COL, TECH_BACK_ROW, TECH_BACK_W, 3, FRAME_GRAY);
}

static void draw_info(void) {
    memset(tx_text, ' ', sizeof(tx_text));
    memset(tx_color, TEXT_WHITE, sizeof(tx_color));
    BlockId b = build_menu[selected];
    tx_put(0, (32 - 11) / 2, TEXT_ACCENT, "Informacion");
    tx_put(1, 4, TEXT_WHITE, b == BLOCK_CORE ? "Nucleo: Shard" : block_defs[b].label);
    tx_put(2, 4, TEXT_GRAY, category_labels[block_category[b]]);
    for (int r = 0; r < INFO_ROWS && info_scroll + r < info_text.count; r++) {
        const InfoLine *l = &info_text.lines[info_scroll + r];
        int col = 1 + l->indent + (l->item ? 2 : 0);
        tx_put(INFO_TOP + r, col, l->color, l->label);
        tx_put(INFO_TOP + r, col + (int)strlen(l->label), TEXT_WHITE, l->value);
    }
    /* more above or below */
    if (info_scroll > 0) tx_put(INFO_TOP, 31, TEXT_ACCENT, "^");
    if (info_scroll + INFO_ROWS < info_text.count) tx_put(INFO_TOP + INFO_ROWS - 1, 31, TEXT_ACCENT, "v");
    tx_put(TECH_BACK_ROW + 1, TECH_BACK_COL + (TECH_BACK_W - (int)strlen(TECH_BACK_LABEL)) / 2, TEXT_WHITE,
           TECH_BACK_LABEL);
    tx_flush();
}

static void open_info(BlockId b) {
    infoview_build(b, &info_text);
    info_open = 1;
    info_scroll = 0;
    info_dragging = 0;
    ui_dirty = 1;
}

static void close_info(void) {
    info_open = 0;
    fx_ui_sound(FX_SOUND_BUTTON);
    ui_dirty = 1;
}

static void info_scroll_to(int line) {
    int max = info_text.count - INFO_ROWS;
    if (line > max) line = max;
    if (line < 0) line = 0;
    if (line != info_scroll) {
        info_scroll = line;
        ui_dirty = 1;
    }
}

/* the cross or L/R scroll it, the stylus drags it; B, START or "Atras" close it */
static void info_input(u32 down, u32 held, u32 rep) {
    if (down & (KEY_B | KEY_START)) { close_info(); return; }
    if (rep & KEY_UP) info_scroll_to(info_scroll - 1);
    if (rep & KEY_DOWN) info_scroll_to(info_scroll + 1);
    if (rep & KEY_L) info_scroll_to(info_scroll - INFO_ROWS);
    if (rep & KEY_R) info_scroll_to(info_scroll + INFO_ROWS);
    if (!(held & KEY_TOUCH)) { info_dragging = 0; return; }
    touchPosition touch;
    touchRead(&touch);
    int col = touch.px / 8, row = touch.py / 8;
    if (down & KEY_TOUCH) {
        if (row >= TECH_BACK_ROW && col >= TECH_BACK_COL && col < TECH_BACK_COL + TECH_BACK_W) {
            close_info();
            return;
        }
        info_dragging = 1;
        info_drag_y = touch.py;
        info_drag_scroll = info_scroll;
        return;
    }
    if (info_dragging) info_scroll_to(info_drag_scroll - (touch.py - info_drag_y) / 8);
}

/* text cut to `width` columns */
static void tx_putn(int row, int col, int width, int color, const char *text) {
    char buf[33];
    snprintf(buf, sizeof(buf), "%.*s", width, text);
    tx_put(row, col, color, buf);
}

/* text over two lines of `width` columns, cut at a space */
static void tx_wrapped(int row, int col, int width, int color, const char *text) {
    int n = (int)strlen(text);
    if (n <= width) { tx_putn(row, col, width, color, text); return; }
    int cut = width;
    while (cut > 0 && text[cut] != ' ') cut--;
    if (cut == 0) cut = width;
    tx_putn(row, col, cut, color, text);
    tx_putn(row + 1, col, width, color, text + cut + (text[cut] == ' '));
}

/* The description box (gfx_desc_layout) over the HUD when it is the top
 * screen: frame and black on BG2, over the panels and the minimap's sprites
 * (priority 2), and the text in the console's rows. */
static void draw_sub_description(void) {
    static uint16_t cells[DESC_MAX_ROWS][DESC_COLS];
    static int rows;
    int c = screens_swapped() ? desc_content() : -1;
    int n = c >= 0 ? gfx_desc_layout((TechContent)c, cells) : 0;
    if (n < rows) {   /* uncover the HUD: draw_game_text puts the health bars back */
        for (int r = n; r < rows; r++)
            for (int k = 0; k < 32; k++) map_over[r * 32 + k] = SUB_CLEAR_TILE;
        ui_dirty = 1;
    }
    rows = n;
    for (int r = 0; r < rows; r++)
        for (int k = 0; k < DESC_COLS; k++) {
            int code = cells[r][k] & ~DESC_ACCENT;
            tx_text[r][k] = ' ';
            if (code < DESC_GLYPH) {
                map_over[r * 32 + k] = SUB_FRAME(FRAME_GRAY, code - DESC_FRAME);
                continue;
            }
            map_over[r * 32 + k] = SUB_BLACK;
            tx_text[r][k] = (char)(code - DESC_GLYPH + 32);
            tx_color[r][k] = cells[r][k] & DESC_ACCENT ? TEXT_ACCENT : TEXT_LIGHT;
        }
}

/* The HUD's text (the icons and frames are on BG1/BG2: draw_sub_layer). */
static void draw_game_text(void) {
    char buf[64], info[3][24];
    memset(tx_text, ' ', sizeof(tx_text));
    memset(tx_color, TEXT_WHITE, sizeof(tx_color));

    /* the wave box: the ship between its health bars (HudFragment's
     * SideBars, the left and the right one), and its icon when it changes */
    int hp = gfx_ship_health_px(&world);
    for (int c = 0; c < SIDEBAR_CELLS; c++) {
        u16 t = (u16)SIDEBAR_TILE(c, sidebar_fill(c, hp));
        map_over[(HUD_SHIP_ROW + c) * 32 + HUD_SHIP_COL] = t;
        map_over[(HUD_SHIP_ROW + c) * 32 + HUD_SHIP_COL + 1] = t | MAP_FLIP_H;
    }
    int ship = world.units[0].type;
    if (ship != ship_icon_shown) {
        static u8 icon[256];
        gfx_ship_icon(ship, icon);
        vram_copy(sub_tiles + (GFX_SHIP - GFX_STRIP) * GFX_BYTES / 2, icon, GFX_BYTES);
        ship_icon_shown = ship;
    }
    /* "Oleada N", the time to the next one, the enemies, the core */
    const int wide = HUD_WAVE_W - 1 - HUD_WAVE_TEXT, narrow = HUD_SKIP_COL - HUD_WAVE_TEXT;
    int secs = world.wave_timer / 60;
    int capture = world_sector_capture_wave(&world);
    if (world.game_over) {
        tx_putn(HUD_WAVE_ROW + 1, HUD_WAVE_TEXT, wide, TEXT_RED, "Nucleo caido");
        tx_putn(HUD_WAVE_ROW + 2, HUD_WAVE_TEXT, wide, TEXT_LIGHT, world.sector.id ? "A: reintentar" : "A: nueva");
    } else {
        if (capture) snprintf(buf, sizeof(buf), "Oleada %d/%d", world.wave + 1 > capture ? capture : world.wave + 1, capture);
        else snprintf(buf, sizeof(buf), "Oleada %d", world.wave + 1);
        tx_putn(HUD_WAVE_ROW + 1, HUD_WAVE_TEXT, wide, TEXT_ACCENT, buf);
        if (world.sector.captured) {
            tx_putn(HUD_WAVE_ROW + 2, HUD_WAVE_TEXT, wide, TEXT_ACCENT, "Capturado");
        } else {
            if (sim_paused) snprintf(buf, sizeof(buf), "En pausa");
            else snprintf(buf, sizeof(buf), "Proxima %d:%02d", secs / 60, secs % 60);
            tx_putn(HUD_WAVE_ROW + 2, HUD_WAVE_TEXT, wide, sim_paused ? TEXT_GRAY : TEXT_LIGHT, buf);
        }
    }
    int n = world_unit_count(&world, TEAM_CRUX);
    snprintf(buf, sizeof(buf), "%d enemigo%s", n, n == 1 ? "" : "s");
    tx_putn(HUD_WAVE_ROW + 3, HUD_WAVE_TEXT, narrow, n ? TEXT_WHITE : TEXT_GRAY, buf);
    snprintf(buf, sizeof(buf), "Nucleo %d", world_core_health(&world));
    tx_putn(HUD_WAVE_ROW + 4, HUD_WAVE_TEXT, narrow, TEXT_LIGHT, buf);

    /* the chosen block: name, cost (red when the core lacks it), state */
    BlockId sel = build_menu[selected];
    int unlocked = world_unlocked(&world, sel);
    tx_wrapped(HUD_INFO_ROW + 1, HUD_TEXT_COL + 3, HUD_TEXT_W - 3, unlocked ? TEXT_WHITE : TEXT_GRAY,
               block_defs[sel].label);
    int k = 0;
    for (int i = ITEM_COPPER; i < ITEM_COUNT && k < 4; i++)
        if (block_defs[sel].cost[i]) {
            int c = block_defs[sel].cost[i];   /* 4 digits: 16000 is "16k" */
            snprintf(buf, sizeof(buf), c >= 10000 ? "%dk" : "%d", c >= 10000 ? c / 1000 : c);
            tx_putn(HUD_INFO_ROW + 3 + k / 2, HUD_TEXT_COL + (k % 2) * HUD_COST_PITCH + 1, HUD_COST_PITCH - 1,
                    world.core_items[i] >= block_defs[sel].cost[i] ? TEXT_LIGHT : TEXT_RED, buf);
            k++;
        }
    if (!unlocked) tx_put(HUD_INFO_ROW + 5, HUD_TEXT_COL, TEXT_RED, "Bloqueado");
    else {
        if (block_is_sorter(sel) || sel == BLOCK_UNLOADER || sel == BLOCK_LANDING_PAD)
            snprintf(buf, sizeof(buf), "Filtro %s", item_defs[sorter_filter].label);
        else snprintf(buf, sizeof(buf), "Rotar %s", rot_text[rotation]);
        tx_putn(HUD_INFO_ROW + 5, HUD_TEXT_COL, HUD_STATE_W, TEXT_GRAY, buf);
    }

    /* under the panel: the block under the cursor, messages, help */
    block_info(info);
    for (int i = 0; i < 3; i++)
        tx_putn(HUD_CURSOR_ROW + i, HUD_PANEL_COL, HUD_PANEL_W, i ? TEXT_LIGHT : TEXT_ACCENT, info[i]);
    static const char *shown_message;
    static uint32_t message_frame;
    if (message != shown_message) { shown_message = message; message_frame = frame; }
    if (*message && frame - message_frame > 180) message = shown_message = "";
    tx_wrapped(HUD_MSG_ROW, HUD_PANEL_COL, HUD_PANEL_W, TEXT_WHITE, message);
    int msg_lines = !*message ? 0 : (int)strlen(message) > HUD_PANEL_W ? 2 : 1;
    if (opt.show_fps) snprintf(buf, sizeof(buf), "FPS %d", fps);
    else if (world.stack_amount)
        snprintf(buf, sizeof(buf), "Lleva %s %d", item_short[world.stack_item], world.stack_amount);
    else if (world.mine_x >= 0) snprintf(buf, sizeof(buf), "Minando");
    else if (world_player(&world)) snprintf(buf, sizeof(buf), "Nave %d", world_player(&world)->health);
    else snprintf(buf, sizeof(buf), "Nave en %d s", world.respawn_timer / 60 + 1);
    if (HUD_MSG_ROW + msg_lines <= HUD_HELP_ROW) tx_putn(HUD_HELP_ROW, HUD_PANEL_COL, HUD_PANEL_W, TEXT_GRAY, buf);
    draw_sub_description();
    tx_flush();
}

static void draw_ui(void) {
    int screen = app_state == ST_TITLE ? SCREEN_TITLE : app_state == ST_OPTIONS ? SCREEN_OPTIONS
               : app_state == ST_ABOUT ? SCREEN_ABOUT : app_state == ST_SECTORS ? SCREEN_SECTORS
               : paused ? SCREEN_PAUSE : tech_open ? SCREEN_TECH : logic_view.open ? SCREEN_LOGIC
               : info_open ? SCREEN_INFO : SCREEN_GAME;
    if (screen != shown_screen) {
        consoleClear();
        tx_reset_shown();
        shown_screen = screen;
        ui_dirty = 1;
    }
    if (ui_dirty) draw_sub_layer(screen);
    if (screen == SCREEN_TITLE) draw_title();
    else if (screen == SCREEN_OPTIONS) draw_options();
    else if (screen == SCREEN_ABOUT) draw_about();
    else if (screen == SCREEN_SECTORS) draw_sectors();
    else if (screen == SCREEN_PAUSE) draw_pause();
    else if (screen == SCREEN_TECH) draw_tech();
    else if (screen == SCREEN_INFO) draw_info();
    else if (screen == SCREEN_LOGIC) {
        logicview_draw(&logic_view, &world, tx_text, tx_color);
        tx_flush();
    }
    else draw_game_text();
    ui_dirty = 0;
}

/* ------------------------------------------------------------------ */
/* Input                                                               */
/* ------------------------------------------------------------------ */

/* The plans placed, the last one on top, for undo (a ring: the oldest go) */
#define UNDO_MAX 64
static int16_t undo_x[UNDO_MAX], undo_y[UNDO_MAX];
static int undo_top, undo_count;

static void undo_push(int x, int y) {
    undo_x[undo_top] = (int16_t)x;
    undo_y[undo_top] = (int16_t)y;
    undo_top = (undo_top + 1) % UNDO_MAX;
    if (undo_count < UNDO_MAX) undo_count++;
}

/* the last plan still in the queue, out (built ones stay) */
static void undo_plan(void) {
    while (undo_count) {
        undo_top = (undo_top + UNDO_MAX - 1) % UNDO_MAX;
        undo_count--;
        if (world_plan_cancel(&world, undo_x[undo_top], undo_y[undo_top])) {
            message = "Plan deshecho";
            return;
        }
    }
    message = "Nada que deshacer";
}

static void cancel_plans(void) {
    message = world.plan_count ? "Planes cancelados" : "No hay planes";
    world_plans_clear(&world);
    undo_count = 0;
}

/* `dragging`: placing while moving with A held; walking over existing
 * blocks is then not reported as an error. */
static void try_place(int x, int y, int dragging) {
    BlockId b = build_menu[selected];
    Tile *t = world_tile(&world, x, y);
    if (!world_unlocked(&world, b)) {
        message = "Bloqueado: ver Tecnologia";
        ui_dirty = 1;
        return;
    }
    int configurable = block_is_sorter(b) || b == BLOCK_UNLOADER || b == BLOCK_LANDING_PAD;
    if (!dragging && configurable && t && t->block == b) {
        /* A on an existing sorter or unloader: reconfigure it, like tapping it on PC */
        world_configure(&world, x, y, sorter_filter);
        message = b == BLOCK_UNLOADER ? "Descargador configurado"
                : b == BLOCK_LANDING_PAD ? "Plataforma configurada" : "Clasificador configurado";
        ui_dirty = 1;
        return;
    }
    if (!dragging && t && t->block == BLOCK_SWITCH) {
        /* A on a switch: flip it, like tapping it on PC */
        message = world_switch_toggle(&world, x, y) ? "Interruptor encendido" : "Interruptor apagado";
        ui_dirty = 1;
        return;
    }
    if (!dragging && t && (t->block == BLOCK_MESSAGE || block_is_processor(t->block))) {
        /* A on a processor or a message: its editor (the game waits) */
        if (!logicview_open(&logic_view, &world, x, y))
            message = t->block == BLOCK_MESSAGE ? "Sin sitio para mas mensajes" : "Sin sitio para mas procesadores";
        ui_dirty = 1;
        return;
    }
    if (!dragging && t && t->block == BLOCK_ADVANCED_LAUNCH_PAD) {
        /* A on a launch pad: the next destination (a captured sector) */
        static char text[2][32];
        static int k;
        k ^= 1;
        int d = world_launch_next_dest(&world);
        snprintf(text[k], sizeof(text[k]), "Destino: %s",
                 !world.sector.id ? "solo en campana" : d ? sector_defs[d - 1].label : "ninguno");
        message = text[k];
        fx_ui_sound(FX_SOUND_BUTTON);
        ui_dirty = 1;
        return;
    }
    if (!dragging && b == BLOCK_MASS_DRIVER && t && t->block == BLOCK_MASS_DRIVER) {
        /* MassDriverBuild.onConfigureBuildTapped(): A on a mass driver
         * chooses it, A on another one links them (again: unlinks) */
        static int sel_x = -1, sel_y = -1;
        int ox, oy;
        world_origin(&world, x, y, &ox, &oy);
        Tile *s = sel_x >= 0 ? world_tile(&world, sel_x, sel_y) : 0;
        if (!s || s->block != BLOCK_MASS_DRIVER || s->part != 0) {
            sel_x = ox;
            sel_y = oy;
            message = "Impulsor elegido: A en otro";
        } else {
            int r = world_driver_configure(&world, sel_x, sel_y, ox, oy);
            message = r > 0 ? "Impulsores enlazados" : r == 0 ? "Enlace quitado" : "Fuera de alcance";
            sel_x = sel_y = -1;
        }
        fx_ui_sound(FX_SOUND_BUTTON);
        ui_dirty = 1;
        return;
    }
    if (!dragging && t && factory_def(t->block)) {
        /* A on a unit factory: the next unit it makes (UnitFactory.configure) */
        static char text[2][32];   /* two: the message shows again when it changes */
        static int k;
        k ^= 1;
        snprintf(text[k], sizeof(text[k]), "Fabrica: %s", unit_label(world_factory_next_plan(&world, x, y)));
        message = text[k];
        fx_ui_sound(FX_SOUND_BUTTON);
        ui_dirty = 1;
        return;
    }
    if (!dragging && t && block_is_door(t->block)) {
        /* A on a door opens or closes it */
        if (world_toggle_door(&world, x, y)) {
            message = world_door_open(&world, x, y) ? "Puerta abierta" : "Puerta cerrada";
            fx_ui_sound(FX_SOUND_BUTTON);
        } else message = "Hay algo en la puerta";
        ui_dirty = 1;
        return;
    }
    /* a plan for the ship (the place sound comes when it is built) */
    BuildResult r = world_plan_build(&world, b, x, y, rotation, configurable ? sorter_filter : 0);
    if (r == BUILD_OK) { fx_ui_sound(FX_SOUND_BUTTON); undo_push(x, y); }
    if (!(dragging && r == BUILD_OCCUPIED))
        message = r != BUILD_OK ? build_result_text(r)
                : world_can_place(&world, b, x, y) == BUILD_NO_RESOURCES ? "Plan (faltan materiales)" : "Plan";
    ui_dirty = 1;
}

static void next_filter(void) {
    sorter_filter = (ItemId)(sorter_filter % (ITEM_COUNT - 1) + 1);
    ui_dirty = 1;
}

/* Move the cursor one tile in `dir`, building or removing on the way when
 * A / the stylus (build) or B (remove) is held, like dragging on PC. */
static void step_cursor(int dir, int build, int remove) {
    int nx = cur_x + dir_dx[dir], ny = cur_y + dir_dy[dir];
    if (nx < 0 || ny < 0 || nx >= world_map_w(&world) || ny >= world_map_h(&world)) return;
    if (remove) {
        if (world_plan_remove(&world, nx, ny) == BUILD_OK) {
            fx_ui_sound(FX_SOUND_BUTTON);
            if (world_plan_at(&world, nx, ny) >= 0) undo_push(nx, ny);   /* to take down */
        }
        ui_dirty = 1;
    } else if (build && (block_is_conveyor(build_menu[selected]) || build_menu[selected] == BLOCK_PLASTANIUM_CONVEYOR)) {
        /* the belt follows the cursor */
        rotation = dir;
        world_rotate(&world, cur_x, cur_y, dir);
        try_place(nx, ny, 1);
    } else if (build) {
        try_place(nx, ny, 1);
    }
    cur_x = nx;
    cur_y = ny;
}

static void remove_at_cursor(void) {
    int had_plan = world_plan_at(&world, cur_x, cur_y) >= 0;
    Tile *t = world_tile(&world, cur_x, cur_y);
    message = build_result_text(world_plan_remove(&world, cur_x, cur_y));
    if (message == build_result_text(BUILD_OK)) {
        message = t && t->block != BLOCK_AIR ? "Para desmontar" : had_plan ? "Plan quitado" : "Quitado";
        fx_ui_sound(FX_SOUND_BUTTON);
        if (world_plan_at(&world, cur_x, cur_y) >= 0) undo_push(cur_x, cur_y);
    }
    ui_dirty = 1;
}

/* scroll limits: an edge of the tree may come to the middle of the screen,
 * no further (the original's View.clamp()) */
static void tech_clamp(int *sx, int *sy) {
    int x0 = tech_view.min_x * 8 - SCREEN_W / 2, x1 = (tech_view.max_x + 1) * 8 - SCREEN_W / 2;
    int y0 = tech_view.min_y * 8 - SCREEN_H / 2, y1 = (tech_view.max_y + 1) * 8 - SCREEN_H / 2;
    if (*sx < x0) *sx = x0;
    if (*sx > x1) *sx = x1;
    if (*sy < y0) *sy = y0;
    if (*sy > y1) *sy = y1;
}

/* scroll (whole cells) so that a node and its info box are on the screen */
static void tech_focus(int node) {
    TechInfo info;
    techview_info(&world, tech_view.nodes[node].content, &info);
    int scx = tech_target_x >> 3, scy = tech_target_y >> 3;
    techview_items(&world, items_collapsed, &tech_items);
    techview_focus(&tech_view, node, &info, tech_items.height, &scx, &scy);
    int tx = scx * 8, ty = scy * 8;
    tech_clamp(&tx, &ty);
    tech_target_x = tx & ~7;
    tech_target_y = ty & ~7;
}

static void tech_refresh(void) {
    techview_update(&tech_view, &world);
    if (tech_sel >= 0 && !tech_view.visible[tech_sel]) tech_sel = -1;
    ui_dirty = 1;
}

static void open_tech(void) {
    if (!tech_ready) {
        techview_init(&tech_view);
        tech_ready = 1;
        techview_update(&tech_view, &world);
        /* the core in the middle, a little low (View.panY = -200), so the
         * branches above it show */
        int gx, gy;
        techview_node_cell(&tech_view, 0, &gx, &gy);
        tech_scroll_x = tech_target_x = (gx - 16) * 8;
        tech_scroll_y = tech_target_y = (gy - 16) * 8;
    }
    tech_open = 1;
    memset(icon_shown, 0, sizeof(icon_shown));   /* the minimap's and icon slots' tiles hold other things */
    tech_touch = tech_drag = 0;
    tech_refresh();
    tech_clamp(&tech_target_x, &tech_target_y);
}

static void close_tech(void) {
    tech_open = 0;
    box_shown = 0;
    fx_ui_sound(FX_SOUND_BUTTON);
    bgSetScroll(bg_sub, 0, 0);
    ui_dirty = 1;
}

static void tech_research(void) {
    if (tech_sel < 0) return;
    TechContent c = tech_view.nodes[tech_sel].content;
    if (TECH_IS_PRODUCE(c)) return;   /* items and liquids unlock by getting them */
    ResearchResult r = world_research(&world, (BlockId)c);
    if (r == RESEARCH_OK) fx_ui_sound(FX_SOUND_PLACE);        /* Sounds.uiUnlock */
    else if (r == RESEARCH_PROGRESS) fx_ui_sound(FX_SOUND_BUTTON);
    tech_refresh();
    if (tech_sel >= 0) tech_focus(tech_sel);
}

/* the info box is drawn when the view rests on whole cells */
static int tech_box_place(void) {
    if (tech_sel < 0 || tech_drag || tech_scroll_x != tech_target_x || tech_scroll_y != tech_target_y ||
        (tech_scroll_x & 7) || (tech_scroll_y & 7))
        return 0;
    techview_info(&world, tech_view.nodes[tech_sel].content, &box_info);
    return techview_box_place(&tech_view, tech_sel, tech_scroll_x >> 3, tech_scroll_y >> 3, &box_info,
                              &box_col, &box_row);
}

/* every frame: ease the scroll, show or hide the info box */
static void tech_tick(void) {
    if (!tech_open || paused) return;
    int dx = tech_target_x - tech_scroll_x, dy = tech_target_y - tech_scroll_y;
    tech_scroll_x += dx / 4 ? dx / 4 : (dx > 0) - (dx < 0);
    tech_scroll_y += dy / 4 ? dy / 4 : (dy > 0) - (dy < 0);
    bgSetScroll(bg_sub, tech_scroll_x & 511, tech_scroll_y & 511);
    if (!tech_window_holds(tech_scroll_x, tech_scroll_y)) ui_dirty = 1;   /* draw the cells it comes to */
    int shown = tech_box_place();
    static int last_col = -1, last_row = -1, last_sel = -1;
    if (shown != box_shown || (shown && (box_col != last_col || box_row != last_row || tech_sel != last_sel))) {
        box_shown = shown;
        last_col = box_col;
        last_row = box_row;
        last_sel = tech_sel;
        ui_dirty = 1;
    }
}

/* A tap: the back button, the research button, a node, or nothing (which
 * closes the info box, like tapping the original's view). */
static void tech_tap(int x, int y) {
    int col = x / 8, row = y / 8;
    if (box_shown && col >= box_col && col < box_col + box_info.width && row >= box_row &&
        row < box_row + box_info.height) {
        int b = row - box_row - box_info.button_row;
        if (box_info.button >= 0 && b >= 0 && b < 3) {
            if (box_info.button) tech_research();
            else fx_ui_sound(FX_SOUND_BUTTON);
        }
        return;
    }
    if (col < tech_items.width && row < tech_items.height) {
        if (row <= 1) {   /* the header folds the list */
            items_collapsed ^= 1;
            fx_ui_sound(FX_SOUND_BUTTON);
            ui_dirty = 1;
        }
        return;
    }
    if (row >= TECH_BACK_ROW && col >= TECH_BACK_COL && col < TECH_BACK_COL + TECH_BACK_W) {
        close_tech();
        return;
    }
    int node = techview_node_at(&tech_view, (tech_scroll_x + x) >> 3, (tech_scroll_y + y) >> 3, NULL);
    if (node != tech_sel) fx_ui_sound(FX_SOUND_BUTTON);
    tech_sel = node;
    if (node >= 0) tech_focus(node);
    ui_dirty = 1;
}

/* The tech tree: drag to move it, tap a node to see what it needs and the
 * button to research it; or the cross to go from node to node and A. */
static void tech_input(u32 down, u32 held, u32 rep) {
    if (down & (KEY_B | KEY_START)) { close_tech(); return; }
    int dir = rep & KEY_RIGHT ? 0 : rep & KEY_UP ? 1 : rep & KEY_LEFT ? 2 : rep & KEY_DOWN ? 3 : -1;
    if (dir >= 0) {
        int next = tech_sel < 0 ? 0 : techview_next(&tech_view, tech_sel, dir);
        if (next != tech_sel) fx_ui_sound(FX_SOUND_BUTTON);
        tech_sel = next;
        tech_focus(tech_sel);
        ui_dirty = 1;
    }
    if ((down & KEY_A) && tech_sel >= 0 && box_shown && box_info.button >= 0) {
        if (box_info.button) tech_research();
        else fx_ui_sound(FX_SOUND_BUTTON);
    }
    if (held & KEY_TOUCH) {
        touchPosition touch;
        touchRead(&touch);
        if (down & KEY_TOUCH) {
            tech_touch = 1;
            tech_drag = 0;
            touch_x0 = touch.px;
            touch_y0 = touch.py;
            scroll_x0 = tech_scroll_x;
            scroll_y0 = tech_scroll_y;
        }
        if (!tech_touch) return;
        touch_last_x = touch.px;
        touch_last_y = touch.py;
        int mx = touch.px - touch_x0, my = touch.py - touch_y0;
        if (!tech_drag && mx * mx + my * my > 6 * 6) tech_drag = 1;
        if (tech_drag) {
            int sx = scroll_x0 - mx, sy = scroll_y0 - my;
            tech_clamp(&sx, &sy);
            tech_scroll_x = tech_target_x = sx;
            tech_scroll_y = tech_target_y = sy;
        }
    } else if (tech_touch) {
        tech_touch = 0;
        if (tech_drag) {
            /* settle on whole cells, where the info box can be drawn */
            tech_drag = 0;
            tech_target_x = (tech_scroll_x + 4) & ~7;
            tech_target_y = (tech_scroll_y + 4) & ~7;
            tech_clamp(&tech_target_x, &tech_target_y);
        } else {
            tech_tap(touch_last_x, touch_last_y);
        }
    }
}

static void center_camera(void) {
    cam_x = cur_x * TILE_PX + 8 - SCREEN_W / 2;
    cam_y = cur_y * TILE_PX + 8 - MAP_H / 2;
}

static int ship_x = -1, ship_y;   /* where the stylus sent the ship (game on the touch screen) */

static void center_cursor(void) {
    cur_x = world.core_x + 2;
    cur_y = world.core_y;
    ship_x = -1;
    center_camera();
}

/* Going into a game: making or loading a map takes a moment, and the
 * first frames of a new view fill the tiles and slots of the whole screen
 * (and the minimap shows the old map for a while): it looked broken. So
 * the screens fade to black first, the work is done in the dark, the new
 * view is drawn for a few frames still dark, and then it fades in.
 * The music fades out with the screens and then plays silence for a whole
 * buffer of maxmod's stream: it is filled by hand each frame, so while the
 * game is busy maxmod plays the buffer over and over (closing the stream
 * and opening it again instead left the DSi with a black screen). */
static volatile u32 heartbeat;   /* frames counted, for the watchdog (main) */
#define LOAD_FADE 8
#define LOAD_HUSH 20   /* frames: more than STREAM_LEN (0.3 s) of silence */
static int dark_frames;   /* frames still dark while the new view is drawn */
static int fade_in;       /* frames of fading in left (16 = black) */

static void load_begin(void) {
    int music = app_state == ST_GAME ? MUSIC_GAME : MUSIC_MENU;
    for (int f = 1; f <= LOAD_FADE + LOAD_HUSH; f++) {
        swiWaitForVBlank();
        heartbeat++;
        int k = f < LOAD_FADE ? f : LOAD_FADE;
        setBrightness(3, -16 * k / LOAD_FADE);
        music_duck(256 - 256 * k / LOAD_FADE);
        if (f == LOAD_FADE) {
            music_cut();            /* a game starts quiet */
            music = MUSIC_GAME;
        }
        music_update(music);
    }
}

static void load_done(void) {
    /* the whole minimap at once (it is refreshed a few rows a frame) */
    for (int i = 0; i < 32; i++) update_minimap();
    dark_frames = 3;
    fade_in = 16;
}

static void new_game(void) {
    seed = seed * 1664525u + 1013904223u;   /* a different map each time */
    world_generate(&world, seed);
    fx_clear();
    logic_reset_runtime(&world);
    saved_wave = world.wave;   /* the old save stays until the first autosave */
    center_cursor();
    message = "Nueva partida";
    sim_paused = 0;
    ui_dirty = 1;
}

/* a free game in SAVE_PATH, each sector in its own file */
static const char *save_path(int sector_id) {
    static char path[32];
    if (!sector_id) return SAVE_PATH;
    snprintf(path, sizeof(path), "mindustry-dsi-s%d.sav", sector_id);
    return path;
}

/* the research and captures of a sector game go to the campaign */
static void store_campaign(void) {
    if (!world.sector.id) return;
    campaign_store(&campaign, &world);
    if (storage_ok) campaign_write(&campaign, CAMPAIGN_PATH);
}

static SaveResult save_game(void) {
    store_campaign();
    if (!storage_ok) return SAVE_IO_ERROR;
    music_fill();   /* the music goes on while the card is written */
    SaveResult r = save_write(&world, save_path(world.sector.id));
    if (r == SAVE_OK) saved_wave = world.wave;
    return r;
}

static SaveResult load_game(void) {
    if (!storage_ok) return SAVE_NO_FILE;
    while (save_step(SIZE_MAX, NULL)) {}   /* an autosave under way ends first */
    SaveResult r = save_read(&world, save_path(world.sector.id));
    if (r == SAVE_OK) {
        campaign_apply(&campaign, &world);
        fx_clear();
        logic_reset_runtime(&world);
        saved_wave = world.wave;
        center_cursor();
        /* belts and drills show their new frame at once */
        conveyor_frame = drill_frame = -1;
    }
    return r;
}



/* ------------------------------------------------------------------ */
/* Settings (the original's settings dialog), kept on the card         */
/* ------------------------------------------------------------------ */

#define SETTINGS_PATH "mindustry-dsi.cfg"

static const char *const speed_labels[3] = { "Lenta", "Normal", "Rapida" };

static void apply_settings(void) {
    fx_set_volume(opt.sfx_volume);
    music_set_volume(opt.music_volume);
    static const u8 delay[3] = { 20, 15, 10 }, repeat[3] = { 8, 5, 3 };
    keysSetRepeat(delay[opt.cursor_speed], repeat[opt.cursor_speed]);
}

static void load_settings(void) {
    if (!storage_ok) return;
    FILE *f = fopen(SETTINGS_PATH, "r");
    if (!f) return;
    char key[32];
    int value;
    while (fscanf(f, " %31[^=]=%d", key, &value) == 2) {
        if (!strcmp(key, "sfx") && value >= 0 && value <= 100) opt.sfx_volume = value / 10 * 10;
        else if (!strcmp(key, "music") && value >= 0 && value <= 100) opt.music_volume = value / 10 * 10;
        else if (!strcmp(key, "autosave")) opt.autosave = value != 0;
        else if (!strcmp(key, "swap")) opt.swap_screens = value != 0;
        else if (!strcmp(key, "fps")) opt.show_fps = value != 0;
        else if (!strcmp(key, "cursor") && value >= 0 && value < 3) opt.cursor_speed = value;
    }
    fclose(f);
}

static int save_settings(void) {
    if (!storage_ok) return 0;
    FILE *f = fopen(SETTINGS_PATH, "w");
    if (!f) return 0;
    fprintf(f, "sfx=%d\nmusic=%d\nautosave=%d\nswap=%d\nfps=%d\ncursor=%d\n", opt.sfx_volume, opt.music_volume,
            opt.autosave, opt.swap_screens, opt.show_fps, opt.cursor_speed);
    return fclose(f) == 0;
}

/* The world goes on the touch screen only while playing with that
 * option on; menus always use the touch screen. */
static int screens_swapped(void) {
    return app_state == ST_GAME && opt.swap_screens && !paused && !tech_open && !logic_view.open && !info_open;
}

static void apply_screens(void) {
    static int swapped = -1;
    int s = screens_swapped();
    if (s == swapped) return;
    swapped = s;
    if (s) lcdMainOnBottom();
    else lcdMainOnTop();
}

/* ------------------------------------------------------------------ */
/* Title menu, options and about                                       */
/* ------------------------------------------------------------------ */

enum { TITLE_CONTINUE, TITLE_NEW, TITLE_CAMPAIGN, TITLE_OPTIONS, TITLE_ABOUT, TITLE_QUIT, TITLE_COUNT };
static const char *const title_items[TITLE_COUNT] = {
    "Continuar", "Partida libre", "Campana", "Opciones", "Acerca de", "Salir"
};
#define TITLE_ROW 4            /* buttons: 2 rows each, one row apart */
#define TITLE_COL 5
#define TITLE_W   22
static int title_sel;

enum { OPT_SFX, OPT_MUSIC, OPT_AUTOSAVE, OPT_SWAP, OPT_FPS, OPT_CURSOR, OPT_RESET, OPT_BACK, OPT_COUNT };
#define OPT_ROW 3
static int opt_sel, options_from_pause;
static const char *options_message = "";

static void draw_title_layer(void) {
    for (int i = 0; i < TITLE_COUNT; i++) {
        int row = TITLE_ROW + i * 3;
        for (int r = row; r < row + 2; r++)
            for (int c = TITLE_COL; c < TITLE_COL + TITLE_W; c++) map_sub[r * 32 + c] = SUB_STRIP(STRIP_BUTTON);
        sub_icon(TITLE_COL + 1, row, GFX_MENU_ICON + i * 2 + (i == title_sel));
    }
}

static void draw_title(void) {
    char buf[40];
    line(0, "");
    line(1, "         MINDUSTRY DSi");
    line(2, "");
    for (int i = 0; i < TITLE_COUNT; i++) {
        int row = TITLE_ROW + i * 3;
        const char *label = title_items[i];
        if (i == TITLE_CONTINUE && !has_game) label = "Continuar (no hay)";
        snprintf(buf, sizeof(buf), "%c%s", i == title_sel ? '>' : ' ', label);
        cell(row, TITLE_COL + 3, TITLE_W - 3, buf);
        cell(row + 1, TITLE_COL + 3, TITLE_W - 3, "");
    }
    snprintf(buf, sizeof(buf), " %s", message);
    line(22, buf);
    line(23, " pre-alfa - port de Mindustry");
}

static void opt_value(int i, char *buf, int n) {
    switch (i) {
        case OPT_SFX:      snprintf(buf, (size_t)n, "%d%%", opt.sfx_volume); break;
        case OPT_MUSIC:    snprintf(buf, (size_t)n, "%d%%", opt.music_volume); break;
        case OPT_AUTOSAVE: snprintf(buf, (size_t)n, "%s", opt.autosave ? "Si" : "No"); break;
        case OPT_SWAP:     snprintf(buf, (size_t)n, "%s", opt.swap_screens ? "Si" : "No"); break;
        case OPT_FPS:      snprintf(buf, (size_t)n, "%s", opt.show_fps ? "Si" : "No"); break;
        case OPT_CURSOR:   snprintf(buf, (size_t)n, "%s", speed_labels[opt.cursor_speed]); break;
        default:           buf[0] = 0; break;
    }
}

static void draw_options_layer(void) {
    for (int i = 0; i < OPT_COUNT; i++) {
        int row = OPT_ROW + i * 2;
        for (int c = 1; c < 31; c++)
            map_sub[row * 32 + c] = i == opt_sel ? SUB_STRIP(STRIP_BUTTON) : SUB_TILE(GFX_BAR, 0);
    }
}

static void draw_options(void) {
    static const char *const names[OPT_COUNT] = {
        "Volumen efectos", "Volumen musica", "Autoguardado", "Juego en tactil", "Mostrar FPS", "Velocidad cursor",
        "Restablecer", "Volver"
    };
    char buf[40], value[16];
    line(0, " OPCIONES");
    line(1, "");
    line(2, "");
    for (int i = 0; i < OPT_COUNT; i++) {
        opt_value(i, value, sizeof(value));
        if (value[0]) snprintf(buf, sizeof(buf), " %-17s< %-7s>", names[i], value);
        else snprintf(buf, sizeof(buf), " %s", names[i]);
        cell(OPT_ROW + i * 2, 1, 30, buf);
        line(OPT_ROW + i * 2 + 1, "");
    }
    for (int r = OPT_ROW + OPT_COUNT * 2; r < 20; r++) line(r, "");
    snprintf(buf, sizeof(buf), " %s", options_message);
    line(20, buf);
    line(21, storage_ok ? " Se guardan en " SETTINGS_PATH : " Sin tarjeta SD: no se guardan");
    line(22, " Arriba/abajo, izq./der. o toca");
    line(23, " B: volver");
}

#ifndef MDSI_VERSION
#define MDSI_VERSION "dev"   /* the Makefile passes the git commit */
#endif

static void draw_about(void) {
    static const char *const text[24] = {
        " ACERCA DE",
        "",
        " Mindustry DSi (pre-alfa)",
        " Version " MDSI_VERSION ", mapas 256x256",
        " Port para Nintendo DSi de",
        " Mindustry, de Anuken y sus",
        " colaboradores:",
        " github.com/Anuken/Mindustry",
        "",
        " Reescrito en C con devkitARM,",
        " libnds y maxmod.",
        "",
        " Sprites, sonidos y tipografia",
        " son los del juego original.",
        "",
        " Software libre bajo la licencia",
        " GNU GPL v3, como el original.",
        "", "", "", "", "",
        "",
        " Toca o pulsa B para volver",
    };
    for (int r = 0; r < 24; r++) line(r, text[r]);
}

static void open_options(int from_pause) {
    app_state = ST_OPTIONS;
    options_from_pause = from_pause;
    opt_sel = 0;
    options_message = "";
    ui_dirty = 1;
}

static void close_options(void) {
    options_message = "";
    if (storage_ok && !save_settings()) message = "No se pudieron guardar las opciones";
    app_state = options_from_pause ? ST_GAME : ST_TITLE;   /* the pause menu stays open */
    ui_dirty = 1;
}

static void change_option(int i, int step) {
    switch (i) {
        case OPT_SFX:
            opt.sfx_volume += step * 10;
            opt.sfx_volume = opt.sfx_volume < 0 ? 0 : opt.sfx_volume > 100 ? 100 : opt.sfx_volume;
            break;
        case OPT_MUSIC:
            opt.music_volume += step * 10;
            opt.music_volume = opt.music_volume < 0 ? 0 : opt.music_volume > 100 ? 100 : opt.music_volume;
            break;
        case OPT_AUTOSAVE: opt.autosave ^= 1; break;
        case OPT_SWAP:     opt.swap_screens ^= 1; break;
        case OPT_FPS:      opt.show_fps ^= 1; break;
        case OPT_CURSOR:   opt.cursor_speed = (opt.cursor_speed + 3 + step) % 3; break;
        case OPT_RESET:
            opt = default_options;
            options_message = "Valores por defecto";
            break;
        case OPT_BACK:
            close_options();
            break;
    }
    apply_settings();
    fx_ui_sound(FX_SOUND_BUTTON);   /* also lets the player hear the volume */
    ui_dirty = 1;
}

static void options_input(u32 down, u32 rep) {
    if (down & (KEY_B | KEY_START)) { fx_ui_sound(FX_SOUND_BUTTON); close_options(); return; }
    if (rep & KEY_UP)   { opt_sel = (opt_sel + OPT_COUNT - 1) % OPT_COUNT; ui_dirty = 1; }
    if (rep & KEY_DOWN) { opt_sel = (opt_sel + 1) % OPT_COUNT; ui_dirty = 1; }
    if (rep & KEY_LEFT)  change_option(opt_sel, -1);
    if (rep & KEY_RIGHT) change_option(opt_sel, 1);
    if (down & KEY_A) change_option(opt_sel, 1);
    if (down & KEY_TOUCH) {
        touchPosition touch;
        touchRead(&touch);
        int row = touch.py / 8, i = (row - OPT_ROW) / 2;
        if (row < OPT_ROW || i >= OPT_COUNT || (row - OPT_ROW) % 2) return;
        opt_sel = i;
        /* "<" and the left of the value lower it; the rest raises it */
        int col = touch.px / 8;
        change_option(i, col >= 19 && col < 24 ? -1 : 1);
    }
}

static void run_mark(int on);
static int quitting;   /* the title's "Salir": a wanted exit */

static void enter_game(void) {
    run_mark(1);
    app_state = ST_GAME;
    has_game = 1;
    paused = tech_open = info_open = 0;
    ui_dirty = 1;
}

/* ------------------------------------------------------------------ */
/* The campaign: the sectors of Serpulo (the original's planet dialog) */
/* ------------------------------------------------------------------ */

#define SECTOR_ROW 3   /* each sector: 2 rows, one row apart */
static int sector_sel;

/* The planet on the top screen (planetview.c). While the sector list is
 * open the world is not drawn: BG0 shows the planet over the whole screen,
 * drawn in software into the block set past its first 64 gfx (the rest of
 * the fixed block gfx and the virtual gfx' slots, put back on leaving), in
 * an extended palette of its own (one of the drills' item palettes, put
 * back too); BG1-BG3 are hidden. The icons and the chosen sector's name are
 * sprites in the logo's VRAM. */
#define PLANET_TILE0 256    /* in the block set: past gfx 64 */
#define PLANET_PAL 1        /* the extended palette it borrows */
#define PLANET_TILES (PLANET_VIEW_W / 8 * (PLANET_VIEW_H / 8))
_Static_assert(PLANET_TILE0 + PLANET_TILES <= 1024, "the planet does not fit in the block set");
_Static_assert(PLANET_TILE0 <= GFX_FLOOR_SET * 4, "the planet would cover the fixed block gfx it keeps");
static int planet_turn, planet_tilt, planet_turn_to, planet_tilt_to, planet_zoom = PLANET_ZOOM_DEFAULT;
static int planet_dirty, planet_pending;
static uint32_t planet_time;
/* allocated on the first visit (as static data they would not fit in the
 * DS's RAM beside the rest); NULL: no memory, the planet is not drawn */
#define PLANET_FB_SIZE (PLANET_VIEW_W * PLANET_VIEW_H)
static u8 *planet_fb, *planet_tile_buf;
static uint8_t planet_open[SECTOR_COUNT];

static void planet_view(PlanetView *v) {
    for (int s = 0; s < SECTOR_COUNT; s++) planet_open[s] = (uint8_t)campaign_sector_open(&campaign, (SectorId)s);
    v->turn = planet_turn;
    v->tilt = planet_tilt;
    v->zoom = planet_zoom;
    v->time = planet_time;
    v->selected = sector_sel;
    v->captured = campaign.captured;
    v->open = planet_open;
}

static void planet_aim(void) {
    planet_target(sector_sel, &planet_turn_to, &planet_tilt_to);
    if (planet_tilt_to > PLANET_TURN / 2) planet_tilt_to -= PLANET_TURN;   /* signed tilt */
    planet_dirty = 1;
}

/* one of BG0's extended palettes (VRAM E is the CPU's while it is written) */
static void set_ext_palette(int n, const u16 *p) {
    vramSetBankE(VRAM_E_LCD);
    dma_copy_ram(p, VRAM_E_EXT_PALETTE[0][n], 256 * 2);
    vramSetBankE(VRAM_E_BG_EXT_PALETTE);
}

static void planet_enter(void) {
    static int ready;
    if (!ready) {
        ready = 1;
        planet_fb = malloc(PLANET_FB_SIZE);
        planet_tile_buf = memalign(32, PLANET_FB_SIZE);
        if (!planet_fb || !planet_tile_buf || !planet_init(pal)) {
            free(planet_fb);
            free(planet_tile_buf);
            planet_fb = planet_tile_buf = NULL;
        }
    }
    set_ext_palette(PLANET_PAL, planet_palette);
    for (int row = 0; row < 24; row++)
        for (int col = 0; col < 32; col++)
            map_block[map_index(col, row)] = (u16)(GFX_PAL(PLANET_PAL) | (PLANET_TILE0 + row * 32 + col));
    bgSetScroll(bg_block, 0, 0);
    bgHide(bg_floor);
    bgHide(bg_decal);
    bgHide(bg_ui);
    planet_aim();
    planet_turn = planet_turn_to;
    planet_tilt = planet_tilt_to;
    /* the sun rises over the chosen sector */
    planet_time = planet_morning(planet_turn);
    planet_pending = 0;
}

static void planet_leave(void) {
    /* the fixed block gfx and the item palette under the planet, back */
    vram_copy(bg_tiles + PLANET_TILE0 * 32, tiles + PLANET_TILE0 / 4 * GFX_BYTES,
              (GFX_FLOOR_SET - PLANET_TILE0 / 4) * GFX_BYTES);
    static u16 ext[256];
    gfx_ext_palette_main(ext, PLANET_PAL);
    set_ext_palette(PLANET_PAL, ext);
    /* the virtual gfx in their slots are gone; the animations go in again */
    memset(virt_slot, 0, sizeof(virt_slot));
    memset(slot_key, 0, sizeof(slot_key));
    memset(wall_hash, 0, sizeof(wall_hash));
    memset(slot_stamp, 0, sizeof(slot_stamp));
    edges_forget();
    conveyor_frame = ticonveyor_frame = drill_frame = -1;
    bgShow(bg_floor);
    bgShow(bg_decal);
    bgShow(bg_ui);
}

/* in vblank: the last frame drawn goes to VRAM */
static void planet_vblank(void) {
    if (!planet_pending) return;
    dmaCopy(planet_tile_buf, bg_tiles + PLANET_TILE0 * 32, PLANET_FB_SIZE);
    planet_pending = 0;
}

/* turns the planet toward the chosen sector (L/R turn it by hand, X/Y
 * zoom) and draws it when it moved, and every few frames for the sun, the
 * clouds and the pulses. `frames`: the vblanks since the last call, so the
 * planet turns at the same speed when a frame takes longer to draw. */
static void planet_update(u32 held, u32 down, int frames) {
    uint32_t before = planet_time;
    planet_time += (uint32_t)frames;
    if (held & (KEY_L | KEY_R)) {
        int d = (held & KEY_L ? -48 : 48) * planet_zoom_radius[PLANET_ZOOM_DEFAULT] / planet_zoom_radius[planet_zoom];
        planet_turn = (planet_turn + d * frames) & (PLANET_TURN - 1);
        planet_turn_to = planet_turn;
        planet_dirty = 1;
    }
    if ((down & KEY_X) && planet_zoom < PLANET_ZOOMS - 1) { planet_zoom++; planet_dirty = 1; }
    if ((down & KEY_Y) && planet_zoom > 0) { planet_zoom--; planet_dirty = 1; }
    for (int f = 0; f < frames; f++) {
        int dt = ((planet_turn_to - planet_turn + PLANET_TURN / 2) & (PLANET_TURN - 1)) - PLANET_TURN / 2;
        int dl = planet_tilt_to - planet_tilt;
        if (!dt && !dl) break;
        planet_turn = (planet_turn + (dt / 6 ? dt / 6 : dt)) & (PLANET_TURN - 1);
        planet_tilt += dl / 6 ? dl / 6 : dl;
        planet_dirty = 1;
    }
    if (planet_time / 4 != before / 4) planet_dirty = 1;
    if (!planet_dirty || planet_pending || !planet_fb) return;
    PlanetView v;
    planet_view(&v);
    planet_render(planet_fb, &v);
    planet_to_tiles(planet_fb, planet_tile_buf);
    DC_FlushRange(planet_tile_buf, PLANET_FB_SIZE);
    planet_pending = 1;
    planet_dirty = 0;
}

/* The sprites over the planet: icons in vram_logo[3] (one 16x16 each: the
 * sectors', the lock, then the chosen one's, pulsing), the chosen sector's
 * name in vram_logo[0..2] (three 64x32, the top 16 rows). */
#define ICON_SLOT(k) (vram_logo[3] + (k) * 128)
#define ICON_PULSING PLANET_ICONS
static int label_shown = -1, pulse_shown = -1;

static void planet_sprites_load(void) {
    static u8 px[256], tiled[256];
    for (int k = 0; k < PLANET_ICONS; k++) {
        planet_icon(k, 0, px);
        planet_sprite_tiles(px, 16, 16, tiled);
        vram_copy(ICON_SLOT(k), tiled, 256);
    }
    label_shown = pulse_shown = -1;
}

static void planet_sprites(void) {
    PlanetView v;
    planet_view(&v);
    PlanetMark marks[SECTOR_COUNT];
    int n = planet_marks(&v, marks);
    static u8 px[PLANET_LABEL_W * PLANET_LABEL_H], part[64 * 32], tiled[64 * 32];
    static int label_w;
    if (label_shown != sector_sel) {
        label_w = planet_label(sector_defs[sector_sel].label, px);
        for (int j = 0; j < 3; j++) {
            memset(part, 0, sizeof(part));
            for (int y = 0; y < PLANET_LABEL_H; y++) memcpy(part + y * 64, px + y * PLANET_LABEL_W + j * 64, 64);
            planet_sprite_tiles(part, 64, 32, tiled);
            vram_copy(vram_logo[j], tiled, sizeof(tiled));
        }
        label_shown = sector_sel;
    }
    for (int m = 0; m < n && sprite_id < 124; m++) {
        int slot = marks[m].icon;
        if (marks[m].selected) {
            /* white to Pal.accent and back */
            int step = planet_icon_pulse(planet_time) / 32, key = step * PLANET_ICONS + marks[m].icon;
            if (key != pulse_shown) {
                static u8 icon[256], icon_tiled[256];
                planet_icon(marks[m].icon, step * 32, icon);
                planet_sprite_tiles(icon, 16, 16, icon_tiled);
                vram_copy(ICON_SLOT(ICON_PULSING), icon_tiled, 256);
                pulse_shown = key;
            }
            slot = ICON_PULSING;
            /* the name over it, in the screen */
            int lx = marks[m].x - label_w / 2, ly = marks[m].y - 8 - 4 - PLANET_LABEL_H;
            if (lx < 2) lx = 2;
            if (lx + label_w > PLANET_VIEW_W - 2) lx = PLANET_VIEW_W - 2 - label_w;
            if (ly < 2) ly = marks[m].y + 8 + 4;
            for (int j = 0; j * 64 < label_w; j++)
                oamSet(&oamMain, sprite_id++, lx + j * 64, ly, 0, 0, SpriteSize_64x32, SpriteColorFormat_256Color,
                       vram_logo[j], -1, false, false, false, false, false);
        }
        oamSet(&oamMain, sprite_id++, marks[m].x - 8, marks[m].y - 8, 0, 0, SpriteSize_16x16,
               SpriteColorFormat_256Color, ICON_SLOT(slot), -1, false, false, false, false, false);
    }
}

static void open_sectors(void) {
    app_state = ST_SECTORS;
    sector_sel = 0;
    /* the last sector that can be played */
    for (int s = 0; s < SECTOR_COUNT; s++)
        if (campaign_sector_open(&campaign, (SectorId)s) && !campaign.captured[s]) { sector_sel = s; break; }
    message = "";
    ui_dirty = 1;
}

static void draw_sectors_layer(void) {
    for (int s = 0; s < SECTOR_COUNT; s++) {
        int row = SECTOR_ROW + s * 3;
        for (int r = row; r < row + 2; r++)
            for (int c = 1; c < 31; c++)
                map_sub[r * 32 + c] = s == sector_sel ? SUB_STRIP(STRIP_BUTTON) : SUB_TILE(GFX_BAR, 0);
    }
}

static void draw_sectors(void) {
    char buf[40], why[40];
    line(0, " CAMPANA - SERPULO");
    line(1, "");
    line(2, "");
    for (int s = 0; s < SECTOR_COUNT; s++) {
        int row = SECTOR_ROW + s * 3, open = campaign_sector_open(&campaign, (SectorId)s);
        const char *state = campaign.captured[s] ? "Capturado" : open ? "Disponible" : "Bloqueado";
        snprintf(buf, sizeof(buf), "%c%-18s%11s", s == sector_sel ? '>' : ' ', sector_defs[s].label, state);
        cell(row, 1, 30, buf);
        if (open) snprintf(why, sizeof(why), "Sobrevive %d oleadas", sector_maps[s].capture_wave);
        else campaign_sector_missing(&campaign, (SectorId)s, why, sizeof(why));
        snprintf(buf, sizeof(buf), "  %s", why);
        cell(row + 1, 1, 30, buf);
        line(row + 2, "");
    }
    for (int r = SECTOR_ROW + SECTOR_COUNT * 3; r < 20; r++) line(r, "");
    line(20, " Investigacion comun a todos");
    snprintf(buf, sizeof(buf), " %s", message);
    line(21, buf);
    line(22, " A: jugar  B: volver");
    line(23, " L/R: girar  X/Y: zoom");
}

/* plays sector s: its game in memory or on the card, or a new one */
static void play_sector(int s) {
    if (!campaign_sector_open(&campaign, (SectorId)s)) {
        static char why[40];
        campaign_sector_missing(&campaign, (SectorId)s, why, sizeof(why));
        message = why;
        return;
    }
    load_begin();
    if (!(has_game && world.sector.id == s + 1 && !world.game_over)) {
        /* the game in memory is kept on the card before it is replaced */
        if (has_game && !world.game_over && storage_ok) save_game();
        world.sector.id = (uint8_t)(s + 1);
        SaveResult r = load_game();
        if (r != SAVE_OK || world.sector.id != s + 1 || world.game_over) {
            sector_start(&world, &campaign, (SectorId)s);
            fx_clear();
            logic_reset_runtime(&world);
            saved_wave = world.wave;
            center_cursor();
            message = sector_defs[s].label;
        } else {
            message = "Sector cargado";
        }
    }
    sim_paused = 0;
    enter_game();
    load_done();
}

static void sectors_input(u32 down, u32 rep) {
    int choose = -1;
    int before = sector_sel;
    if (rep & KEY_UP)   { sector_sel = (sector_sel + SECTOR_COUNT - 1) % SECTOR_COUNT; ui_dirty = 1; }
    if (rep & KEY_DOWN) { sector_sel = (sector_sel + 1) % SECTOR_COUNT; ui_dirty = 1; }
    if (down & KEY_A) choose = sector_sel;
    if (down & KEY_TOUCH) {
        touchPosition touch;
        touchRead(&touch);
        int row = touch.py / 8, i = (row - SECTOR_ROW) / 3;
        if (row >= SECTOR_ROW && i < SECTOR_COUNT && (row - SECTOR_ROW) % 3 < 2) choose = sector_sel = i;
    }
    if (sector_sel != before) planet_aim();
    if (down & KEY_B) {
        fx_ui_sound(FX_SOUND_BUTTON);
        app_state = ST_TITLE;
        message = "";
        ui_dirty = 1;
        return;
    }
    if (choose < 0) return;
    fx_ui_sound(FX_SOUND_BUTTON);
    ui_dirty = 1;
    play_sector(choose);
}

/* The processor / message editor (logicview.c): the buttons, D-pad with
 * repeat, and the touched text cell. The game waits while it is open. */
static void logic_input(u32 down, u32 rep) {
    int keys = 0;
    if (down & KEY_A) keys |= LV_KEY_A;
    if (down & KEY_B) keys |= LV_KEY_B;
    if (down & KEY_X) keys |= LV_KEY_X;
    if (rep & KEY_Y) keys |= LV_KEY_Y;
    if (down & KEY_L) keys |= LV_KEY_L;
    if (down & KEY_R) keys |= LV_KEY_R;
    if (down & KEY_START) keys |= LV_KEY_START;
    if (rep & KEY_UP) keys |= LV_KEY_UP;
    if (rep & KEY_DOWN) keys |= LV_KEY_DOWN;
    if (rep & KEY_LEFT) keys |= LV_KEY_LEFT;
    if (rep & KEY_RIGHT) keys |= LV_KEY_RIGHT;
    int col = 0, row = 0;
    if (down & KEY_TOUCH) {
        touchPosition touch;
        touchRead(&touch);
        keys |= LV_KEY_TOUCH;
        col = touch.px / 8;
        row = touch.py / 8;
    }
    if (!keys) return;
    if (keys & ~(LV_KEY_UP | LV_KEY_DOWN | LV_KEY_LEFT | LV_KEY_RIGHT)) fx_ui_sound(FX_SOUND_BUTTON);
    if (!logicview_input(&logic_view, &world, keys, col, row)) message = "Editor cerrado";
    ui_dirty = 1;
}

/* returns 0 to quit */
static int title_input(u32 down, u32 rep) {
    int choose = -1;
    if (rep & KEY_UP)   { title_sel = (title_sel + TITLE_COUNT - 1) % TITLE_COUNT; ui_dirty = 1; }
    if (rep & KEY_DOWN) { title_sel = (title_sel + 1) % TITLE_COUNT; ui_dirty = 1; }
    if (down & KEY_A) choose = title_sel;
    if (down & KEY_TOUCH) {
        touchPosition touch;
        touchRead(&touch);
        int row = (touch.py + 4) / 8, col = touch.px / 8, i = (row - TITLE_ROW) / 3;   /* layer is 4 px up */
        if (row >= TITLE_ROW && i < TITLE_COUNT && (row - TITLE_ROW) % 3 < 2 && col >= TITLE_COL &&
            col < TITLE_COL + TITLE_W)
            choose = title_sel = i;
    }
    if (choose < 0) return 1;
    fx_ui_sound(FX_SOUND_BUTTON);
    ui_dirty = 1;
    switch (choose) {
        case TITLE_CONTINUE:
            if (has_game) {
                load_begin();
                enter_game();
                load_done();
            } else {
                message = "No hay partida: empieza una nueva";
            }
            break;
        case TITLE_NEW:
            load_begin();
            new_game();
            enter_game();
            load_done();
            break;
        case TITLE_CAMPAIGN:
            open_sectors();
            break;
        case TITLE_OPTIONS:
            open_options(0);
            break;
        case TITLE_ABOUT:
            app_state = ST_ABOUT;
            break;
        case TITLE_QUIT:
            while (save_step(SIZE_MAX, NULL)) {}   /* an autosave under way ends first */
            quitting = 1;
            run_mark(0);
            return 0;
    }
    return 1;
}

/* back to the title menu, saving the game first */
static void quit_to_title(void) {
    if (storage_ok && !world.game_over && save_game() != SAVE_OK) {
        message = "No se pudo guardar; no salgo";
        return;
    }
    if (world.game_over) has_game = 0;
    run_mark(0);
    paused = tech_open = info_open = 0;
    app_state = ST_TITLE;
    title_sel = has_game ? TITLE_CONTINUE : TITLE_NEW;
    message = storage_ok && has_game ? "Partida guardada" : "";
    ui_dirty = 1;
}

static int pause_input(u32 down, u32 rep) {
    int choose = -1;
    if (rep & KEY_UP)   { pause_sel = (pause_sel + PAUSE_COUNT - 1) % PAUSE_COUNT; ui_dirty = 1; }
    if (rep & KEY_DOWN) { pause_sel = (pause_sel + 1) % PAUSE_COUNT; ui_dirty = 1; }
    if (down & KEY_A) choose = pause_sel;
    if (down & (KEY_START | KEY_B)) choose = PAUSE_RESUME;
    if (down & KEY_TOUCH) {
        touchPosition touch;
        touchRead(&touch);
        int row = touch.py / 8, i = (row - PAUSE_ROW) / 2;
        if (row >= PAUSE_ROW && i < PAUSE_COUNT) choose = pause_sel = i;
    }
    ui_dirty |= choose >= 0;
    if (choose >= 0) fx_ui_sound(FX_SOUND_BUTTON);
    switch (choose) {
        case PAUSE_RESUME:
            paused = 0;
            break;
        case PAUSE_TECH:
            paused = 0;
            open_tech();
            break;
        case PAUSE_WAVE:
            if (!world.game_over) {
                world_next_wave(&world);
                message = "Oleada llamada";
                paused = 0;
            }
            break;
        case PAUSE_SAVE:
            message = save_result_text(save_game());
            break;
        case PAUSE_LOAD: {
            SaveResult r = load_game();
            message = r == SAVE_OK ? "Partida cargada" : save_result_text(r);
            if (r == SAVE_OK) paused = 0;
            break;
        }
        case PAUSE_OPTIONS:
            open_options(1);
            break;
        case PAUSE_QUIT:
            quit_to_title();
            break;
    }
    return 1;
}


static int touching_minimap;   /* the stylus went down on the minimap and is still there */
static int touching_world;     /* the same, on the world (game on the touch screen) */

/* The HUD's buttons (both screens): the menu, pause, the tech tree, and the
 * game to the other screen. */
static void hud_button(int icon) {
    switch (icon) {
        case HUD_ICON_MENU:
            paused = 1;
            pause_sel = PAUSE_RESUME;
            message = "";
            break;
        case HUD_ICON_PAUSE:
            sim_paused = !sim_paused;
            break;
        case HUD_ICON_TREE:
            open_tech();
            break;
        case HUD_ICON_SWAP:
            opt.swap_screens ^= 1;
            save_settings();
            message = opt.swap_screens ? "Lapiz: mover la nave" : "";
            break;
        case HUD_ICON_ROTATE:
            rotation = (rotation + 3) & 3;   /* clockwise, like R */
            break;
        case HUD_ICON_UNDO:
            undo_plan();
            break;
        case HUD_ICON_CANCEL:
            cancel_plans();
            break;
        case HUD_ICON_INFO:
            open_info(build_menu[selected]);
            break;
    }
    fx_ui_sound(FX_SOUND_BUTTON);
    ui_dirty = 1;
}

/* Game on the touch screen: the stylus only moves the ship (and mines the
 * ore it is sent to); the +Control Pad and A/B build. The buttons over the
 * corner: the menu, pause, and the game back to the top screen. */
static void world_touch(u32 down, u32 held) {
    if (!(held & KEY_TOUCH)) { touching_world = 0; return; }
    touchPosition touch;
    touchRead(&touch);
    if (down & KEY_TOUCH) {
        int b = touch.px / 16;
        if (touch.py >= TOUCH_BTN_ROW * 8 && touch.py < TOUCH_BTN_ROW * 8 + 16 && b < TOUCH_BTNS) {
            hud_button(touch_btn_icon[b]);
            return;
        }
        touching_world = touch.py < MAP_H;
    }
    if (!touching_world) return;
    int py = touch.py >= MAP_H ? MAP_H - 1 : touch.py;
    ship_x = (cam_x + touch.px) / TILE_PX;
    ship_y = (cam_y + py) / TILE_PX;
}

/* Stylus on the bottom screen: the minimap moves the cursor (and the ship
 * and the camera) there; the panel chooses a block or rotates; the button
 * opens the tech tree. */
static void handle_touch(u32 down, u32 held) {
    if (screens_swapped()) { world_touch(down, held); return; }
    if (!(held & KEY_TOUCH)) { touching_minimap = 0; return; }
    touchPosition touch;
    touchRead(&touch);
    int px = touch.px - MINI_COL * 8, py = touch.py - MINI_ROW * 8;
    int size = MINI_SIZE;
    if (down & KEY_TOUCH) touching_minimap = px >= 0 && py >= 0 && px < size && py < size;
    if (touching_minimap) {
        int mw = world_map_w(&world) / MINI_SCALE, mh = world_map_h(&world) / MINI_SCALE;
        px = px < 0 ? 0 : px >= mw ? mw - 1 : px;
        py = py < 0 ? 0 : py >= mh ? mh - 1 : py;
        cur_x = px * MINI_SCALE;
        cur_y = py * MINI_SCALE;
        center_camera();
        return;
    }
    if (!(down & KEY_TOUCH)) return;
    int col = touch.px / 8, row = touch.py / 8;
    /* the top-left buttons and the skip-wave button */
    if (row >= HUD_BAR_ROW && row < HUD_BAR_ROW + 2 && col < HUD_BAR_COLS) {
        hud_button(col < HUD_PAUSE_COL ? HUD_ICON_MENU : col < HUD_TREE_COL ? HUD_ICON_PAUSE
                   : col < HUD_SWAP_COL ? HUD_ICON_TREE : col < HUD_UNDO_COL ? HUD_ICON_SWAP : col < HUD_CANCEL_COL ? HUD_ICON_UNDO
                   : col < HUD_INFO_COL ? HUD_ICON_CANCEL : HUD_ICON_INFO);
        return;
    }
    if (row >= HUD_ROTATE_ROW && row < HUD_ROTATE_ROW + 2 && col >= HUD_ROTATE_COL && col < HUD_ROTATE_COL + 2) {
        if (block_defs[build_menu[selected]].rotatable) hud_button(HUD_ICON_ROTATE);
        return;
    }
    if (row >= HUD_INFO_ROW && row < HUD_INFO_ROW + HUD_INFO_H && col >= HUD_PANEL_COL) {
        /* the chosen block's information, with its description */
        fx_ui_sound(FX_SOUND_BUTTON);
        open_info(build_menu[selected]);
        return;
    }
    if (row >= HUD_SKIP_ROW && row < HUD_SKIP_ROW + 2 && col >= HUD_SKIP_COL && col < HUD_SKIP_COL + 2) {
        if (!world.game_over) {
            world_next_wave(&world);
            message = "Oleada adelantada";
        }
        fx_ui_sound(FX_SOUND_BUTTON);
        ui_dirty = 1;
        return;
    }
    /* the block panel: the categories, the blocks */
    if (col >= HUD_CAT_COL && col < HUD_CAT_COL + 4 && row >= HUD_CAT_ROW && row < HUD_CAT_ROW + 10) {
        int c = ((row - HUD_CAT_ROW) / 2) * 2 + (col - HUD_CAT_COL) / 2;
        if (c < CAT_COUNT) {
            select_category(c);
            fx_ui_sound(FX_SOUND_BUTTON);
            ui_dirty = 1;
        }
        return;
    }
    int c = col - ICON_COL, r = row - ICON_ROW;
    if (c < 0 || r < 0) return;
    c /= ICON_PITCH;
    r /= ICON_PITCH;
    if (c >= ICON_COLS || r >= ICON_ROWS) return;
    int i = category_block(current_category(), r * ICON_COLS + c);
    if (i < 0) return;
    select_block(i);
    fx_ui_sound(FX_SOUND_BUTTON);
}

/* returns 0 when the player wants to quit */
static int handle_input(void) {
    scanKeys();
    u32 down = keysDown(), held = keysHeld(), rep = keysDownRepeat();

    if (app_state == ST_TITLE) return title_input(down, rep);
    if (app_state == ST_OPTIONS) { options_input(down, rep); return 1; }
    if (app_state == ST_SECTORS) { sectors_input(down, rep); return 1; }
    if (app_state == ST_ABOUT) {
        if (down & (KEY_A | KEY_B | KEY_START | KEY_TOUCH)) {
            app_state = ST_TITLE;
            fx_ui_sound(FX_SOUND_BUTTON);
            ui_dirty = 1;
        }
        return 1;
    }
    if (paused) return pause_input(down, rep);
    if (tech_open) { tech_input(down, held, rep); return 1; }
    if (logic_view.open) { logic_input(down, rep); return 1; }
    if (info_open) { info_input(down, held, rep); return 1; }
    if (down & KEY_START) {
        paused = 1;
        pause_sel = PAUSE_RESUME;
        message = "";
        ui_dirty = 1;
        return 1;
    }
    if (world.game_over) {
        if ((down & KEY_A) && world.sector.id) {
            /* the research made in the lost game is kept (it is global) */
            int s = world.sector.id - 1;
            load_begin();
            store_campaign();
            sector_start(&world, &campaign, (SectorId)s);
            fx_clear();
            logic_reset_runtime(&world);
            saved_wave = world.wave;
            center_cursor();
            message = "Sector reiniciado";
            ui_dirty = 1;
            load_done();
        } else if (down & KEY_A) {
            load_begin();
            new_game();
            load_done();
        }
        return 1;
    }
    if (down & KEY_SELECT) next_filter();
    handle_touch(down, held);
    if (down & KEY_L) { rotation = (rotation + 1) & 3; ui_dirty = 1; }
    if (down & KEY_R) { rotation = (rotation + 3) & 3; ui_dirty = 1; }
    if (down & KEY_X) select_block((selected + 1) % MENU_COUNT);
    if (down & KEY_Y) select_block((selected + MENU_COUNT - 1) % MENU_COUNT);

    int dir = -1;
    if (rep & KEY_RIGHT) dir = 0;
    else if (rep & KEY_UP) dir = 1;
    else if (rep & KEY_LEFT) dir = 2;
    else if (rep & KEY_DOWN) dir = 3;
    if (dir >= 0) step_cursor(dir, held & KEY_A, (held & KEY_B) && !(held & KEY_A));

    if (down & KEY_A) try_place(cur_x, cur_y, 0);
    if (down & KEY_B) remove_at_cursor();
    return 1;
}

/* The camera follows the cursor when it gets near an edge of the view. */
#define CAM_MARGIN_X (3 * TILE_PX)
#define CAM_MARGIN_Y (2 * TILE_PX)
static void clamp_camera(void) {
    if (cam_x < 0) cam_x = 0;
    if (cam_y < 0) cam_y = 0;
    if (cam_x > world_map_w(&world) * TILE_PX - SCREEN_W) cam_x = world_map_w(&world) * TILE_PX - SCREEN_W;
    if (cam_y > world_map_h(&world) * TILE_PX - MAP_H) cam_y = world_map_h(&world) * TILE_PX - MAP_H;
}

static void update_camera(void) {
    if (app_state != ST_GAME) {
        /* the title: a slow loop around the core, like the menu's background */
        int a = (int)(menu_frames++ / 6) & 255;
        cam_x = world.core_x * TILE_PX + 8 - SCREEN_W / 2 + trig_cos(a) * 9 * TILE_PX / 4096;
        cam_y = world.core_y * TILE_PX + 8 - MAP_H / 2 + trig_sin(a) * 6 * TILE_PX / 4096;
        clamp_camera();
        return;
    }
    if (touching_world) { clamp_camera(); return; }   /* the world stays under the stylus */
    int px = cur_x * TILE_PX, py = cur_y * TILE_PX;
    int tx = cam_x, ty = cam_y;
    if (px < cam_x + CAM_MARGIN_X) tx = px - CAM_MARGIN_X;
    if (px + TILE_PX > cam_x + SCREEN_W - CAM_MARGIN_X) tx = px + TILE_PX - SCREEN_W + CAM_MARGIN_X;
    if (py < cam_y + CAM_MARGIN_Y) ty = py - CAM_MARGIN_Y;
    if (py + TILE_PX > cam_y + MAP_H - CAM_MARGIN_Y) ty = py + TILE_PX - MAP_H + CAM_MARGIN_Y;
    /* ease in, but always move at least one pixel */
    int sx = (tx - cam_x) / 4, sy = (ty - cam_y) / 4;
    cam_x += sx ? sx : (tx > cam_x) - (tx < cam_x);
    cam_y += sy ? sy : (ty > cam_y) - (ty < cam_y);
    clamp_camera();
}

/* ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ */
/* Loading screen                                                      */
/* ------------------------------------------------------------------ */

/* The original's loading screen (loadview.c) while the game starts, before
 * the title: drawn like the planet, in software over BG0 (its tiles and
 * extended palette, which planet_leave puts back); the touch screen stays
 * dark. The bar moves towards each step's share as the step starts, so the
 * work of a step shows as one long frame in the frame-time panel, like the
 * original's. */
static u8 *load_fb, *load_tile_buf;
static int load_progress;   /* on screen */
#define LOAD_SPEED 48       /* the bar's speed: from 0 to the end in 21 frames */

static int loading_begin(void) {
    load_fb = malloc(LOAD_W * LOAD_H);
    load_tile_buf = memalign(32, LOAD_W * LOAD_H);
    if (!load_fb || !load_tile_buf || !load_init()) {
        free(load_fb);
        free(load_tile_buf);
        load_fb = load_tile_buf = NULL;
        return 0;
    }
    static u16 lpal[256];
    load_palette(lpal);
    /* the first picture in place before BG0 shows it */
    load_render(load_fb, 0, "system", MDSI_VERSION);
    planet_to_tiles(load_fb, load_tile_buf);
    DC_FlushRange(load_tile_buf, LOAD_W * LOAD_H);
    dmaCopy(load_tile_buf, bg_tiles + PLANET_TILE0 * 32, LOAD_W * LOAD_H);
    set_ext_palette(PLANET_PAL, lpal);
    for (int row = 0; row < 24; row++)
        for (int col = 0; col < 32; col++)
            map_block[map_index(col, row)] = (u16)(GFX_PAL(PLANET_PAL) | (PLANET_TILE0 + row * 32 + col));
    bgSetScroll(bg_block, 0, 0);
    bgUpdate();
    bgHide(bg_floor);
    bgHide(bg_decal);
    bgHide(bg_ui);
    load_progress = 0;
    return 1;
}

/* one frame of the loading screen; `fade` 0..16 darkens it */
static void loading_frame(const char *stage, int fade) {
    load_frame_time(timerElapsed(2));
    load_render(load_fb, load_progress, stage, MDSI_VERSION);
    planet_to_tiles(load_fb, load_tile_buf);
    DC_FlushRange(load_tile_buf, LOAD_W * LOAD_H);
    swiWaitForVBlank();
    heartbeat++;
    dmaCopy(load_tile_buf, bg_tiles + PLANET_TILE0 * 32, LOAD_W * LOAD_H);
    setBrightness(1, -fade);
    music_update(MUSIC_NONE);
}

/* the bar up to `target` (of LOAD_PROGRESS_MAX) before `stage` is loaded */
static void loading_to(int target, const char *stage) {
    if (!load_fb) return;
    do {
        load_progress = load_progress + LOAD_SPEED < target ? load_progress + LOAD_SPEED : target;
        loading_frame(stage, 0);
    } while (load_progress < target);
}

static void loading_end(void) {
    if (!load_fb) return;
    loading_to(LOAD_PROGRESS_MAX, "system");
    for (int i = 0; i < 20; i++) loading_frame("system", 0);   /* a moment full */
    for (int f = 1; f <= 16; f++) loading_frame("system", f);
    setBrightness(3, -16);
    planet_leave();
    load_free();
    free(load_fb);
    free(load_tile_buf);
    load_fb = load_tile_buf = NULL;
}

/* A safety net for the screens kept dark (the start, going into a game):
 * if the game stops counting frames for about two seconds the screens are
 * lit again, so whatever is on them can be seen; and a crash shows its
 * report lit, not in the dark. Stuck for longer in a game (no frame in 10
 * seconds: nothing there takes so long), it says where, so it can be
 * fixed: what the game was doing (mdsi_phase). */
static int watchdog_game;   /* in a game: a hang is reported */

static void watchdog(void) {
    static u32 last;
    static int still;
    if (heartbeat != last) { last = heartbeat; still = 0; return; }
    if (++still >= 2) {
        REG_MASTER_BRIGHT = 0;
        REG_MASTER_BRIGHT_SUB = 0;
    }
    if (still >= 10 && watchdog_game) {
        consoleDemoInit();
        iprintf("\x1b[2J Mindustry DSi se ha trabado\n\n");
        iprintf(" Haciendo: %s\n", mdsi_phase ? mdsi_phase : "?");
        iprintf(" Version: %s\n", MDSI_VERSION);
        iprintf(" Oleada %d, unidades %d\n\n", world_mem ? world.wave : 0,
                world_mem ? world_unit_count(&world, TEAM_CRUX) : 0);
        iprintf(" Haz una foto de esta pantalla\n y apaga la consola.\n");
        for (;;) {}
    }
}

/* the report also goes to the card, in case the console is switched off
 * or restarts before it can be seen (best effort: the card may be half
 * way through a write) */
#define ERROR_PATH "mindustry-dsi-error.txt"
static void write_report(const char *what) {
    if (!storage_ok) return;
    FILE *f = fopen(ERROR_PATH, "a");
    if (!f) return;
    fprintf(f, "%s | haciendo: %s | version %s | sector %d oleada %d\n", what, mdsi_phase ? mdsi_phase : "?",
            MDSI_VERSION, world_mem ? world.sector.id : 0, world_mem ? world.wave : 0);
    fclose(f);
}

static void crash_handler(ExcptContext *ctx, unsigned flags) {
    REG_MASTER_BRIGHT = 0;
    REG_MASTER_BRIGHT_SUB = 0;
    consoleDemoInit();
    guruMeditationDump(ctx, flags);
    iprintf("\n Haciendo: %s\n Version: %s\n", mdsi_phase ? mdsi_phase : "?", MDSI_VERSION);
    write_report("excepcion");
    for (;;) {}
}

/* the game gives up (out of memory, abort, an exit nobody asked for):
 * said on the screen and on the card, instead of a silent restart */
static void fatal_report(const char *what) {
    REG_MASTER_BRIGHT = 0;
    REG_MASTER_BRIGHT_SUB = 0;
    consoleDemoInit();
    iprintf("\x1b[2J Mindustry DSi: error\n\n %s\n Haciendo: %s\n Version: %s\n", what,
            mdsi_phase ? mdsi_phase : "?", MDSI_VERSION);
    if (world_mem) iprintf(" Sector %d, oleada %d\n", world.sector.id, world.wave);
    iprintf("\n Haz una foto de esta pantalla\n y apaga la consola.\n");
    write_report(what);
    for (;;) swiWaitForVBlank();
}

void abort(void) {
    fatal_report("abort");
    for (;;) {}
}

static void on_exit_report(void) {
    if (!quitting) fatal_report("el juego se cerro solo");
}

/* A game in progress leaves a mark on the card, taken away when it is left
 * the normal way: if the console restarts in the middle of a game (with
 * no report on the screen), the next start says so. */
#define RUN_PATH "mindustry-dsi.run"
static void run_mark(int on) {
    if (!storage_ok) return;
    if (!on) { remove(RUN_PATH); return; }
    FILE *f = fopen(RUN_PATH, "w");
    if (!f) return;
    fprintf(f, "%d %d %s\n", world.sector.id, world.wave, MDSI_VERSION);
    fclose(f);
}

/* the mark of a game cut short, if any: a message for the title */
static const char *run_mark_check(void) {
    static char text[40];
    if (!storage_ok) return NULL;
    FILE *f = fopen(RUN_PATH, "r");
    if (!f) return NULL;
    int sector = 0, wave = 0;
    if (fscanf(f, "%d %d", &sector, &wave) != 2) sector = wave = 0;
    fclose(f);
    remove(RUN_PATH);
    snprintf(text, sizeof(text), "La partida se corto (oleada %d)", wave);
    return text;
}

int main(int argc, char *argv[]) {
    (void)argc; (void)argv;

    setExceptionHandler(crash_handler);
    world_fatal = fatal_report;
    atexit(on_exit_report);
    setBrightness(3, -16);   /* dark until the loading screen is drawn */
    timerStart(3, ClockDivider_1024, TIMER_FREQ_1024(1), watchdog);
    video_init();
    world_mem = calloc(1, sizeof(World));
    if (!world_mem) {
        /* a DS (4 MB) or a DSi game run in DS mode */
        setBrightness(3, 0);
        iprintf("\x1b[10;2HMindustry DSi necesita la\x1b[11;2Hmemoria de una DSi (modo DSi).");
        for (;;) swiWaitForVBlank();
    }
    /* frames per second (and the loading screen's frame times), counted
     * with a hardware timer */
    timerStart(2, ClockDivider_1024, 0, NULL);
    if (loading_begin()) setBrightness(1, 0);
    select_category(CAT_DISTRIBUTION);   /* start with the conveyor */
    loading_to(160, "system");
    storage_ok = fatInitDefault();
    loading_to(380, "sound");
    music_init();   /* after maxmod (fx_init) and the SD card; without NitroFS, no music */
    loading_to(520, "content");
    load_settings();
    apply_settings();
    if (!storage_ok || campaign_read(&campaign, CAMPAIGN_PATH) != SAVE_OK) campaign_init(&campaign);
    /* the last game, ready to continue from the title menu; without one, a
     * new map for the background */
    loading_to(700, "map");
    SaveResult loaded = load_game();
    has_game = loaded == SAVE_OK;
    if (!has_game) {
        world_generate(&world, seed);
        logic_reset_runtime(&world);
        saved_wave = world.wave;
        center_cursor();
    }
    title_sel = has_game ? TITLE_CONTINUE : TITLE_NEW;
    if (!storage_ok) message = "Sin tarjeta SD: no se guardara";
    else if (loaded != SAVE_OK && loaded != SAVE_NO_FILE) message = save_result_text(loaded);
    else message = "";
    const char *cut = run_mark_check();   /* the last game ended with a restart */
    if (cut) message = cut;
    update_camera();
    loading_end();
    timerElapsed(2);   /* the frames from here on */
    u32 fps_ticks = 0, fps_frames = 0, frame_acc = 0;
    fade_in = 16;   /* the title comes out of the dark */

    while (pmMainLoop()) {
        swiWaitForVBlank();
        heartbeat++;
        watchdog_game = app_state == ST_GAME;
        /* the vblanks this loop took (1 unless a frame ran long) */
        u32 dt = timerElapsed(2);
        fps_ticks += dt;
        frame_acc += dt * 60;
        int frames = (int)(frame_acc / (BUS_CLOCK >> 10));
        frame_acc -= (u32)frames * (BUS_CLOCK >> 10);
        if (frames > 4) { frames = 4; frame_acc = 0; }   /* after a load: no catching up */
        mdsi_phase = "sonido";
        fx_frame();
        mdsi_phase = "pantallas";
        apply_screens();
        /* VRAM/OAM writes right after vblank to avoid tearing */
        /* the planet while choosing a sector, otherwise the world */
        static int planet_shown;
        if ((app_state == ST_SECTORS) != planet_shown) {
            planet_shown = app_state == ST_SECTORS;
            if (planet_shown) planet_enter();
            else planet_leave();
        }
        if (planet_shown) planet_vblank();
        else {
            mdsi_phase = "dibujo: mapa";
            animate_tiles();   /* not under the planet: they share the block set */
            draw_map();
        }
        mdsi_phase = "dibujo: franja";
        draw_strip();
        bgUpdate();
        oamUpdate(&oamMain);
        oamUpdate(&oamSub);
        mdsi_phase = "minimapa";
        if (!tech_open) update_minimap();

        mdsi_phase = "controles";
        if (!handle_input()) break;
        mdsi_phase = "planeta";
        if (app_state == ST_SECTORS) planet_update(keysHeld(), keysDown(), frames);
        if (app_state == ST_GAME && !paused && !sim_paused && !tech_open && !logic_view.open && !info_open) {
            /* the ship follows the cursor and mines the ore under it; with
             * the game on the touch screen it goes where the stylus sends it */
            if (!screens_swapped() || ship_x < 0) { ship_x = cur_x; ship_y = cur_y; }
            world_player_goal(&world, ship_x, ship_y);
            world_update(&world);
            mdsi_phase = "efectos";
            fx_tick();
        }
        mdsi_phase = "eventos";
        WorldEvent ev;
        while (world_poll_event(&ev)) {
            fx_event(&ev, cam_x, cam_y);
            if (ev.type == EV_CAPTURED) {
                /* the next sectors may open: kept at once */
                save_game();   /* stores the campaign even without a card */
                message = "Sector capturado!";
                ui_dirty = 1;
            }
        }

        /* autosave when each wave arrives, like the original's autosave */
        mdsi_phase = "autoguardado";
        /* in the background: the world is copied and written a part each
         * frame (all at once it stopped a big base for a good while) */
        if (opt.autosave && storage_ok && app_state == ST_GAME && world.wave != saved_wave && !world.game_over &&
            !save_busy()) {
            store_campaign();
            music_fill();
            saved_wave = world.wave;
            if (save_begin(&world, save_path(world.sector.id)) != SAVE_OK) {
                message = "Error al autoguardar";
                ui_dirty = 1;
            } else if (!save_busy()) {   /* no memory for the copy: it was saved at once */
                message = "Guardado automatico";
                run_mark(1);
                ui_dirty = 1;
            }
        }
        SaveResult bg;
        if (save_busy() && !save_step(AUTOSAVE_STEP, &bg)) {
            message = bg == SAVE_OK ? "Guardado automatico" : "Error al autoguardar";
            if (bg == SAVE_OK) run_mark(1);
            ui_dirty = 1;
        }
        mdsi_phase = "camara";
        update_camera();
        tech_tick();
        mdsi_phase = "dibujo: sprites";
        draw_sprites();
        draw_sub_sprites();

        /* counted every frame: the block slots and floor edges stamp with it
         * (`ui_dirty || ++frame` skipped it while the panel was redrawn,
         * and then no slot was ever free) */
        frame++;
        mdsi_phase = "dibujo: interfaz";
        if (ui_dirty || frame % 15 == 0) draw_ui();
        mdsi_phase = "musica";
        music_update(app_state == ST_GAME ? MUSIC_GAME : MUSIC_MENU);
        if (dark_frames > 0) {
            if (--dark_frames == 0) music_duck(256);
        } else if (fade_in > 0) {
            setBrightness(3, -(--fade_in));
        }

        fps_frames++;
        if (fps_ticks >= (BUS_CLOCK >> 10)) {
            fps = (int)fps_frames;
            fps_frames = 0;
            fps_ticks -= BUS_CLOCK >> 10;
        }
    }
    return 0;
}
