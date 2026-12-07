/*
 * Mindustry DSi - PC preview tool.
 * Renders what the top screen would show (floor + blocks + items) using the
 * same world and graphics code as the DS build, and writes a PPM image.
 *   make -C dsi/tests preview   ->  dsi/tests/preview.ppm
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "world.h"
#include "gfx.h"
#include "trig.h"
#include "techview.h"
#include "combat.h"
#include "sector.h"
#include "planetview.h"
#include "loadview.h"
#include "hud.h"
#include "logicview.h"
#include "infoview.h"

#define VIEW_W (24 * 16)
#define VIEW_H (18 * 16)

static World w;
static uint8_t tiles[GFX_COUNT * GFX_BYTES];
static uint16_t pal[256];
static uint8_t fb[VIEW_H][VIEW_W]; /* palette indices */
static uint8_t dfb[VIEW_H][VIEW_W]; /* decal layer (BG2), over the floor and under the blocks */

/* effects, as fx.c keeps them on the DS */
typedef struct { int x, y, big, age; } PFx;
typedef struct { int x, y, size; } PRubble;
typedef struct { int x, y, x2, y2, kind, age; } PBeam;
static PBeam pbeam[48];
static PFx pfx[32];
static PRubble prubble[16];
static int nrubble;

static void fx_step(void) {
    WorldEvent e;
    while (world_poll_event(&e)) {
        if (e.type == EV_BEAM) {
            for (int i = 0; i < 48; i++)
                if (!pbeam[i].age) { pbeam[i] = (PBeam){ e.x / 16, e.y / 16, e.x2 / 16, e.y2 / 16, e.arg, 1 }; break; }
            continue;
        }
        int big = e.type == EV_UNIT_DIED || e.type == EV_EXPLOSION || e.type == EV_BLOCK_DESTROYED;
        if (!big && e.type != EV_HIT) continue;
        for (int i = 0; i < 32; i++)
            if (!pfx[i].age) { pfx[i] = (PFx){ e.x / 16, e.y / 16, big, 1 }; break; }
        if (e.type == EV_BLOCK_DESTROYED && nrubble < 16)
            prubble[nrubble++] = (PRubble){ e.x / 16, e.y / 16, e.arg };
    }
    for (int i = 0; i < 32; i++)
        if (pfx[i].age && ++pfx[i].age > (pfx[i].big ? 30 : 14)) pfx[i].age = 0;
    for (int i = 0; i < 48; i++)
        if (pbeam[i].age && ++pbeam[i].age > gfx_beam_life[pbeam[i].kind]) pbeam[i].age = 0;
}

static void blit_tiles(uint8_t (*dst)[VIEW_W], const uint8_t *data, int n, int px, int py) {
    int tiles = n / 8;
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++) {
            uint8_t c = data[((y / 8) * tiles + x / 8) * 64 + (y % 8) * 8 + x % 8];
            if (c && px + x >= 0 && py + y >= 0 && px + x < VIEW_W && py + y < VIEW_H) dst[py + y][px + x] = c;
        }
}

/* a gfx with its extended palette (top screen), as the DS shows it */
static void blit_gfx(int gfx, int px, int py) {
    int pl = GFX_PAL_OF(gfx);
    gfx = GFX_ID(gfx);
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            int t = (y / 8) * 2 + x / 8;
            uint8_t c = tiles[gfx * GFX_BYTES + t * 64 + (y % 8) * 8 + x % 8];
            if (pl) c = gfx_ext_index(0, pl, c);
            if (c && px + x >= 0 && py + y >= 0 && px + x < VIEW_W && py + y < VIEW_H)
                fb[py + y][px + x] = c;
        }
}

/* Same as the DS hardware: an n x n affine sprite (not double size) with
 * the matrix from gfx_affine(), centred at (cx, cy). */
static void blit_affine_team(const uint8_t *data, int n, int angle, int cx, int cy, int team) {
    int pa, pb, pc, pd;
    gfx_affine(gfx_rotation_index(angle), &pa, &pb, &pc, &pd);
    int tiles = n / 8;
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++) {
            int X = x - n / 2, Y = y - n / 2;
            int u = ((pa * X + pb * Y) >> 8) + n / 2;
            int v = ((pc * X + pd * Y) >> 8) + n / 2;
            if (u < 0 || v < 0 || u >= n || v >= n) continue;
            uint8_t c = data[((v / 8) * tiles + u / 8) * 64 + (v % 8) * 8 + u % 8];
            int sx = cx - n / 2 + x, sy = cy - n / 2 + y;
            if (c && sx >= 0 && sy >= 0 && sx < VIEW_W && sy < VIEW_H)
                fb[sy][sx] = team < 0 ? gfx_shadow_index(fb[sy][sx]) : gfx_team_index(c, team);
        }
}

/* a 128 px unit as the DS draws it: four 64x64 affine sprites of double
 * size, each centred on its quarter turned with the unit */
static void blit_big_team(const uint8_t *data, int angle, int cx, int cy, int team) {
    int pa, pb, pc, pd;
    gfx_affine(gfx_rotation_index(angle), &pa, &pb, &pc, &pd);
    for (int q = 0; q < 4; q++) {
        int dx, dy;
        gfx_quarter_offset(angle, q, &dx, &dy);
        const uint8_t *quarter = data + q * 64 * 64;
        for (int y = 0; y < 128; y++)
            for (int x = 0; x < 128; x++) {
                int X = x - 64, Y = y - 64;
                int u = ((pa * X + pb * Y) >> 8) + 32, v = ((pc * X + pd * Y) >> 8) + 32;
                if (u < 0 || v < 0 || u >= 64 || v >= 64) continue;
                uint8_t c = quarter[((v / 8) * 8 + u / 8) * 64 + (v % 8) * 8 + u % 8];
                int sx = cx + dx - 64 + x, sy = cy + dy - 64 + y;
                if (c && sx >= 0 && sy >= 0 && sx < VIEW_W && sy < VIEW_H)
                fb[sy][sx] = team < 0 ? gfx_shadow_index(fb[sy][sx]) : gfx_team_index(c, team);
            }
    }
}

static void blit_affine(const uint8_t *data, int n, int angle, int cx, int cy) {
    blit_affine_team(data, n, angle, cx, cy, TEAM_SHARDED);
}

static void blit_item(int item, int px, int py) {
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++) {
            uint8_t c = gfx_item_sprite((ItemId)item)[y * 8 + x];
            int X = px + x, Y = py + y;
            if (c && X >= 0 && Y >= 0 && X < VIEW_W && Y < VIEW_H) fb[Y][X] = c;
        }
}

/* Draw the view with its top-left corner at (ox, oy) pixels into a PPM. */
static int edge_keys;
static void render(int ox, int oy, const char *path) {
    memset(fb, 0, sizeof(fb));
    memset(dfb, 0, sizeof(dfb));
    /* lighting, and the floor with its edges, quarter by quarter as main.c */
    static uint8_t light[(VIEW_H / 16) * (VIEW_W / 16)];
    static uint32_t keys[(VIEW_H / 16) * (VIEW_W / 16) * 4];
    edge_keys = 0;
    gfx_light_levels(&w, ox / 16, oy / 16, VIEW_W / 16, VIEW_H / 16, light);
    for (int ty = 0; ty < VIEW_H / 16; ty++)
        for (int tx = 0; tx < VIEW_W / 16; tx++) {
            int fg = gfx_shade(gfx_floor_at(&w, ox / 16 + tx, oy / 16 + ty), light[ty * (VIEW_W / 16) + tx]);
            blit_gfx(fg, tx * 16, ty * 16);
            for (int q = 0; q < 4; q++) {
                uint32_t key = gfx_floor_edge(&w, ox / 16 + tx, oy / 16 + ty, fg, q);
                if (!key) continue;
                /* the distinct quarters main.c would cache (the DS sees
                 * 17x13 tiles of these 24x18) */
                int seen = 0;
                for (int k = 0; k < edge_keys && !seen; k++) seen = keys[k] == key;
                if (!seen) keys[edge_keys++] = key;
                uint8_t quarter[64];
                gfx_floor_edge_tile(tiles, key, quarter);
                for (int p = 0; p < 64; p++) {
                    uint8_t c = quarter[p];
                    if (c && GFX_PAL_OF(fg)) c = gfx_ext_index(0, GFX_PAL_OF(fg), c);
                    fb[ty * 16 + (q >> 1) * 8 + p / 8][tx * 16 + (q & 1) * 8 + p % 8] = c;
                }
            }
        }
    /* rubble decals: 16 px pieces of the GFX_RUBBLE* tiles */
    for (int i = 0; i < nrubble; i++) {
        PRubble *r = &prubble[i];
        int k = r->size == 3 ? 3 : 2;
        int base = r->size == 1 ? GFX_RUBBLE1 : r->size == 2 ? GFX_RUBBLE2 : GFX_RUBBLE3;
        for (int py = 0; py < k; py++)
            for (int px = 0; px < k; px++)
                blit_tiles(dfb, &tiles[(base + py * k + px) * GFX_BYTES], 16,
                           r->x - 8 * k + px * 16 - ox, r->y - 8 * k + py * 16 - oy);
    }
    static uint16_t plans[(VIEW_H / 16) * (VIEW_W / 16)];
    gfx_plan_map(&w, ox / 16, oy / 16, VIEW_W / 16, VIEW_H / 16, plans);
    for (int ty = 0; ty < VIEW_H / 16; ty++)
        for (int tx = 0; tx < VIEW_W / 16; tx++) {
            int g = gfx_block_planned(&w, ox / 16 + tx, oy / 16 + ty, plans[ty * (VIEW_W / 16) + tx] - 1);
            if (!g) continue;
            int level = light[ty * (VIEW_W / 16) + tx];
            if (world_derelict(&w, ox / 16 + tx, oy / 16 + ty) && level < 2) level = 2;
            g = gfx_shade(g, level);
            uint32_t wkey = gfx_wall_shade(&w, ox / 16 + tx, oy / 16 + ty);
            uint8_t pic[GFX_BYTES];
            const uint8_t *dpx = 0;
            int dres = 0;
            Tile *dt = world_tile(&w, ox / 16 + tx, oy / 16 + ty);
            if (!wkey && dt && block_is_display(dt->block)) {
                int dx, dy;
                world_origin(&w, ox / 16 + tx, oy / 16 + ty, &dx, &dy);
                dpx = logic_display_pixels(&w, dx, dy, &dres, 0);
            }
            if (dpx) {
                /* a logic display's picture, as main.c puts it in a slot */
                int size = block_defs[dt->block].size;
                gfx_display_tile(tiles, g, dpx, dres, size * 8 - logic_display_size(dt->block) / 4,
                                 dt->part % size, dt->part / size, pic);
                for (int y = 0; y < 16; y++)
                    for (int x = 0; x < 16; x++) {
                        uint8_t c = pic[((y / 8) * 2 + x / 8) * 64 + (y % 8) * 8 + x % 8];
                        if (c) fb[ty * 16 + y][tx * 16 + x] = c;
                    }
            } else if (wkey) {
                /* the smooth darkness of walls, as main.c puts it in a slot
                 * (with only the light's shade on top) */
                g = gfx_shade(GFX_ID(g), light[ty * (VIEW_W / 16) + tx]);
                gfx_wall_shade_tile(tiles, wkey, pic);
                for (int y = 0; y < 16; y++)
                    for (int x = 0; x < 16; x++) {
                        uint8_t c = pic[((y / 8) * 2 + x / 8) * 64 + (y % 8) * 8 + x % 8];
                        if (c && GFX_PAL_OF(g)) c = gfx_ext_index(0, GFX_PAL_OF(g), c);
                        if (c) fb[ty * 16 + y][tx * 16 + x] = c;
                    }
            } else
                blit_gfx(g, tx * 16, ty * 16);
            for (int y = 0; y < 16; y++)   /* blocks hide the decals under them */
                for (int x = 0; x < 16; x++) {
                    int t = (y / 8) * 2 + x / 8;
                    if (tiles[GFX_ID(g) * GFX_BYTES + t * 64 + (y % 8) * 8 + x % 8]) dfb[ty * 16 + y][tx * 16 + x] = 0;
                }
        }
    for (int ty = 0; ty < VIEW_H / 16; ty++)
        for (int tx = 0; tx < VIEW_W / 16; tx++) {
            Tile *t = world_tile(&w, ox / 16 + tx, oy / 16 + ty);
            if (!t || !t->item) continue;
            int px = tx * 16 + 8, py = ty * 16 + 8, sdx, sdy, pct;
            if (world_stack_pos(&w, ox / 16 + tx, oy / 16 + ty, &sdx, &sdy, &pct)) {
                /* the plastanium conveyor's stack, as main.c draws it */
                px += sdx * 16 * (100 - pct) / 100;
                py += sdy * 16 * (100 - pct) / 100;
                for (int y = 0; y < 16; y++)
                    for (int x = 0; x < 16; x++) {
                        uint8_t c = spr_stack[((y / 8) * 2 + x / 8) * 64 + (y % 8) * 8 + x % 8];
                        int X = px - 8 + x, Y = py - 8 + y;
                        if (c && X >= 0 && Y >= 0 && X < VIEW_W && Y < VIEW_H) fb[Y][X] = c;
                    }
                blit_item(t->item, px - 4, py - 4);
                continue;
            }
            if (block_is_conveyor(t->block)) {
                uint8_t items[CONVEYOR_CAPACITY], pos[CONVEYOR_CAPACITY];
                int n = world_conveyor_items(t, items, pos);
                for (int k = 0; k < n; k++) {
                    int off = pos[k] * 16 / CONVEYOR_ONE - 8;
                    blit_item(items[k], px + dir_dx[t->rot] * off - 4, py + dir_dy[t->rot] * off - 4);
                }
                continue;
            } else if (t->block != BLOCK_ROUTER) continue;
            blit_item(t->item, px - 4, py - 4);
        }

    /* bridges between linked bridge conveyors, as main.c draws them */
    for (int ty = -MAX_BRIDGE_RANGE; ty < VIEW_H / 16; ty++)
        for (int tx = -MAX_BRIDGE_RANGE; tx < VIEW_W / 16; tx++) {
            int bx = ox / 16 + tx, by = oy / 16 + ty, lx, ly;
            if (!world_bridge_link(&w, bx, by, &lx, &ly)) continue;
            int kind = gfx_bridge_kind(world_tile(&w, bx, by)->block);
            int sx = lx > bx ? 1 : lx < bx ? -1 : 0, sy = ly > by ? 1 : ly < by ? -1 : 0;
            for (int x = bx + sx, y = by + sy; x != lx || y != ly; x += sx, y += sy) {
                const uint8_t *seg = gfx_bridge_segment(kind, sx == 0);
                for (int py = 0; py < 16; py++)
                    for (int px = 0; px < 16; px++) {
                        uint8_t c = seg[((py / 8) * 2 + px / 8) * 64 + (py % 8) * 8 + px % 8];
                        int X = x * 16 - ox + px, Y = y * 16 - oy + py;
                        if (c && X >= 0 && Y >= 0 && X < VIEW_W && Y < VIEW_H) fb[Y][X] = c;
                    }
            }
        }

    /* the decal layer (BG2: rubble, opaque) between the floor and the blocks */
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < VIEW_W; x++)
            if (dfb[y][x]) fb[y][x] = dfb[y][x];

    /* turret heads, units, bullets (sub units -> 16 px per tile) */
    for (int ty = -2; ty < VIEW_H / 16; ty++)
        for (int tx = -2; tx < VIEW_W / 16; tx++) {
            Tile *t = world_tile(&w, ox / 16 + tx, oy / 16 + ty);
            int n;
            if (!t || t->part || !gfx_turret_head_sprite(t->block, &n)) continue;
            int half = block_defs[t->block].size * 8;
            blit_affine(gfx_turret_head_sprite(t->block, 0), n, t->rot, tx * 16 + half, ty * 16 + half);
        }
    /* the flying units' shadows, under every unit */
    for (int i = 0; i < MAX_UNITS; i++) {
        Unit *u = &w.units[i];
        if (!u->alive || !unit_defs[u->type].flying) continue;
        int n;
        const uint8_t *spr = gfx_unit_sprite(u->type, &n);
        int cx = u->x / 16 - ox + GFX_SHADOW_DX, cy = u->y / 16 - oy + GFX_SHADOW_DY;
        if (n == 128) blit_big_team(spr, u->angle, cx, cy, -1);
        else blit_affine_team(spr, n, u->angle, cx, cy, -1);
    }
    /* the boulders (over the shadows, as on the DS) */
    for (int ty = -1; ty <= VIEW_H / 16; ty++)
        for (int tx = -1; tx <= VIEW_W / 16; tx++) {
            int b = gfx_boulder(&w, ox / 16 + tx, oy / 16 + ty);
            if (b < 0) continue;
            const uint8_t *spr = gfx_boulder_sprite(b);
            for (int y = 0; y < 32; y++)
                for (int x = 0; x < 32; x++) {
                    int sx = tx * 16 - ox % 16 + 8 - 16 + x, sy = ty * 16 - oy % 16 + 8 - 16 + y;
                    int c = spr[((y / 8) * 4 + x / 8) * 64 + (y % 8) * 8 + x % 8];   /* 8x8 tiles */
                    if (c && sx >= 0 && sy >= 0 && sx < VIEW_W && sy < VIEW_H) fb[sy][sx] = (uint8_t)c;
                }
        }
    /* units on payload conveyors and routers, under the others */
    for (int ty = -3; ty <= VIEW_H / 16; ty++)
        for (int tx = -3; tx <= VIEW_W / 16; tx++) {
            int32_t ux, uy;
            int angle, type = world_payload(&w, ox / 16 + tx, oy / 16 + ty, &ux, &uy, &angle);
            if (type < 0) continue;
            int n;
            const uint8_t *spr = gfx_unit_sprite(type, &n);
            if (n == 128) blit_big_team(spr, angle, ux / 16 - ox, uy / 16 - oy, TEAM_SHARDED);
            else blit_affine_team(spr, n, angle, ux / 16 - ox, uy / 16 - oy, TEAM_SHARDED);
        }
    for (int air = 0; air <= 1; air++)
        for (int i = MAX_UNITS - 1; i >= 0; i--) {
            Unit *u = &w.units[i];
            if (!u->alive || unit_defs[u->type].flying != air) continue;
            int n;
            const uint8_t *spr = gfx_unit_sprite(u->type, &n);
            if (n == 128) blit_big_team(spr, u->angle, u->x / 16 - ox, u->y / 16 - oy, u->team);
            else blit_affine_team(spr, n, u->angle, u->x / 16 - ox, u->y / 16 - oy, u->team);
        }
    /* mining beam (dots of the ore's icon), as main.c draws it */
    const Unit *p = world_player(&w);
    if (p && w.mine_x >= 0 && w.mine_timer > 0)
        for (int k = 1; k <= 4; k++) {
            int ex = w.mine_x * 16 + 8, ey = w.mine_y * 16 + 8, f = k * 4;
            blit_item(ITEM_COPPER, ex + (p->x / 16 - ex) * f / 17 - 4 - ox, ey + (p->y / 16 - ey) * f / 17 - 4 - oy);
        }
    for (int i = 0; i < MAX_BULLETS; i++) {
        Bullet *b = &w.bullets[i];
        if (!b->alive) continue;
        int ang = trig_atan2(-b->vy, b->vx);
        blit_affine(gfx_bullet_sprite(b->type), SPR_BULLET_PX, ang, b->x / 16 - ox, b->y / 16 - oy);
    }

    /* beams: 32 px pieces, as fx.c draws them */
    for (int i = 0; i < 48; i++) {
        PBeam *b = &pbeam[i];
        if (!b->age) continue;
        int dx = b->x2 - b->x, dy = b->y2 - b->y;
        int len = isqrt((uint32_t)(dx * dx + dy * dy));
        if (!len) continue;
        int n = (len + 31) / 32, ang = trig_atan2(-dy, dx);
        for (int k = 0; k < n; k++)
            blit_affine(gfx_beam_sprite(b->kind), 32, ang, b->x + dx * (2 * k + 1) / (2 * n) - ox,
                        b->y + dy * (2 * k + 1) / (2 * n) - oy);
    }
    /* effects on top: Fx.explosion (64 px) and Fx.hitBulletSmall (16 px) */
    for (int i = 0; i < 32; i++) {
        PFx *e = &pfx[i];
        if (!e->age) continue;
        if (e->big) blit_tiles(fb, spr_fx_explosion[(e->age - 1) * SPR_FX_EXPLOSION_FRAMES / 30], 64,
                               e->x - 32 - ox, e->y - 32 - oy);
        else blit_tiles(fb, spr_fx_hit[(e->age - 1) * SPR_FX_HIT_FRAMES / 14], 16, e->x - 8 - ox, e->y - 8 - oy);
    }

    FILE *f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", VIEW_W, VIEW_H);
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < VIEW_W; x++) {
            uint16_t c = pal[fb[y][x]];
            int r = (c & 31), g = (c >> 5) & 31, b = (c >> 10) & 31;
            uint8_t rgb[3] = { (uint8_t)(r << 3), (uint8_t)(g << 3), (uint8_t)(b << 3) };
            fwrite(rgb, 1, 3, f);
        }
    fclose(f);
}

static void rgb_at(int x, int y, uint8_t rgb[3]) {
    uint16_t c = pal[fb[y][x]];
    int r = (c & 31), g = (c >> 5) & 31, b = (c >> 10) & 31;
    rgb[0] = (uint8_t)(r << 3); rgb[1] = (uint8_t)(g << 3); rgb[2] = (uint8_t)(b << 3);
}

static void put_rgb(FILE *f, uint16_t c) {
    uint8_t rgb[3] = { (uint8_t)((c & 31) << 3), (uint8_t)(((c >> 5) & 31) << 3), (uint8_t)(((c >> 10) & 31) << 3) };
    fwrite(rgb, 1, 3, f);
}

/* a cell: tile in the whole buffer, the bottom screen's extended palette
 * in bits 16.. */
static uint8_t tile_px(int cell, int x, int y) {
    uint8_t c = tiles[(cell & 0xffff) * 64 + y * 8 + x];
    return gfx_ext_index(1, cell >> 16, c);
}

/* The top screen as the ROM shows it: 256x184 of the last render from
 * (x0, y0) and the core's items strip below, with the ship's health (as
 * draw_strip in main.c); `touch`: the game on the touch screen, with its
 * buttons over the corner. */
static int screen_desc = -1;   /* the description box over the top (draw_description), -1 none */

static void world_screen(int x0, int y0, const char *path, int touch) {
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6\n256 192\n255\n");
    static uint16_t cells[DESC_MAX_ROWS][DESC_COLS], desc_pal[2][256];
    static uint8_t desc_tiles[DESC_TILES * GFX_TILE_BYTES];
    gfx_build_desc_tiles(desc_tiles);
    gfx_desc_ext_palette(desc_pal[0], 0);
    gfx_desc_ext_palette(desc_pal[1], 1);
    int desc_rows = screen_desc >= 0 && !touch ? gfx_desc_layout((TechContent)screen_desc, cells) : 0;
    uint8_t s[32];
    int strip[32];
    gfx_fill_strip(&w, s);
    for (int c = 0; c < 32; c++) strip[c] = STRIP_FIRST_TILE + s[c];
    for (int y = 0; y < 192; y++)
        for (int x = 0; x < 256; x++) {
            int b = x / 16;
            if (y / 8 < desc_rows) {
                uint16_t cell = cells[y / 8][x / 8];
                put_rgb(f, desc_pal[cell & DESC_ACCENT ? 1 : 0]
                               [desc_tiles[(cell & ~DESC_ACCENT) * GFX_TILE_BYTES + (y % 8) * 8 + x % 8]]);
            } else if (touch && y < 16 && b < TOUCH_BTNS) {
                put_rgb(f, pal[tile_px((GFX_HUD + touch_btn_icon[b]) * 4 + (y / 8) * 2 + (x / 8) % 2, x % 8, y % 8)]);
            } else if (y < 184) {
                uint8_t rgb[3];
                rgb_at(x0 + x, y0 + y, rgb);
                fwrite(rgb, 1, 3, f);
            } else {
                put_rgb(f, pal[tile_px(strip[x / 8], x % 8, y - 184)]);
            }
        }
    fclose(f);
}

static void top_screen(int x0, int y0, const char *path) { world_screen(x0, y0, path, 0); }

/* The description box over a HUD picture and its text file, as
 * draw_sub_description in main.c draws it with the HUD on the top screen:
 * the frame and black over the rows it covers, their text replaced. */
static void hud_description(TechContent c, const char *path, const char *text_path) {
    static uint16_t cells[DESC_MAX_ROWS][DESC_COLS];
    static uint8_t desc_tiles[DESC_TILES * GFX_TILE_BYTES], img[192][256][3];
    static char lines[256][80];
    gfx_build_desc_tiles(desc_tiles);
    int rows = gfx_desc_layout(c, cells), n = 0;
    FILE *f = fopen(path, "rb");
    if (!f || fscanf(f, "P6 256 192 255") < 0 || fgetc(f) == EOF || fread(img, 1, sizeof(img), f) != sizeof(img)) {
        if (f) fclose(f);
        return;
    }
    fclose(f);
    for (int y = 0; y < rows * 8; y++)
        for (int x = 0; x < 256; x++) {
            int code = cells[y / 8][x / 8] & ~DESC_ACCENT;
            if (code >= DESC_GLYPH) code = DESC_GLYPH;   /* black: the console draws the letters */
            uint16_t col = pal[desc_tiles[code * GFX_TILE_BYTES + (y % 8) * 8 + x % 8]];
            img[y][x][0] = (uint8_t)((col & 31) << 3);
            img[y][x][1] = (uint8_t)(((col >> 5) & 31) << 3);
            img[y][x][2] = (uint8_t)(((col >> 10) & 31) << 3);
        }
    if (!(f = fopen(path, "wb"))) return;
    fprintf(f, "P6\n256 192\n255\n");
    fwrite(img, 1, sizeof(img), f);
    fclose(f);
    if (!(f = fopen(text_path, "r"))) return;
    while (n < 256 && fgets(lines[n], sizeof(lines[n]), f))
        if (atoi(lines[n]) >= rows) n++;   /* the HUD's text outside the box */
    fclose(f);
    if (!(f = fopen(text_path, "w"))) return;
    for (int i = 0; i < n; i++) fputs(lines[i], f);
    for (int r = 0; r < rows; r++) {
        char text[DESC_COLS + 1];
        int len = 0, accent = 0;
        for (int k = 1; k < DESC_COLS - 1; k++) {
            int code = cells[r][k] & ~DESC_ACCENT;
            if (code < DESC_GLYPH) continue;
            accent = cells[r][k] & DESC_ACCENT;
            text[len++] = (char)(code - DESC_GLYPH + 32);
        }
        while (len && text[len - 1] == ' ') len--;
        text[len] = 0;
        if (len) fprintf(f, "%d 1 {%d}%s\n", r, accent ? TEXT_ACCENT : TEXT_LIGHT, text);
    }
    fclose(f);
}

/* The bottom screen during a game (like draw_sub_layer, draw_sub_sprites and
 * draw_game_text in main.c, layout in hud.h); the text goes to a side file,
 * one "row col {colour}text" per line, that tools put on top. */
static void bottom_screen(int cam_x, int cam_y, BlockId sel, int rotation, const char *path, const char *text_path) {
    static uint8_t px[192][256], frames[FRAME_KINDS][9 * 64], item_tile[64];
    for (int k = 0; k < FRAME_KINDS; k++) gfx_build_frame(frames[k], k);
    int cells[24][32], over[24][32];   /* over: -1 none, frame part, 1000 + item */
    for (int r = 0; r < 24; r++)
        for (int c = 0; c < 32; c++) { cells[r][c] = -1; over[r][c] = -1; }
    #define ICON(col, row, g) \
        for (int k = 0; k < 4; k++) cells[(row) + k / 2][(col) + k % 2] = (GFX_ID(g) * 4 + k) | (GFX_PAL_OF(g) << 16)
    #define BORDER(col, row, wd, ht) \
        for (int r = 0; r < (ht); r++) for (int c = 0; c < (wd); c++) \
            if (r == 0 || c == 0 || r == (ht) - 1 || c == (wd) - 1) \
                over[(row) + r][(col) + c] = (r == 0 ? 0 : r == (ht) - 1 ? 2 : 1) * 3 + (c == 0 ? 0 : c == (wd) - 1 ? 2 : 1)
    ICON(HUD_MENU_COL, HUD_BAR_ROW, GFX_HUD + HUD_ICON_MENU);
    ICON(HUD_PAUSE_COL, HUD_BAR_ROW, GFX_HUD + HUD_ICON_PAUSE);
    ICON(HUD_TREE_COL, HUD_BAR_ROW, GFX_HUD + HUD_ICON_TREE);
    ICON(HUD_SWAP_COL, HUD_BAR_ROW, GFX_HUD + HUD_ICON_SWAP);
    ICON(HUD_UNDO_COL, HUD_BAR_ROW, GFX_HUD + HUD_ICON_UNDO);
    ICON(HUD_CANCEL_COL, HUD_BAR_ROW, GFX_HUD + HUD_ICON_CANCEL);
    ICON(HUD_INFO_COL, HUD_BAR_ROW, GFX_HUD + HUD_ICON_INFO);
    BORDER(0, HUD_WAVE_ROW, HUD_WAVE_W, HUD_WAVE_H);
    ICON(HUD_SHIP_COL, HUD_SHIP_ROW + 1, GFX_SHIP);
    /* the ship's health bars (over: 2000 + tile, + 100 flipped) */
    for (int c = 0; c < SIDEBAR_CELLS; c++) {
        int t = c * 9 + sidebar_fill(c, gfx_ship_health_px(&w));
        over[HUD_SHIP_ROW + c][HUD_SHIP_COL] = 2000 + t;
        over[HUD_SHIP_ROW + c][HUD_SHIP_COL + 1] = 2100 + t;
    }
    ICON(HUD_SKIP_COL, HUD_SKIP_ROW, GFX_HUD + HUD_ICON_PLAY);
    BORDER(HUD_PANEL_COL, HUD_INFO_ROW, HUD_PANEL_W, HUD_INFO_H);
    ICON(HUD_TEXT_COL, HUD_INFO_ROW + 1, gfx_icon(sel, w.unlocked[sel] ? ICON_NORMAL : ICON_LOCKED));
    BORDER(HUD_PANEL_COL, HUD_GRID_ROW, HUD_PANEL_W, HUD_GRID_H);
    int cat = block_category[sel];
    for (int c = 0; c < CAT_COUNT; c++) ICON(HUD_CAT_COL + (c % 2) * 2, HUD_CAT_ROW + (c / 2) * 2, GFX_TAB + c * 2 + (c == cat));
    if (block_defs[sel].rotatable) ICON(HUD_ROTATE_COL, HUD_ROTATE_ROW, GFX_ROTATE);
    int sl = 0, sel_col = -1, sel_row = 0;
    for (int i = 0; i < (int)(sizeof(build_menu) / sizeof(build_menu[0])) && sl < ICON_SLOTS; i++) {
        BlockId b = build_menu[i];
        if (block_category[b] != cat) continue;
        int col = ICON_COL + (sl % ICON_COLS) * ICON_PITCH, row = ICON_ROW + (sl / ICON_COLS) * ICON_PITCH;
        ICON(col, row, gfx_icon(b, b == sel ? ICON_SELECTED : w.unlocked[b] ? ICON_NORMAL : ICON_LOCKED));
        if (b == sel) { sel_col = col; sel_row = row; }
        sl++;
    }
    FILE *f = fopen(text_path, "w");
    if (!f) return;
    int k = 0;
    for (int i = ITEM_COPPER; i < ITEM_COUNT && k < 4; i++)
        if (block_defs[sel].cost[i]) {
            int row = HUD_INFO_ROW + 3 + k / 2, col = HUD_TEXT_COL + (k % 2) * HUD_COST_PITCH, c = block_defs[sel].cost[i];
            over[row][col] = 1000 + i;
            fprintf(f, c >= 10000 ? "%d %d {%d}%dk\n" : "%d %d {%d}%d\n", row, col + 1,
                    w.core_items[i] >= (uint32_t)c ? TEXT_LIGHT : TEXT_RED, c >= 10000 ? c / 1000 : c);
            k++;
        }
    #undef ICON
    #undef BORDER
    for (int r = 0; r < 24; r++)
        for (int c = 0; c < 32; c++)
            for (int y = 0; y < 8; y++)
                for (int x = 0; x < 8; x++) {
                    int o = over[r][c];
                    uint8_t v = 0;
                    if (o >= 2000) {
                        int t = (o - 2000) % 100, flip = o >= 2100;
                        v = tiles[(GFX_SIDEBAR * 4 + t) * 64 + y * 8 + (flip ? 7 - x : x)];
                    } else if (o >= 1000) {
                        gfx_build_item_on_black(item_tile, (ItemId)(o - 1000));
                        v = item_tile[y * 8 + x];
                    } else if (o >= 0) {
                        v = frames[FRAME_GRAY][o * 64 + y * 8 + x];
                    }
                    if (!v) v = cells[r][c] >= 0 ? tile_px(cells[r][c], x, y) : frames[FRAME_GRAY][4 * 64 + y * 8 + x];
                    px[r * 8 + y][c * 8 + x] = v;
                }
    if (sel_col >= 0)   /* the selection frame (a sprite on the DS) */
        for (int y = 0; y < 16; y++)
            for (int x = 0; x < 16; x++)
                if (x == 0 || y == 0 || x == 15 || y == 15) px[sel_row * 8 + y][sel_col * 8 + x] = SPR_PAL_WHITE;
    int mx = MINI_COL * 8, my = MINI_ROW * 8;
    for (int y = 0; y < MINI_SIZE; y++)
        for (int x = 0; x < MINI_SIZE; x++)
            px[my + y][mx + x] = gfx_minimap_pixel(&w, x * MINI_SCALE, y * MINI_SCALE, MINI_SCALE);
    for (int i = 0; i < MAX_UNITS; i++) {
        Unit *u = &w.units[i];
        if (!u->alive) continue;
        int n = i == PLAYER_UNIT ? 3 : 2;
        uint8_t c = i == PLAYER_UNIT ? SPR_PAL_WHITE : gfx_team_color(u->team);
        for (int y = 0; y < n; y++)
            for (int x = 0; x < n; x++)
                px[my + u->y / (SUB_PER_TILE * MINI_SCALE) - 1 + y][mx + u->x / (SUB_PER_TILE * MINI_SCALE) - 1 + x] = c;
    }
    /* the camera's view, as the DS's 8x8 sprite */
    int fx = mx + cam_x / (16 * MINI_SCALE), fy = my + cam_y / (16 * MINI_SCALE);
    for (int y = 0; y < 6; y++)
        for (int x = 0; x < 8; x++)
            if (x == 0 || y == 0 || x == 7 || y == 5) px[fy + y][fx + x] = SPR_PAL_WHITE;
    FILE *img = fopen(path, "wb");
    if (img) {
        fprintf(img, "P6\n256 192\n255\n");
        for (int y = 0; y < 192; y++)
            for (int x = 0; x < 256; x++) put_rgb(img, pal[px[y][x]]);
        fclose(img);
    }

    /* the text, as draw_game_text */
    int secs = w.wave_timer / 60, n = world_unit_count(&w, TEAM_CRUX);
    fprintf(f, "%d %d {%d}Oleada %d\n", HUD_WAVE_ROW + 1, HUD_WAVE_TEXT, TEXT_ACCENT, w.wave + 1);
    fprintf(f, "%d %d {%d}Proxima %d:%02d\n", HUD_WAVE_ROW + 2, HUD_WAVE_TEXT, TEXT_LIGHT, secs / 60, secs % 60);
    fprintf(f, "%d %d {%d}%d enemigo%s\n", HUD_WAVE_ROW + 3, HUD_WAVE_TEXT, n ? TEXT_WHITE : TEXT_GRAY, n, n == 1 ? "" : "s");
    fprintf(f, "%d %d {%d}Nucleo %d\n", HUD_WAVE_ROW + 4, HUD_WAVE_TEXT, TEXT_LIGHT, world_core_health(&w));
    /* the name over two lines of 10 columns, cut at a space */
    const char *name = block_defs[sel].label;
    int width = HUD_TEXT_W - 3, len = (int)strlen(name), cut = len;
    if (len > width) { cut = width; while (cut > 0 && name[cut] != ' ') cut--; if (!cut) cut = width; }
    fprintf(f, "%d %d %.*s\n", HUD_INFO_ROW + 1, HUD_TEXT_COL + 3, cut, name);
    if (cut < len) fprintf(f, "%d %d %.*s\n", HUD_INFO_ROW + 2, HUD_TEXT_COL + 3, width, name + cut + (name[cut] == ' '));
    if (w.unlocked[sel]) fprintf(f, "%d %d {%d}Rotar %s\n", HUD_INFO_ROW + 5, HUD_TEXT_COL, TEXT_GRAY, rotation == 0 ? "->" : "");
    else fprintf(f, "%d %d {%d}Bloqueado\n", HUD_INFO_ROW + 5, HUD_TEXT_COL, TEXT_RED);
    char cursor_name[HUD_PANEL_W + 1];
    gfx_short_label(block_defs[BLOCK_DRILL].label, HUD_PANEL_W, cursor_name);
    fprintf(f, "%d %d {%d}%s\n%d %d {%d}Vida 160\n", HUD_CURSOR_ROW, HUD_PANEL_COL, TEXT_ACCENT, cursor_name,
            HUD_CURSOR_ROW + 1, HUD_PANEL_COL, TEXT_LIGHT);
    fprintf(f, "%d %d Construido\n%d %d {%d}Nave %d\n", HUD_MSG_ROW, HUD_PANEL_COL, HUD_HELP_ROW, HUD_PANEL_COL, TEXT_GRAY,
            w.units[PLAYER_UNIT].health);
    fclose(f);
}

/* A bottom screen from 8x8 cells (tile indices) to a PPM. */
static void cells_ppm(int cells[24][32], int scroll_y, const char *path) {
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6\n256 192\n255\n");
    for (int y = 0; y < 192; y++)
        for (int x = 0; x < 256; x++) {
            int Y = (y + scroll_y) % 192;
            put_rgb(f, pal[tile_px(cells[Y / 8][x / 8], x % 8, Y % 8)]);
        }
    fclose(f);
}

static void fill_cells(int cells[24][32], int tile) {
    for (int r = 0; r < 24; r++)
        for (int c = 0; c < 32; c++) cells[r][c] = tile;
}

static void put_icon(int cells[24][32], int col, int row, int gfx) {
    for (int k = 0; k < 4; k++) cells[row + k / 2][col + k % 2] = gfx * 4 + k;
}

/* The title menu (like draw_title / draw_title_layer in main.c): the
 * world with the logo on top, the buttons below. */
static void title_screens(int x0, int y0) {
    FILE *f = fopen("preview_title_top.ppm", "wb");
    if (!f) return;
    fprintf(f, "P6\n256 192\n255\n");
    for (int y = 0; y < 192; y++)
        for (int x = 0; x < 256; x++) {
            int ly = y - 28;
            uint8_t c = 0;
            if (ly >= 0 && ly < 32) {
                int piece = x / 64, lx = x % 64;
                c = spr_logo[piece][((ly / 8) * 8 + lx / 8) * 64 + (ly % 8) * 8 + lx % 8];
            }
            if (c) put_rgb(f, pal[c]);
            else {
                uint8_t rgb[3];
                rgb_at(x0 + x, y0 + y, rgb);
                fwrite(rgb, 1, 3, f);
            }
        }
    fclose(f);

    static const char *items[6] = { "Continuar", "Partida libre", "Campana", "Opciones", "Acerca de", "Salir" };
    int cells[24][32];
    fill_cells(cells, GFX_BAR * 4);
    for (int i = 0; i < 6; i++) {
        int row = 4 + i * 3;
        for (int r = row; r < row + 2; r++)
            for (int c = 5; c < 27; c++) cells[r][c] = STRIP_FIRST_TILE + STRIP_BUTTON;
        put_icon(cells, 6, row, GFX_MENU_ICON + i * 2 + (i == 0));
    }
    cells_ppm(cells, 4, "preview_title_bottom.ppm");
    f = fopen("preview_title_bottom.txt", "w");
    if (!f) return;
    fprintf(f, "1 9 MINDUSTRY DSi\n");
    for (int i = 0; i < 6; i++) fprintf(f, "%d 8 %c%s\n", 4 + i * 3, i == 0 ? '>' : ' ', items[i]);
    fprintf(f, "23 0  pre-alfa - port de Mindustry\n");
    fclose(f);

    /* the options (draw_options / draw_options_layer) */
    fill_cells(cells, GFX_BAR * 4);
    for (int c = 1; c < 31; c++) cells[3][c] = STRIP_FIRST_TILE + STRIP_BUTTON;
    cells_ppm(cells, 0, "preview_options_bottom.ppm");
    f = fopen("preview_options_bottom.txt", "w");
    if (!f) return;
    static const char *opts[7][2] = {
        { "Volumen efectos", "80%" }, { "Autoguardado", "Si" }, { "Juego en tactil", "Si" },
        { "Mostrar FPS", "No" }, { "Velocidad cursor", "Normal" }, { "Restablecer", "" }, { "Volver", "" },
    };
    fprintf(f, "0 0  OPCIONES\n");
    for (int i = 0; i < 7; i++) {
        if (opts[i][1][0]) fprintf(f, "%d 1  %-17s< %-7s>\n", 3 + i * 2, opts[i][0], opts[i][1]);
        else fprintf(f, "%d 1  %s\n", 3 + i * 2, opts[i][0]);
    }
    fprintf(f, "21 0  Se guardan en mindustry-dsi.cfg\n22 0  Arriba/abajo, izq./der. o toca\n23 0  B: volver\n");
    fclose(f);
}


/* The information screen (main.c's draw_info_layer and draw_info) of a
 * block, scrolled to line `scroll`: picture and text file. */
static void info_screen(BlockId b, int scroll, const char *name) {
    enum { TOP = 4, ROWS = TECH_BACK_ROW - 4 };
    static InfoText t;
    static uint8_t frame[9 * 64], item[64];
    static int cell[24][32];   /* -1 black, 0..8 frame part, 100 + item, 200 + icon part */
    char path[64];
    infoview_build(b, &t);
    gfx_build_frame(frame, FRAME_GRAY);
    for (int r = 0; r < 24; r++)
        for (int c = 0; c < 32; c++) cell[r][c] = -1;
    for (int k = 0; k < 4; k++) cell[1 + k / 2][1 + k % 2] = 200 + k;
    for (int r = 0; r < ROWS && scroll + r < t.count; r++)
        if (t.lines[scroll + r].item) cell[TOP + r][1 + t.lines[scroll + r].indent] = 100 + t.lines[scroll + r].item;
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < TECH_BACK_W; c++)
            cell[TECH_BACK_ROW + r][TECH_BACK_COL + c] = (r == 0 ? 0 : r == 2 ? 2 : 1) * 3 + (c == 0 ? 0 : c == TECH_BACK_W - 1 ? 2 : 1);
    int icon = gfx_icon(b, ICON_NORMAL);
    snprintf(path, sizeof(path), "%s.ppm", name);
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6\n256 192\n255\n");
    for (int y = 0; y < 192; y++)
        for (int x = 0; x < 256; x++) {
            int v = cell[y / 8][x / 8], ix = x % 8, iy = y % 8;
            uint8_t c = gfx_black();
            if (v >= 200) c = tile_px((GFX_ID(icon) * 4 + v - 200) | (GFX_PAL_OF(icon) << 16), ix, iy);
            else if (v >= 100) { gfx_build_item_on_black(item, (ItemId)(v - 100)); c = item[iy * 8 + ix]; }
            else if (v >= 0) c = frame[v * 64 + iy * 8 + ix];
            put_rgb(f, pal[c ? c : gfx_black()]);
        }
    fclose(f);
    snprintf(path, sizeof(path), "%s.txt", name);
    if (!(f = fopen(path, "w"))) return;
    fprintf(f, "0 10 {%d}Informacion\n1 4 %s\n2 4 {%d}%s\n", TEXT_ACCENT, block_defs[b].label, TEXT_GRAY,
            category_labels[block_category[b]]);
    for (int r = 0; r < ROWS && scroll + r < t.count; r++) {
        const InfoLine *l = &t.lines[scroll + r];
        int col = 1 + l->indent + (l->item ? 2 : 0);
        fprintf(f, "%d %d {%d}%s\n", TOP + r, col, l->color, l->label);
        if (l->value[0]) fprintf(f, "%d %d %s\n", TOP + r, col + (int)strlen(l->label), l->value);
    }
    if (scroll > 0) fprintf(f, "%d 31 {%d}^\n", TOP, TEXT_ACCENT);
    if (scroll + ROWS < t.count) fprintf(f, "%d 31 {%d}v\n", TOP + ROWS - 1, TEXT_ACCENT);
    fprintf(f, "%d %d %s\n", TECH_BACK_ROW + 1, TECH_BACK_COL + (TECH_BACK_W - (int)strlen(TECH_BACK_LABEL)) / 2,
            TECH_BACK_LABEL);
    fclose(f);
}

/* The tech tree screen as main.c draws it (draw_tech_plane, draw_tech_layer,
 * draw_tech): the tree scrolled by (scx, scy) cells, node `sel` chosen. */
static void tech_screen(int scx, int scy, int sel, int collapsed, const char *name) {
    char path[64];
    static TechView v;
    static uint8_t frames[FRAME_KINDS][9 * 64], icon[4 * 64], line[64];
    for (int k = 0; k < FRAME_KINDS; k++) gfx_build_frame(frames[k], k);
    techview_init(&v);
    techview_update(&v, &w);
    /* BG1: the plane, as palette indices per screen pixel */
    static uint8_t px[192][256];
    for (int y = 0; y < 192; y++)
        for (int x = 0; x < 256; x++) {
            int cx = scx + x / 8, cy = scy + y / 8, ix = x % 8, iy = y % 8;
            int part, node = techview_node_at(&v, cx, cy, &part);
            uint8_t c;
            if (node >= 0) {
                TechContent b = v.nodes[node].content;
                int kx = part % 4, ky = part / 4;
                if (kx >= 1 && kx <= 2 && ky >= 1 && ky <= 2) {
                    gfx_build_node_icon(icon, tiles, b, techview_node_icon(&w, b));
                    c = icon[((ky - 1) * 2 + kx - 1) * 64 + iy * 8 + ix];
                } else {
                    int kind = node == sel ? FRAME_DOWN : techview_node_kind(&w, b);
                    int t = (ky == 0 ? 0 : ky == 3 ? 2 : 1) * 3 + (kx == 0 ? 0 : kx == 3 ? 2 : 1);
                    c = frames[kind][t * 64 + iy * 8 + ix];
                }
            } else {
                int in = cx >= 0 && cy >= 0 && cx < TECHVIEW_W && cy < TECHVIEW_H;
                gfx_build_line(line, in ? v.gray[cy][cx] : 0, in ? v.lit[cy][cx] : 0);
                c = line[iy * 8 + ix];
            }
            px[y][x] = c ? c : gfx_black();
        }
    /* BG2: frames (-2 - kind * 9 - part), item icons (1000 + item) */
    static int over[24][32];
    for (int r = 0; r < 24; r++)
        for (int c = 0; c < 32; c++) over[r][c] = -1;
    #define FRAME(col, row, wd, ht, kind) \
        for (int r = 0; r < (ht); r++) for (int c = 0; c < (wd); c++) \
            over[(row) + r][(col) + c] = -2 - ((kind) * 9 + (r == 0 ? 0 : r == (ht) - 1 ? 2 : 1) * 3 + \
                                              (c == 0 ? 0 : c == (wd) - 1 ? 2 : 1))
    snprintf(path, sizeof(path), "%s.txt", name);
    FILE *t = fopen(path, "w");
    if (!t) return;
    TechItems it;
    techview_items(&w, collapsed, &it);
    FRAME(0, 0, it.width, it.height, FRAME_GRAY);
    fprintf(t, "1 1 {%d}%s\n1 %d %s\n", TEXT_ACCENT, TECH_ITEMS_LABEL, it.width - 2,
            collapsed ? "\x83" : "\x82");
    if (!collapsed)
        for (int k = 0; k < it.count; k++) {
            over[2 + k][2 + it.amount_w] = 1000 + it.item[k];
            fprintf(t, "%d 1 %s\n%d %d {%d}%s\n", 2 + k, it.amount[k], 2 + k, 4 + it.amount_w, TEXT_LIGHT,
                    item_defs[it.item[k]].label);
        }
    FRAME(TECH_BACK_COL, TECH_BACK_ROW, TECH_BACK_W, 3, FRAME_GRAY);
    fprintf(t, "%d %d %s\n", TECH_BACK_ROW + 1, TECH_BACK_COL + (TECH_BACK_W - (int)strlen(TECH_BACK_LABEL)) / 2,
            TECH_BACK_LABEL);
    TechInfo info;
    techview_info(&w, v.nodes[sel].content, &info);
    int bc, br;
    if (techview_box_place(&v, sel, scx, scy, &info, &bc, &br)) {
        FRAME(bc, br, info.width, info.height, FRAME_GRAY);
        for (int i = 0; i < info.count; i++) {
            const TechLine *l = &info.lines[i];
            int c0 = bc + 1 + (l->item ? 2 : 0);
            if (l->item) over[br + 1 + i][bc + 1] = 1000 + l->item;
            fprintf(t, "%d %d {%d}%s\n", br + 1 + i, c0, l->name_color, l->name);
            if (l->amount[0])
                fprintf(t, "%d %d {%d}%s\n", br + 1 + i, c0 + (int)strlen(l->name), l->amount_color, l->amount);
        }
        if (info.button >= 0) {
            FRAME(bc + 1, br + info.button_row, info.width - 2, 3, info.button ? FRAME_ACCENT : FRAME_GRAY);
            fprintf(t, "%d %d {%d}%s\n", br + info.button_row + 1,
                    bc + (info.width - (int)strlen(TECH_RESEARCH_LABEL)) / 2, info.button ? TEXT_WHITE : TEXT_GRAY,
                    TECH_RESEARCH_LABEL);
        }
    }
    #undef FRAME
    fclose(t);
    snprintf(path, sizeof(path), "%s.ppm", name);
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6\n256 192\n255\n");
    for (int y = 0; y < 192; y++)
        for (int x = 0; x < 256; x++) {
            int o = over[y / 8][x / 8];
            uint8_t c = 0;
            if (o >= 1000) {
                gfx_build_item_on_black(line, (ItemId)(o - 1000));
                c = line[(y % 8) * 8 + x % 8];
            } else if (o <= -2) {
                int id = -2 - o;
                c = frames[id / 9][(id % 9) * 64 + (y % 8) * 8 + x % 8];
            }
            put_rgb(f, pal[c ? c : px[y][x]]);
        }
    fclose(f);
}

/* The blocks added later: bridge over walls, overflow gates, power and the
 * silicon smelter, large walls. Run for a while so things move. */
static void blocks_scene(void) {
    world_generate(&w, 0x4d494e44u);
    nrubble = 0;
    memset(pfx, 0, sizeof(pfx));
    int cx = w.core_x, cy = w.core_y;
    for (int y = cy - 9; y <= cy + 9; y++)
        for (int x = cx - 12; x <= cx + 12; x++) {
            Tile *t = world_tile(&w, x, y);
            if (t && t->block == BLOCK_ROCK) t->block = BLOCK_AIR;
        }
    w.core_items[ITEM_COPPER] = w.core_items[ITEM_LEAD] = 4000;
    w.wave_timer = 1 << 30;
    /* sand + coal line feeding a smelter powered by a generator over a node */
    for (int x = cx - 11; x <= cx - 7; x++) world_place(&w, BLOCK_CONVEYOR, x, cy - 6, 0);
    world_place(&w, BLOCK_SILICON_SMELTER, cx - 6, cy - 7, 0);
    world_tile(&w, cx - 6, cy - 7)->progress = 10;
    world_tile(&w, cx - 6, cy - 7)->aux = 10;
    world_place(&w, BLOCK_POWER_NODE, cx - 7, cy - 3, 0);
    world_place(&w, BLOCK_COMBUSTION_GENERATOR, cx - 10, cy - 3, 0);
    world_tile(&w, cx - 10, cy - 3)->progress = 10;
    world_tile(&w, cx - 10, cy - 3)->item = ITEM_COAL;
    for (int y = cy - 5; y <= cy - 2; y++) world_place(&w, BLOCK_CONVEYOR, cx - 4, y, 3);
    /* a bridge jumping over a wall line */
    world_place(&w, BLOCK_CONVEYOR, cx + 3, cy - 6, 0);
    world_place(&w, BLOCK_BRIDGE, cx + 4, cy - 6, 0);
    for (int x = cx + 5; x <= cx + 7; x++) world_place(&w, BLOCK_WALL_COPPER, x, cy - 6, 0);
    world_place(&w, BLOCK_BRIDGE, cx + 8, cy - 6, 0);
    world_place(&w, BLOCK_CONVEYOR, cx + 9, cy - 6, 0);
    /* a vertical bridge */
    world_place(&w, BLOCK_BRIDGE, cx + 10, cy - 1, 1);
    world_place(&w, BLOCK_BRIDGE, cx + 10, cy - 4, 1);
    /* overflow / underflow gates */
    world_place(&w, BLOCK_CONVEYOR, cx + 3, cy + 5, 0);
    world_place(&w, BLOCK_OVERFLOW_GATE, cx + 4, cy + 5, 0);
    world_place(&w, BLOCK_CONVEYOR, cx + 5, cy + 5, 0);
    world_place(&w, BLOCK_CONVEYOR, cx + 4, cy + 4, 1);
    world_place(&w, BLOCK_CONVEYOR, cx + 4, cy + 6, 3);
    world_place(&w, BLOCK_UNDERFLOW_GATE, cx + 7, cy + 5, 0);
    /* large walls and a Duo */
    for (int i = 0; i < 4; i++) world_place(&w, BLOCK_WALL_COPPER_LARGE, cx - 10 + i * 2, cy + 6, 0);
    world_place(&w, BLOCK_DUO, cx - 2, cy + 6, 0);
    w.core_items[ITEM_GRAPHITE] += 100;
    world_place(&w, BLOCK_SCATTER, cx, cy + 6, 0);
    world_place(&w, BLOCK_HAIL, cx - 1, cy + 7, 0);
    for (int i = 0; i < 300; i++) {
        if ((i % 20) == 0) {
            Tile *a = world_tile(&w, cx - 11, cy - 6), *b = world_tile(&w, cx + 3, cy - 6);
            if (!a->item) { a->item = (uint8_t)((i / 20) % 3 ? ITEM_SAND : ITEM_COAL); a->progress = 0; }
            if (!b->item) { b->item = ITEM_COPPER; b->progress = 0; }
        }
        world_update(&w);
    }
    render((cx - 12) * 16, (cy - 9) * 16, "preview_blocks.ppm");
}

/* The new turrets in action: power turrets on a row of generators, item
 * turrets with their ammo, enemies coming from the right. */
static void turrets_scene(void) {
    memset(&w, 0, sizeof(w));
    w.core_x = 2; w.core_y = 9;
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
            Tile *t = world_tile(&w, 2 + dx, 9 + dy);
            t->block = BLOCK_CORE;
            t->part = (uint8_t)((dy + 1) * 3 + dx + 1);
        }
    world_tile(&w, 1, 8)->health = block_defs[BLOCK_CORE].health;
    for (int y = 0; y < WORLD_H; y++)
        for (int x = 0; x < WORLD_W; x++) world_tile(&w, x, y)->floor = (uint8_t)((x * 7 + y * 3) % 11 == 0 ? FLOOR_DARKSAND : FLOOR_STONE);
    for (int y = 14; y < 18; y++)
        for (int x = 1; x < 6; x++) world_tile(&w, x, y)->ore = (uint8_t)(x < 3 ? ORE_TITANIUM : ORE_THORIUM);
    w.wave_timer = 1 << 30;
    w.flow_dirty = 1;
    w.mine_x = w.mine_y = -1;
    w.respawn_timer = 0xffff;
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 3000;
    /* power: generators in a column, power turrets touching them */
    for (int y = 1; y < 13; y++) world_place(&w, BLOCK_COMBUSTION_GENERATOR, 5, y, 0);
    world_place(&w, BLOCK_ARC, 6, 1, 0);
    world_place(&w, BLOCK_LANCER, 6, 3, 0);
    world_place(&w, BLOCK_PARALLAX, 6, 6, 0);
    world_place(&w, BLOCK_SEGMENT, 6, 9, 0);
    world_place(&w, BLOCK_SCORCH, 6, 12, 0);
    /* item turrets */
    world_place(&w, BLOCK_SALVO, 9, 1, 0);
    world_place(&w, BLOCK_RIPPLE, 9, 4, 0);
    world_place(&w, BLOCK_FUSE, 9, 8, 0);
    world_place(&w, BLOCK_SWARMER, 9, 12, 0);
    world_place(&w, BLOCK_CYCLONE, 12, 1, 0);
    static const int ammo[][2] = {
        { BLOCK_SALVO, ITEM_GRAPHITE }, { BLOCK_RIPPLE, ITEM_PLASTANIUM }, { BLOCK_FUSE, ITEM_THORIUM },
        { BLOCK_SWARMER, ITEM_PYRATITE }, { BLOCK_CYCLONE, ITEM_PLASTANIUM }, { BLOCK_SCORCH, ITEM_COAL },
    };
    for (int y = 0; y < 18; y++)
        for (int x = 0; x < 24; x++) {
            Tile *t = world_tile(&w, x, y);
            for (int k = 0; k < 6; k++)
                if (t->part == 0 && t->block == ammo[k][0])
                    for (int n = 0; n < 40 && turret_accept(t, (ItemId)ammo[k][1], 1); n++) {}
        }
    /* drills and crafters at work */
    world_place(&w, BLOCK_PNEUMATIC_DRILL, 1, 14, 0);
    world_place(&w, BLOCK_LASER_DRILL, 3, 14, 0);
    world_place(&w, BLOCK_PLASTANIUM_COMPRESSOR, 13, 15, 0);
    world_place(&w, BLOCK_PHASE_WEAVER, 16, 15, 0);
    world_place(&w, BLOCK_PYRATITE_MIXER, 19, 15, 0);
    for (int x = 15; x < 21; x++) world_place(&w, BLOCK_COMBUSTION_GENERATOR, x, 17, 0);
    world_place(&w, BLOCK_COMBUSTION_GENERATOR, 4, 13, 0);
    world_place(&w, BLOCK_COMBUSTION_GENERATOR, 6, 14, 0);
    /* enemies */
    static const int8_t pos[][3] = {
        {14, 4, UNIT_DAGGER}, {17, 6, UNIT_DAGGER}, {13, 9, UNIT_DAGGER}, {16, 11, UNIT_CRAWLER},
        {19, 3, UNIT_DAGGER}, {11, 7, UNIT_FLARE}, {18, 9, UNIT_FLARE}, {15, 13, UNIT_DAGGER},
        {21, 7, UNIT_DAGGER}, {10, 12, UNIT_DAGGER},
    };
    for (int i = 0; i < 10; i++) {
        Unit *u = &w.units[PLAYER_UNIT + 1 + i];
        memset(u, 0, sizeof(*u));
        u->alive = 1; u->team = TEAM_CRUX; u->health = 30000;
        u->type = (uint8_t)pos[i][2];
        u->x = pos[i][0] * SUB_PER_TILE + 128;
        u->y = pos[i][1] * SUB_PER_TILE + 128;
        u->angle = 128;
        u->target_x = u->target_y = u->target_unit = -1;
    }
    nrubble = 0;
    memset(pfx, 0, sizeof(pfx));
    memset(pbeam, 0, sizeof(pbeam));
    for (int i = 0; i < 136; i++) {
        for (int y = 0; y < 18; y++)
            for (int x = 0; x < 24; x++) {
                Tile *t = world_tile(&w, x, y);
                if (t->block == BLOCK_COMBUSTION_GENERATOR) { t->progress = 10; t->item = ITEM_COAL; }
                if (t->part == 0 && crafter_def(t->block))
                    for (int k = 0; k < 3; k++) t->slot_item[k] = 20;
            }
        world_update(&w);
        fx_step();
        if (i % 40 == 0) {   /* a crux bullet for the segment to shoot down */
            Bullet *b = &w.bullets[MAX_BULLETS - 1];
            *b = (Bullet){ .x = 12 * SUB_PER_TILE, .y = 10 * SUB_PER_TILE, .vx = -30, .alive = 1,
                           .type = BULLET_STANDARD, .team = TEAM_CRUX, .life = 120, .aim_x = -1, .aim_y = -1 };
        }
    }
    render(0, 0, "preview_turrets.ppm");
}

/* Serpulo's other blocks: walls, doors, storage linked to the core, an
 * unloader, crafters, solar panels, batteries, an RTG, menders, overdrive
 * and force projectors, shock mines, enemies on the way. */
static void serpulo_scene(void) {
    memset(&w, 0, sizeof(w));
    w.core_x = 3; w.core_y = 8;
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
            Tile *t = world_tile(&w, 3 + dx, 8 + dy);
            t->block = BLOCK_CORE;
            t->part = (uint8_t)((dy + 1) * 3 + dx + 1);
        }
    world_tile(&w, 2, 7)->health = block_defs[BLOCK_CORE].health;
    for (int y = 0; y < WORLD_H; y++)
        for (int x = 0; x < WORLD_W; x++)
            world_tile(&w, x, y)->floor = (uint8_t)((x * 5 + y * 3) % 13 == 0 ? FLOOR_DARKSAND : FLOOR_STONE);
    for (int y = 15; y < 18; y++)
        for (int x = 18; x < 24; x++) world_tile(&w, x, y)->ore = ORE_SCRAP;
    w.wave_timer = 1 << 30;
    w.flow_dirty = 1;
    w.mine_x = w.mine_y = -1;
    w.respawn_timer = 0xffff;
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 3000;
    /* storage touching the core, an unloader taking silicon out of it */
    world_place(&w, BLOCK_VAULT, 5, 7, 0);
    world_place(&w, BLOCK_CONTAINER, 2, 10, 0);
    world_place(&w, BLOCK_UNLOADER, 8, 8, 0);
    world_configure(&w, 8, 8, ITEM_SILICON);
    for (int x = 9; x < 12; x++) world_place(&w, BLOCK_TITANIUM_CONVEYOR, x, 8, 0);
    world_place(&w, BLOCK_INVERTED_SORTER, 12, 8, 0);
    world_configure(&w, 12, 8, ITEM_COPPER);
    world_place(&w, BLOCK_TITANIUM_CONVEYOR, 13, 8, 0);
    world_place(&w, BLOCK_INCINERATOR, 14, 8, 0);
    /* power: solar panels, batteries, an RTG, nodes */
    world_place(&w, BLOCK_LARGE_SOLAR_PANEL, 0, 0, 0);
    world_place(&w, BLOCK_LARGE_SOLAR_PANEL, 3, 0, 0);
    for (int x = 6; x < 10; x++) world_place(&w, BLOCK_SOLAR_PANEL, x, 0, 0);
    world_place(&w, BLOCK_BATTERY, 6, 1, 0);
    world_place(&w, BLOCK_BATTERY, 7, 1, 0);
    world_place(&w, BLOCK_BATTERY_LARGE, 8, 1, 0);
    world_place(&w, BLOCK_RTG_GENERATOR, 11, 0, 0);
    world_place(&w, BLOCK_POWER_NODE_LARGE, 0, 3, 0);
    world_place(&w, BLOCK_SURGE_TOWER, 13, 3, 0);
    /* crafters, fed by hand below */
    world_place(&w, BLOCK_KILN, 13, 0, 0);
    world_place(&w, BLOCK_SURGE_SMELTER, 15, 0, 0);
    world_place(&w, BLOCK_SILICON_CRUCIBLE, 18, 0, 0);
    world_place(&w, BLOCK_BLAST_MIXER, 21, 0, 0);
    world_place(&w, BLOCK_PULVERIZER, 21, 2, 0);
    /* projectors */
    world_place(&w, BLOCK_MENDER, 9, 5, 0);
    world_place(&w, BLOCK_MEND_PROJECTOR, 10, 4, 0);
    world_place(&w, BLOCK_OVERDRIVE_PROJECTOR, 15, 4, 0);
    world_place(&w, BLOCK_FORCE_PROJECTOR, 17, 7, 0);
    /* walls and doors in front, shock mines beyond */
    static const BlockId walls[] = {
        BLOCK_TITANIUM_WALL_LARGE, BLOCK_PLASTANIUM_WALL_LARGE, BLOCK_THORIUM_WALL_LARGE,
        BLOCK_PHASE_WALL_LARGE, BLOCK_SURGE_WALL_LARGE,
    };
    for (int i = 0; i < 5; i++) world_place(&w, walls[i], 20, 4 + i * 2, 0);
    world_place(&w, BLOCK_DOOR_LARGE, 20, 14, 0);
    world_place(&w, BLOCK_TITANIUM_WALL, 19, 12, 0);
    world_place(&w, BLOCK_PLASTANIUM_WALL, 19, 13, 0);
    world_place(&w, BLOCK_THORIUM_WALL, 18, 12, 0);
    world_place(&w, BLOCK_PHASE_WALL, 18, 13, 0);
    world_place(&w, BLOCK_SURGE_WALL, 17, 12, 0);
    world_place(&w, BLOCK_DOOR, 17, 13, 0);
    world_toggle_door(&w, 17, 13);
    for (int y = 4; y < 16; y += 3) world_place(&w, BLOCK_SHOCK_MINE, 22, y, 0);
    /* enemies */
    static const int8_t pos[][3] = { {23, 6, UNIT_DAGGER}, {23, 10, UNIT_DAGGER}, {22, 13, UNIT_CRAWLER} };
    for (int i = 0; i < 3; i++) {
        Unit *u = &w.units[PLAYER_UNIT + 1 + i];
        memset(u, 0, sizeof(*u));
        u->alive = 1; u->team = TEAM_CRUX; u->health = 30000;
        u->type = (uint8_t)pos[i][2];
        u->x = pos[i][0] * SUB_PER_TILE + 128;
        u->y = pos[i][1] * SUB_PER_TILE + 128;
        u->angle = 128;
        u->target_x = u->target_y = u->target_unit = -1;
    }
    /* a damaged wall for the menders */
    world_tile(&w, 20, 4)->health /= 2;
    nrubble = 0;
    memset(pfx, 0, sizeof(pfx));
    memset(pbeam, 0, sizeof(pbeam));
    for (int i = 0; i < 200; i++) {
        for (int y = 0; y < 18; y++)
            for (int x = 0; x < 24; x++) {
                Tile *t = world_tile(&w, x, y);
                const CrafterDef *c = t->part == 0 ? crafter_def(t->block) : 0;
                if (c)
                    for (int k = 0; k < CRAFTER_INPUTS; k++)
                        if (c->in_item[k]) t->slot_item[k] = (uint8_t)(c->in_amount[k] * 2);
                if (t->block == BLOCK_RTG_GENERATOR && t->part == 0) t->slot_item[0] = 5;
            }
        world_update(&w);
        fx_step();
    }
    render(0, 0, "preview_serpulo.ppm");
}

/* liquids: pumps on a lake, conduits, a bridge, tanks, the crafters and
 * generators that use liquids, the reactor and the liquid turrets */
static void liquids_scene(void) {
    memset(&w, 0, sizeof(w));
    w.core_x = 30; w.core_y = 30;
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
            Tile *t = world_tile(&w, 30 + dx, 30 + dy);
            t->block = BLOCK_CORE;
            t->part = (uint8_t)((dy + 1) * 3 + dx + 1);
        }
    world_tile(&w, 29, 29)->health = block_defs[BLOCK_CORE].health;
    for (int y = 0; y < WORLD_H; y++)
        for (int x = 0; x < WORLD_W; x++) {
            FloorId f = (x * 5 + y * 3) % 13 == 0 ? FLOOR_SAND : FLOOR_STONE;
            if (y >= 12 && x <= 9) f = x <= 3 && y >= 14 ? FLOOR_DEEP_WATER : FLOOR_SHALLOW_WATER;
            if (y >= 15 && x >= 10 && x <= 12) f = FLOOR_SAND_WATER;
            if (y >= 16 && x >= 13 && x <= 15) f = FLOOR_DARKSAND_WATER;
            if (y >= 15 && x >= 18) f = FLOOR_TAR;
            if (y >= 12 && y <= 14 && x >= 15 && x <= 17) f = FLOOR_DARKSAND;
            world_tile(&w, x, y)->floor = (uint8_t)f;
        }
    w.wave_timer = 1 << 30;
    w.flow_dirty = 1;
    w.mine_x = w.mine_y = -1;
    w.respawn_timer = 0xffff;
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 3000;
    /* pumps on the lake, conduits, a junction, a bridge over a tank */
    for (int x = 3; x <= 5; x++) world_place(&w, BLOCK_MECHANICAL_PUMP, x, 12, 0);
    world_place(&w, BLOCK_ROTARY_PUMP, 0, 14, 0);
    world_place(&w, BLOCK_IMPULSE_PUMP, 5, 14, 0);
    for (int x = 3; x <= 7; x++) world_place(&w, BLOCK_CONDUIT, x, 11, 0);
    world_place(&w, BLOCK_LIQUID_JUNCTION, 8, 11, 0);
    world_place(&w, BLOCK_CONDUIT, 9, 11, 0);
    world_place(&w, BLOCK_BRIDGE_CONDUIT, 10, 11, 0);
    world_place(&w, BLOCK_LIQUID_CONTAINER, 11, 12, 0);
    world_place(&w, BLOCK_BRIDGE_CONDUIT, 13, 11, 0);
    world_place(&w, BLOCK_LIQUID_TANK, 14, 9, 0);
    world_place(&w, BLOCK_PULSE_CONDUIT, 8, 14, 1);
    world_place(&w, BLOCK_PULSE_CONDUIT, 8, 13, 1);
    world_place(&w, BLOCK_PULSE_CONDUIT, 8, 12, 1);
    world_place(&w, BLOCK_PLATED_CONDUIT, 8, 10, 1);
    world_place(&w, BLOCK_LIQUID_ROUTER, 8, 9, 0);
    world_place(&w, BLOCK_STEAM_GENERATOR, 9, 8, 0);
    world_place(&w, BLOCK_CRYOFLUID_MIXER, 6, 8, 0);
    world_place(&w, BLOCK_CONDUIT, 6, 7, 1);
    world_place(&w, BLOCK_CONDUIT, 6, 6, 1);
    world_place(&w, BLOCK_DIFFERENTIAL_GENERATOR, 5, 3, 0);
    world_place(&w, BLOCK_THORIUM_REACTOR, 11, 4, 0);
    /* scrap: melter, separator, disassembler */
    world_place(&w, BLOCK_MELTER, 2, 1, 0);
    world_place(&w, BLOCK_SEPARATOR, 3, 0, 0);
    world_place(&w, BLOCK_DISASSEMBLER, 0, 2, 0);
    /* spores and oil */
    world_place(&w, BLOCK_CULTIVATOR, 14, 0, 0);
    world_place(&w, BLOCK_SPORE_PRESS, 16, 0, 0);
    world_place(&w, BLOCK_COAL_CENTRIFUGE, 18, 0, 0);
    world_place(&w, BLOCK_WATER_EXTRACTOR, 20, 0, 0);
    world_place(&w, BLOCK_OIL_EXTRACTOR, 15, 12, 0);
    world_place(&w, BLOCK_PHASE_CONDUIT, 14, 7, 0);
    world_place(&w, BLOCK_PHASE_CONDUIT, 20, 7, 0);
    /* power */
    for (int y = 0; y < 6; y++)
        for (int x = 22; x < 24; x++) world_place(&w, BLOCK_COMBUSTION_GENERATOR, x, y, 0);
    world_place(&w, BLOCK_POWER_NODE_LARGE, 20, 3, 0);
    world_place(&w, BLOCK_POWER_NODE_LARGE, 9, 1, 0);
    world_place(&w, BLOCK_POWER_NODE_LARGE, 13, 13, 0);
    world_place(&w, BLOCK_POWER_NODE, 2, 13, 0);
    for (int y = 15; y < 18; y++)
        for (int x = 12; x < 14; x++) world_place(&w, BLOCK_COMBUSTION_GENERATOR, x, y, 0);
    /* liquid turrets and their targets on the tar */
    world_place(&w, BLOCK_WAVE, 18, 9, 0);
    world_place(&w, BLOCK_TSUNAMI, 20, 11, 0);
    static const int8_t pos[][3] = { {22, 16, UNIT_DAGGER}, {19, 16, UNIT_DAGGER}, {23, 8, UNIT_DAGGER} };
    for (int i = 0; i < 3; i++) {
        Unit *u = &w.units[PLAYER_UNIT + 1 + i];
        memset(u, 0, sizeof(*u));
        u->alive = 1; u->team = TEAM_CRUX; u->health = 30000;
        u->type = (uint8_t)pos[i][2];
        u->x = pos[i][0] * SUB_PER_TILE + 128;
        u->y = pos[i][1] * SUB_PER_TILE + 128;
        u->angle = 128;
        u->target_x = u->target_y = u->target_unit = -1;
    }
    nrubble = 0;
    memset(pfx, 0, sizeof(pfx));
    memset(pbeam, 0, sizeof(pbeam));
    for (int i = 0; i < 240; i++) {
        for (int y = 0; y < 18; y++)
            for (int x = 0; x < 24; x++) {
                Tile *t = world_tile(&w, x, y);
                if (t->part) continue;
                const CrafterDef *c = crafter_def(t->block);
                if (c)
                    for (int k = 0; k < CRAFTER_INPUTS; k++)
                        if (c->in_item[k]) t->slot_item[k] = (uint8_t)(c->in_amount[k] * 2);
                if (t->block == BLOCK_COMBUSTION_GENERATOR) { t->progress = 5; t->item = ITEM_COAL; }
                if (t->block == BLOCK_STEAM_GENERATOR) { t->progress = 5; t->item = ITEM_COAL; }
                if (t->block == BLOCK_DIFFERENTIAL_GENERATOR) t->progress = 5;
                if (t->block == BLOCK_DISASSEMBLER) t->progress = 5;
                if (t->block == BLOCK_THORIUM_REACTOR) {
                    t->progress = 12;
                    t->liquid = LIQUID_CRYOFLUID;
                    t->liquid_amount = 20 * LIQ_UNIT;
                }
                if (t->block == BLOCK_CULTIVATOR || t->block == BLOCK_OIL_EXTRACTOR) {
                    t->liquid = LIQUID_WATER;
                    t->liquid_amount = 30 * LIQ_UNIT;
                }
                if (t->block == BLOCK_WAVE || t->block == BLOCK_TSUNAMI) {
                    t->liquid = t->block == BLOCK_WAVE ? LIQUID_WATER : LIQUID_CRYOFLUID;
                    t->liquid_amount = 9 * LIQ_UNIT;
                }
            }
        /* the enemies stay where they are (they would walk to the core) */
        for (int k = 0; k < 3; k++) {
            Unit *u = &w.units[PLAYER_UNIT + 1 + k];
            u->x = pos[k][0] * SUB_PER_TILE + 128;
            u->y = pos[k][1] * SUB_PER_TILE + 128;
        }
        world_update(&w);
        fx_step();
    }
    render(0, 0, "preview_liquids.ppm");
}

/* Units (docs/preview_units.png): the factories and reconstructors working
 * (rotated each way), every unit type of ours on the left and of the enemy
 * (crux colours) on the right, beams of the new weapons. */
static void units_scene(void) {
    memset(&w, 0, sizeof(w));
    w.core_x = 2; w.core_y = 16;
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
            Tile *t = world_tile(&w, 2 + dx, 16 + dy);
            t->block = BLOCK_CORE;
            t->part = (uint8_t)((dy + 1) * 3 + dx + 1);
        }
    world_tile(&w, 1, 15)->health = block_defs[BLOCK_CORE].health;
    for (int y = 0; y < WORLD_H; y++)
        for (int x = 0; x < WORLD_W; x++)
            world_tile(&w, x, y)->floor = (uint8_t)((x * 5 + y * 3) % 13 == 0 ? FLOOR_DARKSAND : FLOOR_STONE);
    w.wave_timer = 1 << 30;
    w.mine_x = w.mine_y = -1;
    w.respawn_timer = 0xffff;
    for (int i = 0; i < ITEM_COUNT; i++) w.core_items[i] = 5000;
    /* ground factory -> additive reconstructor -> multiplicative one */
    world_place(&w, BLOCK_GROUND_FACTORY, 0, 0, 0);
    world_place(&w, BLOCK_ADDITIVE_RECONSTRUCTOR, 3, 0, 0);
    world_place(&w, BLOCK_MULTIPLICATIVE_RECONSTRUCTOR, 6, 0, 0);
    world_place(&w, BLOCK_AIR_FACTORY, 0, 3, 1);
    world_place(&w, BLOCK_AIR_FACTORY, 3, 3, 3);
    world_place(&w, BLOCK_ADDITIVE_RECONSTRUCTOR, 0, 6, 2);
    world_place(&w, BLOCK_ADDITIVE_RECONSTRUCTOR, 3, 6, 3);
    world_place(&w, BLOCK_LARGE_SOLAR_PANEL, 0, 9, 0);
    world_place(&w, BLOCK_POWER_NODE, 3, 9, 0);
    /* ours */
    static const int8_t ours[][3] = {
        {7, 7, UNIT_DAGGER}, {9, 7, UNIT_MACE}, {11, 7, UNIT_FORTRESS}, {7, 9, UNIT_NOVA}, {9, 9, UNIT_PULSAR},
        {11, 10, UNIT_QUASAR}, {7, 12, UNIT_CRAWLER}, {9, 12, UNIT_ATRAX}, {8, 15, UNIT_SPIROCT},
        {5, 13, UNIT_MONO}, {5, 15, UNIT_POLY}, {11, 14, UNIT_MEGA}, {6, 11, UNIT_FLARE},
    };
    static const int8_t theirs[][3] = {
        {15, 3, UNIT_DAGGER}, {17, 3, UNIT_MACE}, {19, 3, UNIT_FORTRESS}, {15, 5, UNIT_NOVA}, {17, 5, UNIT_PULSAR},
        {20, 6, UNIT_QUASAR}, {15, 8, UNIT_CRAWLER}, {17, 8, UNIT_ATRAX}, {20, 10, UNIT_SPIROCT},
        {15, 11, UNIT_FLARE}, {16, 14, UNIT_HORIZON}, {20, 15, UNIT_ZENITH},
    };
    int k = PLAYER_UNIT + 1;
    for (int team = 0; team < 2; team++) {
        int n = team ? (int)(sizeof(theirs) / sizeof(theirs[0])) : (int)(sizeof(ours) / sizeof(ours[0]));
        for (int i = 0; i < n; i++, k++) {
            const int8_t *p = team ? theirs[i] : ours[i];
            Unit *u = &w.units[k];
            memset(u, 0, sizeof(*u));
            u->alive = 1; u->team = team ? TEAM_CRUX : TEAM_SHARDED; u->health = 30000;
            u->type = (uint8_t)p[2];
            u->x = p[0] * SUB_PER_TILE + 128;
            u->y = p[1] * SUB_PER_TILE + 128;
            u->angle = team ? 160 : 32;
            u->target_x = u->target_y = u->target_unit = u->task_x = u->task_y = -1;
        }
    }
    /* the new beams: sap, healing laser, healing lightning */
    memset(pbeam, 0, sizeof(pbeam));
    pbeam[0] = (PBeam){ 20 * 16 + 8, 10 * 16 + 8, 13 * 16, 12 * 16, BEAM_SAP, 1 };
    pbeam[1] = (PBeam){ 11 * 16 + 8, 10 * 16 + 8, 15 * 16, 6 * 16, BEAM_HEAL_LASER, 1 };
    pbeam[2] = (PBeam){ 9 * 16 + 8, 9 * 16 + 8, 13 * 16, 9 * 16, BEAM_HEAL_LIGHTNING, 1 };
    nrubble = 0;
    memset(pfx, 0, sizeof(pfx));
    /* a unit in each machine, halfway */
    Tile *f = world_tile(&w, 0, 0);
    f->timer = 450;
    world_tile(&w, 3, 0)->progress = UNIT_DAGGER + 1;
    world_tile(&w, 3, 0)->timer = 300;
    render(0, 0, "preview_units.ppm");
}

/* Payload conveyors and routers carrying units, the launch pads and the
 * accelerator (preview_payload.ppm) */
static void payload_scene(void) {
    memset(&w, 0, sizeof(w));
    for (int y = 0; y < WORLD_H; y++)
        for (int x = 0; x < WORLD_W; x++)
            world_tile(&w, x, y)->floor = (uint8_t)((x * 5 + y * 3) % 13 == 0 ? FLOOR_DARKSAND : FLOOR_STONE);
    w.core_x = 30; w.core_y = 30;
    w.wave_timer = 1 << 30;
    w.mine_x = w.mine_y = -1;
    w.respawn_timer = 0xffff;
    for (int i = 0; i < ITEM_COUNT; i++) w.core_items[i] = 30000;
    world_place(&w, BLOCK_GROUND_FACTORY, 0, 0, 0);
    world_place(&w, BLOCK_PAYLOAD_CONVEYOR, 3, 0, 0);
    world_place(&w, BLOCK_PAYLOAD_ROUTER, 6, 0, 3);
    world_place(&w, BLOCK_PAYLOAD_CONVEYOR, 9, 0, 0);
    world_place(&w, BLOCK_PAYLOAD_CONVEYOR, 6, 3, 3);
    world_place(&w, BLOCK_ADVANCED_LAUNCH_PAD, 0, 6, 0);
    world_place(&w, BLOCK_LANDING_PAD, 4, 6, 0);
    world_place(&w, BLOCK_INTERPLANETARY_ACCELERATOR, 9, 4, 0);
    Tile *c = world_tile(&w, 3, 0);
    c->aux = UNIT_DAGGER + 1; c->timer = 30; c->slot_item[0] = 2; c->slot_item[1] = 0xff;
    c = world_tile(&w, 6, 3);
    c->aux = UNIT_MACE + 1; c->timer = 10; c->slot_item[0] = 1; c->slot_item[1] = 0xff;
    c = world_tile(&w, 9, 0);
    c->aux = UNIT_NOVA + 1; c->timer = 22; c->slot_item[0] = 2; c->slot_item[1] = 0xff;
    memset(pbeam, 0, sizeof(pbeam));
    memset(pfx, 0, sizeof(pfx));
    nrubble = 0;
    render(0, 0, "preview_payload.ppm");
}

/* Logic (docs/preview_logic.png): a processor drawing on a display and a
 * large display, with a switch, a message, memory and an illuminator; and
 * the editor's screens as text (preview_logic_*.txt). */
static void logic_line(LogicProc *p, int op, int sub, const char *a0, const char *a1, const char *a2,
                       const char *a3, const char *a4) {
    const char *a[6] = { a0, a1, a2, a3, a4, 0 };
    LogicInstr *in = &p->code[p->count++];
    in->op = (uint8_t)op;
    in->sub = (uint8_t)sub;
    for (int i = 0; i < 6; i++) in->a[i] = (uint8_t)(a[i] ? logic_name(p, a[i]) : 0);
}

static void logic_text(const char *path, LogicView *v) {
    char text[24][32];
    uint8_t color[24][32];
    logicview_draw(v, &w, text, color);
    FILE *f = fopen(path, "w");
    if (!f) return;
    for (int r = 0; r < 24; r++) fprintf(f, "%.32s\n", text[r]);
    fclose(f);
}

static void logic_scene(void) {
    memset(&w, 0, sizeof(w));
    for (int y = 0; y < WORLD_H; y++)
        for (int x = 0; x < WORLD_W; x++)
            world_tile(&w, x, y)->floor = (uint8_t)((x * 5 + y * 3) % 13 == 0 ? FLOOR_DARKSAND : FLOOR_STONE);
    w.core_x = 40; w.core_y = 40;
    w.wave_timer = 1 << 30;
    w.mine_x = w.mine_y = -1;
    w.respawn_timer = 0xffff;
    for (int i = 0; i < ITEM_COUNT; i++) w.core_items[i] = 30000;
    logic_reset_runtime(&w);
    world_place(&w, BLOCK_MICRO_PROCESSOR, 4, 5, 0);
    world_place(&w, BLOCK_LOGIC_DISPLAY, 0, 4, 0);
    world_place(&w, BLOCK_LARGE_LOGIC_DISPLAY, 8, 0, 0);
    world_place(&w, BLOCK_SWITCH, 4, 3, 0);
    world_place(&w, BLOCK_MESSAGE, 5, 5, 0);
    world_place(&w, BLOCK_MEMORY_CELL, 4, 6, 0);
    world_place(&w, BLOCK_MEMORY_BANK, 5, 6, 0);
    world_place(&w, BLOCK_LOGIC_PROCESSOR, 0, 0, 0);
    world_place(&w, BLOCK_HYPER_PROCESSOR, 3, 0, 0);
    world_place(&w, BLOCK_TILE_LOGIC_DISPLAY, 13, 9, 0);
    world_place(&w, BLOCK_ILLUMINATOR, 6, 5, 0);
    for (int i = 0; i < 400; i++) world_update(&w);   /* built */
    world_switch_toggle(&w, 4, 3);
    LogicProc *p = world_logic_proc(&w, 4, 5, 1);
    logic_line(p, LOP_DRAW, LDRAW_CLEAR, "20", "30", "60", 0, 0);
    logic_line(p, LOP_DRAW, LDRAW_COLOR, "255", "200", "0", "255", 0);
    logic_line(p, LOP_DRAW, LDRAW_POLY, "40", "40", "6", "28", "@time");
    logic_line(p, LOP_DRAW, LDRAW_COLOR, "0", "220", "255", "255", 0);
    logic_line(p, LOP_DRAW, LDRAW_LINE_RECT, "6", "6", "68", "68", 0);
    logic_line(p, LOP_DRAWFLUSH, 0, "display1", 0, 0, 0, 0);
    logic_line(p, LOP_DRAW, LDRAW_CLEAR, "0", "0", "0", 0, 0);
    logic_line(p, LOP_DRAW, LDRAW_COLOR, "255", "60", "60", "255", 0);
    logic_line(p, LOP_DRAW, LDRAW_TRIANGLE, "20", "20", "156", "20", "88");
    p->code[p->count - 1].a[5] = (uint8_t)logic_name(p, "150");
    logic_line(p, LOP_DRAW, LDRAW_COLOR, "80", "255", "120", "255", 0);
    logic_line(p, LOP_DRAW, LDRAW_RECT, "70", "40", "36", "36", 0);
    logic_line(p, LOP_DRAWFLUSH, 0, "display2", 0, 0, 0, 0);
    logic_line(p, LOP_PRINT, 0, "\"Hola DSi\"", 0, 0, 0, 0);
    logic_line(p, LOP_PRINTFLUSH, 0, "message1", 0, 0, 0, 0);
    logic_line(p, LOP_SENSOR, 0, "on", "switch1", "@enabled", 0, 0);
    logic_line(p, LOP_JUMP, LCOND_EQUAL, "0", "on", "false", 0, 0);
    logic_line(p, LOP_END, 0, 0, 0, 0, 0, 0);
    logic_code_changed(&w, p);
    for (int i = 0; i < 120; i++) world_update(&w);
    memset(pbeam, 0, sizeof(pbeam));
    memset(pfx, 0, sizeof(pfx));
    nrubble = 0;
    render(0, 0, "preview_logic.ppm");
    LogicView v;
    logicview_open(&v, &w, 4, 5);
    v.sel = 2;
    logic_text("preview_logic_list.txt", &v);
    logicview_input(&v, &w, LV_KEY_A, 0, 0);
    logic_text("preview_logic_instr.txt", &v);
    logicview_input(&v, &w, LV_KEY_A, 0, 0);
    logic_text("preview_logic_pick.txt", &v);
    logicview_input(&v, &w, LV_KEY_B, 0, 0);
    for (int k = 0; k < 6; k++) logicview_input(&v, &w, LV_KEY_DOWN, 0, 0);
    logicview_input(&v, &w, LV_KEY_A, 0, 0);
    logic_text("preview_logic_keyboard.txt", &v);
}

/* The 4x4 turrets (docs/preview_turrets4.png): Spectre, Meltdown (cooled
 * with water) and Foreshadow on a field of generators, against a wave of
 * big units; drawn just after the Foreshadow fires. */
static void turrets4_scene(void) {
    memset(&w, 0, sizeof(w));
    w.core_x = 2; w.core_y = 9;
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
            Tile *t = world_tile(&w, 2 + dx, 9 + dy);
            t->block = BLOCK_CORE;
            t->part = (uint8_t)((dy + 1) * 3 + dx + 1);
        }
    world_tile(&w, 1, 8)->health = block_defs[BLOCK_CORE].health;
    for (int y = 0; y < WORLD_H; y++)
        for (int x = 0; x < WORLD_W; x++)
            world_tile(&w, x, y)->floor = (uint8_t)((x * 3 + y * 7) % 11 == 0 ? FLOOR_DARKSAND : FLOOR_STONE);
    w.wave_timer = 1 << 30;
    w.flow_dirty = 1;
    w.mine_x = w.mine_y = -1;
    w.respawn_timer = 0xffff;
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 9000;
    for (int y = 1; y < 17; y++)
        for (int x = 4; x < 7; x++) world_place(&w, BLOCK_COMBUSTION_GENERATOR, x, y, 0);
    world_place(&w, BLOCK_SPECTRE, 7, 1, 0);
    world_place(&w, BLOCK_MELTDOWN, 7, 7, 0);
    world_place(&w, BLOCK_FORESHADOW, 7, 12, 0);
    Tile *sp = world_tile(&w, 7, 1), *md = world_tile(&w, 7, 7), *fs = world_tile(&w, 7, 12);
    for (int n = 0; n < 40 && turret_accept(sp, ITEM_THORIUM, 1); n++) {}
    for (int n = 0; n < 40 && turret_accept(fs, ITEM_SURGE_ALLOY, 1); n++) {}
    md->liquid = LIQUID_WATER;
    md->liquid_amount = (uint16_t)LIQ(60);
    static const int8_t pos[][3] = {
        {17, 2, UNIT_MACE}, {20, 4, UNIT_FORTRESS}, {15, 5, UNIT_DAGGER}, {18, 8, UNIT_FORTRESS},
        {16, 10, UNIT_MACE}, {21, 9, UNIT_QUASAR}, {19, 13, UNIT_SPIROCT}, {14, 15, UNIT_DAGGER},
        {22, 15, UNIT_ZENITH}, {13, 7, UNIT_ATRAX},
    };
    int n = (int)(sizeof(pos) / sizeof(pos[0]));
    for (int i = 0; i < n; i++) {
        Unit *u = &w.units[PLAYER_UNIT + 1 + i];
        memset(u, 0, sizeof(*u));
        u->alive = 1; u->team = TEAM_CRUX; u->health = 30000;
        u->type = (uint8_t)pos[i][2];
        u->x = pos[i][0] * SUB_PER_TILE + 128;
        u->y = pos[i][1] * SUB_PER_TILE + 128;
        u->angle = 128;
        u->target_x = u->target_y = u->target_unit = u->task_x = u->task_y = -1;
    }
    nrubble = 0;
    memset(pfx, 0, sizeof(pfx));
    memset(pbeam, 0, sizeof(pbeam));
    int fired = -1;
    for (int i = 0; i < 400 && (fired < 0 || i < fired + 3); i++) {
        for (int y = 1; y < 17; y++)
            for (int x = 4; x < 7; x++) {
                Tile *g = world_tile(&w, x, y);
                g->progress = 10; g->item = ITEM_COAL;
            }
        int ammo = fs->slot_item[0];
        world_tile(&w, 1, 8)->health = block_defs[BLOCK_CORE].health;   /* the scene goes on */
        world_update(&w);
        fx_step();
        if (fired < 0 && fs->slot_item[0] < ammo) fired = i;
        for (int k = 0; k < n; k++) {
            Unit *u = &w.units[PLAYER_UNIT + 1 + k];
            u->alive = 1;
            u->health = 30000;
            u->x = pos[k][0] * SUB_PER_TILE + 128;
            u->y = pos[k][1] * SUB_PER_TILE + 128;
        }
    }
    printf("torretas 4x4: la Foreshadow dispara en el tick %d; Meltdown disparando: %d\n", fired, md->slot_time[3] > 0);
    render(0, 0, "preview_turrets4.ppm");
}

/* the rest of Serpulo (part 1): distributor, armored and phase conveyors,
 * blast drill, impact reactor, multi-press, overdrive dome, diodes and the
 * repair blocks healing our daggers */
static void refuel(void) {
    for (int i = 0; i < WORLD_W * WORLD_H; i++)
        if (w.tiles[i].block == BLOCK_COMBUSTION_GENERATOR) { w.tiles[i].progress = 10; w.tiles[i].item = ITEM_COAL; }
}

static void serpulo2_scene(void) {
    memset(&w, 0, sizeof(w));
    w.core_x = 21; w.core_y = 15;
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
            Tile *t = world_tile(&w, 21 + dx, 15 + dy);
            t->block = BLOCK_CORE;
            t->part = (uint8_t)((dy + 1) * 3 + dx + 1);
        }
    world_tile(&w, 20, 14)->health = block_defs[BLOCK_CORE].health;
    for (int y = 0; y < WORLD_H; y++)
        for (int x = 0; x < WORLD_W; x++)
            world_tile(&w, x, y)->floor = (uint8_t)((x * 3 + y * 7) % 11 == 0 ? FLOOR_DARKSAND : FLOOR_STONE);
    for (int y = 5; y < 9; y++)
        for (int x = 1; x < 5; x++) world_tile(&w, x, y)->ore = ORE_THORIUM;
    w.wave_timer = 1 << 30;
    w.flow_dirty = 1;
    w.mine_x = w.mine_y = -1;
    w.respawn_timer = 0xffff;
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 9000;

    /* items: a conveyor into a distributor, out by armored conveyors and a
     * phase conveyor over 7 tiles */
    for (int x = 0; x < 3; x++) world_place(&w, BLOCK_CONVEYOR, x, 1, 0);
    world_place(&w, BLOCK_DISTRIBUTOR, 3, 1, 0);
    for (int x = 5; x < 9; x++) world_place(&w, BLOCK_ARMORED_CONVEYOR, x, 1, 0);
    for (int x = 5; x < 8; x++) world_place(&w, BLOCK_ARMORED_CONVEYOR, x, 2, 0);
    world_place(&w, BLOCK_CONVEYOR, 8, 2, 3);
    world_place(&w, BLOCK_PHASE_CONVEYOR, 9, 1, 0);
    world_place(&w, BLOCK_PHASE_CONVEYOR, 16, 1, 0);
    world_place(&w, BLOCK_COMBUSTION_GENERATOR, 9, 2, 0);
    for (int x = 17; x < 20; x++) world_place(&w, BLOCK_TITANIUM_CONVEYOR, x, 1, 0);
    /* blast drill on thorium; impact reactor; multi-press; overdrive dome */
    world_place(&w, BLOCK_BLAST_DRILL, 1, 5, 0);
    for (int y = 5; y < 9; y++) world_place(&w, BLOCK_COMBUSTION_GENERATOR, 5, y, 0);
    world_place(&w, BLOCK_IMPACT_REACTOR, 6, 5, 0);
    world_place(&w, BLOCK_MULTI_PRESS, 11, 5, 0);
    for (int y = 5; y < 8; y++) world_place(&w, BLOCK_COMBUSTION_GENERATOR, 10, y, 0);
    world_place(&w, BLOCK_OVERDRIVE_DOME, 15, 5, 0);
    for (int y = 5; y < 8; y++)
        for (int x = 18; x < 21; x++) world_place(&w, BLOCK_COMBUSTION_GENERATOR, x, y, 0);
    Tile *ir = world_tile(&w, 6, 5), *mp = world_tile(&w, 11, 5), *dome = world_tile(&w, 15, 5);
    /* diodes between batteries, and the four rotations */
    world_place(&w, BLOCK_BATTERY, 1, 11, 0);
    world_place(&w, BLOCK_DIODE, 2, 11, 0);
    world_place(&w, BLOCK_BATTERY, 3, 11, 0);
    for (int r = 0; r < 4; r++) world_place(&w, BLOCK_DIODE, 1 + r, 13, r);
    /* repair point and repair turret, each with a hurt dagger */
    world_place(&w, BLOCK_REPAIR_POINT, 7, 12, 0);
    world_place(&w, BLOCK_COMBUSTION_GENERATOR, 6, 12, 0);
    world_place(&w, BLOCK_REPAIR_TURRET, 11, 12, 0);
    for (int y = 12; y < 14; y++) world_place(&w, BLOCK_COMBUSTION_GENERATOR, 10, y, 0);
    static const int8_t pos[][2] = { {9, 15}, {14, 12} };
    for (int i = 0; i < 2; i++) {
        Unit *u = &w.units[PLAYER_UNIT + 1 + i];
        memset(u, 0, sizeof(*u));
        u->alive = 1; u->team = TEAM_SHARDED; u->health = 20;
        u->type = UNIT_DAGGER;
        u->angle = 64;
        u->target_x = u->target_y = u->target_unit = u->task_x = u->task_y = -1;
    }
    nrubble = 0;
    memset(pfx, 0, sizeof(pfx));
    memset(pbeam, 0, sizeof(pbeam));
    for (int i = 0; i < 240; i++) {
        refuel();
        Tile *in = world_tile(&w, 0, 1);
        if (in->item == ITEM_NONE) { in->item = (uint8_t)(i % 3 ? ITEM_TITANIUM : ITEM_SILICON); in->progress = 0; }
        ir->timer = IMPACT_WARMUP_MAX;
        ir->progress = 10;
        ir->liquid = LIQUID_CRYOFLUID; ir->liquid_amount = (uint16_t)LIQ(60);
        mp->slot_item[0] = 12;
        mp->liquid = LIQUID_WATER; mp->liquid_amount = (uint16_t)LIQ(10);
        dome->slot_item[0] = dome->slot_item[1] = 5;
        world_tile(&w, 1, 11)->timer = 4000;
        world_update(&w);
        fx_step();
        for (int k = 0; k < 2; k++) {
            Unit *u = &w.units[PLAYER_UNIT + 1 + k];
            u->alive = 1;
            if (u->health > 100) u->health = 20;
            u->x = pos[k][0] * SUB_PER_TILE + 128;
            u->y = pos[k][1] * SUB_PER_TILE + 128;
        }
    }
    printf("serpulo 2: cupula %d%%, reactor %d%%, bateria tras el diodo %d%%, taladro %d de torio\n",
           world_boost(&w, 13, 9), world_impact_warmup(&w, 6, 5), world_battery_percent(&w, 3, 11),
           world_tile(&w, 1, 5)->progress);
    render(0, 0, "preview_serpulo2.ppm");
}

/* the plastanium conveyor (a stack on its way, edges by state) and two
 * mass drivers, one shooting at the other */
static void driver_scene(void) {
    memset(&w, 0, sizeof(w));
    w.core_x = 30; w.core_y = 30;
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
            Tile *t = world_tile(&w, 30 + dx, 30 + dy);
            t->block = BLOCK_CORE;
            t->part = (uint8_t)((dy + 1) * 3 + dx + 1);
        }
    world_tile(&w, 29, 29)->health = block_defs[BLOCK_CORE].health;
    for (int y = 0; y < WORLD_H; y++)
        for (int x = 0; x < WORLD_W; x++)
            world_tile(&w, x, y)->floor = (uint8_t)((x * 5 + y * 3) % 13 == 0 ? FLOOR_DARKSAND : FLOOR_STONE);
    w.wave_timer = 1 << 30;
    w.flow_dirty = 1;
    w.mine_x = w.mine_y = -1;
    w.respawn_timer = 0xffff;
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 9000;
    /* a line of plastanium conveyors from a conveyor, turning down, into
     * another conveyor; a second line on its own */
    for (int x = 0; x < 2; x++) world_place(&w, BLOCK_CONVEYOR, x, 1, 0);
    for (int x = 2; x < 9; x++) world_place(&w, BLOCK_PLASTANIUM_CONVEYOR, x, 1, 0);
    world_place(&w, BLOCK_PLASTANIUM_CONVEYOR, 9, 1, 3);
    world_place(&w, BLOCK_PLASTANIUM_CONVEYOR, 9, 2, 3);
    world_place(&w, BLOCK_PLASTANIUM_CONVEYOR, 9, 3, 3);
    world_place(&w, BLOCK_CONVEYOR, 9, 4, 3);
    world_place(&w, BLOCK_CONVEYOR, 9, 5, 2);
    for (int x = 2; x < 6; x++) world_place(&w, BLOCK_PLASTANIUM_CONVEYOR, x, 4, 2);
    /* mass drivers: A at (1,7) shoots at B at (12,9); B into a conveyor */
    world_place(&w, BLOCK_MASS_DRIVER, 1, 7, 0);
    world_place(&w, BLOCK_MASS_DRIVER, 12, 9, 0);
    for (int x = 1; x < 4; x++) world_place(&w, BLOCK_COMBUSTION_GENERATOR, x, 10, 0);
    for (int x = 12; x < 15; x++) world_place(&w, BLOCK_COMBUSTION_GENERATOR, x, 12, 0);
    for (int x = 15; x < 18; x++) world_place(&w, BLOCK_CONVEYOR, x, 10, 0);
    world_place(&w, BLOCK_CONVEYOR, 0, 8, 0);
    world_driver_configure(&w, 1, 7, 12, 9);
    nrubble = 0;
    memset(pfx, 0, sizeof(pfx));
    memset(pbeam, 0, sizeof(pbeam));
    int shot = 0;
    for (int i = 0; i < 400; i++) {
        refuel();
        Tile *in = world_tile(&w, 0, 1), *feed = world_tile(&w, 0, 8);
        if (in->item == ITEM_NONE) { in->item = ITEM_TITANIUM; in->progress = PROGRESS_MAX; }
        if (feed->item == ITEM_NONE) { feed->item = (uint8_t)(i % 2 ? ITEM_COPPER : ITEM_LEAD); feed->progress = PROGRESS_MAX; }
        world_update(&w);
        fx_step();
        for (int k = 0; k < MAX_BULLETS; k++)
            if (w.bullets[k].alive && w.bullets[k].type == BULLET_DRIVER) shot = 1;
        /* stop with the bolt half way and stacks on the belt */
        if (shot && i > 200) {
            int mid = 0;
            for (int k = 0; k < MAX_BULLETS; k++)
                if (w.bullets[k].alive && w.bullets[k].type == BULLET_DRIVER && w.bullets[k].x > 6 * SUB_PER_TILE) mid = 1;
            if (mid) break;
        }
    }
    int items, state;
    world_driver_info(&w, 12, 9, 0, 0, &items, &state, 0);
    printf("impulsor: disparo %s, B tiene %d items; plastanio: %d en el muelle\n", shot ? "si" : "no", items,
           world_tile(&w, 2, 1)->progress);
    render(0, 0, "preview_driver.ppm");
}

/* the core upgrades: the shard became a foundation, then a nucleus, with a
 * vault linked to it; the gamma it makes mines over coal */
static void core_scene(void) {
    memset(&w, 0, sizeof(w));
    w.core_x = 6; w.core_y = 6;
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
            Tile *t = world_tile(&w, 6 + dx, 6 + dy);
            t->block = BLOCK_CORE;
            t->part = (uint8_t)((dy + 1) * 3 + dx + 1);
        }
    world_tile(&w, 5, 5)->health = block_defs[BLOCK_CORE].health;
    for (int y = 0; y < WORLD_H; y++)
        for (int x = 0; x < WORLD_W; x++)
            world_tile(&w, x, y)->floor = (uint8_t)((x * 5 + y * 3) % 13 == 0 ? FLOOR_DARKSAND : FLOOR_STONE);
    for (int y = 3; y < 7; y++)
        for (int x = 12; x < 16; x++) world_tile(&w, x, y)->ore = ORE_COAL;
    w.wave_timer = 1 << 30;
    w.flow_dirty = 1;
    w.mine_x = w.mine_y = -1;
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 20000;
    int f = world_place(&w, BLOCK_CORE_FOUNDATION, 5, 5, 0);
    int n = world_place(&w, BLOCK_CORE_NUCLEUS, 4, 4, 0);
    world_place(&w, BLOCK_VAULT, 1, 5, 0);
    world_place(&w, BLOCK_CONVEYOR, 9, 6, 2);
    world_place(&w, BLOCK_CONVEYOR, 10, 6, 2);
    nrubble = 0;
    memset(pfx, 0, sizeof(pfx));
    memset(pbeam, 0, sizeof(pbeam));
    w.respawn_timer = 0;
    world_update(&w);
    Unit *p = &w.units[0];
    p->x = 13 * SUB_PER_TILE; p->y = 5 * SUB_PER_TILE; p->angle = 32;
    w.mine_x = 14; w.mine_y = 4;
    for (int i = 0; i < 30; i++) {
        p->x = 13 * SUB_PER_TILE; p->y = 5 * SUB_PER_TILE; p->vx = p->vy = 0;
        world_update(&w);
        fx_step();
    }
    printf("nucleo: fundacion %d, nucleo %d, bloque %d, nave %d, capacidad %u\n", f, n, world_core_block(&w),
           p->type, (unsigned)world_core_capacity(&w));
    render(0, 0, "preview_core.ppm");
}

/* hot rocks with thermal generators on them, a battery, and the four scrap
 * walls (their variants by position) */
static void thermal_scene(void) {
    memset(&w, 0, sizeof(w));
    w.core_x = 40; w.core_y = 40;
    for (int y = 0; y < WORLD_H; y++)
        for (int x = 0; x < WORLD_W; x++) {
            int dx = x - 5, dy = y - 6, d2 = dx * dx + dy * dy;
            Tile *t = world_tile(&w, x, y);
            t->floor = (uint8_t)(d2 <= 2 ? FLOOR_MAGMAROCK : d2 <= 6 ? FLOOR_HOTROCK : d2 <= 14 + (x * 7 + y * 3) % 5 ? FLOOR_BASALT
                                 : (x * 5 + y * 3) % 13 == 0 ? FLOOR_DARKSAND : FLOOR_STONE);
        }
    w.wave_timer = 1 << 30;
    w.mine_x = w.mine_y = -1;
    w.respawn_timer = 0xffff;
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 9000;
    world_place(&w, BLOCK_THERMAL_GENERATOR, 4, 5, 0);
    world_place(&w, BLOCK_THERMAL_GENERATOR, 2, 5, 0);
    world_place(&w, BLOCK_BATTERY, 6, 5, 0);
    world_place(&w, BLOCK_POWER_NODE, 6, 6, 0);
    for (int x = 11; x < 15; x++) world_place(&w, BLOCK_SCRAP_WALL, x, 1, 0);
    world_place(&w, BLOCK_SCRAP_WALL_LARGE, 11, 3, 0);
    world_place(&w, BLOCK_SCRAP_WALL_LARGE, 13, 3, 0);
    world_place(&w, BLOCK_SCRAP_WALL_HUGE, 11, 6, 0);
    world_place(&w, BLOCK_SCRAP_WALL_GIGANTIC, 11, 10, 0);
    for (int i = 0; i < 60; i++) world_update(&w);
    printf("termico: %d y %d por tick, bateria %d%%\n", world_thermal_power(&w, 4, 5), world_thermal_power(&w, 2, 5),
           world_battery_percent(&w, 6, 5));
    render(0, 0, "preview_thermal.ppm");
}

/* tier 4: the exponential reconstructor, a scepter, a vela firing its
 * laser, an arkyid, an antumbra and a quad (crux ones in red) */
static void tier4_scene(void) {
    memset(&w, 0, sizeof(w));
    w.core_x = 60; w.core_y = 60;
    for (int y = 0; y < WORLD_H; y++)
        for (int x = 0; x < WORLD_W; x++)
            world_tile(&w, x, y)->floor = (uint8_t)((x * 5 + y * 3) % 13 == 0 ? FLOOR_DARKSAND : FLOOR_STONE);
    w.wave_timer = 1 << 30;
    w.mine_x = w.mine_y = -1;
    w.respawn_timer = 0xffff;
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 9000;
    world_place(&w, BLOCK_EXPONENTIAL_RECONSTRUCTOR, 0, 4, 0);
    static const struct { int type, team, x, y, angle; } units[] = {
        { UNIT_SCEPTER, TEAM_SHARDED, 9, 3, 0 }, { UNIT_VELA, TEAM_SHARDED, 9, 9, 0 },
        { UNIT_ARKYID, TEAM_CRUX, 13, 3, 160 }, { UNIT_ANTUMBRA, TEAM_CRUX, 14, 9, 140 },
        { UNIT_QUAD, TEAM_SHARDED, 4, 13, 64 },
    };
    for (unsigned i = 0; i < sizeof(units) / sizeof(units[0]); i++) {
        Unit *u = &w.units[i + 1];
        memset(u, 0, sizeof(*u));
        u->alive = 1;
        u->type = (uint8_t)units[i].type;
        u->team = (uint8_t)units[i].team;
        u->health = (int16_t)unit_defs[u->type].health;
        u->x = units[i].x * SUB_PER_TILE;
        u->y = units[i].y * SUB_PER_TILE;
        u->angle = (uint8_t)units[i].angle;
        u->target_unit = -1;
        u->target_x = u->target_y = -1;
    }
    nrubble = 0;
    memset(pfx, 0, sizeof(pfx));
    memset(pbeam, 0, sizeof(pbeam));
    /* the vela's laser at its target: a pulse along its facing */
    world_emit_beam(BEAM_HEAL_LASER, 9 * SUB_PER_TILE, 9 * SUB_PER_TILE, 9 * SUB_PER_TILE + WU(180), 9 * SUB_PER_TILE);
    fx_step();
    render(0, 0, "preview_tier4.ppm");
}

/* tier 5: the tetrative reconstructor and an oct of ours, a reign and a
 * corvus firing its laser, and a crux toxopid and eclipse */
static void tier5_scene(void) {
    memset(&w, 0, sizeof(w));
    w.core_x = 60; w.core_y = 60;
    for (int y = 0; y < WORLD_H; y++)
        for (int x = 0; x < WORLD_W; x++)
            world_tile(&w, x, y)->floor = (uint8_t)((x * 5 + y * 3) % 13 == 0 ? FLOOR_DARKSAND : FLOOR_STONE);
    w.wave_timer = 1 << 30;
    w.mine_x = w.mine_y = -1;
    w.respawn_timer = 0xffff;
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 9000;
    world_place(&w, BLOCK_TETRATIVE_RECONSTRUCTOR, 0, 0, 0);
    static const struct { int type, team, x, y, angle; } units[] = {
        { UNIT_OCT, TEAM_SHARDED, 5, 14, 64 },
        { UNIT_REIGN, TEAM_SHARDED, 13, 4, 0 }, { UNIT_CORVUS, TEAM_SHARDED, 12, 13, 0 },
        { UNIT_TOXOPID, TEAM_CRUX, 20, 4, 150 }, { UNIT_ECLIPSE, TEAM_CRUX, 20, 13, 128 },
    };
    for (unsigned i = 0; i < sizeof(units) / sizeof(units[0]); i++) {
        Unit *u = &w.units[i + 1];
        memset(u, 0, sizeof(*u));
        u->alive = 1;
        u->type = (uint8_t)units[i].type;
        u->team = (uint8_t)units[i].team;
        u->health = (int16_t)unit_defs[u->type].health;
        u->x = units[i].x * SUB_PER_TILE;
        u->y = units[i].y * SUB_PER_TILE;
        u->angle = (uint8_t)units[i].angle;
        u->target_unit = -1;
        u->target_x = u->target_y = -1;
    }
    nrubble = 0;
    memset(pfx, 0, sizeof(pfx));
    memset(pbeam, 0, sizeof(pbeam));
    world_emit_beam(BEAM_HEAL_LASER, 12 * SUB_PER_TILE, 13 * SUB_PER_TILE, 12 * SUB_PER_TILE + WU(96), 13 * SUB_PER_TILE);
    fx_step();
    render(0, 0, "preview_tier5.ppm");
}


/* the campaign: each sector's whole map (1 px a tile)
 * and the top screen around its core */
static void campaign_scene(void) {
    static Campaign c;
    campaign_init(&c);
    for (int s = 0; s < SECTOR_COUNT; s++) {
        char path[48];
        sector_start(&w, &c, (SectorId)s);
        snprintf(path, sizeof(path), "preview_sector%d.ppm", s);
        FILE *f = fopen(path, "wb");
        if (!f) continue;
        fprintf(f, "P6\n%d %d\n255\n", WORLD_W, WORLD_H);
        for (int y = 0; y < WORLD_H; y++)
            for (int x = 0; x < WORLD_W; x++) put_rgb(f, pal[gfx_minimap_color(&w, x, y)]);
        fclose(f);
        nrubble = 0;
        memset(pfx, 0, sizeof(pfx));
        memset(pbeam, 0, sizeof(pbeam));
        int ox = w.core_x * 16 + 8 - VIEW_W / 2, oy = w.core_y * 16 + 8 - VIEW_H / 2;
        if (ox < 0) ox = 0;
        if (oy < 0) oy = 0;
        if (ox > WORLD_W * 16 - VIEW_W) ox = WORLD_W * 16 - VIEW_W;
        if (oy > WORLD_H * 16 - VIEW_H) oy = WORLD_H * 16 - VIEW_H;
        render(ox, oy, "preview.ppm");
        {
            /* a stretch of wall: the view whose rock and open ground are most even */
            int vw = VIEW_W / 16, vh = VIEW_H / 16, best = -1, bx = 0, by = 0;
            for (int ty = 0; ty + vh <= world_map_h(&w); ty += 4)
                for (int tx = 0; tx + vw <= world_map_w(&w); tx += 4) {
                    int rock = 0;
                    for (int y = ty; y < ty + vh; y++)
                        for (int x = tx; x < tx + vw; x++) rock += world_tile(&w, x, y)->block == BLOCK_ROCK;
                    int d = 2 * rock - vw * vh, score = vw * vh - (d < 0 ? -d : d);
                    if (score > best) { best = score; bx = tx; by = ty; }
                }
            snprintf(path, sizeof(path), "preview_sector%d_walls.ppm", s);
            render(bx * 16, by * 16, path);
        }
        {
            /* ores over the map's own floor: the one nearest the core on a
             * floor without baked ores (snow, ice, moss...) */
            int best = -1, bx = 0, by = 0;
            for (int y = 0; y < world_map_h(&w); y++)
                for (int x = 0; x < world_map_w(&w); x++) {
                    Tile *t = world_tile(&w, x, y);
                    if (!t->ore || t->floor < FLOOR_BASALT || t->block != BLOCK_AIR) continue;
                    int d = (x - w.core_x) * (x - w.core_x) + (y - w.core_y) * (y - w.core_y);
                    if (best < 0 || d < best) { best = d; bx = x; by = y; }
                }
            if (best >= 0) {
                int px = bx * 16 + 8 - VIEW_W / 2, py = by * 16 + 8 - VIEW_H / 2;
                snprintf(path, sizeof(path), "preview_sector%d_ore.ppm", s);
                render(px < 0 ? 0 : px, py < 0 ? 0 : py, path);
            }
        }
        {
            /* the same sector at night (24 minute day, the game starts at
             * 4 minutes before noon): lit by the core and the player's ship */
            uint32_t tick = w.tick;
            w.tick = 24 * 60 * 60 / 6 + 24 * 60 * 60 / 2;
            snprintf(path, sizeof(path), "preview_sector%d_night.ppm", s);
            render(ox, oy, path);
            w.tick = tick;
        }
        snprintf(path, sizeof(path), "preview_sector%d_top.ppm", s);
        top_screen(VIEW_W / 2 - 128 + (w.core_x * 16 + 8 - VIEW_W / 2 - ox), VIEW_H / 2 - 92 + (w.core_y * 16 + 8 - VIEW_H / 2 - oy), path);
    }

    /* the sector list (draw_sectors / draw_sectors_layer in main.c) after
     * capturing Ground Zero and researching junction and router */
    c.captured[SECTOR_GROUND_ZERO] = 1;
    c.unlocked[BLOCK_JUNCTION] = c.unlocked[BLOCK_ROUTER] = 1;
    int sel = SECTOR_FROZEN_FOREST;
    int cells[24][32];
    fill_cells(cells, GFX_BAR * 4);
    for (int r = 3 + sel * 3; r < 5 + sel * 3; r++)
        for (int col = 1; col < 31; col++) cells[r][col] = STRIP_FIRST_TILE + STRIP_BUTTON;
    cells_ppm(cells, 0, "preview_sectors_bottom.ppm");

    /* the top screen: the planet turned to the chosen sector (main.c's
     * planet mode), with its icons and the chosen one's name as sprites */
    static uint8_t view[PLANET_VIEW_W * PLANET_VIEW_H], label[PLANET_LABEL_W * PLANET_LABEL_H], icon[256];
    static uint16_t rgb[PLANET_VIEW_W * PLANET_VIEW_H];   /* the view (planet_palette), then the sprites (pal) */
    uint8_t opened[SECTOR_COUNT];
    for (int s = 0; s < SECTOR_COUNT; s++) opened[s] = (uint8_t)campaign_sector_open(&c, (SectorId)s);
    planet_init(pal);
    /* the chosen sector at the default zoom, two others, from afar (clouds),
     * up close, and at night (the bases' lights) */
    static const struct { int sector, zoom; uint32_t time; } shots[] = {
        { SECTOR_FROZEN_FOREST, PLANET_ZOOM_DEFAULT, 0 }, { SECTOR_GROUND_ZERO, PLANET_ZOOM_DEFAULT, 3000 },
        { SECTOR_BIOMASS_FACILITY, 3, 0 }, { SECTOR_FROZEN_FOREST, 0, 9000 },
        { SECTOR_CRATERS, 4, 0 }, { SECTOR_FROZEN_FOREST, 1, 40000 },
    };
    for (int shot = 0; shot < (int)(sizeof(shots) / sizeof(shots[0])); shot++) {
        PlanetView v = { 0, 0, shots[shot].zoom, shots[shot].time, shots[shot].sector, c.captured, opened };
        planet_target(v.selected, &v.turn, &v.tilt);
        /* main.c starts the clock in the morning of the chosen sector */
        v.time += planet_morning(v.turn);
        planet_render(view, &v);
        for (int i = 0; i < PLANET_VIEW_W * PLANET_VIEW_H; i++) rgb[i] = planet_palette[view[i]];
        PlanetMark marks[SECTOR_COUNT];
        int n = planet_marks(&v, marks);
        for (int m = 0; m < n; m++) {
            planet_icon(marks[m].icon, marks[m].selected ? planet_icon_pulse(v.time) : 0, icon);
            for (int y = 0; y < 16; y++)
                for (int x = 0; x < 16; x++) {
                    int px = marks[m].x - 8 + x, py = marks[m].y - 8 + y;
                    if (icon[y * 16 + x] && px >= 0 && py >= 0 && px < PLANET_VIEW_W && py < PLANET_VIEW_H)
                        rgb[py * PLANET_VIEW_W + px] = pal[icon[y * 16 + x]];
                }
            if (!marks[m].selected) continue;
            int w = planet_label(sector_defs[v.selected].label, label);
            int lx = marks[m].x - w / 2, ly = marks[m].y - 8 - 4 - PLANET_LABEL_H;
            for (int y = 0; y < PLANET_LABEL_H; y++)
                for (int x = 0; x < w; x++) {
                    int px = lx + x, py = ly + y;
                    if (label[y * PLANET_LABEL_W + x] && px >= 0 && py >= 0 && px < PLANET_VIEW_W && py < PLANET_VIEW_H)
                        rgb[py * PLANET_VIEW_W + px] = pal[label[y * PLANET_LABEL_W + x]];
                }
        }
        char name[48];
        snprintf(name, sizeof(name), "preview_planet%d.ppm", shot);
        FILE *pf = fopen(name, "wb");
        if (!pf) return;
        fprintf(pf, "P6\n%d %d\n255\n", PLANET_VIEW_W, PLANET_VIEW_H);
        for (int i = 0; i < PLANET_VIEW_W * PLANET_VIEW_H; i++) put_rgb(pf, rgb[i]);
        fclose(pf);
    }
    FILE *f = fopen("preview_sectors_bottom.txt", "w");
    if (!f) return;
    fprintf(f, "0 0  CAMPANA - SERPULO\n");
    for (int s = 0; s < SECTOR_COUNT; s++) {
        char why[40];
        int open = campaign_sector_open(&c, (SectorId)s);
        const char *state = c.captured[s] ? "Capturado" : open ? "Disponible" : "Bloqueado";
        fprintf(f, "%d 1 %c%-18s%11s\n", 3 + s * 3, s == sel ? '>' : ' ', sector_defs[s].label, state);
        if (open) snprintf(why, sizeof(why), "Sobrevive %d oleadas", sector_maps[s].capture_wave);
        else campaign_sector_missing(&c, (SectorId)s, why, sizeof(why));
        fprintf(f, "%d 1 %s  %s\n", 4 + s * 3, open ? "" : "{2}", why);
    }
    fprintf(f, "20 0  Investigacion comun a todos\n22 0  A: jugar  B: volver\n23 0  L/R: girar  X/Y: zoom\n");
    fclose(f);
}

/* the construction system: plans (ghosts), sites at several stages, the
 * ship and a poly building, a wall being taken down and one marked for it */
static void stage(int block, int x, int y, int flags, int steps) {
    BuildPlan p = { (int16_t)x, (int16_t)y, (uint8_t)block, (uint8_t)flags, 0, 0 };
    while (steps-- > 0) world_work_plan(&w, &p, 100);
}

static void construct_scene(void) {
    memset(&w, 0, sizeof(w));
    w.core_x = 2; w.core_y = 15;
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
            Tile *t = world_tile(&w, 2 + dx, 15 + dy);
            t->block = BLOCK_CORE;
            t->part = (uint8_t)((dy + 1) * 3 + dx + 1);
        }
    world_tile(&w, 1, 14)->health = block_defs[BLOCK_CORE].health;
    for (int y = 0; y < WORLD_H; y++)
        for (int x = 0; x < WORLD_W; x++)
            world_tile(&w, x, y)->floor = (uint8_t)((x * 3 + y * 7) % 11 == 0 ? FLOOR_DARKSAND : FLOOR_STONE);
    for (int y = 2; y < 5; y++)
        for (int x = 15; x < 18; x++) world_tile(&w, x, y)->ore = ORE_TITANIUM;
    w.wave_timer = 1 << 30;
    w.flow_dirty = 1;
    w.mine_x = w.mine_y = -1;
    w.respawn_timer = 0;
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 9000;
    for (int x = 4; x < 13; x++) world_place(&w, BLOCK_CONVEYOR, x, 15, 0);
    /* sites, part built */
    stage(BLOCK_LASER_DRILL, 15, 2, 0, 50);
    stage(BLOCK_THORIUM_REACTOR, 9, 2, 0, 500);
    stage(BLOCK_SALVO, 5, 3, 0, 100);
    stage(BLOCK_GROUND_FACTORY, 19, 9, 0, 120);
    /* a wall coming down, and one marked to be taken down */
    world_place(&w, BLOCK_TITANIUM_WALL_LARGE, 5, 9, 0);
    stage(BLOCK_AIR, 5, 9, PLAN_BREAKING, 80);
    world_place(&w, BLOCK_TITANIUM_WALL_LARGE, 5, 12, 0);
    /* the ship's queue: the reactor first, then plans not begun */
    world_plan_build(&w, BLOCK_THORIUM_REACTOR, 9, 2, 0, 0);
    world_plan_build(&w, BLOCK_GROUND_FACTORY, 19, 9, 0, 0);
    world_plan_build(&w, BLOCK_DUO, 13, 9, 0, 0);
    world_plan_build(&w, BLOCK_KILN, 9, 9, 0, 0);
    for (int x = 13; x < 18; x++) world_plan_build(&w, BLOCK_CONVEYOR, x, 15, 0, 0);
    world_plan_remove(&w, 5, 12);
    world_update(&w);   /* the ship leaves the core */
    Unit *p = &w.units[PLAYER_UNIT];
    p->x = 12 * SUB_PER_TILE; p->y = 12 * SUB_PER_TILE;
    world_player_goal(&w, 12, 12);
    combat_spawn_unit(&w, UNIT_POLY, 13 * SUB_PER_TILE, 6 * SUB_PER_TILE, 0);
    nrubble = 0;
    memset(pfx, 0, sizeof(pfx));
    memset(pbeam, 0, sizeof(pbeam));
    for (int i = 0; i < 13; i++) { world_update(&w); fx_step(); }
    int b, pct, br;
    world_construct_info(&w, 9, 2, &b, &pct, &br);
    printf("construccion: %d planes, reactor al %d%%\n", w.plan_count, pct);
    render(0, 0, "preview_construct.ppm");
}

/* The loading screen (loadview.c) part of the way, and at the end */
static void preview_loading(void) {
    static uint8_t fb[LOAD_W * LOAD_H];
    static uint16_t lpal[256];
    load_palette(lpal);
    static const struct { int progress; const char *stage; } shots[] = { { 400, "map" }, { 1024, "system" } };
    for (int shot = 0; shot < 2; shot++) {
        for (int i = 0; i < 30; i++) load_frame_time(i == 25 ? 50 : 16);   /* one slow frame */
        load_render(fb, shots[shot].progress, shots[shot].stage, "dev");
        char name[40];
        snprintf(name, sizeof(name), "preview_loading%d.ppm", shot);
        FILE *f = fopen(name, "wb");
        if (!f) return;
        fprintf(f, "P6\n%d %d\n255\n", LOAD_W, LOAD_H);
        for (int i = 0; i < LOAD_W * LOAD_H; i++) put_rgb(f, lpal[fb[i]]);
        fclose(f);
    }
    load_free();
}

int main(int argc, char **argv) {
    world_generate(&w, 0x4d494e44u);
    gfx_palette(pal);
    gfx_build_tiles(tiles);

    if (argc == 2 && !strcmp(argv[1], "gameplay")) {
        /* preview_tool gameplay: for each sector, a moment of a game as the
         * DS shows it (both screens, gameplay_S_top/bottom): a drill and its
         * conveyor into the core, Duos round it, and the first waves come
         * to it; and the view of its abandoned buildings (gameplay_S_ruins) */
        static Campaign c;
        campaign_init(&c);
        for (int s = 0; s < SECTOR_COUNT; s++) {
            char top[48], bot[48], txt[48];
            sector_start(&w, &c, (SectorId)s);
            for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 3000;
            int cx = w.core_x, cy = w.core_y;
            /* Duos at the corners, loaded */
            static const int8_t duo[4][2] = { { -3, -3 }, { 3, -3 }, { -3, 3 }, { 3, 3 } };
            for (int k = 0; k < 4; k++)
                if (world_place(&w, BLOCK_DUO, cx + duo[k][0], cy + duo[k][1], 0) == BUILD_OK)
                    world_tile(&w, cx + duo[k][0], cy + duo[k][1])->slot_item[0] = 200;
            /* the closest copper a drill fits on, a conveyor along x then y */
            int best = 1 << 30, dx0 = -1, dy0 = -1;
            for (int y = cy - 16; y <= cy + 16; y++)
                for (int x = cx - 16; x <= cx + 16; x++) {
                    int d = (x - cx) * (x - cx) + (y - cy) * (y - cy);
                    if (d < 25 || d >= best || world_can_place(&w, BLOCK_DRILL, x, y) != BUILD_OK) continue;
                    int count;
                    if (world_drill_ore_tier(&w, x, y, 2, 2, &count) != ITEM_COPPER || count < 3) continue;
                    best = d; dx0 = x; dy0 = y;
                }
            if (dx0 >= 0) {
                world_place(&w, BLOCK_DRILL, dx0, dy0, 0);
                /* out of the drill's side towards the core, then up or down */
                int x = dx0 < cx ? dx0 + 2 : dx0 - 1, y = dy0, tx = cx, ty = cy;
                int stepx = tx > x ? 1 : -1, stepy = ty > y ? 1 : -1;
                for (int n = 0; n < 40; n++) {
                    Tile *t = world_tile(&w, x, y);
                    if (!t || t->block == BLOCK_CORE) break;
                    int rot = x != tx && abs(x - tx) > 1 ? (stepx > 0 ? 0 : 2) : (stepy > 0 ? 3 : 1);
                    if (t->block == BLOCK_AIR) world_place(&w, BLOCK_CONVEYOR, x, y, rot);
                    if (rot == 0 || rot == 2) x += stepx; else y += stepy;
                }
            }
            /* the first waves, until enemies are near the core */
            world_next_wave(&w);
            world_next_wave(&w);
            for (int i = 0, near_for = 0; i < 9000 && near_for < 40; i++) {
                world_update(&w);
                fx_step();
                int near = 0;
                for (int k = 0; k < MAX_UNITS; k++) {
                    Unit *u = &w.units[k];
                    if (!u->alive || u->team != TEAM_CRUX) continue;
                    int ux = u->x / SUB_PER_TILE - cx, uy = u->y / SUB_PER_TILE - cy;
                    if (ux * ux + uy * uy < 12 * 12) near = 1;
                }
                if (near) near_for++;
            }
            /* the camera between the core and the closest enemy */
            int fx = cx, fy = cy, fd = 1 << 30;
            for (int k = 0; k < MAX_UNITS; k++) {
                Unit *u = &w.units[k];
                if (!u->alive || u->team != TEAM_CRUX) continue;
                int ux = u->x / SUB_PER_TILE, uy = u->y / SUB_PER_TILE;
                int d = (ux - cx) * (ux - cx) + (uy - cy) * (uy - cy);
                if (d < fd) { fd = d; fx = ux; fy = uy; }
            }
            int vx = fd < 30 * 30 ? (cx + fx) / 2 : cx, vy = fd < 30 * 30 ? (cy + fy) / 2 : cy;
            int ox = vx * 16 + 8 - VIEW_W / 2, oy = vy * 16 + 8 - VIEW_H / 2;
            render(ox, oy, "gameplay_view.ppm");
            snprintf(top, sizeof(top), "gameplay_%d_top.ppm", s);
            snprintf(bot, sizeof(bot), "gameplay_%d_bottom.ppm", s);
            snprintf(txt, sizeof(txt), "gameplay_%d_bottom.txt", s);
            top_screen(VIEW_W / 2 - 128, VIEW_H / 2 - 96, top);
            bottom_screen(ox + VIEW_W / 2 - 128, oy + VIEW_H / 2 - 96, BLOCK_CONVEYOR, 0, bot, txt);
            /* the abandoned buildings: the 16x12 view with most of them */
            sector_start(&w, &c, (SectorId)s);
            int most = -1, rx = 0, ry = 0;
            for (int y = 0; y + 12 <= world_map_h(&w); y += 2)
                for (int x = 0; x + 16 <= world_map_w(&w); x += 2) {
                    int n = 0;
                    for (int yy = y; yy < y + 12; yy++)
                        for (int xx = x; xx < x + 16; xx++) n += world_derelict(&w, xx, yy);
                    if (n > most) { most = n; rx = x; ry = y; }
                }
            render(rx * 16 - 64, ry * 16 - 48, "gameplay_view.ppm");
            snprintf(top, sizeof(top), "gameplay_%d_ruins.ppm", s);
            top_screen(64, 48, top);
        }
        remove("gameplay_view.ppm");
        return 0;
    }

    if (argc == 5 && !strcmp(argv[1], "spot")) {
        /* preview_tool spot SECTOR X Y: the view of a sector at its start,
         * centred on tile (X, Y), with the player's ship there */
        static Campaign c;
        campaign_init(&c);
        sector_start(&w, &c, (SectorId)atoi(argv[2]));
        int x = atoi(argv[3]), y = atoi(argv[4]), boulders = 0;
        for (int i = 0; i < WORLD_W * WORLD_H; i++)
            boulders += (w.tiles[i].flags & TILE_BOULDER) != 0;
        printf("rocas sueltas en el mapa: %d\n", boulders);
        w.units[0].x = x * SUB_PER_TILE + SUB_PER_TILE / 2;
        w.units[0].y = y * SUB_PER_TILE + SUB_PER_TILE / 2;
        render(x * 16 + 8 - VIEW_W / 2, y * 16 + 8 - VIEW_H / 2, "preview_spot.ppm");
        printf("cuartos de suelo compuestos distintos: %d\n", edge_keys);
        return 0;
    }

    /* A small factory: 2x2 drills on the copper patch east of the core,
     * feeding a belt into the core, plus a router and some walls. */
    int cx = w.core_x, cy = w.core_y;
    world_place(&w, BLOCK_DRILL, cx + 5, cy - 3, 0);
    world_place(&w, BLOCK_DRILL, cx + 7, cy - 3, 0);
    for (int x = cx + 8; x >= cx + 2; x--) world_place(&w, BLOCK_CONVEYOR, x, cy - 1, 2);
    world_place(&w, BLOCK_DRILL, cx + 5, cy, 0);
    world_place(&w, BLOCK_CONVEYOR, cx + 4, cy + 1, 1);
    world_place(&w, BLOCK_CONVEYOR, cx + 4, cy, 1);   /* curves into the main belt */
    for (int x = cx - 3; x <= cx + 1; x++) world_place(&w, BLOCK_WALL_COPPER, x, cy - 4, 0);

    /* coal from the south -> graphite press -> core, crossing a lead line */
    w.core_items[ITEM_COPPER] += 400;
    w.core_items[ITEM_LEAD] += 100;
    world_place(&w, BLOCK_DRILL, cx + 1, cy + 7, 0);
    world_place(&w, BLOCK_DRILL, cx - 1, cy + 7, 0);
    world_place(&w, BLOCK_CONVEYOR, cx + 1, cy + 6, 1);
    world_place(&w, BLOCK_CONVEYOR, cx + 1, cy + 5, 1);
    world_place(&w, BLOCK_GRAPHITE_PRESS, cx + 1, cy + 3, 0);
    world_place(&w, BLOCK_CONVEYOR, cx, cy + 3, 1);
    world_place(&w, BLOCK_CONVEYOR, cx, cy + 2, 1);
    /* lead line through a junction and a sorter set to copper: lead is
     * sent aside, up into the core */
    world_place(&w, BLOCK_DRILL, cx - 7, cy + 3, 0);
    world_place(&w, BLOCK_CONVEYOR, cx - 5, cy + 3, 0);
    world_place(&w, BLOCK_JUNCTION, cx - 4, cy + 3, 0);
    world_place(&w, BLOCK_CONVEYOR, cx - 3, cy + 3, 0);
    world_place(&w, BLOCK_SORTER, cx - 2, cy + 3, 0);
    world_configure(&w, cx - 2, cy + 3, ITEM_COPPER);
    world_place(&w, BLOCK_CONVEYOR, cx - 2, cy + 2, 1);
    world_place(&w, BLOCK_CONVEYOR, cx - 2, cy + 1, 0);
    for (int i = 0; i < 60 * 30; i++) world_update(&w);

    /* defence: two Duos fed with copper and graphite, and an attack from
     * the north-east: daggers placed by hand, then a few ticks of battle */
    world_place(&w, BLOCK_DUO, cx + 3, cy - 5, 0);
    world_place(&w, BLOCK_DUO, cx - 5, cy - 2, 0);
    world_tile(&w, cx + 3, cy - 5)->slot_item[1] = 20;
    world_tile(&w, cx - 5, cy - 2)->slot_item[0] = 20;
    static const int8_t pos[][3] = {
        {9, -7, UNIT_DAGGER}, {11, -5, UNIT_DAGGER}, {-6, -8, UNIT_CRAWLER},
        {2, -10, UNIT_DAGGER}, {-9, -4, UNIT_FLARE}, {6, -10, UNIT_FLARE},
    };
    for (int i = 0; i < 6; i++) {
        Unit *u = &w.units[PLAYER_UNIT + 1 + i];
        memset(u, 0, sizeof(*u));
        u->alive = 1; u->team = TEAM_CRUX; u->health = 3000;
        u->type = (uint8_t)pos[i][2];
        u->x = (cx + pos[i][0]) * SUB_PER_TILE + 128;
        u->y = (cy + pos[i][1]) * SUB_PER_TILE + 128;
        u->angle = 200;
        u->target_x = u->target_y = u->target_unit = -1;
    }
    /* the player's ship, mining copper ore next to the core */
    for (int y = cy - 6; y <= cy - 5; y++)
        for (int x = cx - 2; x <= cx; x++) world_tile(&w, x, y)->ore = ORE_COPPER;
    world_player_goal(&w, cx - 1, cy - 5);
    w.flow_dirty = 1;
    /* something to show the effects: a dagger about to die, a wall blown up */
    w.units[PLAYER_UNIT + 1].health = 20;
    for (int y = cy - 11; y < cy + 7; y++)
        for (int x = cx - 12; x < cx + 12; x++)
            if (world_tile(&w, x, y)->block == BLOCK_WALL_COPPER && nrubble == 0) {
                world_damage_building(&w, x, y, 1000);
                fx_step();
            }
    for (int i = 0; i < 40; i++) { world_update(&w); fx_step(); }

    render((cx - 12) * 16, (cy - 11) * 16, "preview.ppm");
    top_screen(64, 56, "preview_top.ppm");
    screen_desc = BLOCK_DRILL;   /* a block just chosen: its description over the world */
    top_screen(64, 56, "preview_desc.ppm");
    screen_desc = TECH_ITEM + ITEM_SILICON;
    top_screen(64, 56, "preview_desc_item.ppm");
    screen_desc = -1;
    world_screen(64, 56, "preview_touch.ppm", 1);
    title_screens(64, 56);
    w.unlocked[BLOCK_JUNCTION] = w.unlocked[BLOCK_ROUTER] = 1;
    /* the ship hit: its health bars a little down */
    if (w.units[0].alive) w.units[0].health = (int16_t)(unit_defs[w.units[0].type].health * 3 / 5);
    bottom_screen((cx - 12) * 16 + 64, (cy - 11) * 16 + 56, BLOCK_CONVEYOR, 0, "preview_bottom.ppm", "preview_bottom.txt");
    /* the game on the touch screen: the HUD on top, with a block's description */
    bottom_screen((cx - 12) * 16 + 64, (cy - 11) * 16 + 56, BLOCK_DRILL, 0, "preview_hud_desc.ppm",
                  "preview_hud_desc.txt");
    hud_description(BLOCK_DRILL, "preview_hud_desc.ppm", "preview_hud_desc.txt");
    {
        /* the tech tree: the sorter half paid, chosen */
        uint32_t keep[ITEM_COUNT];
        memcpy(keep, w.core_items, sizeof(keep));
        w.core_items[ITEM_COPPER] = 60;
        w.core_items[ITEM_LEAD] = 0;
        world_research(&w, BLOCK_SORTER);
        w.core_items[ITEM_COPPER] = 1240;
        w.core_items[ITEM_SAND] = 310;
        w.core_items[ITEM_COAL] = 95;
        uint8_t keep_unlocked[ITEM_COUNT];
        memcpy(keep_unlocked, w.items_unlocked, sizeof(keep_unlocked));
        memset(w.items_unlocked, 0, sizeof(w.items_unlocked));
        world_sync_unlocks(&w);   /* copper, sand, coal, graphite: lead and silicon still locked */
        static const TechContent shown[2] = { BLOCK_SORTER, TECH_ITEM + ITEM_LEAD };
        static const char *const names[2] = { "preview_tech_bottom", "preview_tech_items_bottom" };
        for (int k = 0; k < 2; k++) {
            TechView v;
            techview_init(&v);
            techview_update(&v, &w);
            int sel = 0;
            for (int i = 0; i < TECH_NODE_COUNT; i++) if (v.nodes[i].content == shown[k]) sel = i;
            /* as main.c opens it, then the node tapped (tech_focus) */
            int gx, gy;
            techview_node_cell(&v, 0, &gx, &gy);
            int scx = gx - 16, scy = gy - 16;
            TechInfo info;
            techview_info(&w, shown[k], &info);
            TechItems it;
            techview_items(&w, k, &it);
            techview_focus(&v, sel, &info, it.height, &scx, &scy);
            tech_screen(scx, scy, sel, k, names[k]);
        }
        /* everything researched: the whole tree, here its far right end
         * (wider than the DS's 64-cell background: main.c draws it as the
         * view moves) */
        uint8_t keep_blocks[sizeof(w.unlocked)], keep_liquids[sizeof(w.liquids_unlocked)];
        memcpy(keep_blocks, w.unlocked, sizeof(keep_blocks));
        memcpy(keep_liquids, w.liquids_unlocked, sizeof(keep_liquids));
        memset(w.unlocked, 1, sizeof(w.unlocked));
        memset(w.items_unlocked, 1, sizeof(w.items_unlocked));
        memset(w.liquids_unlocked, 1, sizeof(w.liquids_unlocked));
        {
            TechView v;
            techview_init(&v);
            techview_update(&v, &w);
            int sel = 0;
            for (int i = 0; i < TECH_NODE_COUNT; i++)
                if (v.nodes[i].content == BLOCK_INTERPLANETARY_ACCELERATOR) sel = i;
            int gx, gy;
            techview_node_cell(&v, sel, &gx, &gy);
            tech_screen(gx - 20, gy - 12, sel, 1, "preview_tech_all_bottom");
        }
        info_screen(BLOCK_SCATTER, 0, "preview_info_bottom");
        info_screen(BLOCK_SCATTER, 16, "preview_info2_bottom");
        memcpy(w.unlocked, keep_blocks, sizeof(keep_blocks));
        memcpy(w.liquids_unlocked, keep_liquids, sizeof(keep_liquids));
        memcpy(w.items_unlocked, keep_unlocked, sizeof(keep_unlocked));
        memcpy(w.core_items, keep, sizeof(keep));
        memset(w.research_done, 0, sizeof(w.research_done));
    }
    printf("enemigos vivos: %d, balas: ", world_unit_count(&w, TEAM_CRUX));
    int nb = 0;
    for (int i = 0; i < MAX_BULLETS; i++) nb += w.bullets[i].alive;
    printf("%d, vida del nucleo: %d\n", nb, world_core_health(&w));
    blocks_scene();
    turrets_scene();
    serpulo_scene();
    liquids_scene();
    units_scene();
    payload_scene();
    logic_scene();
    turrets4_scene();
    serpulo2_scene();
    construct_scene();
    driver_scene();
    core_scene();
    thermal_scene();
    tier4_scene();
    tier5_scene();
    campaign_scene();
    preview_loading();
    printf("preview.ppm y preview_blocks.ppm escritos; nucleo: cobre %u, plomo %u, grafito %u\n",
           (unsigned)w.core_items[ITEM_COPPER], (unsigned)w.core_items[ITEM_LEAD],
           (unsigned)w.core_items[ITEM_GRAPHITE]);
    return 0;
}
