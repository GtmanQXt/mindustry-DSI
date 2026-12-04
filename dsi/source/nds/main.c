/*
 * Mindustry DSi - Nintendo DS(i) front end.
 *
 * Bottom (touch) screen: the world (tiled backgrounds + sprites) and, along
 *                        its lower edge, the block toolbar.
 * Top screen:            HUD, details of the selected block (text console).
 *
 * Port of Mindustry (https://github.com/Anuken/Mindustry, GPLv3).
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include <nds.h>
#include <fat.h>
#include <stdio.h>
#include <string.h>

#include "world.h"
#include "gfx.h"
#include "trig.h"
#include "save.h"
#include "fx.h"

#define SCREEN_W 256
#define SCREEN_H 192
#define TILE_PX  16
#define VIEW_TW  (SCREEN_W / TILE_PX + 1)   /* 17 columns incl. partial */
#define VIEW_TH  (SCREEN_H / TILE_PX + 1)   /* 13 rows incl. partial */
#define MAX_SPRITES 128
#define BAR_H    16                         /* toolbar at the bottom of the touch screen */
#define MAP_H    (SCREEN_H - BAR_H)         /* visible part of the map */
#define BAR_ROW  (MAP_H / 8)                /* first BG3 map row of the toolbar */
#define BAR_SLOTS (SCREEN_W / 16)

static World world;

/* Backgrounds (main engine, mode 0): BG1 = floor, BG2 = decals (rubble),
 * BG0 = blocks, BG3 = toolbar. The toolbar has priority 0 and all the
 * world's sprites priority 1, so it covers them. */
static int bg_floor, bg_block, bg_decal, bg_ui;
static u16 *map_floor, *map_block, *map_ui;

/* Sprite graphics in VRAM. */
static u16 *spr_item[ITEM_COUNT];
static u16 *spr_cursor[2][2];     /* [size 1 or 2 tiles][valid] */
static u16 *vram_unit[UNIT_TYPE_COUNT], *vram_duo_head, *vram_bullet[BULLET_TYPE_COUNT];
static u16 *vram_bridge_seg[2];
static uint32_t seed = 0x4d494e44u;  /* "MIND" */
static uint32_t frame;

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

/* Saving: the file goes next to the ROM (fatInitDefault() makes that the
 * working directory) or to the root of the card. */
#define SAVE_PATH "mindustry-dsi.sav"
static int storage_ok;            /* the SD/flashcard could be mounted */
static int saved_wave = -1;       /* wave of the last autosave */

/* Pause menu (START), like the original's pause dialog. */
static int paused, pause_sel;
enum { PAUSE_RESUME, PAUSE_WAVE, PAUSE_SAVE, PAUSE_LOAD, PAUSE_NEW, PAUSE_QUIT, PAUSE_COUNT };
static const char *pause_items[PAUSE_COUNT] = {
    "Continuar", "Llamar oleada ahora", "Guardar partida", "Cargar partida", "Nueva partida",
    "Guardar y salir"
};
#define PAUSE_ROW 6

static ItemId sorter_filter = ITEM_COPPER; /* item for new/configured sorters */

/* toolbar order: distribution, production, power, defense */
static const BlockId build_menu[] = {
    BLOCK_CONVEYOR, BLOCK_JUNCTION, BLOCK_ROUTER, BLOCK_SORTER,
    BLOCK_BRIDGE, BLOCK_OVERFLOW_GATE, BLOCK_UNDERFLOW_GATE, BLOCK_DRILL,
    BLOCK_GRAPHITE_PRESS, BLOCK_SILICON_SMELTER, BLOCK_COMBUSTION_GENERATOR, BLOCK_POWER_NODE,
    BLOCK_WALL_COPPER, BLOCK_WALL_COPPER_LARGE, BLOCK_DUO
};
#define MENU_COUNT ((int)(sizeof(build_menu) / sizeof(build_menu[0])))
#define ROTATE_SLOT (BAR_SLOTS - 1)          /* last toolbar slot: rotate */
_Static_assert(MENU_COUNT <= ROTATE_SLOT, "toolbar does not fit");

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
    lcdMainOnBottom();   /* the world goes on the touch screen */

    /* 512x256 maps so a 17x13-tile view can scroll with wrap-around. */
    bg_block = bgInit(0, BgType_Text8bpp, BgSize_T_512x256, 0, 1);
    bg_floor = bgInit(1, BgType_Text8bpp, BgSize_T_512x256, 2, 1);
    bg_decal = bgInit(2, BgType_Text8bpp, BgSize_T_512x256, 4, 1);
    bg_ui = bgInit(3, BgType_Text8bpp, BgSize_T_256x256, 6, 1);
    bgSetPriority(bg_ui, 0);
    map_ui = bgGetMapPtr(bg_ui);
    dmaFillHalfWords(0, map_ui, 32 * 32 * 2);
    bgSetPriority(bg_block, 1);
    bgSetPriority(bg_decal, 2);
    bgSetPriority(bg_floor, 3);
    /* decals are half see-through over the floor, like the fading rubble */
    REG_BLDCNT = BLEND_ALPHA | BLEND_SRC_BG2 | BLEND_DST_BG1;
    REG_BLDALPHA = 9 | (7 << 8);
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

    /* 1D mapping with 128-byte steps: up to 128 KB of sprite graphics (the
     * explosion frames alone take 32 KB, the limit of the 32-byte mode) */
    oamInit(&oamMain, SpriteMapping_1D_128, false);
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
    for (int i = 0; i < UNIT_TYPE_COUNT; i++) {
        vram_unit[i] = oamAllocateGfx(&oamMain, SpriteSize_32x32, SpriteColorFormat_256Color);
        vram_copy(vram_unit[i], gfx_unit_sprite(i), SPR_UNIT_PX * SPR_UNIT_PX);
    }
    vram_duo_head = oamAllocateGfx(&oamMain, SpriteSize_32x32, SpriteColorFormat_256Color);
    vram_copy(vram_duo_head, gfx_duo_head_sprite(), SPR_UNIT_PX * SPR_UNIT_PX);
    for (int i = 0; i < 2; i++) {
        vram_bridge_seg[i] = oamAllocateGfx(&oamMain, SpriteSize_16x16, SpriteColorFormat_256Color);
        vram_copy(vram_bridge_seg[i], gfx_bridge_segment(i), 16 * 16);
    }
    for (int i = 0; i < BULLET_TYPE_COUNT; i++) {
        vram_bullet[i] = oamAllocateGfx(&oamMain, SpriteSize_16x16, SpriteColorFormat_256Color);
        vram_copy(vram_bullet[i], gfx_bullet_sprite(i), SPR_BULLET_PX * SPR_BULLET_PX);
    }

    fx_init(bgGetMapPtr(bg_decal));
    consoleDemoInit(); /* text console on the sub engine: the top screen */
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
    fx_draw_decals(cam_x, cam_y);
    bgSetScroll(bg_floor, cam_x, cam_y);
    bgSetScroll(bg_block, cam_x, cam_y);
    bgSetScroll(bg_decal, cam_x, cam_y);
}

/* The toolbar: one 16x16 icon per block, the rotate button last. */
static void draw_toolbar(void) {
    for (int i = 0; i < BAR_SLOTS; i++) {
        int g = GFX_BAR;
        if (i < MENU_COUNT) g = GFX_ICON + build_menu[i] * 2 + (i == selected);
        else if (i == ROTATE_SLOT) g = GFX_ARROW + rotation;
        u16 base = (u16)(g * 4);
        map_ui[BAR_ROW * 32 + i * 2]           = base;
        map_ui[BAR_ROW * 32 + i * 2 + 1]       = base + 1;
        map_ui[(BAR_ROW + 1) * 32 + i * 2]     = base + 2;
        map_ui[(BAR_ROW + 1) * 32 + i * 2 + 1] = base + 3;
    }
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

/* a rotated sprite centred on a world position in pixels */
static void put_rotated(u16 *gfx, int size_px, int px, int py, int angle, int priority) {
    int sx = px - cam_x - size_px / 2, sy = py - cam_y - size_px / 2;
    if (sprite_id >= MAX_SPRITES || sx < -size_px || sy < -size_px || sx >= SCREEN_W || sy >= MAP_H)
        return;
    oamSet(&oamMain, sprite_id++, sx, sy, priority, 0,
           size_px == 32 ? SpriteSize_32x32 : SpriteSize_16x16, SpriteColorFormat_256Color,
           gfx, gfx_rotation_index(angle), false, false, false, false, false);
}

static void draw_sprites(void) {
    oamClear(&oamMain, 0, 128);
    set_rotation_matrices();

    BlockId sel = build_menu[selected];
    int big = block_defs[sel].size > 1;
    int valid = world_can_place(&world, sel, cur_x, cur_y) == BUILD_OK;
    oamSet(&oamMain, 0, cur_x * TILE_PX - cam_x, cur_y * TILE_PX - cam_y, 1, 0,
           big ? SpriteSize_32x32 : SpriteSize_16x16, SpriteColorFormat_256Color,
           spr_cursor[big][valid], -1, false, false, false, false, false);

    /* lower OAM index = drawn on top: bullets, units, turret heads, items.
     * World sub units -> pixels: 256 sub per 16 px tile. */
    sprite_id = fx_draw(1, MAX_SPRITES, cam_x, cam_y);   /* effects on top */
    for (int i = 0; i < MAX_BULLETS; i++) {
        Bullet *b = &world.bullets[i];
        if (b->alive)
            put_rotated(vram_bullet[b->type], SPR_BULLET_PX, b->x / 16, b->y / 16,
                        trig_atan2(-b->vy, b->vx), 1);
    }
    /* flying units over ground units; the player's ship (units[0]) on top */
    for (int air = 1; air >= 0; air--)
        for (int i = 0; i < MAX_UNITS; i++) {
            Unit *u = &world.units[i];
            if (u->alive && unit_defs[u->type].flying == air)
                put_rotated(fx_unit_gfx(i, u->type, vram_unit[u->type]), SPR_UNIT_PX, u->x / 16, u->y / 16,
                            u->angle, 1);
        }
    int tx0 = cam_x / TILE_PX, ty0 = cam_y / TILE_PX;
    for (int ty = ty0; ty < ty0 + VIEW_TH; ty++)
        for (int tx = tx0; tx < tx0 + VIEW_TW; tx++) {
            Tile *t = world_tile(&world, tx, ty);
            if (t && t->block == BLOCK_DUO)
                put_rotated(vram_duo_head, SPR_UNIT_PX, tx * TILE_PX + 8, ty * TILE_PX + 8, t->rot, 1);
        }

    /* the bridge between two linked bridge conveyors (over other blocks);
     * links that start just off screen are found by looking further back */
    for (int ty = ty0 - BRIDGE_RANGE; ty < ty0 + VIEW_TH; ty++)
        for (int tx = tx0 - BRIDGE_RANGE; tx < tx0 + VIEW_TW; tx++) {
            int lx, ly;
            if (!world_bridge_link(&world, tx, ty, &lx, &ly)) continue;
            int sx = lx > tx ? 1 : lx < tx ? -1 : 0, sy = ly > ty ? 1 : ly < ty ? -1 : 0;
            for (int x = tx + sx, y = ty + sy; (x != lx || y != ly) && sprite_id < MAX_SPRITES; x += sx, y += sy) {
                int px = x * TILE_PX - cam_x, py = y * TILE_PX - cam_y;
                if (px <= -TILE_PX || py <= -TILE_PX || px >= SCREEN_W || py >= SCREEN_H) continue;
                oamSet(&oamMain, sprite_id++, px, py, 1, 0, SpriteSize_16x16, SpriteColorFormat_256Color,
                       vram_bridge_seg[sx == 0], -1, false, false, false, false, false);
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
static const char *item_short[ITEM_COUNT] = { "", "Cu", "Pb", "Ar", "Ca", "Gr", "Si" };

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

/* what the block under the cursor holds / its power */
static void block_info(char *buf, int n) {
    Tile *t = world_tile(&world, cur_x, cur_y);
    buf[0] = 0;
    if (!t || t->block == BLOCK_AIR || t->block == BLOCK_ROCK) return;
    int ox, oy;
    world_origin(&world, cur_x, cur_y, &ox, &oy);
    Tile *o = world_tile(&world, ox, oy);
    int len = snprintf(buf, (size_t)n, " %s:", block_defs[t->block].label);
    switch (t->block) {
        case BLOCK_BRIDGE: {
            int lx, ly;
            len += snprintf(buf + len, (size_t)(n - len), " %d items%s", world_bridge_items(&world, ox, oy),
                            world_bridge_link(&world, ox, oy, &lx, &ly) ? "" : ", final");
            break;
        }
        case BLOCK_SILICON_SMELTER:
            len += snprintf(buf + len, (size_t)(n - len), " Ca %d Ar %d Si %d", o->progress, o->aux, o->item);
            break;
        case BLOCK_COMBUSTION_GENERATOR:
            len += snprintf(buf + len, (size_t)(n - len), " Ca %d", o->progress);
            break;
        case BLOCK_DUO:
            len += snprintf(buf + len, (size_t)(n - len), " Cu %d Gr %d Si %d", o->slot_item[0],
                            o->slot_item[1], o->slot_item[3]);
            break;
        default:
            if (block_defs[t->block].health)
                len += snprintf(buf + len, (size_t)(n - len), " vida %d", o->health);
            break;
    }
    int made, need, sat = world_power_status(&world, cur_x, cur_y, &made, &need);
    if (sat >= 0 && len < n)
        snprintf(buf + len, (size_t)(n - len), " E%d%%", sat);
}

static void draw_pause(void) {
    char buf[64];
    line(0, " MINDUSTRY DSi       pre-alfa");
    snprintf(buf, sizeof(buf), " Oleada %d  Nucleo %d", world.wave + 1, world_core_health(&world));
    line(1, buf);
    for (int r = 2; r < 24; r++) line(r, "");
    line(4, "        == EN PAUSA ==");
    for (int i = 0; i < PAUSE_COUNT; i++) {
        snprintf(buf, sizeof(buf), "   %c %s", i == pause_sel ? '>' : ' ', pause_items[i]);
        line(PAUSE_ROW + i * 2, buf);
    }
    snprintf(buf, sizeof(buf), " %s", message);
    line(PAUSE_ROW + PAUSE_COUNT * 2 + 1, buf);
    line(20, storage_ok ? " Archivo: " SAVE_PATH : " Sin tarjeta SD: no se puede guardar");
    line(22, " Arriba/abajo + A");
    line(23, " START / B: volver al juego");
    ui_dirty = 0;
}

static void draw_ui(void) {
    char buf[64], cost[24];
    if (paused) { draw_pause(); return; }
    line(0, " MINDUSTRY DSi       pre-alfa");
    snprintf(buf, sizeof(buf), " Cu %-5lu Pb %-5lu Ar %-5lu",
             (unsigned long)world.core_items[ITEM_COPPER],
             (unsigned long)world.core_items[ITEM_LEAD],
             (unsigned long)world.core_items[ITEM_SAND]);
    line(2, buf);
    snprintf(buf, sizeof(buf), " Ca %-5lu Gr %-5lu Si %-5lu",
             (unsigned long)world.core_items[ITEM_COAL],
             (unsigned long)world.core_items[ITEM_GRAPHITE],
             (unsigned long)world.core_items[ITEM_SILICON]);
    line(3, buf);
    int secs = world.wave_timer / 60;
    snprintf(buf, sizeof(buf), " Oleada %d  sig. %d:%02d  enem. %d", world.wave + 1, secs / 60,
             secs % 60, world_unit_count(&world, TEAM_CRUX));
    line(1, buf);
    snprintf(buf, sizeof(buf), " Nucleo %d/%d", world_core_health(&world), block_defs[BLOCK_CORE].health);
    line(4, buf);
    const Unit *p = world_player(&world);
    if (!p) {
        snprintf(buf, sizeof(buf), " Nave: reconstruyendo... %d s", world.respawn_timer / 60 + 1);
    } else {
        int n = snprintf(buf, sizeof(buf), " Nave %3d/%d", p->health, unit_defs[UNIT_ALPHA].health);
        if (world.stack_amount)
            snprintf(buf + n, sizeof(buf) - (size_t)n, "  lleva %d %s", world.stack_amount,
                     item_short[world.stack_item]);
        else if (world.mine_x >= 0)
            snprintf(buf + n, sizeof(buf) - (size_t)n, "  minando");
    }
    line(5, buf);
    BlockId sel = build_menu[selected];
    snprintf(buf, sizeof(buf), " Bloque: %s", block_defs[sel].label);
    line(7, buf);
    cost_text(cost, sizeof(cost), sel);
    snprintf(buf, sizeof(buf), " Costo: %s", cost);
    line(8, buf);
    if (sel == BLOCK_SORTER)
        snprintf(buf, sizeof(buf), " Rotacion %s  Filtro: %s", rot_text[rotation], item_defs[sorter_filter].label);
    else
        snprintf(buf, sizeof(buf), " Rotacion %s", rot_text[rotation]);
    line(9, buf);
    block_info(buf, sizeof(buf));
    line(11, buf);
    if (world.game_over) {
        line(13, " EL NUCLEO HA SIDO DESTRUIDO");
        snprintf(buf, sizeof(buf), " Oleadas resistidas: %d. A: otra", world.wave > 0 ? world.wave - 1 : 0);
        line(14, buf);
    } else {
        snprintf(buf, sizeof(buf), " %s", message);
        line(13, buf);
        line(14, "");
    }
    line(17, " Toca el mapa: construir");
    line(18, "   (arrastra para hacer cintas)");
    line(19, " Barra de abajo: bloque y rotar");
    line(20, " Cruceta mover  A construir");
    line(21, " B quitar (o manten B y toca)");
    line(22, " L/R rotar  X/Y bloque");
    line(23, " SELECT filtro  START pausa");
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
    if (r == BUILD_OK) fx_ui_sound(FX_SOUND_PLACE);
    if (!(dragging && r == BUILD_OCCUPIED)) message = build_result_text(r);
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
    if (nx < 0 || ny < 0 || nx >= WORLD_W || ny >= WORLD_H) return;
    if (remove) {
        if (world_remove(&world, nx, ny) == BUILD_OK) fx_ui_sound(FX_SOUND_REMOVE);
        ui_dirty = 1;
    } else if (build && build_menu[selected] == BLOCK_CONVEYOR) {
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
    message = build_result_text(world_remove(&world, cur_x, cur_y));
    if (message == build_result_text(BUILD_OK)) {
        message = "Quitado";
        fx_ui_sound(FX_SOUND_REMOVE);
    }
    ui_dirty = 1;
}

static int touching_map;   /* the stylus went down on the map and is still there */

/* Stylus: tap the toolbar to choose a block or rotate; tap the map to build
 * there (to remove with B held), and drag to keep going. */
static void handle_touch(u32 down, u32 held) {
    if (!(held & KEY_TOUCH)) { touching_map = 0; return; }
    touchPosition touch;
    touchRead(&touch);
    if (down & KEY_TOUCH) {
        if (touch.py >= MAP_H) {
            int slot = touch.px / 16;
            if (slot < MENU_COUNT) selected = slot;
            else if (slot == ROTATE_SLOT) rotation = (rotation + 1) & 3;
            else return;
            fx_ui_sound(FX_SOUND_BUTTON);
            ui_dirty = 1;
            return;
        }
        touching_map = 1;
        cur_x = (cam_x + touch.px) / TILE_PX;
        cur_y = (cam_y + touch.py) / TILE_PX;
        if (held & KEY_B) remove_at_cursor();
        else try_place(cur_x, cur_y, 0);
        return;
    }
    if (!touching_map || touch.py >= MAP_H) return;
    int tx = (cam_x + touch.px) / TILE_PX, ty = (cam_y + touch.py) / TILE_PX;
    /* walk to the stylus one tile at a time, so belts stay connected */
    for (int n = 0; n < 4 && (tx != cur_x || ty != cur_y); n++) {
        int dx = tx - cur_x, dy = ty - cur_y;
        int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
        int dir = ax >= ay ? (dx > 0 ? 0 : 2) : (dy > 0 ? 3 : 1);
        step_cursor(dir, !(held & KEY_B), held & KEY_B);
    }
}

static void center_cursor(void) {
    cur_x = world.core_x + 2;
    cur_y = world.core_y;
    cam_x = cur_x * TILE_PX - SCREEN_W / 2;
    cam_y = cur_y * TILE_PX - MAP_H / 2;
}

static void new_game(void) {
    seed = seed * 1664525u + 1013904223u;   /* a different map each time */
    world_generate(&world, seed);
    fx_clear();
    saved_wave = world.wave;   /* the old save stays until the first autosave */
    center_cursor();
    message = "Nueva partida";
    ui_dirty = 1;
}

static SaveResult save_game(void) {
    if (!storage_ok) return SAVE_IO_ERROR;
    SaveResult r = save_write(&world, SAVE_PATH);
    if (r == SAVE_OK) saved_wave = world.wave;
    return r;
}

static SaveResult load_game(void) {
    if (!storage_ok) return SAVE_NO_FILE;
    SaveResult r = save_read(&world, SAVE_PATH);
    if (r == SAVE_OK) {
        fx_clear();
        saved_wave = world.wave;
        center_cursor();
        /* belts and drills show their new frame at once */
        conveyor_frame = drill_frame = -1;
    }
    return r;
}

/* returns 0 when the player wants to quit */
static int pause_input(u32 down, u32 rep) {
    int choose = -1;
    if (rep & KEY_UP)   { pause_sel = (pause_sel + PAUSE_COUNT - 1) % PAUSE_COUNT; ui_dirty = 1; }
    if (rep & KEY_DOWN) { pause_sel = (pause_sel + 1) % PAUSE_COUNT; ui_dirty = 1; }
    if (down & KEY_A) choose = pause_sel;
    if (down & (KEY_START | KEY_B)) choose = PAUSE_RESUME;
    ui_dirty |= choose >= 0;
    if (choose >= 0) fx_ui_sound(FX_SOUND_BUTTON);
    switch (choose) {
        case PAUSE_RESUME:
            paused = 0;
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
        case PAUSE_NEW:
            new_game();
            paused = 0;
            break;
        case PAUSE_QUIT:
            if (!storage_ok || world.game_over) return 0;
            if (save_game() == SAVE_OK) return 0;
            message = "No se pudo guardar; no salgo";
            break;
    }
    return 1;
}

/* returns 0 when the player wants to quit */
static int handle_input(void) {
    scanKeys();
    u32 down = keysDown(), held = keysHeld(), rep = keysDownRepeat();

    if (paused) return pause_input(down, rep);
    if (down & KEY_START) {
        paused = 1;
        pause_sel = PAUSE_RESUME;
        message = "";
        ui_dirty = 1;
        return 1;
    }
    if (world.game_over) {
        if (down & KEY_A) new_game();
        return 1;
    }
    if (down & KEY_SELECT) next_filter();
    handle_touch(down, held);
    if (down & KEY_L) { rotation = (rotation + 1) & 3; ui_dirty = 1; }
    if (down & KEY_R) { rotation = (rotation + 3) & 3; ui_dirty = 1; }
    if (down & KEY_X) { selected = (selected + 1) % MENU_COUNT; ui_dirty = 1; }
    if (down & KEY_Y) { selected = (selected + MENU_COUNT - 1) % MENU_COUNT; ui_dirty = 1; }

    int dir = -1;
    if (rep & KEY_RIGHT) dir = 0;
    else if (rep & KEY_UP) dir = 1;
    else if (rep & KEY_LEFT) dir = 2;
    else if (rep & KEY_DOWN) dir = 3;
    if (dir >= 0) step_cursor(dir, held & KEY_A, (held & KEY_B) && !(held & KEY_A));

    if (down & KEY_A) try_place(cur_x, cur_y, 0);
    if ((down & KEY_B) && !(held & KEY_TOUCH)) remove_at_cursor();
    return 1;
}

/* The camera follows the cursor when it gets near an edge of the map view
 * (not while the stylus is down, or the map would slide under it). */
#define CAM_MARGIN_X (3 * TILE_PX)
#define CAM_MARGIN_Y (2 * TILE_PX)
static void update_camera(void) {
    if (!touching_map) {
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
    }
    if (cam_x < 0) cam_x = 0;
    if (cam_y < 0) cam_y = 0;
    if (cam_x > WORLD_W * TILE_PX - SCREEN_W) cam_x = WORLD_W * TILE_PX - SCREEN_W;
    if (cam_y > WORLD_H * TILE_PX - MAP_H) cam_y = WORLD_H * TILE_PX - MAP_H;
}

/* ------------------------------------------------------------------ */

int main(int argc, char *argv[]) {
    (void)argc; (void)argv;

    video_init();
    storage_ok = fatInitDefault();
    SaveResult loaded = load_game();
    if (loaded != SAVE_OK) {
        world_generate(&world, seed);
        saved_wave = world.wave;
        center_cursor();
    }
    if (!storage_ok) message = "Sin tarjeta SD: no se guardara";
    else if (loaded == SAVE_OK) message = "Partida cargada";
    else if (loaded != SAVE_NO_FILE) message = save_result_text(loaded);
    update_camera();
    keysSetRepeat(15, 5);

    while (pmMainLoop()) {
        swiWaitForVBlank();
        /* VRAM/OAM writes right after vblank to avoid tearing */
        animate_tiles();
        draw_map();
        draw_toolbar();
        bgUpdate();
        oamUpdate(&oamMain);

        if (!handle_input()) break;
        if (!paused) {
            /* the ship follows the cursor and mines the ore under it */
            world_player_goal(&world, cur_x, cur_y);
            world_update(&world);
            fx_tick();
        }
        WorldEvent ev;
        while (world_poll_event(&ev)) fx_event(&ev, cam_x, cam_y);

        /* autosave when each wave arrives, like the original's autosave */
        if (storage_ok && world.wave != saved_wave && !world.game_over) {
            if (save_game() == SAVE_OK) message = "Guardado automatico";
            else { saved_wave = world.wave; message = "Error al autoguardar"; }
            ui_dirty = 1;
        }
        update_camera();
        draw_sprites();

        if (ui_dirty || (++frame % 15) == 0) draw_ui();
    }
    return 0;
}
