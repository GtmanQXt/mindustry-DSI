/*
 * Mindustry DSi - Nintendo DS(i) front end.
 *
 * Top screen:    the world (two tiled backgrounds + sprites for items).
 * Bottom screen: HUD and touch build menu (text console).
 *
 * Port of Mindustry (https://github.com/Anuken/Mindustry, GPLv3).
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include <nds.h>
#include <stdio.h>
#include <string.h>

#include "world.h"
#include "gfx.h"

#define SCREEN_W 256
#define SCREEN_H 192
#define TILE_PX  16
#define VIEW_TW  (SCREEN_W / TILE_PX + 1)   /* 17 columns incl. partial */
#define VIEW_TH  (SCREEN_H / TILE_PX + 1)   /* 13 rows incl. partial */
#define MAX_ITEM_SPRITES 120

static World world;

/* Backgrounds (main engine, mode 0): BG1 = floor, BG0 = blocks. */
static int bg_floor, bg_block;
static u16 *map_floor, *map_block;

/* Sprite graphics in VRAM. */
static u16 *spr_item[ITEM_COUNT];
static u16 *spr_cursor[2][2];     /* [size 1 or 2 tiles][valid] */

/* Background tile set in VRAM and the animation frames currently shown. */
static u16 *bg_tiles;
static int conveyor_frame = -1, drill_frame = -1;

/* Player state. */
static int cur_x, cur_y;          /* cursor, in tiles */
static int cam_x, cam_y;          /* camera, in pixels */
static int rotation;              /* 0 right, 1 up, 2 left, 3 down */
static int selected;              /* index into build_menu */
static const char *message = "Bienvenido";
static int ui_dirty = 1;

static ItemId sorter_filter = ITEM_COPPER; /* item for new/configured sorters */

static const BlockId build_menu[] = {
    BLOCK_CONVEYOR, BLOCK_JUNCTION, BLOCK_ROUTER, BLOCK_SORTER,
    BLOCK_DRILL, BLOCK_GRAPHITE_PRESS, BLOCK_WALL_COPPER
};
#define MENU_COUNT ((int)(sizeof(build_menu) / sizeof(build_menu[0])))
#define MENU_ROW   6   /* first console row of the menu */
#define ROTATE_ROW (MENU_ROW + MENU_COUNT + 1)
#define FILTER_ROW (ROTATE_ROW + 1)
#define MESSAGE_ROW (FILTER_ROW + 2)
#define HELP_ROW   (MESSAGE_ROW + 2)

/* ------------------------------------------------------------------ */
/* Video setup                                                         */
/* ------------------------------------------------------------------ */

/* VRAM only accepts 16/32-bit writes, so copy in halfwords. */
static void vram_copy(u16 *dst, const u8 *src, int bytes) {
    for (int i = 0; i < bytes / 2; i++) dst[i] = (u16)(src[2 * i] | (src[2 * i + 1] << 8));
}

static void video_init(void) {
    videoSetMode(MODE_0_2D);
    vramSetBankA(VRAM_A_MAIN_BG);
    vramSetBankB(VRAM_B_MAIN_SPRITE);
    lcdMainOnTop();

    /* 512x256 maps so a 17x13-tile view can scroll with wrap-around. */
    bg_block = bgInit(0, BgType_Text8bpp, BgSize_T_512x256, 0, 1);
    bg_floor = bgInit(1, BgType_Text8bpp, BgSize_T_512x256, 2, 1);
    bgSetPriority(bg_block, 1);
    bgSetPriority(bg_floor, 2);
    map_block = bgGetMapPtr(bg_block);
    map_floor = bgGetMapPtr(bg_floor);

    static u16 pal[256];
    gfx_palette(pal);
    dmaCopy(pal, BG_PALETTE, sizeof(pal));
    dmaCopy(pal, SPRITE_PALETTE, sizeof(pal));

    static u8 tiles[GFX_COUNT * GFX_BYTES];
    gfx_build_tiles(tiles);
    bg_tiles = bgGetGfxPtr(bg_floor);
    vram_copy(bg_tiles, tiles, sizeof(tiles));

    oamInit(&oamMain, SpriteMapping_1D_32, false);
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

    consoleDemoInit(); /* bottom screen text console */
}

/* ------------------------------------------------------------------ */
/* Rendering                                                           */
/* ------------------------------------------------------------------ */

static inline int map_index(int hx, int hy) {
    hx &= 63; hy &= 31;
    return ((hx >> 5) << 10) + (hy << 5) + (hx & 31);
}

static void put_gfx(u16 *map, int tx, int ty, int gfx) {
    int hx = tx * 2, hy = ty * 2;
    u16 base = (u16)(gfx * 4);
    map[map_index(hx, hy)]         = base;
    map[map_index(hx + 1, hy)]     = base + 1;
    map[map_index(hx, hy + 1)]     = base + 2;
    map[map_index(hx + 1, hy + 1)] = base + 3;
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
    f = gfx_drill_frame(world.tick);
    if (f != drill_frame) {
        drill_frame = f;
        for (int i = 0; i < SPR_MINABLE; i++)
            dmaCopy(gfx_drill_data(i, f), bg_tiles + (GFX_DRILL_SPIN + i * 4) * GFX_BYTES / 2,
                    GFX_DRILL_ANIM_BYTES);
    }
}

/* Rewrite the visible part of both maps. ~1800 halfword writes. */
static void draw_map(void) {
    int tx0 = cam_x / TILE_PX, ty0 = cam_y / TILE_PX;
    for (int ty = ty0; ty < ty0 + VIEW_TH; ty++)
        for (int tx = tx0; tx < tx0 + VIEW_TW; tx++) {
            put_gfx(map_floor, tx, ty, gfx_floor_at(&world, tx, ty));
            put_gfx(map_block, tx, ty, gfx_block_at(&world, tx, ty));
        }
    bgSetScroll(bg_floor, cam_x, cam_y);
    bgSetScroll(bg_block, cam_x, cam_y);
}

static void draw_sprites(void) {
    oamClear(&oamMain, 0, 128);

    BlockId sel = build_menu[selected];
    int big = block_defs[sel].size > 1;
    int valid = world_can_place(&world, sel, cur_x, cur_y) == BUILD_OK;
    oamSet(&oamMain, 0, cur_x * TILE_PX - cam_x, cur_y * TILE_PX - cam_y, 0, 0,
           big ? SpriteSize_32x32 : SpriteSize_16x16, SpriteColorFormat_256Color,
           spr_cursor[big][valid], -1, false, false, false, false, false);

    int id = 1;
    int tx0 = cam_x / TILE_PX, ty0 = cam_y / TILE_PX;
    for (int ty = ty0; ty < ty0 + VIEW_TH && id <= MAX_ITEM_SPRITES; ty++)
        for (int tx = tx0; tx < tx0 + VIEW_TW && id <= MAX_ITEM_SPRITES; tx++) {
            Tile *t = world_tile(&world, tx, ty);
            if (!t || t->item == ITEM_NONE) continue;
            int px = tx * TILE_PX + 8, py = ty * TILE_PX + 8; /* tile centre */
            if (t->block == BLOCK_CONVEYOR) {
                /* item slides from the back edge (-8) to the front edge (+8) */
                int off = t->progress * TILE_PX / PROGRESS_MAX - 8;
                px += dir_dx[t->rot] * off;
                py += dir_dy[t->rot] * off;
            } else if (t->block != BLOCK_ROUTER) {
                continue;   /* drills show their ore tint in the block sprite */
            }
            oamSet(&oamMain, id++, px - 4 - cam_x, py - 4 - cam_y, 1, 0,
                   SpriteSize_8x8, SpriteColorFormat_256Color, spr_item[t->item],
                   -1, false, false, false, false, false);
        }
}

/* ------------------------------------------------------------------ */
/* Bottom screen UI                                                    */
/* ------------------------------------------------------------------ */

static const char *rot_text[4] = { "->", "^ ", "<-", "v " };
static const char *item_short[ITEM_COUNT] = { "", "Cu", "Pb", "Ar", "Ca", "Gr" };

static void cost_text(char *out, int n, BlockId b) {
    out[0] = 0;
    for (int i = ITEM_COPPER; i < ITEM_COUNT; i++)
        if (block_defs[b].cost[i]) {
            int len = (int)strlen(out);
            snprintf(out + len, (size_t)(n - len), "%d %s ", block_defs[b].cost[i], item_short[i]);
        }
}

static void line(int row, const char *text) {
    iprintf("\x1b[%d;0H%-31.31s", row, text);
}

static void draw_ui(void) {
    char buf[64], cost[24];
    line(0, " MINDUSTRY DSi       pre-alfa");
    snprintf(buf, sizeof(buf), " Cu %-5lu Pb %-5lu Ar %-5lu",
             (unsigned long)world.core_items[ITEM_COPPER],
             (unsigned long)world.core_items[ITEM_LEAD],
             (unsigned long)world.core_items[ITEM_SAND]);
    line(2, buf);
    snprintf(buf, sizeof(buf), " Ca %-5lu Gr %-5lu",
             (unsigned long)world.core_items[ITEM_COAL],
             (unsigned long)world.core_items[ITEM_GRAPHITE]);
    line(3, buf);
    line(4, " -----------------------------");
    line(5, " Construir (toca para elegir):");
    for (int i = 0; i < MENU_COUNT; i++) {
        cost_text(cost, sizeof(cost), build_menu[i]);
        snprintf(buf, sizeof(buf), " %c %-14s %s", i == selected ? '>' : ' ',
                 block_defs[build_menu[i]].label, cost);
        line(MENU_ROW + i, buf);
    }
    snprintf(buf, sizeof(buf), " [ Rotar: %s ]", rot_text[rotation]);
    line(ROTATE_ROW, buf);
    snprintf(buf, sizeof(buf), " [ Filtro: %s ]", item_defs[sorter_filter].label);
    line(FILTER_ROW, buf);
    snprintf(buf, sizeof(buf), " %s", message);
    line(MESSAGE_ROW, buf);
    line(HELP_ROW,     " Cruceta mover  A construir");
    line(HELP_ROW + 1, " B quitar  L/R rotar  X/Y bloque");
    line(HELP_ROW + 2, " SELECT filtro  START salir");
    ui_dirty = 0;
}

/* ------------------------------------------------------------------ */
/* Input                                                               */
/* ------------------------------------------------------------------ */

/* `dragging`: placing while moving with A held; walking over existing
 * blocks is then not reported as an error. */
static void try_place(int x, int y, int dragging) {
    BlockId b = build_menu[selected];
    Tile *t = world_tile(&world, x, y);
    if (!dragging && b == BLOCK_SORTER && t && t->block == BLOCK_SORTER) {
        /* A on an existing sorter: reconfigure it, like tapping it on PC */
        world_configure(&world, x, y, sorter_filter);
        message = "Clasificador configurado";
        ui_dirty = 1;
        return;
    }
    BuildResult r = world_place(&world, b, x, y, rotation);
    if (r == BUILD_OK && b == BLOCK_SORTER) world_configure(&world, x, y, sorter_filter);
    if (!(dragging && r == BUILD_OCCUPIED)) message = build_result_text(r);
    ui_dirty = 1;
}

static void next_filter(void) {
    sorter_filter = (ItemId)(sorter_filter % (ITEM_COUNT - 1) + 1);
    ui_dirty = 1;
}

static void handle_touch(void) {
    touchPosition touch;
    if (!touchRead(&touch)) return;
    int row = touch.py / 8;
    if (row >= MENU_ROW && row < MENU_ROW + MENU_COUNT) {
        selected = row - MENU_ROW;
        ui_dirty = 1;
    } else if (row == ROTATE_ROW) {
        rotation = (rotation + 1) & 3;
        ui_dirty = 1;
    } else if (row == FILTER_ROW) {
        next_filter();
    }
}

/* returns 0 when the player wants to quit */
static int handle_input(void) {
    scanKeys();
    u32 down = keysDown(), held = keysHeld(), rep = keysDownRepeat();

    if (down & KEY_START) return 0;
    if (down & KEY_SELECT) next_filter();
    if (down & KEY_TOUCH) handle_touch();
    if (down & KEY_L) { rotation = (rotation + 1) & 3; ui_dirty = 1; }
    if (down & KEY_R) { rotation = (rotation + 3) & 3; ui_dirty = 1; }
    if (down & KEY_X) { selected = (selected + 1) % MENU_COUNT; ui_dirty = 1; }
    if (down & KEY_Y) { selected = (selected + MENU_COUNT - 1) % MENU_COUNT; ui_dirty = 1; }

    int dir = -1;
    if (rep & KEY_RIGHT) dir = 0;
    else if (rep & KEY_UP) dir = 1;
    else if (rep & KEY_LEFT) dir = 2;
    else if (rep & KEY_DOWN) dir = 3;

    if (dir >= 0) {
        int nx = cur_x + dir_dx[dir], ny = cur_y + dir_dy[dir];
        if (nx >= 0 && ny >= 0 && nx < WORLD_W && ny < WORLD_H) {
            if ((held & KEY_A) && build_menu[selected] == BLOCK_CONVEYOR) {
                /* drag-building: the belt follows the cursor, like on PC */
                rotation = dir;
                world_rotate(&world, cur_x, cur_y, dir);
                try_place(nx, ny, 1);
            } else if (held & KEY_A) {
                try_place(nx, ny, 1);
            } else if (held & KEY_B) {
                world_remove(&world, nx, ny);
                ui_dirty = 1;
            }
            cur_x = nx;
            cur_y = ny;
        }
    }

    if (down & KEY_A) try_place(cur_x, cur_y, 0);
    if (down & KEY_B) {
        message = build_result_text(world_remove(&world, cur_x, cur_y));
        if (message == build_result_text(BUILD_OK)) message = "Quitado";
        ui_dirty = 1;
    }
    return 1;
}

static void update_camera(void) {
    int tx = cur_x * TILE_PX + 8 - SCREEN_W / 2;
    int ty = cur_y * TILE_PX + 8 - SCREEN_H / 2;
    cam_x += (tx - cam_x) / 4;
    cam_y += (ty - cam_y) / 4;
    if (cam_x < 0) cam_x = 0;
    if (cam_y < 0) cam_y = 0;
    if (cam_x > WORLD_W * TILE_PX - SCREEN_W) cam_x = WORLD_W * TILE_PX - SCREEN_W;
    if (cam_y > WORLD_H * TILE_PX - SCREEN_H) cam_y = WORLD_H * TILE_PX - SCREEN_H;
}

/* ------------------------------------------------------------------ */

int main(int argc, char *argv[]) {
    (void)argc; (void)argv;

    video_init();
    world_generate(&world, 0x4d494e44u); /* "MIND" */
    cur_x = world.core_x + 2;
    cur_y = world.core_y;
    cam_x = cur_x * TILE_PX - SCREEN_W / 2;
    cam_y = cur_y * TILE_PX - SCREEN_H / 2;
    update_camera();
    keysSetRepeat(15, 5);

    while (pmMainLoop()) {
        swiWaitForVBlank();
        /* VRAM/OAM writes right after vblank to avoid tearing */
        animate_tiles();
        draw_map();
        bgUpdate();
        oamUpdate(&oamMain);

        if (!handle_input()) break;
        world_update(&world);
        update_camera();
        draw_sprites();

        if (ui_dirty || (world.tick % 15) == 0) draw_ui();
    }
    return 0;
}
