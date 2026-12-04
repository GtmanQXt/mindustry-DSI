/*
 * Mindustry DSi - PC preview tool.
 * Renders what the top screen would show (floor + blocks + items) using the
 * same world and graphics code as the DS build, and writes a PPM image.
 *   make -C dsi/tests preview   ->  dsi/tests/preview.ppm
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include <stdio.h>
#include <string.h>

#include "world.h"
#include "gfx.h"
#include "trig.h"

#define VIEW_W (24 * 16)
#define VIEW_H (18 * 16)

static World w;
static uint8_t tiles[GFX_COUNT * GFX_BYTES];
static uint16_t pal[256];
static uint8_t fb[VIEW_H][VIEW_W]; /* palette indices */

static void blit_gfx(int gfx, int px, int py) {
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            int t = (y / 8) * 2 + x / 8;
            uint8_t c = tiles[gfx * GFX_BYTES + t * 64 + (y % 8) * 8 + x % 8];
            if (c && px + x >= 0 && py + y >= 0 && px + x < VIEW_W && py + y < VIEW_H)
                fb[py + y][px + x] = c;
        }
}

/* Same as the DS hardware: an n x n affine sprite (not double size) with
 * the matrix from gfx_affine(), centred at (cx, cy). */
static void blit_affine(const uint8_t *data, int n, int angle, int cx, int cy) {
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
            if (c && sx >= 0 && sy >= 0 && sx < VIEW_W && sy < VIEW_H) fb[sy][sx] = c;
        }
}

static void blit_item(int item, int px, int py) {
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++) {
            uint8_t c = gfx_item_sprite((ItemId)item)[y * 8 + x];
            if (c) fb[py + y][px + x] = c;
        }
}

/* Draw the view with its top-left corner at (ox, oy) pixels into a PPM. */
static void render(int ox, int oy, const char *path) {
    memset(fb, 0, sizeof(fb));
    for (int ty = 0; ty < VIEW_H / 16; ty++)
        for (int tx = 0; tx < VIEW_W / 16; tx++) {
            int wx = ox / 16 + tx, wy = oy / 16 + ty;
            blit_gfx(gfx_floor_at(&w, wx, wy), tx * 16, ty * 16);
            int g = gfx_block_at(&w, wx, wy);
            if (g) blit_gfx(g, tx * 16, ty * 16);
        }
    for (int ty = 0; ty < VIEW_H / 16; ty++)
        for (int tx = 0; tx < VIEW_W / 16; tx++) {
            Tile *t = world_tile(&w, ox / 16 + tx, oy / 16 + ty);
            if (!t || !t->item) continue;
            int px = tx * 16 + 8, py = ty * 16 + 8;
            if (t->block == BLOCK_CONVEYOR) {
                int off = t->progress * 16 / PROGRESS_MAX - 8;
                px += dir_dx[t->rot] * off;
                py += dir_dy[t->rot] * off;
            } else if (t->block != BLOCK_ROUTER) continue;
            blit_item(t->item, px - 4, py - 4);
        }

    /* bridges between linked bridge conveyors, as main.c draws them */
    for (int ty = -BRIDGE_RANGE; ty < VIEW_H / 16; ty++)
        for (int tx = -BRIDGE_RANGE; tx < VIEW_W / 16; tx++) {
            int bx = ox / 16 + tx, by = oy / 16 + ty, lx, ly;
            if (!world_bridge_link(&w, bx, by, &lx, &ly)) continue;
            int sx = lx > bx ? 1 : lx < bx ? -1 : 0, sy = ly > by ? 1 : ly < by ? -1 : 0;
            for (int x = bx + sx, y = by + sy; x != lx || y != ly; x += sx, y += sy) {
                const uint8_t *seg = gfx_bridge_segment(sx == 0);
                for (int py = 0; py < 16; py++)
                    for (int px = 0; px < 16; px++) {
                        uint8_t c = seg[((py / 8) * 2 + px / 8) * 64 + (py % 8) * 8 + px % 8];
                        int X = x * 16 - ox + px, Y = y * 16 - oy + py;
                        if (c && X >= 0 && Y >= 0 && X < VIEW_W && Y < VIEW_H) fb[Y][X] = c;
                    }
            }
        }

    /* turret heads, units, bullets (sub units -> 16 px per tile) */
    for (int ty = 0; ty < VIEW_H / 16; ty++)
        for (int tx = 0; tx < VIEW_W / 16; tx++) {
            Tile *t = world_tile(&w, ox / 16 + tx, oy / 16 + ty);
            if (t && t->block == BLOCK_DUO)
                blit_affine(gfx_duo_head_sprite(), SPR_UNIT_PX, t->rot, tx * 16 + 8, ty * 16 + 8);
        }
    for (int air = 0; air <= 1; air++)
        for (int i = MAX_UNITS - 1; i >= 0; i--) {
            Unit *u = &w.units[i];
            if (u->alive && unit_defs[u->type].flying == air)
                blit_affine(gfx_unit_sprite(u->type), SPR_UNIT_PX, u->angle, u->x / 16 - ox, u->y / 16 - oy);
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

    FILE *f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", VIEW_W, VIEW_H);
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < VIEW_W; x++) {
            uint16_t c = pal[fb[y][x]];
            uint8_t rgb[3] = { (uint8_t)((c & 31) << 3), (uint8_t)(((c >> 5) & 31) << 3),
                               (uint8_t)(((c >> 10) & 31) << 3) };
            fwrite(rgb, 1, 3, f);
        }
    fclose(f);
}

/* The blocks added later: bridge over walls, overflow gates, power and the
 * silicon smelter, large walls. Run for a while so things move. */
static void blocks_scene(void) {
    world_generate(&w, 0x4d494e44u);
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

int main(void) {
    world_generate(&w, 0x4d494e44u);
    gfx_palette(pal);
    gfx_build_tiles(tiles);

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
    for (int i = 0; i < 40; i++) world_update(&w);

    render((cx - 12) * 16, (cy - 11) * 16, "preview.ppm");
    printf("enemigos vivos: %d, balas: ", world_unit_count(&w, TEAM_CRUX));
    int nb = 0;
    for (int i = 0; i < MAX_BULLETS; i++) nb += w.bullets[i].alive;
    printf("%d, vida del nucleo: %d\n", nb, world_core_health(&w));
    blocks_scene();
    printf("preview.ppm y preview_blocks.ppm escritos; nucleo: cobre %u, plomo %u, grafito %u\n",
           (unsigned)w.core_items[ITEM_COPPER], (unsigned)w.core_items[ITEM_LEAD],
           (unsigned)w.core_items[ITEM_GRAPHITE]);
    return 0;
}
