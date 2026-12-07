/*
 * Mindustry DSi - host tests for the platform-independent core.
 * Build and run on a PC with:  make -C dsi/tests
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include <stddef.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "world.h"
#include "combat.h"
#include "save.h"
#include "techtree.h"
#include "trig.h"
#include "sector.h"
#include "logicview.h"
#include "techview.h"
#include "infoview.h"

static int failures = 0;
#define CHECK(cond) do { \
    if (!(cond)) { printf("  FALLO %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } \
} while (0)

static World w;

/* A small, fully controlled map: stone floor, no rocks, core at (10,10). */
static void flat_world(void) {
    memset(&w, 0, sizeof(w));
    w.core_x = 10; w.core_y = 10;
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
            Tile *t = world_tile(&w, 10 + dx, 10 + dy);
            t->block = BLOCK_CORE;
            t->part = (uint8_t)((dy + 1) * 3 + dx + 1);
        }
    w.core_items[ITEM_COPPER] = 200;
    world_tile(&w, 9, 9)->health = block_defs[BLOCK_CORE].health;
    w.wave_timer = 1 << 30;     /* no waves unless a test asks for one */
    w.flow_dirty = 1;
    w.mine_x = w.mine_y = -1;
    w.respawn_timer = 0xffff;   /* no player ship unless a test asks for one */
}

static void run(int ticks) { while (ticks--) world_update(&w); }

/* takes every item off a tile (a conveyor holds up to three); how many */
static int take(Tile *t) {
    int n = t->item != ITEM_NONE;
    if (block_is_conveyor(t->block)) {
        if (t->aux) n = t->aux;
        t->aux = 0;
    }
    t->item = ITEM_NONE;
    t->progress = 0;
    return n;
}


static void set_ore(int x, int y, int size, OreId ore) {
    for (int dy = 0; dy < size; dy++)
        for (int dx = 0; dx < size; dx++) world_tile(&w, x + dx, y + dy)->ore = (uint8_t)ore;
}

static void test_generate(void) {
    printf("generacion del mapa\n");
    world_generate(&w, 1234);
    Tile *c = world_tile(&w, w.core_x, w.core_y);
    CHECK(c && c->block == BLOCK_CORE);
    CHECK(world_tile(&w, 0, 0)->block == BLOCK_ROCK);
    CHECK(world_tile(&w, -1, 0) == NULL);
    CHECK(world_tile(&w, w.core_x + 6, w.core_y - 1)->ore == ORE_COPPER);
    CHECK(w.core_items[ITEM_COPPER] == 200);

    static World w2;
    world_generate(&w2, 1234);
    CHECK(memcmp(w.tiles, w2.tiles, sizeof(w.tiles)) == 0); /* deterministic */
}

static void test_build_rules(void) {
    printf("reglas de construccion\n");
    flat_world();
    CHECK(world_place(&w, BLOCK_CONVEYOR, 3, 3, 0) == BUILD_OK);
    CHECK(w.core_items[ITEM_COPPER] == 199);
    CHECK(world_place(&w, BLOCK_CONVEYOR, 3, 3, 0) == BUILD_OCCUPIED);
    CHECK(world_place(&w, BLOCK_DRILL, 4, 4, 0) == BUILD_NO_ORE);
    CHECK(world_place(&w, BLOCK_CORE, 5, 5, 0) == BUILD_NOT_BUILDABLE);
    CHECK(world_place(&w, BLOCK_CONVEYOR, -1, 0, 0) == BUILD_OUT_OF_BOUNDS);
    CHECK(world_remove(&w, 10, 10) == BUILD_PROTECTED);

    world_tile(&w, 4, 4)->ore = ORE_COPPER;   /* one ore tile is enough */
    CHECK(world_place(&w, BLOCK_DRILL, 4, 4, 0) == BUILD_OK);
    CHECK(w.core_items[ITEM_COPPER] == 187);
    /* the drill is 2x2: all four tiles are taken */
    CHECK(world_tile(&w, 5, 5)->block == BLOCK_DRILL && world_tile(&w, 5, 5)->part == 3);
    CHECK(world_place(&w, BLOCK_CONVEYOR, 5, 5, 0) == BUILD_OCCUPIED);
    CHECK(world_place(&w, BLOCK_ROUTER, 3, 3, 0) == BUILD_OCCUPIED); /* conveyor from before */
    CHECK(world_place(&w, BLOCK_DRILL, 3, 5, 0) == BUILD_OCCUPIED);  /* overlaps */
    /* removing any part removes the whole drill */
    CHECK(world_remove(&w, 5, 5) == BUILD_OK);
    CHECK(w.core_items[ITEM_COPPER] == 193); /* 50% refund */
    CHECK(world_tile(&w, 4, 4)->block == BLOCK_AIR && world_tile(&w, 4, 5)->block == BLOCK_AIR);
    CHECK(world_place(&w, BLOCK_DRILL, WORLD_W - 1, 0, 0) == BUILD_OUT_OF_BOUNDS);

    w.core_items[ITEM_COPPER] = 2;
    CHECK(world_place(&w, BLOCK_ROUTER, 6, 6, 0) == BUILD_NO_RESOURCES);
}

static void test_dominant_item(void) {
    printf("el taladro extrae el mineral mayoritario\n");
    flat_world();
    set_ore(2, 2, 2, ORE_COPPER);
    world_tile(&w, 3, 3)->ore = ORE_LEAD;
    int count;
    CHECK(world_drill_ore(&w, 2, 2, 2, &count) == ITEM_COPPER && count == 3);
    world_tile(&w, 2, 2)->floor = FLOOR_SAND;  /* ores win over the floor */
    CHECK(world_drill_ore(&w, 2, 2, 2, &count) == ITEM_COPPER && count == 3);
    CHECK(drill_delay(ITEM_COPPER) == 650 && drill_delay(ITEM_SAND) == 600);
}

/* 2x2 drill -> 4 conveyors -> core */
static void test_mining_chain(void) {
    printf("taladro + cintas -> nucleo\n");
    flat_world();
    set_ore(3, 10, 2, ORE_COPPER);
    CHECK(world_place(&w, BLOCK_DRILL, 3, 10, 0) == BUILD_OK);
    for (int x = 5; x <= 8; x++) CHECK(world_place(&w, BLOCK_CONVEYOR, x, 10, 0) == BUILD_OK);
    uint32_t start = w.core_items[ITEM_COPPER];
    run(60 * 30); /* 30 seconds */
    uint32_t got = w.core_items[ITEM_COPPER] - start;
    printf("  cobre entregado en 30 s: %u\n", (unsigned)got);
    /* original rate: 60 / 650 * 4 tiles = 0.37 items/s -> 11 in 30 s, minus transit */
    CHECK(got >= 10 && got <= 11);
}

static void test_conveyor_direction(void) {
    printf("una cinta no acepta items desde su frente\n");
    flat_world();
    set_ore(3, 4, 2, ORE_COPPER);
    world_place(&w, BLOCK_DRILL, 3, 4, 0);
    world_place(&w, BLOCK_CONVEYOR, 5, 4, 2); /* points back at the drill */
    run(650 / 4 * 2 + 5);
    CHECK(world_tile(&w, 5, 4)->item == ITEM_NONE);
    CHECK(world_tile(&w, 3, 4)->progress == 2); /* stays buffered in drill */
}

static void test_router_split(void) {
    printf("el enrutador reparte a varias salidas\n");
    flat_world();
    w.core_items[ITEM_COPPER] = 1000;
    /* conveyor into router at (5,5); outputs up and down onto conveyors */
    world_place(&w, BLOCK_CONVEYOR, 4, 5, 0);
    world_place(&w, BLOCK_ROUTER, 5, 5, 0);
    world_place(&w, BLOCK_CONVEYOR, 5, 4, 1);
    world_place(&w, BLOCK_CONVEYOR, 5, 6, 3);
    world_place(&w, BLOCK_CONVEYOR, 6, 5, 0);
    int up = 0, down = 0, right = 0;
    for (int i = 0; i < 30; i++) {
        world_tile(&w, 4, 5)->item = ITEM_LEAD;
        world_tile(&w, 4, 5)->progress = PROGRESS_MAX;
        run(ROUTER_DELAY + 3);
        Tile *u = world_tile(&w, 5, 4), *d = world_tile(&w, 5, 6), *r = world_tile(&w, 6, 5);
        if (u->item) up += take(u);
        if (d->item) down += take(d);
        if (r->item) right += take(r);
    }
    printf("  arriba %d, abajo %d, derecha %d\n", up, down, right);
    CHECK(up > 0 && down > 0 && right > 0);
}

/* Put an item at the end of a conveyor so it moves next tick. */
static void feed(int x, int y, ItemId item) {
    Tile *t = world_tile(&w, x, y);
    t->item = (uint8_t)item;
    t->progress = PROGRESS_MAX;
}

static void test_conveyor_line(void) {
    printf("cinta: varios objetos por casilla, como en el original\n");
    flat_world();
    for (int x = 9; x < 20; x++) world_place(&w, BLOCK_CONVEYOR, x, 20, 0);
    int out = 0, most = 0;
    for (int i = 0; i < 1200; i++) {
        /* the first tile always has the next item at its front */
        Tile *in = world_tile(&w, 9, 20);
        if (in->item == ITEM_NONE) feed(9, 20, ITEM_COPPER);
        world_update(&w);
        Tile *mid = world_tile(&w, 15, 20), *o = world_tile(&w, 19, 20);
        if (mid->aux > most) most = mid->aux;
        /* the end takes what reaches the front edge */
        if (o->aux && o->slot_time[o->aux - 1] >= CONVEYOR_ONE) {
            o->aux--;
            if (i >= 600) out++;
        }
    }
    printf("  %d objetos en 10 s, hasta %d en una casilla\n", out, most);
    /* displayed speed 4.2 items/s; itemSpace 0.4: two or three on a tile */
    CHECK(out >= 40 && out <= 46);
    CHECK(most >= 2 && most <= CONVEYOR_CAPACITY);
}

static void test_junction(void) {
    printf("el cruce deja pasar items en ambos ejes\n");
    flat_world();
    w.core_items[ITEM_COPPER] = 1000;
    /* horizontal line 2->6 and vertical line through the junction at (4,4) */
    world_place(&w, BLOCK_CONVEYOR, 3, 4, 0);
    world_place(&w, BLOCK_JUNCTION, 4, 4, 0);
    world_place(&w, BLOCK_CONVEYOR, 5, 4, 0);
    world_place(&w, BLOCK_CONVEYOR, 4, 5, 1);  /* pointing up into the junction */
    world_place(&w, BLOCK_CONVEYOR, 4, 3, 1);
    feed(3, 4, ITEM_COPPER);
    feed(4, 5, ITEM_LEAD);
    run(JUNCTION_DELAY + 3);
    CHECK(world_tile(&w, 5, 4)->item == ITEM_COPPER);  /* went straight right */
    CHECK(world_tile(&w, 4, 3)->item == ITEM_LEAD);    /* went straight up */
}

static void test_sorter(void) {
    printf("el clasificador separa por item\n");
    flat_world();
    w.core_items[ITEM_COPPER] = w.core_items[ITEM_LEAD] = 1000;
    world_place(&w, BLOCK_CONVEYOR, 3, 4, 0);
    CHECK(world_place(&w, BLOCK_SORTER, 4, 4, 0) == BUILD_OK);
    CHECK(w.core_items[ITEM_LEAD] == 998);
    world_configure(&w, 4, 4, ITEM_COPPER);
    world_place(&w, BLOCK_CONVEYOR, 5, 4, 0);  /* straight on */
    world_place(&w, BLOCK_CONVEYOR, 4, 3, 1);  /* up */
    world_place(&w, BLOCK_CONVEYOR, 4, 5, 3);  /* down */

    feed(3, 4, ITEM_COPPER);
    run(1);
    CHECK(world_tile(&w, 5, 4)->item == ITEM_COPPER);
    take(world_tile(&w, 5, 4));

    int up = 0, down = 0;
    for (int i = 0; i < 4; i++) {
        feed(3, 4, ITEM_LEAD);
        run(1);
        Tile *u = world_tile(&w, 4, 3), *d = world_tile(&w, 4, 5);
        if (u->item == ITEM_LEAD) up += take(u);
        if (d->item == ITEM_LEAD) down += take(d);
    }
    CHECK(up == 2 && down == 2);          /* alternates between the sides */
    CHECK(world_tile(&w, 5, 4)->item == ITEM_NONE);

    /* nothing accepts it -> the conveyor stays blocked */
    world_remove(&w, 4, 3);
    world_remove(&w, 4, 5);
    feed(3, 4, ITEM_LEAD);
    run(2);
    CHECK(world_tile(&w, 3, 4)->item == ITEM_LEAD);
}

static void test_graphite_press(void) {
    printf("prensa: carbon -> grafito -> nucleo\n");
    flat_world();
    w.core_items[ITEM_COPPER] = 1000;
    w.core_items[ITEM_LEAD] = 100;
    /* coal drill -> belt -> press (2x2 at 5..6, 10..11) -> belt -> core */
    set_ore(0, 10, 2, ORE_COAL);
    CHECK(world_place(&w, BLOCK_DRILL, 0, 10, 0) == BUILD_OK);
    for (int x = 2; x <= 4; x++) world_place(&w, BLOCK_CONVEYOR, x, 10, 0);
    CHECK(world_place(&w, BLOCK_GRAPHITE_PRESS, 5, 10, 0) == BUILD_OK);
    CHECK(w.core_items[ITEM_LEAD] == 70);
    world_place(&w, BLOCK_CONVEYOR, 7, 10, 0);
    world_place(&w, BLOCK_CONVEYOR, 8, 10, 0);
    run(60 * 60);
    uint32_t g = w.core_items[ITEM_GRAPHITE];
    printf("  grafito en 60 s: %u, carbon: %u\n", (unsigned)g, (unsigned)w.core_items[ITEM_COAL]);
    /* coal: 60/(600+100)*4 = 0.34/s -> ~20 coal in 60 s -> ~10 graphite */
    CHECK(g >= 8 && g <= 11);
    CHECK(w.core_items[ITEM_COAL] == 0);    /* the press takes all the coal */
}

static void test_conveyor_blend(void) {
    printf("piezas de cinta (autotiling)\n");
    flat_world();
    w.core_items[ITEM_COPPER] = 1000;
    int flip;
    world_place(&w, BLOCK_CONVEYOR, 5, 5, 0);          /* pointing right */
    CHECK(world_conveyor_blend(&w, 5, 5, &flip) == 0);
    world_place(&w, BLOCK_CONVEYOR, 5, 4, 3);          /* above, pointing down at it */
    CHECK(world_conveyor_blend(&w, 5, 5, &flip) == 1 && flip == 0);  /* curve from the left side */
    world_place(&w, BLOCK_CONVEYOR, 4, 5, 0);          /* behind */
    CHECK(world_conveyor_blend(&w, 5, 5, &flip) == 2 && flip == 1);
    world_place(&w, BLOCK_CONVEYOR, 5, 6, 1);          /* below, pointing up */
    CHECK(world_conveyor_blend(&w, 5, 5, &flip) == 3);
    world_remove(&w, 4, 5);
    CHECK(world_conveyor_blend(&w, 5, 5, &flip) == 4);
    world_remove(&w, 5, 4);
    CHECK(world_conveyor_blend(&w, 5, 5, &flip) == 1 && flip == 1);  /* curve from the right */
    world_rotate(&w, 5, 6, 3);                         /* now points away */
    CHECK(world_conveyor_blend(&w, 5, 5, &flip) == 0);
    world_place(&w, BLOCK_ROUTER, 4, 5, 0);            /* routers always blend */
    CHECK(world_conveyor_blend(&w, 5, 5, &flip) == 0); /* back only -> straight */
}

static Unit *add_unit(UnitTypeId type, int tx, int ty) {
    for (int i = PLAYER_UNIT + 1; i < MAX_UNITS; i++) {
        Unit *u = &w.units[i];
        if (u->alive) continue;
        memset(u, 0, sizeof(*u));
        u->alive = 1;
        u->team = TEAM_CRUX;
        u->type = (uint8_t)type;
        u->health = (int16_t)unit_defs[type].health;
        u->x = tx * SUB_PER_TILE + 128;
        u->y = ty * SUB_PER_TILE + 128;
        u->target_x = u->target_y = u->target_unit = -1;
        u->task_x = u->task_y = -1;
        return u;
    }
    return NULL;
}

static Unit *add_dagger(int tx, int ty) { return add_unit(UNIT_DAGGER, tx, ty); }

/* the player's ship, alive at a tile */
static Unit *add_player(int tx, int ty) {
    w.respawn_timer = 0;
    run(1);
    Unit *p = &w.units[PLAYER_UNIT];
    p->x = tx * SUB_PER_TILE + 128;
    p->y = ty * SUB_PER_TILE + 128;
    world_player_goal(&w, tx, ty);
    return p;
}

static void test_waves(void) {
    printf("oleadas (Waves.java)\n");
    CHECK(wave_units(0, UNIT_DAGGER) == 1 && wave_units(0, UNIT_CRAWLER) == 0);
    CHECK(wave_units(4, UNIT_DAGGER) == 3 && wave_units(4, UNIT_CRAWLER) == 2);
    CHECK(wave_units(10, UNIT_DAGGER) == 6);
    CHECK(wave_units(12, UNIT_DAGGER) == 4 && wave_units(12, UNIT_FLARE) == 1);
    CHECK(wave_units(13, UNIT_DAGGER) == 1 && wave_units(13, UNIT_CRAWLER) == 8);
    CHECK(wave_units(14, UNIT_CRAWLER) == 0 && wave_units(17, UNIT_FLARE) == 0);
    CHECK(spawn_group_shield(&spawn_groups[3], 13) == 50);   /* dagger, begin 11, 25/wave */

    world_generate(&w, 1234);
    CHECK(world_tile(&w, w.spawn_x, w.spawn_y)->block == BLOCK_SPAWN);
    CHECK(w.flow[w.spawn_y * WORLD_W + w.spawn_x] != FLOW_IMPASSABLE);  /* reachable */
    int dx = w.spawn_x - w.core_x, dy = w.spawn_y - w.core_y;
    CHECK(dx * dx + dy * dy >= 24 * 24);
    CHECK(w.wave_timer == FIRST_WAVE_TIME);
    world_next_wave(&w);
    CHECK(w.wave == 1 && world_unit_count(&w, TEAM_CRUX) == 1);
    CHECK(w.units[PLAYER_UNIT].alive && w.units[PLAYER_UNIT].type == UNIT_ALPHA);
    while (w.wave < 13) {
        for (int i = PLAYER_UNIT + 1; i < MAX_UNITS; i++) w.units[i].alive = 0;
        world_next_wave(&w);
    }
    int flares = 0;
    for (int i = 0; i < MAX_UNITS; i++)
        if (w.units[i].alive && w.units[i].type == UNIT_FLARE) {
            flares++;
            /* flyers come from the map edge */
            int ux = w.units[i].x / SUB_PER_TILE, uy = w.units[i].y / SUB_PER_TILE;
            CHECK(ux <= 3 || uy <= 3 || ux >= WORLD_W - 4 || uy >= WORLD_H - 4);
        }
    CHECK(flares == 1);
}

static void test_daggers_attack_core(void) {
    printf("sin defensas, los daggers llegan al nucleo y lo destruyen\n");
    world_generate(&w, 777);
    w.units[PLAYER_UNIT].alive = 0;      /* and without the player's ship */
    w.respawn_timer = 0xffff;
    for (int i = 0; i < 4; i++) world_next_wave(&w);
    for (int i = 0; i < MAX_UNITS; i++)  /* daggers only */
        if (w.units[i].type == UNIT_CRAWLER) w.units[i].alive = 0;
    int units = world_unit_count(&w, TEAM_CRUX);
    int t;
    for (t = 0; t < 60 * 240 && !w.game_over; t++) world_update(&w);
    printf("  %d daggers, nucleo destruido tras %d s\n", units, t / 60);
    CHECK(w.game_over);
    CHECK(world_core_health(&w) == 0);
}

static void test_duo_defends(void) {
    printf("una Duo con cobre destruye un dagger\n");
    flat_world();
    w.core_items[ITEM_COPPER] = 1000;
    CHECK(world_place(&w, BLOCK_DUO, 10, 5, 0) == BUILD_OK);
    Tile *duo = world_tile(&w, 10, 5);
    CHECK(duo->health == 250);
    CHECK(turret_accept(duo, ITEM_COPPER, 1) && duo->slot_item[0] == 2);
    duo->slot_item[0] = turret_def(BLOCK_DUO)->max_ammo;
    CHECK(!turret_accept(duo, ITEM_COPPER, 0));   /* full */
    CHECK(!turret_accept(duo, ITEM_LEAD, 0));     /* not ammo */

    Unit *u = add_dagger(30, 5);               /* 20 tiles away, walking to the core */
    int t;
    for (t = 0; t < 60 * 30 && u->alive; t++) world_update(&w);
    printf("  dagger destruido en %d.%d s, municion restante %d\n", t / 60, t % 60 * 10 / 60,
           duo->slot_item[0]);
    CHECK(!u->alive);
    /* 150 health / 9 damage = 17 hits */
    CHECK(duo->slot_item[0] <= turret_def(BLOCK_DUO)->max_ammo - 17);
}

static void test_duo_ammo_from_belt(void) {
    printf("la Duo recibe municion por cinta y prefiere grafito\n");
    flat_world();
    w.core_items[ITEM_COPPER] = 1000;
    world_place(&w, BLOCK_CONVEYOR, 4, 4, 0);
    world_place(&w, BLOCK_DUO, 5, 4, 0);
    feed(4, 4, ITEM_COPPER);
    run(1);
    CHECK(world_tile(&w, 5, 4)->slot_item[0] == 2);
    feed(4, 4, ITEM_GRAPHITE);
    run(1);
    CHECK(world_tile(&w, 5, 4)->slot_item[1] == 4);
    Unit *u = add_dagger(5, 14);
    u->health = 30000;   /* survives, just a target */
    run(60);
    CHECK(world_tile(&w, 5, 4)->slot_item[1] < 4);   /* graphite used first */
    CHECK(world_tile(&w, 5, 4)->slot_item[0] == 2);
}

static void test_destroy_and_path(void) {
    printf("los edificios se destruyen y el camino lo tiene en cuenta\n");
    flat_world();
    w.core_items[ITEM_COPPER] = 1000;
    world_place(&w, BLOCK_WALL_COPPER, 5, 5, 0);
    world_damage_building(&w, 5, 5, 319);
    CHECK(world_tile(&w, 5, 5)->block == BLOCK_WALL_COPPER && world_tile(&w, 5, 5)->health == 1);
    world_damage_building(&w, 5, 5, 9);
    CHECK(world_tile(&w, 5, 5)->block == BLOCK_AIR);
    world_place(&w, BLOCK_DRILL, 3, 3, 0);          /* fails: no ore, keep going */
    world_tile(&w, 3, 3)->ore = ORE_COPPER;
    world_place(&w, BLOCK_DRILL, 3, 3, 0);
    world_damage_building(&w, 4, 4, 500);           /* any part damages the whole drill */
    CHECK(world_tile(&w, 3, 3)->block == BLOCK_AIR && world_tile(&w, 4, 4)->block == BLOCK_AIR);

    /* path cost: a wall costs more than walking around, a conveyor does not */
    run(1);
    uint16_t open = w.flow[20 * WORLD_W + 10];
    world_place(&w, BLOCK_CONVEYOR, 10, 19, 0);
    run(10);
    CHECK(w.flow[20 * WORLD_W + 10] == open);
}

static void test_core_capacity(void) {
    printf("el nucleo respeta su capacidad\n");
    flat_world();
    w.core_items[ITEM_SAND] = CORE_CAPACITY;
    world_place(&w, BLOCK_CONVEYOR, 8, 10, 0);
    world_tile(&w, 8, 10)->item = ITEM_SAND;
    world_tile(&w, 8, 10)->progress = PROGRESS_MAX;
    run(5);
    CHECK(w.core_items[ITEM_SAND] == CORE_CAPACITY);
    CHECK(world_tile(&w, 8, 10)->item == ITEM_SAND);
}

static void test_save_load(void) {
    printf("guardar y cargar\n");
    const char *path = "test_save.sav";
    world_generate(&w, 777);
    world_place(&w, BLOCK_CONVEYOR, w.core_x + 2, w.core_y, 2);
    world_next_wave(&w);
    run(120);
    static World saved, loaded;
    memcpy(&saved, &w, sizeof(World));
    CHECK(save_write(&w, path) == SAVE_OK);

    memset(&loaded, 0, sizeof(loaded));
    CHECK(save_read(&loaded, path) == SAVE_OK);
    CHECK(memcmp(&loaded, &saved, sizeof(World)) == 0);

    /* the loaded game goes on exactly like the original one */
    run(300);
    memcpy(&saved, &w, sizeof(World));
    memcpy(&w, &loaded, sizeof(World));
    run(300);
    CHECK(memcmp(&w, &saved, sizeof(World)) == 0);

    /* a damaged file is rejected and the game in memory is kept */
    FILE *f = fopen(path, "r+b");
    fseek(f, 1000, SEEK_SET);
    fputc(0x5a ^ 0xff, f);
    fclose(f);
    memcpy(&loaded, &saved, sizeof(World));
    SaveResult r = save_read(&loaded, path);
    CHECK(r == SAVE_CORRUPT);
    CHECK(memcmp(&loaded, &saved, sizeof(World)) == 0);

    /* the file is packed: most of the map is the same few tiles */
    CHECK(save_write(&saved, path) == SAVE_OK);
    f = fopen(path, "rb");
    fseek(f, 0, SEEK_END);
    long packed = ftell(f);
    fclose(f);
    CHECK(packed < (long)sizeof(World) / 4);
    CHECK(save_read(&loaded, path) == SAVE_OK);
    CHECK(memcmp(&loaded, &saved, sizeof(World)) == 0);

    /* in the background: the game goes on while it is written, and the
     * file has the world as it was when the save began */
    memcpy(&saved, &w, sizeof(World));
    CHECK(save_begin(&w, path) == SAVE_OK && save_busy());
    int steps = 0;
    SaveResult bg = SAVE_IO_ERROR;
    while (save_step(64 * 1024, &bg)) { run(1); steps++; }
    CHECK(bg == SAVE_OK && !save_busy() && steps > 10);
    CHECK(memcmp(&w, &saved, sizeof(World)) != 0);   /* it went on */
    CHECK(save_read(&loaded, path) == SAVE_OK);
    CHECK(memcmp(&loaded, &saved, sizeof(World)) == 0);
    /* a save all at once finishes the one under way first */
    CHECK(save_begin(&saved, path) == SAVE_OK && save_busy());
    CHECK(save_write(&w, "test_save2.sav") == SAVE_OK && !save_busy());
    CHECK(save_read(&loaded, path) == SAVE_OK && memcmp(&loaded, &saved, sizeof(World)) == 0);
    remove("test_save2.sav");

    /* a save of the 64x64 world (version 10) does not load */
    uint32_t head[3] = { 10, 140000, 0 };
    f = fopen(path, "wb");
    fwrite("MDSI", 1, 4, f);
    fwrite(head, sizeof(head), 1, f);
    fclose(f);
    CHECK(save_read(&loaded, path) == SAVE_BAD_FORMAT);

    f = fopen(path, "wb");
    fputs("hola", f);
    fclose(f);
    CHECK(save_read(&loaded, path) == SAVE_BAD_FORMAT);
    remove(path);
    CHECK(save_read(&loaded, path) == SAVE_NO_FILE);

    /* contents that would crash the game are refused */
    memcpy(&loaded, &saved, sizeof(World));
    CHECK(save_validate(&loaded));
    loaded.tiles[5].block = 200;
    CHECK(!save_validate(&loaded));
}

static void test_crawler(void) {
    printf("el crawler explota contra los edificios (SuicideAI)\n");
    flat_world();
    w.core_items[ITEM_COPPER] = 1000;
    /* a wall line across its way to the core, a conveyor behind it */
    for (int y = 0; y < 64; y++) world_place(&w, BLOCK_WALL_COPPER, 20, y, 0);
    world_place(&w, BLOCK_CONVEYOR, 18, 10, 2);
    run(10);
    Unit *u = add_unit(UNIT_CRAWLER, 30, 10);
    int t;
    for (t = 0; t < 60 * 30 && u->alive; t++) world_update(&w);
    printf("  explota tras %d.%d s\n", t / 60, t % 60 * 10 / 60);
    CHECK(!u->alive);
    int damaged = 0, destroyed = 0;
    for (int y = 0; y < 64; y++) {
        Tile *t2 = world_tile(&w, 20, y);
        if (t2->block != BLOCK_WALL_COPPER) destroyed++;
        else if (t2->health < 320) damaged++;
    }
    printf("  muros danados %d, destruidos %d; cinta detras: %d de vida\n", damaged, destroyed,
           world_tile(&w, 18, 10)->health);
    CHECK(damaged >= 3 && destroyed == 0);       /* 80 * 0.68 = 54 at most per wall */
    /* it blows up CRAWLER_TRIGGER (25) from its target, so the wall gets
     * the damage of 3-4 tiles away: about 40 */
    CHECK(world_tile(&w, 20, 10)->health <= 320 - 30);
    /* the walls absorbed the explosion: the conveyor behind is untouched */
    CHECK(world_tile(&w, 18, 10)->health == 45);

    /* without walls, it reaches the conveyors and blows them up */
    flat_world();
    w.core_items[ITEM_COPPER] = 1000;
    for (int x = 12; x < 24; x++) world_place(&w, BLOCK_CONVEYOR, x, 10, 2);
    run(10);
    u = add_unit(UNIT_CRAWLER, 30, 10);
    for (t = 0; t < 60 * 30 && u->alive; t++) world_update(&w);
    int hit = 0;
    for (int x = 12; x < 24; x++)
        hit += world_tile(&w, x, 10)->block != BLOCK_CONVEYOR || world_tile(&w, x, 10)->health < 45;
    printf("  cintas danadas: %d de 12\n", hit);
    /* the first conveyor absorbs the ray (tileDamage), the ones behind it
     * are spared, as in the original */
    CHECK(!u->alive && hit >= 1);

    /* killed by a turret, it still explodes (shootOnDeath) */
    flat_world();
    w.core_items[ITEM_COPPER] = 1000;
    world_place(&w, BLOCK_DUO, 30, 30, 0);
    world_tile(&w, 30, 30)->slot_item[1] = turret_def(BLOCK_DUO)->max_ammo;
    world_place(&w, BLOCK_WALL_COPPER, 34, 30, 0);
    u = add_unit(UNIT_CRAWLER, 36, 31);
    u->health = 1;
    run(30);
    CHECK(!u->alive);
    CHECK(world_tile(&w, 34, 30)->health < 320);
}

static void test_flare(void) {
    printf("el flare vuela hasta el nucleo y lo ataca (FlyingAI)\n");
    flat_world();
    /* rocks do not stop it */
    for (int y = 0; y < WORLD_H; y++) world_tile(&w, 25, y)->block = BLOCK_ROCK;
    Unit *u = add_unit(UNIT_FLARE, 50, 10);
    int start = world_core_health(&w), t, min_d = 1 << 30;
    for (t = 0; t < 60 * 30; t++) {
        world_update(&w);
        int dx = u->x / SUB_PER_TILE - 10, dy = u->y / SUB_PER_TILE - 10;
        if (dx * dx + dy * dy < min_d) min_d = dx * dx + dy * dy;
    }
    printf("  nucleo: %d -> %d en 30 s\n", start, world_core_health(&w));
    CHECK(u->alive && min_d < 25);
    CHECK(world_core_health(&w) < start);
    /* a Duo shoots it down (turrets target air) */
    w.core_items[ITEM_COPPER] = 1000;
    world_place(&w, BLOCK_DUO, 14, 10, 0);
    world_tile(&w, 14, 10)->slot_item[0] = turret_def(BLOCK_DUO)->max_ammo;
    for (t = 0; t < 60 * 30 && u->alive; t++) world_update(&w);
    printf("  derribado por una Duo en %d.%d s\n", t / 60, t % 60 * 10 / 60);
    CHECK(!u->alive);
}

static void test_buildable_count(void) {
    int n = 0;
    for (int b = 0; b < BLOCK_COUNT; b++) n += block_defs[b].buildable;
    CHECK(n == BUILDABLE_COUNT);
}

static void test_scatter_hail(void) {
    printf("Scatter (antiaerea, flak de plomo) y Hail (artilleria, solo suelo)\n");
    flat_world();
    w.core_items[ITEM_COPPER] = 1000;
    w.core_items[ITEM_LEAD] = 1000;
    w.core_items[ITEM_GRAPHITE] = 1000;
    CHECK(world_place(&w, BLOCK_SCATTER, 14, 6, 0) == BUILD_OK);
    Tile *sc = world_tile(&w, 14, 6);
    CHECK(sc->health == 800 && world_tile(&w, 15, 7)->block == BLOCK_SCATTER);
    CHECK(!turret_accept(sc, ITEM_COPPER, 0));
    /* lead comes in through any of its tiles */
    world_place(&w, BLOCK_CONVEYOR, 13, 7, 0);
    feed(13, 7, ITEM_LEAD);
    run(20);
    CHECK(sc->slot_item[0] == 4);
    sc->slot_item[0] = 30;

    /* it does not shoot at ground units */
    Unit *d = add_dagger(20, 7);
    d->health = 30000;
    run(60);
    CHECK(sc->slot_item[0] == 30);
    d->alive = 0;

    /* flak shoots down a flare (two shots per salvo, splash in the air) */
    Unit *f = add_unit(UNIT_FLARE, 30, 6);
    int t;
    for (t = 0; t < 60 * 20 && f->alive; t++) world_update(&w);
    printf("  flare derribado por la Scatter en %d.%d s, municion %d\n", t / 60, t % 60 * 10 / 60,
           sc->slot_item[0]);
    CHECK(!f->alive);
    CHECK(sc->slot_item[0] < 30);

    /* Hail: graphite or silicon, no air targets */
    flat_world();
    w.core_items[ITEM_COPPER] = 1000;
    w.core_items[ITEM_GRAPHITE] = 1000;
    CHECK(world_place(&w, BLOCK_HAIL, 14, 14, 0) == BUILD_OK);
    Tile *h = world_tile(&w, 14, 14);
    CHECK(h->health == 260);
    CHECK(!turret_accept(h, ITEM_COPPER, 0) && turret_accept(h, ITEM_SILICON, 0));
    CHECK(turret_accept(h, ITEM_GRAPHITE, 1) && h->slot_item[1] == 2);
    h->slot_item[1] = 30;
    f = add_unit(UNIT_FLARE, 20, 14);
    f->health = 30000;
    run(90);
    CHECK(h->slot_item[1] == 30);
    f->alive = 0;
    /* a dagger 20 tiles away (in range: 235 / 8 = 29 tiles) */
    d = add_dagger(34, 14);
    int start = d->health;
    for (t = 0; t < 60 * 30 && d->alive; t++) world_update(&w);
    printf("  dagger destruido por la Hail en %d.%d s, municion %d\n", t / 60, t % 60 * 10 / 60,
           h->slot_item[1]);
    CHECK(!d->alive && start > 0);
    CHECK(h->slot_item[1] < 30);
}

/* the new turrets: each one against an enemy it can shoot */
static void feed_generators(void) {
    for (int y = 12; y < 20; y++)
        for (int x = 12; x < 14; x++) {
            Tile *g = world_tile(&w, x, y);
            if (g->block == BLOCK_COMBUSTION_GENERATOR) { g->progress = 10; g->item = ITEM_COAL; }
        }
}

static void test_new_turrets(void) {
    printf("las 10 torretas nuevas\n");
    static const struct { BlockId block; ItemId ammo; UnitTypeId enemy; int dist; } cases[] = {
        { BLOCK_SCORCH,  ITEM_COAL,       UNIT_DAGGER, 5 },
        { BLOCK_ARC,     ITEM_NONE,       UNIT_DAGGER, 6 },
        { BLOCK_LANCER,  ITEM_NONE,       UNIT_DAGGER, 10 },
        { BLOCK_PARALLAX, ITEM_NONE,      UNIT_FLARE, 12 },
        { BLOCK_SALVO,   ITEM_GRAPHITE,   UNIT_DAGGER, 10 },
        { BLOCK_RIPPLE,  ITEM_PLASTANIUM, UNIT_DAGGER, 12 },
        { BLOCK_FUSE,    ITEM_THORIUM,    UNIT_DAGGER, 5 },
        { BLOCK_SWARMER, ITEM_PYRATITE,   UNIT_FLARE, 10 },
        { BLOCK_CYCLONE, ITEM_PLASTANIUM, UNIT_FLARE, 10 },
    };
    for (size_t c = 0; c < sizeof(cases) / sizeof(cases[0]); c++) {
        flat_world();
        for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 2000;
        int bx = 14, by = 14;
        CHECK(world_place(&w, cases[c].block, bx, by, 0) == BUILD_OK);
        Tile *t = world_tile(&w, bx, by);
        const TurretDef *def = turret_def(cases[c].block);
        CHECK(def != 0);
        if (cases[c].ammo) {
            CHECK(turret_accept(t, cases[c].ammo, 1));
            for (int i = 0; i < 200 && turret_accept(t, cases[c].ammo, 1); i++) {}
        }
        if (def->power) {
            for (int y = 12; y < 20; y++)
                for (int x = 12; x < 14; x++) world_place(&w, BLOCK_COMBUSTION_GENERATOR, x, y, 0);
            feed_generators();
        }
        int size = block_defs[cases[c].block].size;
        int ex = bx + size / 2 + cases[c].dist, ey = by + size / 2;
        Unit *e = add_unit(cases[c].enemy, ex, ey);
        e->health = 30000;
        int32_t cx = bx * SUB_PER_TILE + size * 128, cy = by * SUB_PER_TILE + size * 128;
        int32_t d0 = e->x - cx;
        int t0;
        for (t0 = 0; t0 < 60 * 10 && e->health == 30000; t0++) {
            feed_generators();
            world_update(&w);
            if (cases[c].enemy == UNIT_DAGGER) { e->x = ex * SUB_PER_TILE + 128; e->y = ey * SUB_PER_TILE + 128; }
        }
        for (int i = 0; i < 120; i++) {
            feed_generators();
            world_update(&w);
            if (cases[c].enemy == UNIT_DAGGER) { e->x = ex * SUB_PER_TILE + 128; e->y = ey * SUB_PER_TILE + 128; }
        }
        printf("  %-9s primer dano en %3d ticks, dano en 2 s: %d\n", block_defs[cases[c].block].label, t0,
               30000 - e->health);
        CHECK(e->health < 30000);
        if (cases[c].block == BLOCK_PARALLAX) {
            int32_t d = isqrt((uint32_t)((e->x - cx) * (e->x - cx) + (e->y - cy) * (e->y - cy)));
            printf("  flare: de %d a %d sub de la Parallax\n", d0, d);
        }
    }

    /* Segment: shoots down enemy bullets */
    flat_world();
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 2000;
    CHECK(world_place(&w, BLOCK_SEGMENT, 14, 14, 0) == BUILD_OK);
    for (int y = 12; y < 20; y++)
        for (int x = 12; x < 14; x++) world_place(&w, BLOCK_COMBUSTION_GENERATOR, x, y, 0);
    int shot = 0;
    for (int i = 0; i < 300; i++) {
        feed_generators();
        if (i % 30 == 0) {
            Bullet *b = &w.bullets[MAX_BULLETS - 1 - i / 30];
            memset(b, 0, sizeof(*b));
            b->alive = 1; b->type = BULLET_STANDARD; b->team = TEAM_CRUX; b->life = 250;
            b->x = 24 * SUB_PER_TILE; b->y = 40 * SUB_PER_TILE; b->vx = 0; b->vy = -40;
            b->aim_x = b->aim_y = -1;
        }
        uint8_t was[10];
        for (int k = 0; k < 10; k++) was[k] = w.bullets[MAX_BULLETS - 1 - k].alive;
        world_update(&w);
        for (int k = 0; k < 10; k++) {
            Bullet *b = &w.bullets[MAX_BULLETS - 1 - k];
            if (was[k] && !b->alive && b->y > 20 * SUB_PER_TILE) shot++;
        }
    }
    printf("  Segment: %d de 10 balas derribadas\n", shot);
    CHECK(shot >= 5);
}

/* the 4x4 turrets: 24 combustion generators (24 power a tick) touching a
 * turret at (14, 14), fed every tick */
static void big_power(int feed) {
    for (int y = 12; y < 20; y++)
        for (int x = 11; x < 14; x++) {
            if (!feed) world_place(&w, BLOCK_COMBUSTION_GENERATOR, x, y, 0);
            Tile *g = world_tile(&w, x, y);
            if (g->block == BLOCK_COMBUSTION_GENERATOR) { g->progress = 10; g->item = ITEM_COAL; }
        }
}

static void big_turret_world(BlockId block, int power) {
    flat_world();
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 5000;
    CHECK(world_place(&w, block, 14, 14, 0) == BUILD_OK);
    if (power) big_power(0);
}

/* runs until the unit is hurt (at most `limit` ticks), keeping daggers
 * where they are; returns the ticks taken */
static int until_hurt(Unit *e, int hp, int limit, Unit *keep) {
    int32_t kx = keep ? keep->x : 0, ky = keep ? keep->y : 0;
    int32_t ex = e->x, ey = e->y;
    int t;
    for (t = 0; t < limit && e->alive && e->health == hp; t++) {
        big_power(1);
        world_update(&w);
        if (unit_defs[e->type].flying == 0) { e->x = ex; e->y = ey; }
        if (keep) { keep->x = kx; keep->y = ky; }
    }
    return t;
}

static void test_big_turrets(void) {
    printf("Spectre, Meltdown y Foreshadow\n");
    CHECK(block_defs[BLOCK_SPECTRE].size == 4 && block_defs[BLOCK_MELTDOWN].health == 3200);
    CHECK(tech_tree[BLOCK_SPECTRE].parent == BLOCK_CYCLONE && tech_tree[BLOCK_FORESHADOW].parent == BLOCK_MELTDOWN);

    /* Spectre: graphite; thorium goes through two daggers in a row */
    big_turret_world(BLOCK_SPECTRE, 0);
    Tile *s = world_tile(&w, 14, 14);
    CHECK(s->health == 2560);
    CHECK(!turret_accept(s, ITEM_COPPER, 0) && !turret_accept(s, ITEM_SURGE_ALLOY, 0));
    CHECK(turret_accept(s, ITEM_GRAPHITE, 1));
    Unit *d = add_unit(UNIT_DAGGER, 40, 16);   /* 24 tiles from the centre: in range (260 / 8 = 32) */
    d->health = 30000;
    int t = until_hurt(d, 30000, 600, 0);
    printf("  Spectre (grafito): primer impacto en %d ticks, %d de dano\n", t, 30000 - d->health);
    CHECK(d->health < 30000 && 30000 - d->health <= 50);
    big_turret_world(BLOCK_SPECTRE, 0);
    s = world_tile(&w, 14, 14);
    CHECK(turret_accept(s, ITEM_THORIUM, 1));
    Unit *a = add_unit(UNIT_DAGGER, 30, 16), *b = add_unit(UNIT_DAGGER, 32, 16);
    a->health = b->health = 30000;
    until_hurt(b, 30000, 600, a);
    printf("  Spectre (torio): atraviesa: %d y %d de dano\n", 30000 - a->health, 30000 - b->health);
    CHECK(a->health < 30000 && b->health < 30000);

    /* Meltdown: no coolant, no shot; with water it reloads in 90 ticks and
     * fires for 230, every 5 ticks */
    big_turret_world(BLOCK_MELTDOWN, 1);
    Tile *m = world_tile(&w, 14, 14);
    d = add_unit(UNIT_DAGGER, 30, 16);
    d->health = 30000;
    t = until_hurt(d, 30000, 300, 0);
    CHECK(d->health == 30000);
    m->liquid = LIQUID_WATER;
    m->liquid_amount = (uint16_t)LIQ(100);
    t = until_hurt(d, 30000, 300, 0);
    printf("  Meltdown con agua: dispara a los %d ticks\n", t);
    CHECK(d->health < 30000 && t >= 85 && t <= 100);
    int32_t dx = d->x, dy = d->y;
    for (int i = 0; i < 300; i++) { big_power(1); world_update(&w); d->x = dx; d->y = dy; }
    printf("  Meltdown: %d de dano en 5 s (78 cada 5 ticks)\n", 30000 - d->health);
    CHECK(30000 - d->health >= 78 * 40 && 30000 - d->health <= 78 * 47);
    CHECK(m->slot_time[3] == 0);   /* the laser stopped */
    CHECK(world_tile(&w, 14, 14)->liquid_amount < LIQ(100));
    /* without power it stops */
    d->health = 30000;
    m->timer = 90 * 100;
    for (int y = 12; y < 20; y++)
        for (int x = 11; x < 14; x++) world_remove(&w, x, y);
    for (int i = 0; i < 300; i++) { world_update(&w); d->x = dx; d->y = dy; }
    CHECK(d->health == 30000);

    /* Foreshadow: surge alloy, 5 a shot, the strongest target first; the
     * rail goes through a dagger (130 health) and still hurts a fortress */
    big_turret_world(BLOCK_FORESHADOW, 1);
    Tile *f = world_tile(&w, 14, 14);
    CHECK(turret_accept(f, ITEM_SURGE_ALLOY, 1) && f->slot_item[0] == 1);
    CHECK(!turret_accept(f, ITEM_GRAPHITE, 0));
    f->slot_item[0] = 40;
    Unit *weak = add_unit(UNIT_DAGGER, 30, 16), *strong = add_unit(UNIT_FORTRESS, 40, 16);
    Unit *near = add_unit(UNIT_FLARE, 20, 24);
    near->health = 30000;
    int sh = strong->health;
    t = until_hurt(strong, sh, 600, weak);
    printf("  Foreshadow: dispara a los %d ticks; dagger %s, fortress %d -> %d\n", t,
           weak->alive ? "vivo" : "destruido", sh, strong->health);
    CHECK(!weak->alive && strong->health < sh && near->health == 30000);
    CHECK(sh - strong->health <= 1350 - unit_defs[UNIT_DAGGER].health);
    CHECK(f->slot_item[0] == 35);
}


/* combustion generators in a w x h field, fed with coal */
static void gen_field(int x0, int y0, int wd, int ht, int place) {
    for (int y = y0; y < y0 + ht; y++)
        for (int x = x0; x < x0 + wd; x++) {
            if (place) world_place(&w, BLOCK_COMBUSTION_GENERATOR, x, y, 0);
            Tile *g = world_tile(&w, x, y);
            if (g->block == BLOCK_COMBUSTION_GENERATOR) { g->progress = 10; g->item = ITEM_COAL; }
        }
}

static void run_fed(int ticks, int x0, int y0, int wd, int ht) {
    while (ticks--) { gen_field(x0, y0, wd, ht, 0); world_update(&w); }
}

static uint16_t *driver_store(int x, int y) { return w.storages[world_tile(&w, x, y)->timer].items; }

static int driver_count(int x, int y) {
    int n = 0;
    for (int i = 0; i < ITEM_COUNT; i++) n += driver_store(x, y)[i];
    return n;
}

static void test_stack_and_driver(void) {
    printf("cinta de plastanio e impulsor de masa\n");

    /* plastanium conveyor: a loading dock, three that move the stack and
     * the one that hands it out; fed by a conveyor, out into another */
    flat_world();
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 9000;
    CHECK(world_place(&w, BLOCK_CONVEYOR, 19, 20, 0) == BUILD_OK);
    for (int x = 20; x < 25; x++) CHECK(world_place(&w, BLOCK_PLASTANIUM_CONVEYOR, x, 20, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_CONVEYOR, 25, 20, 0) == BUILD_OK);
    int blend;
    CHECK(world_stack_state(&w, 20, 20, &blend) == STACK_LOAD && (blend & 1) && (blend & 4));
    CHECK(world_stack_state(&w, 22, 20, &blend) == STACK_MOVE && blend == 5);
    CHECK(world_stack_state(&w, 24, 20, &blend) == STACK_UNLOAD && blend == 4);
    /* only the loading dock takes items, of one kind */
    Tile *dock = world_tile(&w, 20, 20), *mid = world_tile(&w, 22, 20);
    CHECK(world_place(&w, BLOCK_CONVEYOR, 22, 21, 1) == BUILD_OK);   /* into the middle from below */
    CHECK(world_stack_state(&w, 22, 20, &blend) == STACK_MOVE);
    world_tile(&w, 22, 21)->item = ITEM_LEAD;
    world_tile(&w, 22, 21)->progress = PROGRESS_MAX;
    world_update(&w);
    CHECK(mid->progress == 0 && world_tile(&w, 22, 21)->item == ITEM_LEAD);
    world_remove(&w, 22, 21);
    int out = 0, fed = 0, first_out = -1, dock_full = -1;
    for (int i = 0; i < 400; i++) {
        Tile *in = world_tile(&w, 19, 20), *o = world_tile(&w, 25, 20);
        if (in->item == ITEM_NONE && fed < 30) { in->item = ITEM_COPPER; in->progress = PROGRESS_MAX; fed++; }
        if (i == 5) CHECK(dock->progress >= 1 && dock->item == ITEM_COPPER);
        int had = dock->progress;
        world_update(&w);
        if (had && !dock->progress && dock_full < 0) dock_full = i;   /* the first stack left */
        if (o->item) { out += take(o); if (first_out < 0) first_out = i; }
    }
    printf("  plastanio: %d de %d objetos, el primero en el tick %d (la pila salio en el %d)\n",
           out, fed, first_out, dock_full);
    CHECK(fed == 30 && out == 30);
    /* the stack goes a tile every 15 ticks (one of them in the tick it
     * arrives): 4 hops to the end */
    CHECK(first_out >= dock_full + 4 * 14 && first_out <= dock_full + 4 * 15);
    /* a different item waits for the dock to be empty */
    dock->item = ITEM_COPPER; dock->progress = 3; dock->aux = 1; dock->timer = 0;
    Tile *in = world_tile(&w, 19, 20);
    in->item = ITEM_LEAD; in->progress = PROGRESS_MAX;
    world_update(&w);
    CHECK(in->item == ITEM_LEAD && dock->progress == 3);

    /* mass drivers 30 tiles apart, each powered by generators above it */
    flat_world();
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 9000;
    CHECK(world_place(&w, BLOCK_MASS_DRIVER, 10, 30, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_MASS_DRIVER, 40, 30, 0) == BUILD_OK);
    gen_field(10, 28, 3, 2, 1);
    gen_field(40, 28, 3, 2, 1);
    CHECK(world_place(&w, BLOCK_CONVEYOR, 9, 31, 0) == BUILD_OK);    /* feeds A */
    CHECK(world_place(&w, BLOCK_CONVEYOR, 43, 31, 0) == BUILD_OK);   /* out of B */
    /* no link: it takes nothing */
    in = world_tile(&w, 9, 31);
    in->item = ITEM_COPPER; in->progress = PROGRESS_MAX;
    run_fed(2, 10, 28, 3, 2);
    CHECK(in->item == ITEM_COPPER && driver_count(10, 30) == 0);
    CHECK(world_driver_configure(&w, 11, 31, 41, 32) == 1);
    int lx, ly;
    CHECK(world_driver_info(&w, 12, 32, &lx, &ly, 0, 0, 0) && lx == 40 && ly == 30);
    run_fed(2, 10, 28, 3, 2);
    CHECK(in->item == ITEM_NONE && driver_count(10, 30) == 1);
    /* a full load: it turns to B, B turns to it, then the bolt */
    driver_store(10, 30)[ITEM_LEAD] = 150;   /* more than one shot holds */
    int fired = -1, got = -1, out_items = 0;
    for (int i = 0; i < 400; i++) {
        int before = driver_count(10, 30);
        gen_field(10, 28, 3, 2, 0);
        gen_field(40, 28, 3, 2, 0);
        world_update(&w);
        if (fired < 0 && driver_count(10, 30) < before) fired = i;
        if (got < 0 && driver_count(40, 30) + out_items > 0) got = i;
        Tile *o = world_tile(&w, 43, 31);
        if (o->item) out_items += take(o);
    }
    int state, angle;
    world_driver_info(&w, 10, 30, 0, 0, 0, &state, &angle);
    printf("  impulsor: disparo en el tick %d, llega en el %d, %d objetos salieron de B\n", fired, got, out_items);
    /* 90 degrees to turn at 5 a tick; 30 tiles at 5.5 a tick less 14 */
    CHECK(fired >= 17 && fired <= 22);
    CHECK(got >= fired + 38 && got <= fired + 42);
    /* 151 items: 120 in the first shot, the rest after the reload (200) */
    CHECK(driver_count(10, 30) + driver_count(40, 30) + out_items == 151);
    CHECK(out_items >= 120);
    CHECK(angle == 0);

    /* a bolt that meets an enemy hurts it (75) and its items are lost */
    flat_world();
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 9000;
    CHECK(world_place(&w, BLOCK_MASS_DRIVER, 10, 30, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_MASS_DRIVER, 40, 30, 0) == BUILD_OK);
    gen_field(10, 28, 3, 2, 1);
    gen_field(40, 28, 3, 2, 1);
    CHECK(world_driver_configure(&w, 10, 30, 40, 30) == 1);
    driver_store(10, 30)[ITEM_COPPER] = 50;
    Unit *d = NULL;
    for (int i = 0; i < 120; i++) {
        if (i == 15) d = add_dagger(25, 31);
        if (d) { d->x = 25 * SUB_PER_TILE + 128; d->y = 31 * SUB_PER_TILE + 128; d->vx = d->vy = 0; }
        gen_field(10, 28, 3, 2, 0);
        gen_field(40, 28, 3, 2, 0);
        world_update(&w);
    }
    printf("  impulsor contra un dagger: vida %d\n", d ? d->health : -1);
    CHECK(d && d->health == unit_defs[UNIT_DAGGER].health - 75);
    CHECK(driver_count(10, 30) == 0 && driver_count(40, 30) == 0);
    /* out of range: 58 tiles (464 > 440) */
    CHECK(world_place(&w, BLOCK_MASS_DRIVER, 2, 50, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_MASS_DRIVER, 60, 50, 0) == BUILD_OK);
    CHECK(world_driver_configure(&w, 2, 50, 60, 50) == -1);
    /* the same one again: unlinked */
    CHECK(world_driver_configure(&w, 10, 30, 40, 30) == 0);
}

static void test_core_upgrade(void) {
    printf("mejoras del nucleo: fundacion y nucleo\n");
    flat_world();
    /* without the items it cannot even be planned (CoreBlock.canPlaceOn) */
    CHECK(world_can_plan(&w, BLOCK_CORE_FOUNDATION, 9, 9) == BUILD_NO_RESOURCES);
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 3500;
    w.core_items[ITEM_COPPER] = w.core_items[ITEM_LEAD] = 3200;
    /* it must cover the whole shard */
    CHECK(world_can_place(&w, BLOCK_CORE_FOUNDATION, 10, 9) == BUILD_OCCUPIED);
    CHECK(world_can_place(&w, BLOCK_CORE_FOUNDATION, 8, 8) == BUILD_OK);
    CHECK(world_can_place(&w, BLOCK_CORE_NUCLEUS, 7, 7) == BUILD_NO_RESOURCES);
    /* a container touching the shard's left side; another that the
     * foundation will touch below it */
    CHECK(world_place(&w, BLOCK_CONTAINER, 7, 9, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_CONTAINER, 9, 13, 0) == BUILD_OK);
    w.storages[world_tile(&w, 9, 13)->timer].items[ITEM_SAND] = 40;
    CHECK(world_place(&w, BLOCK_CONVEYOR, 9, 12, 0) == BUILD_OK);
    CHECK(world_can_place(&w, BLOCK_CORE_FOUNDATION, 9, 9) == BUILD_OCCUPIED);   /* the conveyor */
    world_remove(&w, 9, 12);
    uint32_t sand = w.core_items[ITEM_SAND];
    /* a plan; the ship (in range) upgrades it at once */
    Unit *p = add_player(8, 8);
    CHECK(world_plan_build(&w, BLOCK_CORE_FOUNDATION, 9, 9, 0, 0) == BUILD_OK);
    BuildPlan plan = w.plans[0];
    uint32_t copper = w.core_items[ITEM_COPPER], silicon = w.core_items[ITEM_SILICON];
    CHECK(world_work_plan(&w, &plan, 50) == PLAN_DONE);
    CHECK(world_core_block(&w) == BLOCK_CORE_FOUNDATION && world_core_size(&w) == 4);
    int ox, oy;
    world_core_origin(&w, &ox, &oy);
    CHECK(ox == 9 && oy == 9 && world_tile(&w, 12, 12)->block == BLOCK_CORE_FOUNDATION);
    CHECK(world_core_health(&w) == 3500);
    CHECK(w.core_items[ITEM_COPPER] == copper - 3000 && w.core_items[ITEM_SILICON] == silicon - 2000);
    /* 9000 + the two containers (300 each); the new one's sand joins */
    printf("  capacidad %u, arena %u\n", (unsigned)world_core_capacity(&w), (unsigned)w.core_items[ITEM_SAND]);
    CHECK(world_core_capacity(&w) == 9000 + 2 * 300);
    CHECK(w.core_items[ITEM_SAND] == sand + 40);
    CHECK(world_remove(&w, 11, 11) == BUILD_PROTECTED);
    /* the next ship from the core is a beta (the alpha flies on) */
    CHECK(p->type == UNIT_ALPHA);
    p->alive = 0;
    w.respawn_timer = 0;
    world_update(&w);
    CHECK(p->alive && p->type == UNIT_BETA && p->health == 170);
    int32_t cx, cy;
    world_core_center(&w, &cx, &cy);
    CHECK(cx == 11 * SUB_PER_TILE && cy == 11 * SUB_PER_TILE);
    /* unitCapModifier 16 */
    for (int i = 0; i < 16; i++) combat_spawn_unit(&w, UNIT_FLARE, 30 * SUB_PER_TILE, 30 * SUB_PER_TILE, 0);
    CHECK(world_unit_type_count(&w, TEAM_SHARDED, UNIT_FLARE) == 16 && !combat_can_create(&w, UNIT_FLARE));
    /* then the nucleus over the foundation: a gamma, which mines coal */
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 9000;
    CHECK(world_place(&w, BLOCK_CORE_NUCLEUS, 8, 8, 0) == BUILD_OCCUPIED);   /* the container */
    world_remove(&w, 7, 9);
    CHECK(world_place(&w, BLOCK_CORE_NUCLEUS, 8, 8, 0) == BUILD_OK);
    CHECK(world_core_block(&w) == BLOCK_CORE_NUCLEUS && world_core_health(&w) == 6000);
    p->alive = 0;
    w.respawn_timer = 0;
    world_update(&w);
    CHECK(p->type == UNIT_GAMMA && unit_defs[UNIT_GAMMA].mine_tier == 2);
    world_tile(&w, 20, 20)->ore = ORE_COAL;
    CHECK(world_player_can_mine(&w, 20, 20));
    /* a crawler still finds the core (with no ship or flare to shoot it) */
    for (int i = 0; i < MAX_UNITS; i++) w.units[i].alive = 0;
    w.respawn_timer = 0xffff;
    w.flow_dirty = 1;
    Unit *c = add_unit(UNIT_CRAWLER, 30, 10);
    for (int i = 0; i < 600 && c->alive; i++) world_update(&w);
    CHECK(!c->alive && world_core_health(&w) < 6000);
}

static void test_serpulo_rest(void) {
    printf("distribuidor, cintas blindada y de fase, multiprensa, cupula, taladro explosivo,\n"
           "reactor de impacto, reparacion y diodo\n");

    /* distributor: a conveyor in from the left, conveyors out right and
     * down; nothing goes back into the conveyor that feeds it */
    flat_world();
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 9000;
    CHECK(world_place(&w, BLOCK_DISTRIBUTOR, 20, 20, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_CONVEYOR, 19, 20, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_CONVEYOR, 22, 21, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_CONVEYOR, 20, 22, 3) == BUILD_OK);
    int got_r = 0, got_d = 0;
    for (int i = 0; i < 600; i++) {
        Tile *in = world_tile(&w, 19, 20);
        if (in->item == ITEM_NONE) { in->item = ITEM_COPPER; in->progress = PROGRESS_MAX; }
        world_update(&w);
        Tile *r = world_tile(&w, 22, 21), *d = world_tile(&w, 20, 22);
        if (r->item) got_r += take(r);
        if (d->item) got_d += take(d);
    }
    printf("  distribuidor: %d a la derecha, %d abajo\n", got_r, got_d);
    CHECK(got_r > 10 && got_d > 10 && got_r + got_d >= 30);
    CHECK(world_tile(&w, 19, 20)->item == ITEM_COPPER);   /* nothing came back */

    /* armored conveyor: from the sides only out of conveyors */
    flat_world();
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 9000;
    CHECK(world_place(&w, BLOCK_ARMORED_CONVEYOR, 20, 20, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_ROUTER, 20, 19, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_CONVEYOR, 20, 21, 1) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_ROUTER, 19, 20, 0) == BUILD_OK);
    Tile *router_side = world_tile(&w, 20, 19), *router_back = world_tile(&w, 19, 20);
    Tile *belt = world_tile(&w, 20, 21), *arm = world_tile(&w, 20, 20);
    router_side->item = ITEM_LEAD; router_side->aux = 3;
    run(30);
    CHECK(router_side->item == ITEM_LEAD);   /* refused from the side */
    belt->item = ITEM_COPPER; belt->progress = 0;
    run(40);
    CHECK(belt->item == ITEM_NONE && arm->item == ITEM_COPPER);
    take(arm);
    router_back->item = ITEM_SAND; router_back->aux = 2;
    run(20);
    CHECK(router_back->item == ITEM_NONE);   /* from behind: anything */

    /* phase conveyor: 12 tiles, needs power */
    flat_world();
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 9000;
    CHECK(world_place(&w, BLOCK_PHASE_CONVEYOR, 20, 20, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_PHASE_CONVEYOR, 32, 20, 0) == BUILD_OK);
    int lx, ly;
    CHECK(world_bridge_link(&w, 20, 20, &lx, &ly) && lx == 32 && ly == 20);
    CHECK(world_place(&w, BLOCK_CONVEYOR, 33, 20, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_CONTAINER, 34, 19, 0) == BUILD_OK);
    BridgeBuffer *pb = &w.bridges[world_tile(&w, 20, 20)->timer];
    for (int k = 0; k < 10; k++) pb->items[pb->count++] = ITEM_COPPER;
    run(120);
    CHECK(world_bridge_items(&w, 20, 20) == 10);   /* no power */
    CHECK(world_place(&w, BLOCK_COMBUSTION_GENERATOR, 19, 20, 0) == BUILD_OK);
    run_fed(60, 19, 20, 1, 1);
    printf("  cinta de fase con energia: quedan %d de 10 en 1 s\n", world_bridge_items(&w, 20, 20));
    CHECK(world_bridge_items(&w, 20, 20) == 0);
    CHECK(world_storage_items(&w, 34, 19) >= 2 &&
          world_bridge_items(&w, 32, 20) + take(world_tile(&w, 33, 20)) + world_storage_items(&w, 34, 19) == 10);

    /* multi-press: 3 coal + water + power -> 2 graphite every 30 ticks */
    flat_world();
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 9000;
    CHECK(world_place(&w, BLOCK_MULTI_PRESS, 20, 20, 0) == BUILD_OK);
    gen_field(17, 20, 3, 1, 1);
    Tile *mp = world_tile(&w, 20, 20);
    mp->slot_item[0] = 18;
    mp->liquid = LIQUID_WATER; mp->liquid_amount = (uint16_t)LIQ(10);
    run_fed(65, 17, 20, 3, 1);
    printf("  multiprensa en 65 ticks: %d de grafito, carbon %d\n", mp->item, mp->slot_item[0]);
    CHECK(mp->item == 4 && mp->slot_item[0] == 12);
    mp->liquid_amount = 0; mp->liquid = 0;
    run_fed(60, 17, 20, 3, 1);
    CHECK(mp->item == 4);   /* no water, no graphite */

    /* overdrive dome: +150% within 25 tiles, with phase fabric and silicon */
    flat_world();
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 9000;
    CHECK(world_place(&w, BLOCK_OVERDRIVE_DOME, 30, 30, 0) == BUILD_OK);
    gen_field(26, 30, 4, 3, 1);
    run_fed(31, 26, 30, 4, 3);
    CHECK(world_boost(&w, 50, 31) == 100);   /* no items yet */
    Tile *dome = world_tile(&w, 30, 30);
    dome->slot_item[0] = 2; dome->slot_item[1] = 2;
    run_fed(61, 26, 30, 4, 3);
    printf("  cupula: velocidad %d%% a 20 casillas, %d%% a 30\n", world_boost(&w, 51, 31), world_boost(&w, 61, 31));
    CHECK(world_boost(&w, 51, 31) == 250 && world_boost(&w, 61, 31) == 100);
    run_fed(600, 26, 30, 4, 3);
    CHECK(dome->slot_item[0] == 0 && dome->slot_item[1] == 0);   /* one of each every 5 s */

    /* blast drill: thorium, 4x4 */
    flat_world();
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 9000;
    set_ore(20, 20, 4, ORE_THORIUM);
    CHECK(world_place(&w, BLOCK_BLAST_DRILL, 20, 20, 0) == BUILD_OK);
    CHECK(world_tile(&w, 20, 20)->item == ITEM_THORIUM && world_tile(&w, 20, 20)->aux == 16);
    gen_field(17, 20, 3, 1, 1);
    run_fed(60 * 30, 17, 20, 3, 1);
    int mined = world_tile(&w, 20, 20)->progress;
    printf("  taladro explosivo: %d de torio en 30 s (capacidad 20)\n", mined);
    CHECK(mined == 20);

    /* impact reactor: warms up with blast compound, cryofluid and 25 power */
    flat_world();
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 9000;
    CHECK(world_place(&w, BLOCK_IMPACT_REACTOR, 20, 20, 0) == BUILD_OK);
    gen_field(14, 20, 6, 5, 1);
    Tile *ir = world_tile(&w, 20, 20);
    ir->progress = 10;
    ir->liquid = LIQUID_CRYOFLUID; ir->liquid_amount = (uint16_t)LIQ(80);
    int produced = 0, needed = 0;
    for (int s = 0; s < 120; s++) {
        run_fed(60, 14, 20, 6, 5);
        if (ir->liquid_amount < LIQ(40)) { ir->liquid = LIQUID_CRYOFLUID; ir->liquid_amount = (uint16_t)LIQ(80); }
        if (ir->progress < 5) ir->progress = 10;
    }
    world_power_status(&w, 20, 20, &produced, &needed);
    printf("  reactor de impacto en 2 min: calentado %d%%, produce %d.%02d/tick (gasta %d)\n",
           world_impact_warmup(&w, 20, 20), produced / 100, produced % 100, needed / 100);
    CHECK(world_impact_warmup(&w, 20, 20) >= 99 && produced >= 13000 + 3000 - 100);
    /* without cryofluid it cools down */
    ir->liquid_amount = 0; ir->liquid = 0;
    run_fed(600, 14, 20, 6, 5);
    CHECK(world_impact_warmup(&w, 20, 20) < 1);
    /* destroyed while warm: a big explosion */
    ir->timer = IMPACT_WARMUP_MAX / 2;
    CHECK(world_place(&w, BLOCK_WALL_COPPER, 40, 20, 0) == BUILD_OK);
    world_destroy_block(&w, 21, 21);
    CHECK(world_tile(&w, 40, 20)->block == BLOCK_AIR);   /* 18 tiles away: gone */

    /* repair point: heals a damaged dagger of ours in range */
    flat_world();
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 9000;
    w.wave_timer = 1 << 30;
    CHECK(world_place(&w, BLOCK_REPAIR_POINT, 20, 20, 0) == BUILD_OK);
    gen_field(19, 20, 1, 1, 1);
    Unit *d = add_unit(UNIT_DAGGER, 24, 20);
    d->team = TEAM_SHARDED;
    d->health = 30;
    int32_t dx = d->x, dy = d->y;
    for (int i = 0; i < 600; i++) { gen_field(19, 20, 1, 1, 0); world_update(&w); d->x = dx; d->y = dy; }
    printf("  punto de reparacion: dagger de 30 a %d de vida en 10 s\n", d->health);
    CHECK(d->health == 150);   /* fully healed */
    Unit *e = add_unit(UNIT_DAGGER, 22, 20);   /* enemies are not healed */
    e->health = 30;
    int32_t ex = e->x, ey = e->y;
    for (int i = 0; i < 120; i++) { gen_field(19, 20, 1, 1, 0); world_update(&w); e->x = ex; e->y = ey; }
    CHECK(e->health <= 30);

    /* diode: the full battery behind fills the empty one in front */
    flat_world();
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 9000;
    CHECK(world_place(&w, BLOCK_BATTERY, 20, 20, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_DIODE, 21, 20, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_BATTERY, 22, 20, 0) == BUILD_OK);
    run(1);
    world_tile(&w, 20, 20)->timer = 4000;
    run(30);
    printf("  diodo: bateria de atras %d%%, de delante %d%%\n", world_battery_percent(&w, 20, 20),
           world_battery_percent(&w, 22, 20));
    CHECK(world_battery_percent(&w, 22, 20) >= 45 && world_battery_percent(&w, 20, 20) <= 55);
    /* not backwards */
    world_tile(&w, 20, 20)->timer = 0;
    world_tile(&w, 22, 20)->timer = 4000;
    run(30);
    CHECK(world_battery_percent(&w, 20, 20) == 0);
}

/* titanium and thorium need better drills; the new crafters */
static void power_column(int x0, int y0) {
    for (int y = y0; y < y0 + 6; y++)
        for (int x = x0; x < x0 + 2; x++) {
            world_place(&w, BLOCK_COMBUSTION_GENERATOR, x, y, 0);
            Tile *g = world_tile(&w, x, y);
            g->progress = 200; g->item = ITEM_COAL;
        }
}

static void test_drills_and_crafters(void) {
    printf("taladros neumatico y laser, mezcladora, compresor y tejedor\n");
    flat_world();
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 2000;
    set_ore(12, 9, 3, ORE_TITANIUM);
    CHECK(world_place(&w, BLOCK_DRILL, 12, 9, 0) == BUILD_NO_ORE);
    CHECK(world_place(&w, BLOCK_PNEUMATIC_DRILL, 12, 9, 0) == BUILD_OK);
    set_ore(7, 9, 3, ORE_THORIUM);
    CHECK(world_place(&w, BLOCK_PNEUMATIC_DRILL, 7, 9, 0) == BUILD_NO_ORE);
    CHECK(world_place(&w, BLOCK_LASER_DRILL, 6, 9, 0) == BUILD_OK);
    power_column(4, 9);
    uint32_t ti = w.core_items[ITEM_TITANIUM], th = w.core_items[ITEM_THORIUM];
    run(60 * 30);
    ti = w.core_items[ITEM_TITANIUM] - ti;
    th = w.core_items[ITEM_THORIUM] - th;
    printf("  en 30 s: titanio %u (neumatico), torio %u (laser)\n", (unsigned)ti, (unsigned)th);
    CHECK(ti >= 4 && th >= 8);

    static const struct { BlockId block; ItemId out; int amount_in; } crafters[] = {
        { BLOCK_PYRATITE_MIXER, ITEM_PYRATITE, 10 },
        { BLOCK_PLASTANIUM_COMPRESSOR, ITEM_PLASTANIUM, 10 },
        { BLOCK_PHASE_WEAVER, ITEM_PHASE_FABRIC, 30 },
    };
    for (size_t c = 0; c < 3; c++) {
        flat_world();
        for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 2000;
        CHECK(world_place(&w, crafters[c].block, 12, 9, 0) == BUILD_OK);
        Tile *t = world_tile(&w, 12, 9);
        const CrafterDef *cd = crafter_def(crafters[c].block);
        for (int k = 0; k < 3; k++)
            if (cd->in_amount[k]) t->slot_item[k] = (uint8_t)crafters[c].amount_in;
        if (cd->in_liquid) {   /* the compressor's oil */
            t->liquid = cd->in_liquid;
            t->liquid_amount = (uint16_t)(liquid_capacity(crafters[c].block) * LIQ_UNIT);
        }
        uint32_t before = w.core_items[crafters[c].out];
        run(10);
        CHECK(!world_crafter_working(&w, 12, 9) && w.core_items[crafters[c].out] == before);  /* no power */
        power_column(14, 9);
        run(60 * 10);
        uint32_t made = w.core_items[crafters[c].out] - before;
        printf("  %-14s en 10 s: %u\n", block_defs[crafters[c].block].label, (unsigned)made);
        CHECK(made >= 3);
    }
}

static void test_player(void) {
    printf("la nave alpha del jugador: vuela, dispara y mina\n");
    flat_world();
    Unit *p = add_player(10, 14);
    CHECK(p->alive && p->type == UNIT_ALPHA && p->health == 150);

    /* flies to the goal, over rocks */
    world_tile(&w, 20, 14)->block = BLOCK_ROCK;
    world_player_goal(&w, 30, 14);
    run(120);
    CHECK(p->x / SUB_PER_TILE == 30 && p->y / SUB_PER_TILE == 14);

    /* shoots the closest enemy by itself */
    Unit *d = add_dagger(40, 14);
    int t;
    for (t = 0; t < 60 * 20 && d->alive; t++) world_update(&w);
    printf("  dagger destruido por la alpha en %d.%d s (alpha: %d de vida)\n", t / 60,
           t % 60 * 10 / 60, p->health);
    CHECK(!d->alive);

    /* mines copper ore into the core (offloadImmediately near the core) */
    world_tile(&w, 14, 10)->ore = ORE_COPPER;
    world_tile(&w, 15, 10)->ore = ORE_COAL;
    CHECK(world_player_can_mine(&w, 14, 10));
    CHECK(!world_player_can_mine(&w, 15, 10));     /* coal: hardness 2 > mineTier 1 */
    CHECK(!world_player_can_mine(&w, 16, 10));     /* bare stone */
    world_player_goal(&w, 14, 10);
    uint32_t before = w.core_items[ITEM_COPPER];
    run(600);
    printf("  cobre minado en 10 s: %u\n", (unsigned)(w.core_items[ITEM_COPPER] - before));
    CHECK(w.core_items[ITEM_COPPER] - before >= 55 && w.core_items[ITEM_COPPER] - before <= 61);
    world_place(&w, BLOCK_WALL_COPPER, 14, 10, 0);
    CHECK(!world_player_can_mine(&w, 14, 10));     /* something built on it */

    /* far from the core, ore goes into the ship (30 at most) */
    world_tile(&w, 60, 60)->ore = ORE_LEAD;
    world_player_goal(&w, 60, 60);
    run(60 * 30);
    CHECK(w.stack_item == ITEM_LEAD && w.stack_amount == unit_defs[UNIT_ALPHA].item_capacity);
    before = w.core_items[ITEM_LEAD];
    world_player_goal(&w, 12, 12);
    run(240);
    CHECK(w.stack_amount == 0 && w.core_items[ITEM_LEAD] == before + unit_defs[UNIT_ALPHA].item_capacity);

    /* destroyed: the core builds a new one */
    d = add_dagger(13, 12);
    p->health = 1;
    for (t = 0; t < 600 && p->alive; t++) world_update(&w);
    CHECK(!p->alive && world_player(&w) == NULL);
    run(ALPHA_RESPAWN_TIME + 2);
    CHECK(p->alive && p->health == 150);
}

static int accept_coal_ok(Tile *gen) {
    gen->progress = 10;
    gen->item = ITEM_COAL;
    return 1;
}

static void test_bridge(void) {
    printf("el puente de cintas salta por encima de otros bloques\n");
    flat_world();
    w.core_items[ITEM_COPPER] = 2000;
    w.core_items[ITEM_LEAD] = 2000;
    /* conveyor -> bridge (20,30) ... bridge (24,30) -> conveyors -> core at (10,10)?
     * simpler: deliver into a conveyor whose items we count */
    world_place(&w, BLOCK_CONVEYOR, 19, 30, 0);
    CHECK(world_place(&w, BLOCK_BRIDGE, 20, 30, 0) == BUILD_OK);
    for (int x = 21; x <= 23; x++) world_place(&w, BLOCK_WALL_COPPER, x, 30, 0);  /* in the way */
    CHECK(world_place(&w, BLOCK_BRIDGE, 24, 30, 0) == BUILD_OK);
    int lx, ly;
    CHECK(world_bridge_link(&w, 20, 30, &lx, &ly) && lx == 24 && ly == 30);
    CHECK(!world_bridge_link(&w, 24, 30, &lx, &ly));      /* the end of the chain */
    world_place(&w, BLOCK_CONVEYOR, 25, 30, 0);
    world_place(&w, BLOCK_CONVEYOR, 26, 30, 0);

    feed(19, 30, ITEM_COPPER);
    int t, arrived = -1;
    for (t = 0; t < 300 && arrived < 0; t++) {
        world_update(&w);
        Tile *c = world_tile(&w, 25, 30);
        if (c->item == ITEM_COPPER) arrived = t;
    }
    printf("  un item cruza en %d ticks\n", arrived);
    CHECK(arrived >= BRIDGE_TIME && arrived < BRIDGE_TIME + 20);
    /* items do not go back out of the side they came from */
    CHECK(world_tile(&w, 19, 30)->item == ITEM_NONE);

    /* throughput: a full belt keeps flowing */
    int got = 0;
    for (t = 0; t < 60 * 20; t++) {
        Tile *in = world_tile(&w, 19, 30);
        if (in->item == ITEM_NONE) feed(19, 30, ITEM_LEAD);
        Tile *out = world_tile(&w, 26, 30);
        if (out->item != ITEM_NONE && out->progress >= PROGRESS_MAX) got += take(out);
        world_update(&w);
    }
    printf("  %d items en 20 s\n", got);
    CHECK(got >= 60);

    /* removing the far end drops the link */
    world_remove(&w, 24, 30);
    run(1);
    CHECK(!world_bridge_link(&w, 20, 30, &lx, &ly));
    /* a bridge placed against the direction does not link backwards */
    CHECK(world_place(&w, BLOCK_BRIDGE, 30, 30, 2) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_BRIDGE, 33, 30, 2) == BUILD_OK);
    CHECK(world_bridge_link(&w, 33, 30, &lx, &ly) && lx == 30);
}

static void test_overflow_gates(void) {
    printf("compuertas de desborde: frente primero / lados primero\n");
    flat_world();
    w.core_items[ITEM_COPPER] = 2000;
    w.core_items[ITEM_LEAD] = 2000;
    /* in from the left at (20,20); front (21,20), sides (20,19) and (20,21) */
    world_place(&w, BLOCK_CONVEYOR, 19, 20, 0);
    world_place(&w, BLOCK_OVERFLOW_GATE, 20, 20, 0);
    world_place(&w, BLOCK_CONVEYOR, 21, 20, 0);
    world_place(&w, BLOCK_CONVEYOR, 20, 19, 1);
    world_place(&w, BLOCK_CONVEYOR, 20, 21, 3);
    feed(19, 20, ITEM_COPPER);
    run(1);
    CHECK(world_tile(&w, 21, 20)->item == ITEM_COPPER);   /* front free: front */
    feed(19, 20, ITEM_LEAD);                               /* front still busy */
    run(1);
    CHECK(world_tile(&w, 20, 19)->item == ITEM_LEAD || world_tile(&w, 20, 21)->item == ITEM_LEAD);

    flat_world();
    w.core_items[ITEM_COPPER] = 2000;
    w.core_items[ITEM_LEAD] = 2000;
    world_place(&w, BLOCK_CONVEYOR, 19, 20, 0);
    world_place(&w, BLOCK_UNDERFLOW_GATE, 20, 20, 0);
    world_place(&w, BLOCK_CONVEYOR, 21, 20, 0);
    world_place(&w, BLOCK_CONVEYOR, 20, 19, 1);
    world_place(&w, BLOCK_CONVEYOR, 20, 21, 3);
    feed(19, 20, ITEM_COPPER);
    run(1);
    CHECK(world_tile(&w, 21, 20)->item == ITEM_NONE);      /* sides first */
    feed(19, 20, ITEM_COPPER);
    run(1);
    CHECK(world_tile(&w, 20, 19)->item == ITEM_COPPER && world_tile(&w, 20, 21)->item == ITEM_COPPER);
    feed(19, 20, ITEM_COPPER);                             /* both sides busy: front */
    run(1);
    CHECK(world_tile(&w, 21, 20)->item == ITEM_COPPER);
    /* two gates in a row do not pass items instantly (instantTransfer) */
    world_remove(&w, 21, 20);
    world_place(&w, BLOCK_OVERFLOW_GATE, 21, 20, 0);
    world_remove(&w, 20, 19);
    world_remove(&w, 20, 21);
    feed(19, 20, ITEM_COPPER);
    run(2);
    CHECK(world_tile(&w, 19, 20)->item == ITEM_COPPER);
}

static void give_all(void) {
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 4000;
}

static void test_serpulo_blocks(void) {
    printf("bloques de Serpulo: almacenes, descargador, puertas, horno, baterias, reparador\n");
    /* a container touching the core adds to its capacity */
    flat_world();
    give_all();
    uint32_t cap = world_core_capacity(&w);
    CHECK(world_place(&w, BLOCK_CONTAINER, 12, 9, 0) == BUILD_OK);
    CHECK(world_core_capacity(&w) == cap + (uint32_t)storage_capacity(BLOCK_CONTAINER));
    CHECK(world_storage_items(&w, 12, 9) < 0);   /* linked: its items are the core's */
    CHECK(world_place(&w, BLOCK_VAULT, 20, 20, 0) == BUILD_OK);
    CHECK(world_storage_items(&w, 20, 20) == 0);

    /* an unloader next to the core takes silicon out onto a belt */
    flat_world();
    give_all();
    CHECK(world_place(&w, BLOCK_UNLOADER, 10, 12, 0) == BUILD_OK);
    world_configure(&w, 10, 12, ITEM_SILICON);
    for (int y = 13; y < 18; y++) CHECK(world_place(&w, BLOCK_CONVEYOR, 10, y, 3) == BUILD_OK);
    w.core_items[ITEM_SILICON] = 50;
    uint32_t copper = w.core_items[ITEM_COPPER];
    run(60);
    printf("  silicio que queda en el nucleo: %u\n", (unsigned)w.core_items[ITEM_SILICON]);
    CHECK(w.core_items[ITEM_SILICON] < 50 && w.core_items[ITEM_SILICON] > 30 && w.core_items[ITEM_COPPER] == copper);

    /* doors: closed they block units, open they let them through */
    flat_world();
    give_all();
    CHECK(world_place(&w, BLOCK_DOOR, 20, 20, 0) == BUILD_OK);
    CHECK(world_solid(&w, 20, 20) && !world_door_open(&w, 20, 20));
    CHECK(world_toggle_door(&w, 20, 20) && world_door_open(&w, 20, 20) && !world_solid(&w, 20, 20));
    CHECK(world_place(&w, BLOCK_TITANIUM_WALL, 22, 20, 0) == BUILD_OK && world_solid(&w, 22, 20));

    /* the kiln: lead + sand -> metaglass, powered by a generator */
    flat_world();
    give_all();
    CHECK(world_place(&w, BLOCK_KILN, 30, 30, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_COMBUSTION_GENERATOR, 32, 30, 0) == BUILD_OK);
    Tile *kiln = world_tile(&w, 30, 30);
    kiln->slot_item[0] = 5;
    kiln->slot_item[1] = 5;
    for (int i = 0; i < 200; i++) { accept_coal_ok(world_tile(&w, 32, 30)); run(1); }
    printf("  vidrio metalico en 200 ticks: %d\n", kiln->item);
    CHECK(kiln->item >= 4 && kiln->slot_item[0] <= 1);

    /* solar panels charge a battery; at night (nothing) it powers a mender */
    flat_world();
    give_all();
    CHECK(world_place(&w, BLOCK_LARGE_SOLAR_PANEL, 30, 30, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_BATTERY, 33, 30, 0) == BUILD_OK);
    run(600);
    int charge = world_battery_percent(&w, 33, 30);
    printf("  bateria tras 10 s de sol: %d%%\n", charge);
    CHECK(charge > 0);

    /* a mender heals a damaged wall in range */
    CHECK(world_place(&w, BLOCK_MENDER, 34, 30, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_THORIUM_WALL, 35, 31, 0) == BUILD_OK);
    Tile *wall = world_tile(&w, 35, 31);
    wall->health = 100;
    run(400);
    printf("  muro de torio: 100 -> %d\n", wall->health);
    CHECK(wall->health > 100);
}

static void test_power_smelter(void) {
    printf("energia: generador de combustion -> fundidora de silicio\n");
    flat_world();
    w.core_items[ITEM_COPPER] = 2000;
    w.core_items[ITEM_LEAD] = 2000;
    CHECK(world_place(&w, BLOCK_SILICON_SMELTER, 30, 30, 0) == BUILD_OK);
    Tile *sm = world_tile(&w, 30, 30);
    sm->progress = 10; sm->aux = 10;   /* coal and sand */
    run(120);
    CHECK(sm->item == 0 && world_power_status(&w, 30, 30, 0, 0) >= 0); /* no power: nothing */
    CHECK(!world_smelter_working(&w, 30, 30));

    /* a generator next to it, fed with coal */
    CHECK(world_place(&w, BLOCK_COMBUSTION_GENERATOR, 32, 30, 0) == BUILD_OK);
    Tile *gen = world_tile(&w, 32, 30);
    CHECK(accept_coal_ok(gen));
    run(2);
    int made, need;
    CHECK(world_power_status(&w, 31, 31, &made, &need) == 100 && made == 100 && need == 50);
    CHECK(world_smelter_working(&w, 30, 30) && world_generator_working(&w, 32, 30));
    run(40 * 5);
    printf("  silicio en 200 ticks: %d (+ volcado), carbon %d, arena %d\n", sm->item, sm->progress, sm->aux);
    CHECK(sm->progress == 5 && sm->aux == 0 && sm->item == 5);   /* 1 coal + 2 sand each */

    /* far away, joined by power nodes; one generator for three smelters */
    flat_world();
    w.core_items[ITEM_COPPER] = 2000;
    w.core_items[ITEM_LEAD] = 2000;
    world_place(&w, BLOCK_COMBUSTION_GENERATOR, 10, 30, 0);
    world_tile(&w, 10, 30)->progress = 10;
    world_tile(&w, 10, 30)->item = ITEM_COAL;
    CHECK(world_place(&w, BLOCK_POWER_NODE, 14, 30, 0) == BUILD_OK);   /* laser 6 */
    CHECK(world_place(&w, BLOCK_POWER_NODE, 20, 30, 0) == BUILD_OK);
    for (int i = 0; i < 3; i++) {
        world_place(&w, BLOCK_SILICON_SMELTER, 22 + i * 2, 32, 0);
        Tile *t = world_tile(&w, 22 + i * 2, 32);
        t->progress = 10; t->aux = 10;
    }
    run(3);
    int sat = world_power_status(&w, 24, 32, &made, &need);
    printf("  3 fundidoras con 1 generador: %d%% (produce %d, pide %d)\n", sat, made, need);
    CHECK(sat == 66 && need == 150);
    CHECK(world_power_status(&w, 14, 30, 0, 0) == sat);
    /* out of range: a smelter 9 tiles from the last node is not powered */
    world_place(&w, BLOCK_SILICON_SMELTER, 29, 20, 0);
    world_tile(&w, 29, 20)->progress = 10;
    world_tile(&w, 29, 20)->aux = 10;
    run(2);
    CHECK(world_power_status(&w, 29, 20, &made, &need) == 0 && made == 0 && need == 50);
}

static void test_silicon_ammo_and_large_wall(void) {
    printf("municion de silicio en la Duo y muro grande\n");
    flat_world();
    w.core_items[ITEM_COPPER] = 2000;
    world_place(&w, BLOCK_DUO, 5, 4, 0);
    Tile *duo = world_tile(&w, 5, 4);
    CHECK(turret_accept(duo, ITEM_SILICON, 1) && duo->slot_item[3] == 5);
    CHECK(world_place(&w, BLOCK_WALL_COPPER_LARGE, 20, 20, 0) == BUILD_OK);
    CHECK(world_tile(&w, 20, 20)->health == 1280 && world_tile(&w, 21, 21)->block == BLOCK_WALL_COPPER_LARGE);
    CHECK(w.core_items[ITEM_COPPER] == 2000 - 35 - 24);
}

static void test_events(void) {
    printf("eventos para efectos y sonido\n");
    WorldEvent e;
    while (world_poll_event(&e)) {}
    flat_world();
    w.core_items[ITEM_COPPER] = 1000;
    world_place(&w, BLOCK_DUO, 10, 5, 0);
    world_tile(&w, 10, 5)->slot_item[0] = turret_def(BLOCK_DUO)->max_ammo;
    world_place(&w, BLOCK_WALL_COPPER, 20, 20, 0);
    Unit *u = add_dagger(16, 5);
    int shots = 0, hits = 0, unit_hits = 0, died = 0, destroyed = 0;
    for (int t = 0; t < 60 * 20 && u->alive; t++) {
        world_update(&w);
        while (world_poll_event(&e)) {
            shots += e.type == EV_SHOOT && e.arg == UNIT_TYPE_COUNT;
            hits += e.type == EV_HIT;
            unit_hits += e.type == EV_UNIT_HIT && &w.units[e.arg] == u;
            died += e.type == EV_UNIT_DIED && e.arg == UNIT_DAGGER;
        }
    }
    world_damage_building(&w, 20, 20, 1000);
    while (world_poll_event(&e))
        destroyed += e.type == EV_BLOCK_DESTROYED && e.arg == 1 && e.arg2 == BLOCK_WALL_COPPER &&
                     e.x == 20 * SUB_PER_TILE + 128;
    printf("  disparos %d, impactos %d (en el dagger %d), muertes %d\n", shots, hits, unit_hits, died);
    CHECK(shots >= 17 && hits >= 17 && unit_hits >= 17 && died == 1 && destroyed == 1);
    /* the ring never overflows into garbage */
    for (int i = 0; i < 200; i++) world_emit(EV_HIT, i, 0, 0, 0);
    int n = 0, last = -1;
    while (world_poll_event(&e)) { n++; last = e.x; }
    CHECK(n == MAX_EVENTS && last == 199);
}

static void test_tech_tree(void) {
    printf("rama de tecnologia\n");
    world_generate(&w, 42);
    CHECK(world_unlocked(&w, BLOCK_CONVEYOR) && world_unlocked(&w, BLOCK_DRILL) && world_unlocked(&w, BLOCK_DUO));
    CHECK(!world_unlocked(&w, BLOCK_JUNCTION) && !world_unlocked(&w, BLOCK_SILICON_SMELTER));
    /* every buildable block is in the tree, and every parent comes from the root */
    for (int b = 0; b < BLOCK_COUNT; b++) {
        if (!block_defs[b].buildable) continue;
        CHECK(tech_tree[b].parent != BLOCK_AIR);
        int depth = 0;
        for (int p = b; p != BLOCK_CORE && depth < BLOCK_COUNT; p = tech_tree[p].parent) depth++;
        CHECK(depth < BLOCK_COUNT);
    }
    w.core_items[ITEM_COPPER] = 150;
    w.core_items[ITEM_LEAD] = 0;
    CHECK(world_research(&w, BLOCK_ROUTER) == RESEARCH_PARENT);
    CHECK(world_research_visible(&w, BLOCK_JUNCTION) && !world_research_visible(&w, BLOCK_ROUTER));
    CHECK(world_research(&w, BLOCK_JUNCTION) == RESEARCH_OK);
    CHECK(w.core_items[ITEM_COPPER] == 50 && world_unlocked(&w, BLOCK_JUNCTION));
    CHECK(world_research_visible(&w, BLOCK_ROUTER) && !world_research_visible(&w, BLOCK_SORTER));
    CHECK(world_research(&w, BLOCK_JUNCTION) == RESEARCH_DONE);
    /* paid in parts, like the original: 50 of the router's 100 copper */
    CHECK(world_research_percent(&w, BLOCK_ROUTER) == -1);
    CHECK(world_research(&w, BLOCK_ROUTER) == RESEARCH_PROGRESS && w.core_items[ITEM_COPPER] == 0);
    CHECK(world_research_left(&w, BLOCK_ROUTER, ITEM_COPPER) == 50 && world_research_percent(&w, BLOCK_ROUTER) == 50);
    CHECK(!world_research_can_spend(&w, BLOCK_ROUTER));
    CHECK(world_research(&w, BLOCK_ROUTER) == RESEARCH_ITEMS);
    w.core_items[ITEM_COPPER] = 80;
    CHECK(world_research(&w, BLOCK_ROUTER) == RESEARCH_OK && w.core_items[ITEM_COPPER] == 30);
    CHECK(world_unlocked(&w, BLOCK_ROUTER) && world_research_left(&w, BLOCK_ROUTER, ITEM_COPPER) == 0);
    /* lead is missing but copper still helps */
    CHECK(world_research_can_spend(&w, BLOCK_SORTER));
    CHECK(world_research(&w, BLOCK_SORTER) == RESEARCH_PROGRESS && w.core_items[ITEM_COPPER] == 0);
    CHECK(world_research_percent(&w, BLOCK_SORTER) == 30 * 5 * 100 / (100 * 5 + 100 * 7));
    CHECK(world_research(&w, BLOCK_ROCK) == RESEARCH_NONE && world_research(&w, BLOCK_CORE) == RESEARCH_NONE);

    /* items are nodes too (nodeProduce): unlocked when they reach the core */
    world_generate(&w, 42);
    CHECK(world_tech_unlocked(&w, TECH_ITEM + ITEM_COPPER) && !world_tech_unlocked(&w, TECH_ITEM + ITEM_COAL));
    CHECK(world_research_visible(&w, TECH_ITEM + ITEM_SAND) && !world_research_visible(&w, TECH_ITEM + ITEM_COAL));
    CHECK(!world_tech_selectable(&w, TECH_ITEM + ITEM_SAND));
    /* the combustion generator asks for coal first (Research objective) */
    w.unlocked[BLOCK_COMBUSTION_GENERATOR] = 0;
    w.core_items[ITEM_COPPER] = 900;
    w.core_items[ITEM_LEAD] = 600;
    CHECK(!world_tech_selectable(&w, BLOCK_COMBUSTION_GENERATOR));
    CHECK(world_research(&w, BLOCK_COMBUSTION_GENERATOR) == RESEARCH_OBJECTIVE && w.core_items[ITEM_COPPER] == 900);
    w.core_items[ITEM_COAL] = 1;
    world_update(&w);
    CHECK(world_tech_unlocked(&w, TECH_ITEM + ITEM_COAL) && world_tech_selectable(&w, BLOCK_COMBUSTION_GENERATOR));
    CHECK(world_research(&w, BLOCK_COMBUSTION_GENERATOR) == RESEARCH_OK);
    w.core_items[ITEM_COAL] = 0;
    world_update(&w);
    CHECK(world_tech_unlocked(&w, TECH_ITEM + ITEM_COAL));   /* stays unlocked */
}

/* the layout of ResearchDialog: core in the middle, conveyor and drill
 * above (with duo: the core has five children since the ground factory),
 * the copper item below; nodes never overlap and children sit one level away */
static void test_tech_layout(void) {
    printf("disposicion del arbol\n");
    TechLayoutNode n[TECH_NODE_COUNT];
    tech_layout(n);
    CHECK(n[0].content == BLOCK_CORE && n[0].x == 0 && n[0].y == 0 && n[0].parent == -1);
    int pitch = TECH_NODE_CELLS + TECH_GAP_CELLS;
    for (int i = 0; i < TECH_NODE_COUNT; i++) {
        TechContent c = n[i].content;
        printf("  %-16s x %3d y %3d\n", tech_label(c),
               n[i].x, n[i].y);
        if (i) {
            CHECK(n[i].parent >= 0 && n[n[i].parent].content == tech_parent(c));
            int dy = n[i].y - n[n[i].parent].y;
            CHECK(dy == pitch || dy == -pitch);
        }
        for (int j = 0; j < i; j++) {
            int dx = n[i].x - n[j].x, dy = n[i].y - n[j].y;
            if (dx < 0) dx = -dx;
            if (dy < 0) dy = -dy;
            CHECK(dx >= pitch || dy >= pitch);
        }
        /* the root's children: the first half up, the rest down */
        if (c == BLOCK_CONVEYOR || c == BLOCK_CORE_FOUNDATION || c == BLOCK_DRILL) CHECK(n[i].y < 0);
        if (c == BLOCK_DUO || c == BLOCK_GROUND_FACTORY || c == TECH_ITEM + ITEM_COPPER) CHECK(n[i].y > 0);
    }
}

static void set_floor(int x, int y, int wdt, int hgt, FloorId f) {
    for (int dy = 0; dy < hgt; dy++)
        for (int dx = 0; dx < wdt; dx++) world_tile(&w, x + dx, y + dy)->floor = (uint8_t)f;
}

static int liquid_at(int x, int y, int *amount) {
    int cap;
    return world_liquid(&w, x, y, amount, &cap);
}

static void test_liquids(void) {
    printf("liquidos: bombas, tuberias, tanques y puentes\n");
    flat_world();
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 5000;
    set_floor(20, 20, 3, 3, FLOOR_SHALLOW_WATER);
    set_floor(30, 20, 3, 3, FLOOR_DEEP_WATER);
    CHECK(world_place(&w, BLOCK_MECHANICAL_PUMP, 24, 20, 0) == BUILD_NO_LIQUID);
    CHECK(world_place(&w, BLOCK_WALL_COPPER, 31, 21, 0) == BUILD_DEEP);
    CHECK(world_place(&w, BLOCK_MECHANICAL_PUMP, 31, 21, 0) == BUILD_OK);
    CHECK(world_tile(&w, 31, 21)->aux == 15);   /* deep water: x1.5 */
    int count;
    CHECK(world_pump_liquid(&w, 20, 20, 2, &count) == LIQUID_WATER && count == 4);

    /* pump -> conduits -> junction -> conduit -> tank */
    CHECK(world_place(&w, BLOCK_MECHANICAL_PUMP, 20, 20, 0) == BUILD_OK);
    for (int x = 21; x <= 24; x++) CHECK(world_place(&w, BLOCK_CONDUIT, x, 20, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_LIQUID_JUNCTION, 25, 20, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_CONDUIT, 26, 20, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_LIQUID_TANK, 27, 19, 0) == BUILD_OK);
    /* a conduit pointing at the pump gets nothing from it */
    CHECK(world_place(&w, BLOCK_CONDUIT, 20, 21, 1) == BUILD_OK);
    run(60 * 10);
    int amount;
    CHECK(liquid_at(28, 20, &amount) == LIQUID_WATER);
    printf("  en 10 s: %d.%02d de agua en el tanque (bomba: 7/s)\n", amount / LIQ_UNIT, amount % LIQ_UNIT * 100 / LIQ_UNIT);
    CHECK(amount >= 55 * LIQ_UNIT && amount <= 71 * LIQ_UNIT);
    CHECK(liquid_at(20, 21, &amount) == 0);
    CHECK(world_tech_unlocked(&w, TECH_LIQUID + LIQUID_WATER) && !world_tech_unlocked(&w, TECH_LIQUID + LIQUID_SLAG));

    /* no mixing: a router with oil cannot give it to the tank with water */
    CHECK(world_place(&w, BLOCK_LIQUID_ROUTER, 30, 19, 0) == BUILD_OK);
    Tile *r = world_tile(&w, 30, 19);
    r->liquid = LIQUID_OIL;
    r->liquid_amount = 50 * LIQ_UNIT;
    run(30);
    CHECK(r->liquid == LIQUID_OIL && r->liquid_amount == 50 * LIQ_UNIT && liquid_at(28, 20, &amount) == LIQUID_WATER);

    /* a bridge conduit across 3 tiles of anything */
    flat_world();
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 5000;
    set_floor(20, 20, 1, 1, FLOOR_SHALLOW_WATER);
    CHECK(world_place(&w, BLOCK_MECHANICAL_PUMP, 20, 20, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_BRIDGE_CONDUIT, 21, 20, 0) == BUILD_OK);
    for (int x = 22; x <= 24; x++) world_place(&w, BLOCK_WALL_COPPER, x, 20, 0);
    CHECK(world_place(&w, BLOCK_BRIDGE_CONDUIT, 25, 20, 0) == BUILD_OK);
    int lx, ly;
    CHECK(world_bridge_link(&w, 21, 20, &lx, &ly) && lx == 25 && ly == 20);
    CHECK(world_place(&w, BLOCK_LIQUID_CONTAINER, 26, 20, 0) == BUILD_OK);
    run(60 * 5);
    CHECK(liquid_at(26, 20, &amount) == LIQUID_WATER && amount > 10 * LIQ_UNIT);
    printf("  por el puente en 5 s: %d de agua\n", amount / LIQ_UNIT);
}

static void test_liquid_crafting(void) {
    printf("liquidos: fundidor -> separador, mezcladora de criofluido, generador de vapor\n");
    flat_world();
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 1000;
    /* scrap -> melter -> slag -> separator -> core */
    CHECK(world_place(&w, BLOCK_MELTER, 14, 10, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_SEPARATOR, 15, 10, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_CONVEYOR, 12, 11, 2) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_CONVEYOR, 13, 11, 2) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_CONVEYOR, 15, 12, 2) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_CONVEYOR, 14, 12, 1) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_CONVEYOR, 14, 11, 2) == BUILD_OK);
    power_column(17, 8);
    world_tile(&w, 14, 10)->slot_item[0] = 10;
    uint32_t before[ITEM_COUNT];
    memcpy(before, w.core_items, sizeof(before));
    for (int s = 0; s < 30; s++) {
        Tile *m = world_tile(&w, 14, 10);
        if (m->slot_item[0] < 5) m->slot_item[0] = 10;
        run(60);
    }
    int got = 0;
    for (int i = 1; i < ITEM_COUNT; i++) if (w.core_items[i] > before[i]) got += (int)(w.core_items[i] - before[i]);
    printf("  separador en 30 s: %d items (cobre %u, plomo %u, grafito %u, titanio %u)\n", got,
           (unsigned)(w.core_items[ITEM_COPPER] - before[ITEM_COPPER]), (unsigned)(w.core_items[ITEM_LEAD] - before[ITEM_LEAD]),
           (unsigned)(w.core_items[ITEM_GRAPHITE] - before[ITEM_GRAPHITE]), (unsigned)(w.core_items[ITEM_TITANIUM] - before[ITEM_TITANIUM]));
    CHECK(got >= 30 && got <= 55);   /* 35 ticks each: ~51 at most */
    CHECK(world_tech_unlocked(&w, TECH_LIQUID + LIQUID_SLAG));

    /* cryofluid mixer: water + titanium + power -> cryofluid */
    flat_world();
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 5000;
    CHECK(world_place(&w, BLOCK_CRYOFLUID_MIXER, 14, 14, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_LIQUID_TANK, 16, 14, 0) == BUILD_OK);
    power_column(12, 14);
    Tile *mx = world_tile(&w, 14, 14);
    mx->slot_item[0] = 10;
    for (int s = 0; s < 10; s++) {
        mx->liquid = LIQUID_WATER;
        mx->liquid_amount = 36 * LIQ_UNIT;
        run(60);
    }
    int amount;
    CHECK(liquid_at(16, 14, &amount) == LIQUID_CRYOFLUID);
    printf("  criofluido en 10 s: %d (12/s)\n", amount / LIQ_UNIT);
    CHECK(amount >= 100 * LIQ_UNIT && amount <= 121 * LIQ_UNIT);
    printf("  titanio restante %d\n", mx->slot_item[0]);
    CHECK(mx->slot_item[0] >= 5 && mx->slot_item[0] <= 6);   /* one titanium every 2 s */

    /* steam generator: power only with water */
    flat_world();
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 5000;
    CHECK(world_place(&w, BLOCK_STEAM_GENERATOR, 14, 14, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_BATTERY, 16, 14, 0) == BUILD_OK);
    Tile *sg = world_tile(&w, 14, 14);
    sg->progress = 5;
    sg->item = ITEM_COAL;
    run(60);
    CHECK(!world_tile(&w, 16, 14)->timer);
    sg->liquid = LIQUID_WATER;
    sg->liquid_amount = 60 * LIQ_UNIT;
    run(60);
    CHECK(world_tile(&w, 16, 14)->timer > 0);
    printf("  generador de vapor: bateria %d tras 1 s\n", world_tile(&w, 16, 14)->timer);
}

static void test_reactor_and_wave(void) {
    printf("reactor de torio, torretas de liquido, agua profunda\n");
    flat_world();
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 5000;
    CHECK(world_place(&w, BLOCK_THORIUM_REACTOR, 50, 50, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_THORIUM_REACTOR, 25, 30, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_BATTERY, 28, 30, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_WALL_COPPER, 55, 50, 0) == BUILD_OK);
    Tile *a = world_tile(&w, 50, 50), *b = world_tile(&w, 25, 30);
    a->progress = 30;
    b->progress = 30;
    int boom = -1;
    for (int s = 0; s < 20; s++) {
        b->liquid = LIQUID_CRYOFLUID;
        b->liquid_amount = 30 * LIQ_UNIT;
        run(60);
        if (boom < 0 && a->block != BLOCK_THORIUM_REACTOR) boom = s + 1;
    }
    printf("  sin criofluido explota a los %d s; con criofluido calor %d%%, torio %d\n", boom,
           world_reactor_heat(&w, 25, 30), b->progress);
    CHECK(boom >= 2 && boom <= 5);
    CHECK(world_tile(&w, 55, 50)->block == BLOCK_AIR);   /* the wall went with it */
    CHECK(b->block == BLOCK_THORIUM_REACTOR && world_reactor_heat(&w, 25, 30) < 10 && !w.game_over);
    CHECK(b->progress >= 25 && b->progress < 30);
    CHECK(world_tile(&w, 28, 30)->timer > 0);

    /* wave: water pushes a dagger back */
    flat_world();
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 5000;
    CHECK(world_place(&w, BLOCK_WAVE, 30, 30, 0) == BUILD_OK);
    Tile *wv = world_tile(&w, 30, 30);
    wv->liquid = LIQUID_WATER;
    wv->liquid_amount = 10 * LIQ_UNIT;
    Unit *u = add_dagger(40, 31);
    int32_t x0 = u->x;
    for (int i = 0; i < 40; i++) { u->x = x0; u->y = 31 * SUB_PER_TILE + SUB_PER_TILE / 2; world_update(&w); }
    CHECK(wv->liquid_amount < 10 * LIQ_UNIT);
    printf("  wave: %d de agua usada en 40 ticks\n", 10 - wv->liquid_amount / LIQ_UNIT);

    /* ground units go round deep water; nothing is built on it */
    flat_world();
    set_floor(20, 5, 3, 40, FLOOR_DEEP_WATER);
    w.flow_dirty = 1;
    run(1);
    CHECK(w.flow[10 * WORLD_W + 21] == FLOW_IMPASSABLE);
    CHECK(world_floor_speed(&w, 21, 10) == 20 && world_floor_speed(&w, 5, 5) == 100);
}

/* combustion generators in a column at x, from y, kept burning */
static void generators(int x, int y, int n) {
    for (int i = 0; i < n; i++) world_place(&w, BLOCK_COMBUSTION_GENERATOR, x, y + i, 0);
}
static void feed_column(int x, int y, int n) {
    for (int i = 0; i < n; i++) accept_coal_ok(world_tile(&w, x, y + i));
}

static int alive_of(TeamId team, UnitTypeId type) { return world_unit_type_count(&w, team, type); }

static Unit *first_of(TeamId team, UnitTypeId type) {
    for (int i = 0; i < MAX_UNITS; i++)
        if (w.units[i].alive && w.units[i].team == team && w.units[i].type == type) return &w.units[i];
    return NULL;
}

static void test_unit_factory(void) {
    printf("fabrica terrestre -> dagger; reconstructor aditivo -> mace\n");
    flat_world();
    w.spawn_x = 55; w.spawn_y = 40;
    for (int i = 0; i < ITEM_COUNT; i++) w.core_items[i] = 5000;
    CHECK(world_place(&w, BLOCK_GROUND_FACTORY, 20, 20, 0) == BUILD_OK);
    generators(19, 18, 5);
    Tile *f = world_tile(&w, 20, 20);
    CHECK(world_factory_unit(&w, 21, 21) == UNIT_DAGGER);
    /* items come in by the ConsumeItems of the plans: silicon yes, copper no */
    CHECK(world_place(&w, BLOCK_CONVEYOR, 21, 23, 1) == BUILD_OK);
    Tile *belt = world_tile(&w, 21, 23);
    belt->item = ITEM_SILICON;
    belt->progress = PROGRESS_MAX;
    run(2);
    CHECK(f->slot_item[0] == 1 && belt->item == ITEM_NONE);
    belt->item = ITEM_COPPER;
    belt->progress = PROGRESS_MAX;
    run(2);
    CHECK(belt->item == ITEM_COPPER);
    world_remove(&w, 21, 23);
    f->slot_item[0] = f->slot_item[1] = 10;
    int t;
    for (t = 0; t < 60 * 20 && !alive_of(TEAM_SHARDED, UNIT_DAGGER); t++) { feed_column(19, 18, 5); run(1); }
    printf("  dagger en %d.%d s\n", t / 60, t % 60 * 10 / 60);
    CHECK(alive_of(TEAM_SHARDED, UNIT_DAGGER) == 1 && t >= 60 * 15 && t < 60 * 16);
    CHECK(f->slot_item[0] == 0 && f->slot_item[1] == 0);
    Unit *d = first_of(TEAM_SHARDED, UNIT_DAGGER);
    CHECK(d && d->x > 23 * SUB_PER_TILE);   /* out by the front (rot 0: right) */
    /* the plan can be changed */
    CHECK(world_factory_next_plan(&w, 22, 22) == UNIT_CRAWLER && world_factory_next_plan(&w, 20, 20) == UNIT_NOVA);
    CHECK(world_factory_next_plan(&w, 20, 20) == UNIT_DAGGER);

    /* a reconstructor in front takes the next dagger and makes a mace */
    for (int i = 0; i < MAX_UNITS; i++) if (w.units[i].team == TEAM_SHARDED && i != PLAYER_UNIT) w.units[i].alive = 0;
    CHECK(world_place(&w, BLOCK_ADDITIVE_RECONSTRUCTOR, 23, 20, 0) == BUILD_OK);
    f->slot_item[0] = f->slot_item[1] = 10;
    Tile *r = world_tile(&w, 23, 20);
    r->slot_item[0] = r->slot_item[1] = 40;
    for (t = 0; t < 60 * 40 && !alive_of(TEAM_SHARDED, UNIT_MACE); t++) { feed_column(19, 18, 5); run(1); }
    printf("  mace en %d s\n", t / 60);
    CHECK(alive_of(TEAM_SHARDED, UNIT_MACE) == 1 && !alive_of(TEAM_SHARDED, UNIT_DAGGER));
    CHECK(r->slot_item[0] == 0 && r->slot_item[1] == 0 && r->progress == 0);
    Unit *m = first_of(TEAM_SHARDED, UNIT_MACE);
    CHECK(m && m->x > 26 * SUB_PER_TILE);

    /* without power nothing is made */
    flat_world();
    for (int i = 0; i < ITEM_COUNT; i++) w.core_items[i] = 5000;
    world_place(&w, BLOCK_AIR_FACTORY, 20, 20, 1);
    f = world_tile(&w, 20, 20);
    f->slot_item[0] = 60;
    run(60 * 20);
    CHECK(!alive_of(TEAM_SHARDED, UNIT_FLARE) && world_factory_progress(&w, 20, 20) == 0);
    /* with power: a flare, out by the top (rot 1) */
    generators(19, 20, 2);
    for (t = 0; t < 60 * 20 && !alive_of(TEAM_SHARDED, UNIT_FLARE); t++) { feed_column(19, 20, 2); run(1); }
    Unit *fl = first_of(TEAM_SHARDED, UNIT_FLARE);
    CHECK(fl && fl->y < 20 * SUB_PER_TILE);

    /* the unit cap: no more than UNIT_CAP of a type */
    for (int i = 0; i < UNIT_CAP; i++) combat_spawn_unit(&w, UNIT_FLARE, 30 * SUB_PER_TILE, 30 * SUB_PER_TILE, 0);
    CHECK(alive_of(TEAM_SHARDED, UNIT_FLARE) == UNIT_CAP);
    CHECK(!combat_can_create(&w, UNIT_FLARE) && combat_can_create(&w, UNIT_MONO));
}

static void test_armor(void) {
    printf("blindaje (Damage.applyArmor)\n");
    flat_world();
    Unit *m = add_unit(UNIT_MACE, 40, 40);
    world_explosion(&w, m->x, m->y, WU(10), 20);
    CHECK(m->health == 550 - 16);
    world_explosion(&w, m->x, m->y, WU(10), 5);    /* at least a tenth goes through */
    CHECK(m->health == 550 - 16 - 1);
}

static void test_own_units(void) {
    printf("unidades propias: van hacia el spawn y paran fuera de la zona de caida\n");
    flat_world();
    w.spawn_x = 50; w.spawn_y = 40;
    world_tile(&w, 50, 40)->block = BLOCK_SPAWN;
    CHECK(combat_spawn_unit(&w, UNIT_DAGGER, 14 * SUB_PER_TILE, 10 * SUB_PER_TILE, 0));
    CHECK(combat_spawn_unit(&w, UNIT_ATRAX, 14 * SUB_PER_TILE, 12 * SUB_PER_TILE, 0));
    CHECK(combat_spawn_unit(&w, UNIT_FLARE, 14 * SUB_PER_TILE, 14 * SUB_PER_TILE, 0));
    run(60 * 90);
    int32_t sx = 50 * SUB_PER_TILE + 128, sy = 40 * SUB_PER_TILE + 128;
    UnitTypeId types[3] = { UNIT_DAGGER, UNIT_ATRAX, UNIT_FLARE };
    for (int k = 0; k < 3; k++) {
        Unit *u = first_of(TEAM_SHARDED, types[k]);
        CHECK(u != NULL);
        if (!u) continue;
        int32_t dx = u->x - sx, dy = u->y - sy;
        int32_t d = isqrt((uint32_t)(dx * dx + dy * dy));
        printf("  %-8s a %d tiles del spawn\n", unit_label(types[k]), (int)(d / SUB_PER_TILE));
        CHECK(d > DROP_ZONE_RADIUS && d < DROP_ZONE_STOP + WU(40));
    }
    /* a wave kills ours inside the drop zone */
    CHECK(combat_spawn_unit(&w, UNIT_DAGGER, sx + SUB_PER_TILE * 2, sy, 0));
    int before = world_unit_count(&w, TEAM_SHARDED);
    world_next_wave(&w);
    CHECK(world_unit_count(&w, TEAM_SHARDED) == before - 1);
    /* and they fight the wave */
    int crux = world_unit_count(&w, TEAM_CRUX);
    run(60 * 30);
    CHECK(crux > 0 && world_unit_count(&w, TEAM_CRUX) < crux);
}

static void test_support_units(void) {
    printf("mono mina, poly reconstruye, mega repara\n");
    flat_world();
    set_ore(30, 30, 2, ORE_COPPER);
    CHECK(combat_spawn_unit(&w, UNIT_MONO, 12 * SUB_PER_TILE, 12 * SUB_PER_TILE, 0));
    uint32_t copper = w.core_items[ITEM_COPPER];
    run(60 * 40);
    printf("  cobre del mono en 40 s: %u\n", (unsigned)(w.core_items[ITEM_COPPER] - copper));
    CHECK(w.core_items[ITEM_COPPER] >= copper + 30);

    flat_world();
    w.core_items[ITEM_COPPER] = 1000;
    w.core_items[ITEM_TITANIUM] = 1000;
    CHECK(world_place(&w, BLOCK_WALL_COPPER, 20, 14, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_CONVEYOR, 21, 14, 1) == BUILD_OK);
    world_damage_building(&w, 20, 14, 10000);
    world_damage_building(&w, 21, 14, 10000);
    CHECK(world_tile(&w, 20, 14)->block == BLOCK_AIR && w.rebuild_count == 2);
    CHECK(w.rebuild[1].block == BLOCK_CONVEYOR && w.rebuild[1].rot == 1);
    CHECK(combat_spawn_unit(&w, UNIT_POLY, 12 * SUB_PER_TILE, 12 * SUB_PER_TILE, 0));
    run(60 * 20);
    CHECK(world_tile(&w, 20, 14)->block == BLOCK_WALL_COPPER && world_tile(&w, 21, 14)->block == BLOCK_CONVEYOR);
    CHECK(world_tile(&w, 21, 14)->rot == 1 && w.rebuild_count == 0);

    Tile *wall = world_tile(&w, 20, 14);
    wall->health = 20;
    CHECK(combat_spawn_unit(&w, UNIT_MEGA, 12 * SUB_PER_TILE, 12 * SUB_PER_TILE, 0));
    run(60 * 15);
    printf("  muro reparado: %d / %d\n", wall->health, block_defs[BLOCK_WALL_COPPER].health);
    CHECK(wall->health == block_defs[BLOCK_WALL_COPPER].health);
}

static void test_construction(void) {
    printf("construccion: planes, obras, pago gradual, desmontaje\n");
    flat_world();
    w.core_items[ITEM_COPPER] = 200;
    add_player(14, 14);
    /* a plan is not a building: nothing there, nothing paid yet */
    CHECK(world_plan_build(&w, BLOCK_DUO, 15, 15, 0, 0) == BUILD_OK);
    CHECK(world_tile(&w, 15, 15)->block == BLOCK_AIR && w.plan_count == 1 && world_plan_at(&w, 15, 15) == 0);
    CHECK(world_can_plan(&w, BLOCK_DUO, 15, 15) == BUILD_OK);            /* the same place: replaced */
    CHECK(world_can_plan(&w, BLOCK_GRAPHITE_PRESS, 14, 14) == BUILD_OCCUPIED);   /* over the plan */
    /* Duo: 35 copper -> buildTime 17.5 ticks; the alpha (buildSpeed 0.5): 35 ticks */
    run(20);
    int block, pct, breaking;
    CHECK(world_construct_info(&w, 15, 15, &block, &pct, &breaking) && block == BLOCK_DUO && !breaking);
    printf("  Duo en 20 ticks: %d%%, cobre %u\n", pct, (unsigned)w.core_items[ITEM_COPPER]);
    CHECK(pct >= 50 && pct <= 62 && w.core_items[ITEM_COPPER] < 185 && w.core_items[ITEM_COPPER] > 165);
    run(17);
    CHECK(world_tile(&w, 15, 15)->block == BLOCK_DUO && w.core_items[ITEM_COPPER] == 165 && w.plan_count == 0);
    CHECK(world_tile(&w, 15, 15)->health == block_defs[BLOCK_DUO].health);

    /* a copper wall: buildCostMultiplier 6 -> 36 ticks */
    CHECK(world_plan_build(&w, BLOCK_WALL_COPPER, 16, 15, 0, 0) == BUILD_OK);
    run(35);
    CHECK(world_tile(&w, 16, 15)->block == BLOCK_CONSTRUCT1);
    run(3);
    CHECK(world_tile(&w, 16, 15)->block == BLOCK_WALL_COPPER && w.core_items[ITEM_COPPER] == 159);

    /* taking the Duo down: a plan; then a site that goes back, half the
     * items back (rounded): 18 copper */
    CHECK(world_plan_remove(&w, 15, 15) == BUILD_OK);
    CHECK(world_tile(&w, 15, 15)->block == BLOCK_DUO && (w.plans[0].flags & PLAN_BREAKING));
    run(2);
    CHECK(world_construct_info(&w, 15, 15, &block, &pct, &breaking) && breaking && pct >= 90);
    run(40);
    CHECK(world_tile(&w, 15, 15)->block == BLOCK_AIR && w.core_items[ITEM_COPPER] == 159 + 18 && w.plan_count == 0);
    CHECK(world_plan_remove(&w, 10, 10) == BUILD_PROTECTED);

    /* B on a plan takes it out of the queue */
    CHECK(world_plan_build(&w, BLOCK_DUO, 50, 50, 0, 0) == BUILD_OK);
    CHECK(world_plan_remove(&w, 50, 50) == BUILD_OK && w.plan_count == 0);

    /* no items: it stays a plan (BuildPlan.stuck), and is begun when they come */
    w.core_items[ITEM_COPPER] = 0;
    CHECK(world_can_place(&w, BLOCK_DUO, 15, 15) == BUILD_NO_RESOURCES);
    CHECK(world_can_plan(&w, BLOCK_DUO, 15, 15) == BUILD_OK);
    CHECK(world_plan_build(&w, BLOCK_DUO, 15, 15, 0, 0) == BUILD_OK);
    run(100);
    CHECK(world_tile(&w, 15, 15)->block == BLOCK_AIR && (w.plans[0].flags & PLAN_STUCK));
    w.core_items[ITEM_COPPER] = 100;
    run(40);
    CHECK(world_tile(&w, 15, 15)->block == BLOCK_DUO && w.core_items[ITEM_COPPER] == 65);

    /* taken down halfway built: the work goes back, half of what was paid returns */
    CHECK(world_plan_build(&w, BLOCK_DUO, 17, 15, 0, 0) == BUILD_OK);
    run(18);
    int paid = 65 - (int)w.core_items[ITEM_COPPER];
    CHECK(paid > 10 && paid < 25);
    CHECK(world_plan_remove(&w, 17, 15) == BUILD_OK);
    run(40);
    CHECK(world_tile(&w, 17, 15)->block == BLOCK_AIR);
    printf("  Duo desmontado a medias: pago %d, devuelve %d\n", paid, (int)w.core_items[ITEM_COPPER] - (65 - paid));
    CHECK((int)w.core_items[ITEM_COPPER] == 65 - paid + (paid + 1) / 2);

    /* a plan out of the ship's range waits (still a plan); a nearer one,
     * placed later, goes first */
    w.core_items[ITEM_COPPER] = 500;
    w.core_items[ITEM_LEAD] = 500;
    CHECK(world_plan_build(&w, BLOCK_CONVEYOR, 55, 55, 0, 0) == BUILD_OK);
    CHECK(world_plan_build(&w, BLOCK_SORTER, 14, 17, 0, ITEM_LEAD) == BUILD_OK);
    run(30);
    CHECK(world_tile(&w, 14, 17)->block == BLOCK_SORTER && world_tile(&w, 14, 17)->aux == ITEM_LEAD);
    CHECK(world_tile(&w, 55, 55)->block == BLOCK_AIR && w.plan_count == 1);
    world_player_goal(&w, 52, 52);
    run(60 * 4);
    CHECK(world_tile(&w, 55, 55)->block == BLOCK_CONVEYOR && w.plan_count == 0);

    /* a rotation plan turns what is there */
    CHECK(world_plan_build(&w, BLOCK_CONVEYOR, 55, 55, 1, 0) == BUILD_OK);
    run(2);
    CHECK(world_tile(&w, 55, 55)->rot == 1 && w.plan_count == 0);

    /* the enemy destroys a site: the plan is still there, the ship begins it again */
    world_player_goal(&w, 14, 14);
    run(60 * 3);
    CHECK(world_plan_build(&w, BLOCK_DUO, 18, 18, 0, 0) == BUILD_OK);
    run(10);
    CHECK(world_tile(&w, 18, 18)->block == BLOCK_CONSTRUCT1);
    world_damage_building(&w, 18, 18, 100);
    CHECK(world_tile(&w, 18, 18)->block == BLOCK_AIR && w.plan_count == 1 && w.rebuild_count == 1);
    run(40);
    CHECK(world_tile(&w, 18, 18)->block == BLOCK_DUO);
    w.rebuild_count = 0;

    /* a damaged site makes a damaged block: the health fraction stays */
    CHECK(world_plan_build(&w, BLOCK_WALL_COPPER, 15, 16, 0, 0) == BUILD_OK);
    run(2);
    world_tile(&w, 15, 16)->health = 5;
    run(40);
    CHECK(world_tile(&w, 15, 16)->block == BLOCK_WALL_COPPER &&
          world_tile(&w, 15, 16)->health == block_defs[BLOCK_WALL_COPPER].health / 2);

    /* a site left without a plan stays; the same block there takes it up again */
    CHECK(world_plan_build(&w, BLOCK_GRAPHITE_PRESS, 18, 15, 0, 0) == BUILD_OK);
    run(40);
    CHECK(world_construct_info(&w, 19, 16, &block, &pct, 0) && block == BLOCK_GRAPHITE_PRESS && pct > 10);
    CHECK(world_tile(&w, 19, 16)->part == 3);
    int was = pct;
    w.plan_count = 0;
    run(60);
    CHECK(world_construct_info(&w, 18, 15, 0, &pct, 0) && pct == was);
    CHECK(world_can_plan(&w, BLOCK_CONVEYOR, 19, 16) == BUILD_OCCUPIED);
    CHECK(world_plan_build(&w, BLOCK_GRAPHITE_PRESS, 18, 15, 0, 0) == BUILD_OK);
    run(60 * 3);
    CHECK(world_tile(&w, 18, 15)->block == BLOCK_GRAPHITE_PRESS);

    /* a poly helps the ship (BuilderAI): 0.5 + 0.4 */
    w.core_items[ITEM_COPPER] = 500;
    CHECK(combat_spawn_unit(&w, UNIT_POLY, 14 * SUB_PER_TILE, 14 * SUB_PER_TILE, 0));
    CHECK(world_plan_build(&w, BLOCK_DUO, 13, 17, 0, 0) == BUILD_OK);
    run(22);
    CHECK(world_tile(&w, 13, 17)->block == BLOCK_DUO);

    /* the poly builds again what the enemy destroyed (RebuildAI) */
    world_damage_building(&w, 13, 17, 10000);
    CHECK(w.rebuild_count == 1);
    w.units[PLAYER_UNIT].alive = 0;
    w.respawn_timer = 0xffff;
    run(60 * 5);
    CHECK(world_tile(&w, 13, 17)->block == BLOCK_DUO && w.rebuild_count == 0);
}

/* naval factory over a lake: the risso it makes stays on the water */
static void test_naval(void) {
    printf("fabrica naval -> risso, que solo navega por el agua\n");
    flat_world();
    for (int y = 12; y < 32; y++)
        for (int x = 23; x < 60; x++) world_tile(&w, x, y)->floor = x < 25 ? FLOOR_SHALLOW_WATER : FLOOR_DEEP_WATER;
    w.spawn_x = 56; w.spawn_y = 28;
    for (int i = 0; i < ITEM_COUNT; i++) w.core_items[i] = 5000;
    CHECK(world_place(&w, BLOCK_GROUND_FACTORY, 30, 20, 0) == BUILD_DEEP);
    CHECK(world_place(&w, BLOCK_NAVAL_FACTORY, 23, 20, 0) == BUILD_OK);   /* on shallow and deep water */
    generators(22, 18, 5);
    Tile *f = world_tile(&w, 23, 20);
    CHECK(world_factory_unit(&w, 24, 21) == UNIT_RISSO);
    f->slot_item[0] = 20; f->slot_item[1] = 35;
    int t;
    for (t = 0; t < 60 * 60 && !alive_of(TEAM_SHARDED, UNIT_RISSO); t++) { feed_column(22, 18, 5); run(1); }
    printf("  risso en %d s\n", t / 60);
    CHECK(alive_of(TEAM_SHARDED, UNIT_RISSO) == 1);
    Unit *r = first_of(TEAM_SHARDED, UNIT_RISSO);
    int32_t x0 = r ? r->x : 0, dry = 0;
    for (t = 0; t < 60 * 20 && r; t++) {
        run(1);
        Tile *under = world_tile(&w, r->x / SUB_PER_TILE, r->y / SUB_PER_TILE);
        if (!under || !floor_defs[under->floor].liquid) dry++;
    }
    CHECK(r && r->x > x0 + 8 * SUB_PER_TILE && !dry);
    /* a lake with no way to the spawn: it stays on the water */
    w.spawn_x = 5; w.spawn_y = 40;
    w.flow_dirty = 1;
    for (t = 0; t < 60 * 10 && r; t++) {
        run(1);
        if (!floor_defs[world_tile(&w, r->x / SUB_PER_TILE, r->y / SUB_PER_TILE)->floor].liquid) dry++;
    }
    CHECK(!dry);
    CHECK(world_factory_next_plan(&w, 23, 20) == UNIT_RETUSA);
}

static void test_payload_and_pads(void) {
    printf("cinta y enrutador de carga, lanzadera, aterrizaje y acelerador\n");
    flat_world();
    w.spawn_x = 55; w.spawn_y = 40;
    for (int i = 0; i < ITEM_COUNT; i++) w.core_items[i] = 5000;
    /* factory -> conveyor -> router (walls above and below) -> conveyor -> ground */
    CHECK(world_place(&w, BLOCK_GROUND_FACTORY, 30, 20, 0) == BUILD_OK);
    generators(29, 18, 5);
    CHECK(world_place(&w, BLOCK_PAYLOAD_CONVEYOR, 33, 20, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_PAYLOAD_ROUTER, 36, 20, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_WALL_COPPER, 37, 19, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_WALL_COPPER, 37, 23, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_PAYLOAD_CONVEYOR, 39, 20, 0) == BUILD_OK);
    world_tile(&w, 30, 20)->slot_item[0] = world_tile(&w, 30, 20)->slot_item[1] = 10;
    int t, on_belt = 0, on_router = 0, moved = 0;
    for (t = 0; t < 60 * 30 && !alive_of(TEAM_SHARDED, UNIT_DAGGER); t++) {
        feed_column(29, 18, 5);
        run(1);
        int32_t px, py, px2, py2;
        if (world_payload(&w, 33, 20, &px, &py, 0) == UNIT_DAGGER) {
            on_belt = 1;
            run(1);
            t++;
            if (world_payload(&w, 33, 20, &px2, &py2, 0) == UNIT_DAGGER && px2 > px && py2 == py) moved = 1;
        }
        if (world_payload(&w, 36, 20, &px, &py, 0) == UNIT_DAGGER) on_router = 1;
    }
    Unit *d = first_of(TEAM_SHARDED, UNIT_DAGGER);
    printf("  dagger por la cinta en %d s, x = %d\n", t / 60, d ? (int)(d->x / SUB_PER_TILE) : -1);
    CHECK(on_belt && moved && on_router && d && d->x > 41 * SUB_PER_TILE);
    /* a conveyor facing the factory takes nothing: the unit goes on the ground */
    flat_world();
    for (int i = 0; i < ITEM_COUNT; i++) w.core_items[i] = 5000;
    CHECK(world_place(&w, BLOCK_GROUND_FACTORY, 30, 20, 0) == BUILD_OK);
    generators(29, 18, 5);
    CHECK(world_place(&w, BLOCK_PAYLOAD_CONVEYOR, 33, 20, 2) == BUILD_OK);
    world_tile(&w, 30, 20)->slot_item[0] = world_tile(&w, 30, 20)->slot_item[1] = 10;
    for (t = 0; t < 60 * 20 && !alive_of(TEAM_SHARDED, UNIT_DAGGER); t++) { feed_column(29, 18, 5); run(1); }
    CHECK(alive_of(TEAM_SHARDED, UNIT_DAGGER) == 1 && !world_tile(&w, 33, 20)->aux);

    /* launch pad: 100 copper, oil and power; to a captured sector */
    flat_world();
    for (int i = 0; i < ITEM_COUNT; i++) w.core_items[i] = 20000;
    w.sector.id = SECTOR_GROUND_ZERO + 1;
    CHECK(world_launch_next_dest(&w) == 0);   /* nothing captured */
    w.sector.done = 1u << SECTOR_FROZEN_FOREST;
    CHECK(world_launch_next_dest(&w) == SECTOR_FROZEN_FOREST + 1);
    CHECK(world_place(&w, BLOCK_ADVANCED_LAUNCH_PAD, 30, 30, 0) == BUILD_OK);
    generators(29, 30, 4);
    Tile *pad = world_tile(&w, 30, 30);
    CHECK(world_place(&w, BLOCK_CONVEYOR, 31, 34, 1) == BUILD_OK);
    Tile *belt = world_tile(&w, 31, 34);
    belt->item = ITEM_COPPER;
    belt->progress = PROGRESS_MAX;
    run(2);
    CHECK(pad->item == ITEM_COPPER && pad->timer == 1);
    belt->item = ITEM_LEAD;   /* one kind at a time */
    belt->progress = PROGRESS_MAX;
    run(2);
    CHECK(belt->item == ITEM_LEAD && pad->timer == 1);
    world_remove(&w, 31, 34);
    pad->timer = LAUNCH_CAPACITY;
    pad->liquid = LIQUID_OIL;
    pad->liquid_amount = 90 * LIQ_UNIT;
    for (t = 0; t < LAUNCH_TIME * 2 && pad->timer; t++) { feed_column(29, 30, 4); pad->liquid_amount = 90 * LIQ_UNIT; run(1); }
    printf("  lanzamiento en %d s\n", t / 60);
    CHECK(!pad->timer && w.exports[ITEM_COPPER] == LAUNCH_CAPACITY && t >= LAUNCH_TIME - 2);
    Campaign c;
    campaign_init(&c);
    campaign_store(&c, &w);
    CHECK(c.imports[SECTOR_FROZEN_FOREST][ITEM_COPPER] == LAUNCH_CAPACITY && !w.exports[ITEM_COPPER]);

    /* the landing pad in the other sector */
    flat_world();
    for (int i = 0; i < ITEM_COUNT; i++) w.core_items[i] = 20000;
    w.sector.id = SECTOR_FROZEN_FOREST + 1;
    campaign_apply(&c, &w);
    CHECK(w.imports[ITEM_COPPER] == LAUNCH_CAPACITY);
    CHECK(world_place(&w, BLOCK_LANDING_PAD, 30, 30, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_CONTAINER, 34, 30, 0) == BUILD_OK);
    world_configure(&w, 31, 31, ITEM_COPPER);
    Tile *land = world_tile(&w, 30, 30);
    CHECK(land->aux == ITEM_COPPER);
    run(10);
    CHECK(land->progress == LANDING_IDLE);   /* no water */
    land->liquid = LIQUID_WATER;
    land->liquid_amount = LANDING_WATER * LIQ_UNIT;
    for (t = 0; t < 60 * 10 && world_storage_items(&w, 34, 30) < LAUNCH_CAPACITY; t++) run(1);
    printf("  %d de cobre aterrizan en %d s\n", world_storage_items(&w, 34, 30), t / 60);
    CHECK(world_storage_items(&w, 34, 30) == LAUNCH_CAPACITY && !w.imports[ITEM_COPPER] && !land->liquid_amount);
    campaign_store(&c, &w);
    CHECK(!c.imports[SECTOR_FROZEN_FOREST][ITEM_COPPER]);

    /* the accelerator: a nucleus' items, then the charge */
    flat_world();
    for (int i = 0; i < ITEM_COUNT; i++) w.core_items[i] = 20000;
    CHECK(world_place(&w, BLOCK_INTERPLANETARY_ACCELERATOR, 30, 30, 0) == BUILD_OK);
    generators(29, 30, 7);
    Tile *a = world_tile(&w, 30, 30);
    int need;
    ItemId item;
    CHECK(world_accel_items(&w, 33, 33, 0, &need, &item) == 0 && item == ITEM_COPPER && need == 8000);
    CHECK(world_place(&w, BLOCK_CONVEYOR, 31, 37, 1) == BUILD_OK);
    belt = world_tile(&w, 31, 37);
    belt->item = ITEM_COPPER;
    belt->progress = PROGRESS_MAX;
    run(2);
    CHECK(world_accel_items(&w, 30, 30, 0, 0, 0) == 1);
    for (int s = 0; s < 4; s++)
        if (world_accel_items(&w, 30, 30, s, &need, 0) >= 0) { a->slot_item[s] = (uint8_t)(need / 100); a->slot_time[s] = 0; }
    a->progress = 98;
    for (t = 0; t < 60 * 60 && !w.accel_done; t++) { feed_column(29, 30, 7); run(1); }
    printf("  acelerador cargado en %d s\n", t / 60);
    CHECK(w.accel_done && a->aux && world_accel_items(&w, 30, 30, 0, 0, 0) == 0);
}

/* an instruction from its words (the keyword, if any, in sub) */
static void instr(LogicProc *p, int op, int sub, const char *const *args) {
    LogicInstr *in = &p->code[p->count++];
    in->op = (uint8_t)op;
    in->sub = (uint8_t)sub;
    for (int i = 0; i < 6; i++) in->a[i] = (uint8_t)(args[i] ? logic_name(p, args[i]) : 0);
}
#define I(p, op, sub, ...) instr(p, op, sub, (const char *const[6]){ __VA_ARGS__ })

/* the editor, driven like the DS does: touches on its text cells */
static LogicView lv;
static void lv_tap(int col, int row) { logicview_input(&lv, &w, LV_KEY_TOUCH, col, row); }
static void lv_type(const char *s) {
    static const char *const rows[4] = { "1234567890", "qwertyuiop", "asdfghjkl\"", "zxcvbnm.-@" };
    for (; *s; s++)
        for (int r = 0; r < 4; r++) {
            const char *k = strchr(rows[r], *s);
            if (k) { lv_tap(1 + (int)(k - rows[r]) * 3 + 1, 11 + r * 2); break; }
        }
}

static void test_logicview(void) {
    printf("editor de logica: instrucciones, teclado y saltos\n");
    flat_world();
    for (int i = 0; i < ITEM_COUNT; i++) w.core_items[i] = 5000;
    CHECK(world_place(&w, BLOCK_MICRO_PROCESSOR, 30, 30, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_MESSAGE, 32, 30, 0) == BUILD_OK);
    run(600);
    CHECK(logicview_open(&lv, &w, 30, 30) && lv.mode == LV_LIST);
    lv_tap(5, 1);                       /* "(nueva instruccion)" */
    CHECK(lv.mode == LV_PICK_OP);
    lv_tap(1 + (LOP_PRINT % 2) * 16, 2 + LOP_PRINT / 2);   /* print: 2 columns of 16 */
    CHECK(lv.mode == LV_INSTR && lv.field == 2);
    lv_tap(1, 4);                       /* its argument, already chosen */
    CHECK(lv.mode == LV_KEYBOARD);
    lv_type("\"hola\"");
    logicview_input(&lv, &w, LV_KEY_START, 0, 0);
    CHECK(lv.mode == LV_INSTR);
    logicview_input(&lv, &w, LV_KEY_B, 0, 0);
    logicview_input(&lv, &w, LV_KEY_X, 0, 0);   /* a new one after it */
    CHECK(lv.mode == LV_PICK_OP && lv.sel == 1);
    lv_tap(1 + (LOP_PRINTFLUSH % 2) * 16, 2 + LOP_PRINTFLUSH / 2);
    logicview_input(&lv, &w, LV_KEY_A, 0, 0);
    lv_type("message1");
    logicview_input(&lv, &w, LV_KEY_START, 0, 0);
    logicview_input(&lv, &w, LV_KEY_B, 0, 0);
    /* a jump to 1, then a new instruction before it moves the target */
    logicview_input(&lv, &w, LV_KEY_X, 0, 0);
    lv_tap(1 + (LOP_JUMP % 2) * 16, 2 + LOP_JUMP / 2);
    CHECK(lv.mode == LV_INSTR && lv.field == 1);
    logicview_input(&lv, &w, LV_KEY_DOWN, 0, 0);
    logicview_input(&lv, &w, LV_KEY_A, 0, 0);
    lv_type("1");
    logicview_input(&lv, &w, LV_KEY_START, 0, 0);
    logicview_input(&lv, &w, LV_KEY_B, 0, 0);
    LogicProc *p = world_logic_proc(&w, 30, 30, 0);
    char text[48];
    logic_instr_text(p, 2, text, sizeof(text));
    CHECK(!strcmp(text, "jump 1 always"));
    logicview_input(&lv, &w, LV_KEY_UP, 0, 0);
    logicview_input(&lv, &w, LV_KEY_UP, 0, 0);
    CHECK(lv.sel == 0);
    logicview_input(&lv, &w, LV_KEY_X, 0, 0);   /* a noop at 1 */
    logicview_input(&lv, &w, LV_KEY_B, 0, 0);
    logicview_input(&lv, &w, LV_KEY_B, 0, 0);
    CHECK(p->count == 4);
    logic_instr_text(p, 3, text, sizeof(text));
    CHECK(!strcmp(text, "jump 2 always"));
    lv.sel = 1;
    logicview_input(&lv, &w, LV_KEY_Y, 0, 0);   /* deleted again */
    logic_instr_text(p, 2, text, sizeof(text));
    CHECK(!strcmp(text, "jump 1 always"));
    /* back to the start: the message keeps "hola" */
    lv.sel = 2;
    logicview_input(&lv, &w, LV_KEY_A, 0, 0);
    logicview_input(&lv, &w, LV_KEY_DOWN, 0, 0);
    logicview_input(&lv, &w, LV_KEY_DOWN, 0, 0);
    logicview_input(&lv, &w, LV_KEY_A, 0, 0);
    CHECK(lv.mode == LV_KEYBOARD && !strcmp(lv.text, "1"));
    logicview_input(&lv, &w, LV_KEY_Y, 0, 0);
    lv_type("0");
    logicview_input(&lv, &w, LV_KEY_START, 0, 0);
    logicview_input(&lv, &w, LV_KEY_B, 0, 0);
    /* the screen */
    char scr[24][32];
    uint8_t col[24][32];
    logicview_draw(&lv, &w, scr, col);
    CHECK(!strncmp(scr[1] + 4, "print \"hola\"", 12) && !strncmp(scr[2] + 4, "printflush message1", 19));
    CHECK(logicview_input(&lv, &w, LV_KEY_B, 0, 0) == 0 && !lv.open);
    run(30);
    char *m = world_message(&w, 32, 30, 0);
    CHECK(m && !strcmp(m, "hola"));
    /* a message's own text */
    CHECK(logicview_open(&lv, &w, 32, 30) && lv.mode == LV_MESSAGE && !strcmp(lv.text, "hola"));
    logicview_input(&lv, &w, LV_KEY_Y, 0, 0);
    lv_type("9");
    lv_tap(28, 19);                               /* OK */
    CHECK(!lv.open && !strcmp(world_message(&w, 32, 30, 0), "hol9"));
}

static void test_logic(void) {
    printf("logica: procesador, memoria, mensaje, interruptor y pantalla\n");
    flat_world();
    for (int i = 0; i < ITEM_COUNT; i++) w.core_items[i] = 5000;
    CHECK(world_place(&w, BLOCK_MICRO_PROCESSOR, 30, 30, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_MESSAGE, 32, 30, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_MEMORY_CELL, 30, 32, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_SWITCH, 28, 30, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_LOGIC_DISPLAY, 33, 33, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_MESSAGE, 60, 60, 0) == BUILD_OK);   /* out of range */
    LogicProc *p = world_logic_proc(&w, 30, 30, 1);
    CHECK(p != NULL);
    /* count up in cell1[0]; print it; a square on the display while switch1 is on */
    I(p, LOP_READ, 0, "n", "cell1", "0");
    I(p, LOP_OP, LMATH_ADD, "n", "n", "1");
    I(p, LOP_WRITE, 0, "n", "cell1", "0");
    I(p, LOP_PRINT, 0, "\"cuenta \"");
    I(p, LOP_PRINT, 0, "n");
    I(p, LOP_PRINTFLUSH, 0, "message1");
    I(p, LOP_SENSOR, 0, "on", "switch1", "@enabled");
    I(p, LOP_JUMP, LCOND_EQUAL, "0", "on", "0");
    I(p, LOP_DRAW, LDRAW_CLEAR, "0", "0", "0");
    I(p, LOP_DRAW, LDRAW_COLOR, "255", "0", "0", "255");
    I(p, LOP_DRAW, LDRAW_RECT, "20", "20", "40", "40");
    I(p, LOP_DRAWFLUSH, 0, "display1");
    I(p, LOP_GETLINK, 0, "first", "0");
    I(p, LOP_OP, LMATH_SIN, "s", "90");
    I(p, LOP_PACKCOLOR, 0, "c", "1", "0.5", "0", "1");
    logic_code_changed(&w, p);
    run(30);   /* 2 instructions a tick */
    int cap;
    double *mem = world_memory(&w, 30, 32, 0, &cap);
    CHECK(mem && cap == 64 && mem[0] >= 3);
    char *msg = world_message(&w, 32, 30, 0);
    printf("  mensaje: \"%s\", celda %g\n", msg ? msg : "(nada)", mem ? mem[0] : -1);
    CHECK(msg && !strncmp(msg, "cuenta ", 7));
    CHECK(!world_message(&w, 60, 60, 0));
    CHECK(!logic_display_pixels(&w, 33, 33, 0, 0));   /* switch off: never drawn */
    CHECK(world_switch_toggle(&w, 28, 30) == 1);
    run(60);
    int res, ver;
    const uint8_t *px = logic_display_pixels(&w, 34, 34, &res, &ver);
    CHECK(px && res == 48);
    /* the rect 20..60 of 80 (y up): rows and columns 12..35 of 48 */
    if (px) CHECK(px[24 * res + 24] == 0xe0 && px[2 * res + 2] == 0 && px[24 * res + 40] == 0);
    int32_t links[8];
    CHECK(logic_links(&w, p, links, 8) == 4);
    LogicValue v = p->vals[logic_name(p, "s") - 1];
    CHECK(v.obj == 0 && v.num > 0.9999 && v.num < 1.0001);
    v = p->vals[logic_name(p, "c") - 1];
    CHECK(v.obj == 0 && (uint32_t)v.num == 0xff8000ffu);
    v = p->vals[logic_name(p, "first") - 1];
    CHECK(LOBJ_KIND(v.obj) == LOBJ_BUILDING);
    /* jump back with @counter, wait, end */
    p = world_logic_proc(&w, 30, 30, 0);
    p->count = 0;
    I(p, LOP_SET, 0, "x", "5");
    I(p, LOP_WAIT, 0, "0.5");
    I(p, LOP_SET, 0, "@counter", "0");
    logic_code_changed(&w, p);
    run(10);
    CHECK(p->pc == 2 && p->wait_until > w.tick);
    /* saved and loaded with the rest of the world */
    CHECK(save_write(&w, "test_logic.sav") == SAVE_OK);
    static World w2;
    CHECK(save_read(&w2, "test_logic.sav") == SAVE_OK);
    remove("test_logic.sav");
    LogicProc *p2 = world_logic_proc(&w2, 30, 30, 0);
    CHECK(p2 && p2->count == 3 && world_message(&w2, 32, 30, 0) && world_memory(&w2, 30, 32, 0, 0)[0] == mem[0]);
}

static void test_new_enemies(void) {
    printf("unidades nuevas de las oleadas atacan el nucleo\n");
    static const UnitTypeId types[] = { UNIT_MACE, UNIT_FORTRESS, UNIT_NOVA, UNIT_PULSAR, UNIT_QUASAR,
                                        UNIT_ATRAX, UNIT_SPIROCT, UNIT_HORIZON, UNIT_ZENITH };
    for (unsigned k = 0; k < sizeof(types) / sizeof(types[0]); k++) {
        flat_world();
        Unit *u = add_unit(types[k], 40, 10);
        int start = world_core_health(&w), t;
        for (t = 0; t < 60 * 60 && world_core_health(&w) == start; t++) world_update(&w);
        printf("  %-8s dana el nucleo a los %d s\n", unit_label(types[k]), t / 60);
        CHECK(u->alive && world_core_health(&w) < start);
    }
    /* they come in the waves of Waves.java */
    int seen[UNIT_TYPE_COUNT] = { 0 };
    for (int wave = 0; wave < 100; wave++)   /* quasars from wave 82 */
        for (int g = 0; g < spawn_group_count; g++)
            if (spawn_group_units(&spawn_groups[g], wave)) seen[spawn_groups[g].type] = 1;
    for (unsigned k = 0; k < sizeof(types) / sizeof(types[0]); k++) CHECK(seen[types[k]]);
    CHECK(!seen[UNIT_MONO] && !seen[UNIT_POLY] && !seen[UNIT_MEGA]);
}

static void test_thermal_and_scrap(void) {
    printf("generador termico, suelos calientes y muros de chatarra\n");
    /* the map has hot rocks away from the core, without ores or water */
    world_generate(&w, 1234);
    int hot = 0, magma = 0, bad = 0;
    for (int y = 0; y < WORLD_H; y++)
        for (int x = 0; x < WORLD_W; x++) {
            Tile *t = world_tile(&w, x, y);
            if (t->floor < FLOOR_BASALT) continue;
            hot += t->floor == FLOOR_HOTROCK;
            magma += t->floor == FLOOR_MAGMAROCK;
            int dx = x - w.core_x, dy = y - w.core_y;
            if (t->ore != ORE_NONE || dx * dx + dy * dy < 12 * 12) bad++;
        }
    printf("  mapa: %d de roca caliente, %d de magma\n", hot, magma);
    CHECK(hot > 0 && magma > 0 && !bad);

    /* only on heat; power = 1.8 x the heat of its four tiles */
    flat_world();
    give_all();
    CHECK(world_place(&w, BLOCK_THERMAL_GENERATOR, 30, 30, 0) == BUILD_NO_LIQUID);
    world_tile(&w, 30, 30)->floor = FLOOR_MAGMAROCK;
    world_tile(&w, 31, 30)->floor = FLOOR_MAGMAROCK;
    world_tile(&w, 30, 31)->floor = FLOOR_HOTROCK;
    world_tile(&w, 31, 31)->floor = FLOOR_BASALT;
    CHECK(world_place(&w, BLOCK_THERMAL_GENERATOR, 30, 30, 0) == BUILD_OK);
    CHECK(world_thermal_power(&w, 30, 30) == 180 * 200 / 100);
    CHECK(world_place(&w, BLOCK_BATTERY, 32, 30, 0) == BUILD_OK);
    run(223);   /* 360 per tick into 4000 x 100: 20% in 222 ticks */
    int charge = world_battery_percent(&w, 32, 30);
    printf("  bateria tras 223 ticks: %d%%\n", charge);
    CHECK(charge >= 19 && charge <= 20);

    /* scrap walls: scrap, 60 x 4 of health per tile, walls */
    w.core_items[ITEM_SCRAP] = 0;
    CHECK(world_place(&w, BLOCK_SCRAP_WALL, 20, 20, 0) == BUILD_NO_RESOURCES);
    w.core_items[ITEM_SCRAP] = 200;
    CHECK(world_place(&w, BLOCK_SCRAP_WALL_GIGANTIC, 20, 20, 0) == BUILD_OK);
    CHECK(w.core_items[ITEM_SCRAP] == 200 - 96 && world_tile(&w, 20, 20)->health == 3840);
    CHECK(block_is_wall(BLOCK_SCRAP_WALL) && block_is_wall(BLOCK_SCRAP_WALL_HUGE));
    CHECK(tech_tree[BLOCK_SCRAP_WALL].parent == BLOCK_WALL_COPPER_LARGE &&
          tech_tree[BLOCK_DIFFERENTIAL_GENERATOR].parent == BLOCK_THERMAL_GENERATOR);
}

static void test_tier4(void) {
    printf("reconstructor exponencial y unidades de nivel 4\n");
    /* the exponential reconstructor: a zenith in, items, cryofluid and 13
     * power a tick; an antumbra out after 90 s */
    flat_world();
    give_all();
    CHECK(world_place(&w, BLOCK_EXPONENTIAL_RECONSTRUCTOR, 20, 20, 0) == BUILD_OK);
    for (int k = 0; k < 3; k++) {
        for (int dy = 0; dy < 2; dy++)
            for (int dx = 0; dx < 2; dx++) world_tile(&w, 18 + dx, 20 + 2 * k + dy)->floor = FLOOR_MAGMAROCK;
        CHECK(world_place(&w, BLOCK_THERMAL_GENERATOR, 18, 20 + 2 * k, 0) == BUILD_OK);
    }
    Tile *r = world_tile(&w, 20, 20);
    /* more than 255 of an item: kept in the timers of parts 1-3 */
    world_tile(&w, 21, 20)->timer = 850;
    world_tile(&w, 22, 20)->timer = 750;
    world_tile(&w, 23, 20)->timer = 650;
    CHECK(world_unit_block_items(&w, 24, 24, 0) == 850 && world_unit_block_items(&w, 24, 24, 2) == 650);
    r->progress = UNIT_ZENITH + 1;
    int t;
    for (t = 0; t < 60 * 100 && !alive_of(TEAM_SHARDED, UNIT_ANTUMBRA); t++) {
        if (r->liquid_amount < 100 * LIQ_UNIT) { r->liquid = LIQUID_CRYOFLUID; r->liquid_amount = 600 * LIQ_UNIT; }
        run(1);
    }
    printf("  antumbra en %d s\n", t / 60);
    CHECK(alive_of(TEAM_SHARDED, UNIT_ANTUMBRA) == 1 && t >= 60 * 90 - 2 && t <= 60 * 90 + 5);
    CHECK(world_unit_block_items(&w, 20, 20, 0) == 0 && world_unit_block_items(&w, 20, 20, 1) == 0);
    /* without cryofluid it waits */
    world_tile(&w, 21, 20)->timer = 850;
    world_tile(&w, 22, 20)->timer = 750;
    world_tile(&w, 23, 20)->timer = 650;
    r->liquid_amount = 0;
    r->progress = UNIT_FORTRESS + 1;
    run(600);
    CHECK(world_factory_progress(&w, 20, 20) == 0 && !alive_of(TEAM_SHARDED, UNIT_SCEPTER));
    CHECK(reconstructor_upgrade(BLOCK_EXPONENTIAL_RECONSTRUCTOR, UNIT_MEGA) == UNIT_QUAD &&
          reconstructor_upgrade(BLOCK_EXPONENTIAL_RECONSTRUCTOR, UNIT_QUASAR) == UNIT_VELA &&
          reconstructor_upgrade(BLOCK_EXPONENTIAL_RECONSTRUCTOR, UNIT_SPIROCT) == UNIT_ARKYID);

    /* research costs over 65535 count in hundreds */
    flat_world();
    for (int b = 0; b < BLOCK_COUNT; b++) w.unlocked[b] = 1;
    w.unlocked[BLOCK_EXPONENTIAL_RECONSTRUCTOR] = 0;
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 150;
    CHECK(world_research(&w, BLOCK_EXPONENTIAL_RECONSTRUCTOR) == RESEARCH_PROGRESS);
    CHECK(world_research_left(&w, BLOCK_EXPONENTIAL_RECONSTRUCTOR, ITEM_LEAD) == 92000 - 100 &&
          w.core_items[ITEM_LEAD] == 50);

    /* the scepter's field gives shield to its side */
    flat_world();
    Unit *sc = add_unit(UNIT_SCEPTER, 40, 40), *dg = add_unit(UNIT_DAGGER, 42, 40);
    sc->target_unit = dg->target_unit = -1;
    run(SHIELD_FIELD_RELOAD + 1);
    printf("  escudo del dagger junto al scepter: %d\n", dg->shield);
    CHECK(dg->shield >= SHIELD_FIELD_AMOUNT && sc->shield >= SHIELD_FIELD_AMOUNT);

    /* the vela's laser burns a crux dagger in front of it */
    flat_world();
    w.spawn_x = 60; w.spawn_y = 30;
    Unit *v = add_unit(UNIT_VELA, 30, 30);
    v->team = TEAM_SHARDED;
    v->angle = 0;
    Unit *e = add_unit(UNIT_MACE, 38, 30);
    for (t = 0; t < 400 && e->alive; t++) run(1);
    printf("  vela contra mace: %d ticks\n", t);
    CHECK(!e->alive);

    /* the quad's bomb: damage on the ground, our wall around mended */
    flat_world();
    give_all();
    world_tile(&w, 9, 9)->health = 60000;   /* the fortress walks to the core: it must not end the game */
    CHECK(world_place(&w, BLOCK_THORIUM_WALL_LARGE, 53, 52, 0) == BUILD_OK);
    world_tile(&w, 53, 52)->health = 1000;   /* the fortress shoots it too */
    Unit *q = add_unit(UNIT_QUAD, 40, 50);
    q->team = TEAM_SHARDED;
    Unit *g = add_unit(UNIT_FORTRESS, 52, 50);
    int best = 0;
    for (t = 0; t < 1200 && g->alive; t++) {
        run(1);
        if (world_tile(&w, 53, 52)->health > best) best = world_tile(&w, 53, 52)->health;
    }
    printf("  quad contra fortress: %d ticks, muro 1000 -> %d\n", t, best);
    CHECK(!g->alive && best > 1000);
}

static void test_tier5(void) {
    printf("reconstructor tetrativo y unidades de nivel 5\n");
    /* the tetrative reconstructor: an antumbra in, items, cryofluid and 25
     * power a tick; an eclipse out after 4 minutes */
    flat_world();
    give_all();
    CHECK(world_place(&w, BLOCK_TETRATIVE_RECONSTRUCTOR, 20, 20, 0) == BUILD_OK);
    give_all();   /* it took all the lead */
    for (int k = 0; k < 5; k++) {
        for (int dy = 0; dy < 2; dy++)
            for (int dx = 0; dx < 2; dx++) world_tile(&w, 18 + dx, 20 + 2 * k + dy)->floor = FLOOR_MAGMAROCK;
        CHECK(world_place(&w, BLOCK_THERMAL_GENERATOR, 18, 20 + 2 * k, 0) == BUILD_OK);
    }
    Tile *r = world_tile(&w, 20, 20);
    const uint16_t need[4] = { 1000, 600, 500, 350 };
    for (int i = 0; i < 4; i++) world_tile(&w, 21 + i, 20)->timer = need[i];
    CHECK(world_unit_block_items(&w, 28, 28, 3) == 350);
    r->progress = UNIT_ANTUMBRA + 1;
    int t;
    for (t = 0; t < 60 * 260 && !alive_of(TEAM_SHARDED, UNIT_ECLIPSE); t++) {
        if (r->liquid_amount < 300 * LIQ_UNIT) { r->liquid = LIQUID_CRYOFLUID; r->liquid_amount = 1800 * LIQ_UNIT; }
        run(1);
    }
    printf("  eclipse en %d s\n", t / 60);
    CHECK(alive_of(TEAM_SHARDED, UNIT_ECLIPSE) == 1 && t >= 60 * 240 - 2 && t <= 60 * 240 + 5);
    for (int i = 0; i < 4; i++) CHECK(world_unit_block_items(&w, 20, 20, i) == 0);
    CHECK(reconstructor_upgrade(BLOCK_TETRATIVE_RECONSTRUCTOR, UNIT_SCEPTER) == UNIT_REIGN &&
          reconstructor_upgrade(BLOCK_TETRATIVE_RECONSTRUCTOR, UNIT_VELA) == UNIT_CORVUS &&
          reconstructor_upgrade(BLOCK_TETRATIVE_RECONSTRUCTOR, UNIT_ARKYID) == UNIT_TOXOPID &&
          reconstructor_upgrade(BLOCK_TETRATIVE_RECONSTRUCTOR, UNIT_QUAD) == UNIT_OCT &&
          reconstructor_upgrade(BLOCK_TETRATIVE_RECONSTRUCTOR, UNIT_DAGGER) < 0);

    /* research in hundreds; wave groups of Waves.java */
    flat_world();
    for (int b = 0; b < BLOCK_COUNT; b++) w.unlocked[b] = 1;
    w.unlocked[BLOCK_TETRATIVE_RECONSTRUCTOR] = 0;
    for (int i = 1; i < ITEM_COUNT; i++) w.core_items[i] = 150;
    CHECK(world_research(&w, BLOCK_TETRATIVE_RECONSTRUCTOR) == RESEARCH_PROGRESS);
    CHECK(world_research_left(&w, BLOCK_TETRATIVE_RECONSTRUCTOR, ITEM_LEAD) == 199000 - 100 &&
          world_research_left(&w, BLOCK_TETRATIVE_RECONSTRUCTOR, ITEM_SURGE_ALLOY) == 33000 - 150);   /* under 65535: one by one */
    int reign = 0, corvus = 0, toxopid = 0;
    for (int i = 0; i < spawn_group_count; i++) {
        const SpawnGroup *g = &spawn_groups[i];
        if (g->type == UNIT_REIGN) reign = spawn_group_units(g, 81) == 1 && spawn_group_units(g, 80) == 0;
        if (g->type == UNIT_CORVUS) corvus = spawn_group_units(g, 145) == 1 && spawn_group_shield(g, 145) == 100;
        if (g->type == UNIT_TOXOPID) toxopid = spawn_group_units(g, 210) == 1 && spawn_group_shield(g, 210) == 1000;
    }
    CHECK(reign && corvus && toxopid);

    /* every tier 5 unit of ours beats a crux mace in front of it */
    static const UnitTypeId fighters[] = { UNIT_REIGN, UNIT_TOXOPID, UNIT_ECLIPSE };
    for (int k = 0; k < 3; k++) {
        flat_world();
        w.spawn_x = 60; w.spawn_y = 30;
        Unit *u = add_unit(fighters[k], 30, 30);
        u->team = TEAM_SHARDED;
        u->angle = 0;
        Unit *e = add_unit(UNIT_MACE, 37, 30);
        for (t = 0; t < 900 && e->alive; t++) run(1);
        printf("  %s contra mace: %d ticks\n", unit_label(fighters[k]), t);
        CHECK(!e->alive && u->alive);
    }

    /* the corvus charges 80 ticks standing still, then its laser (560) */
    flat_world();
    w.spawn_x = 60; w.spawn_y = 30;
    Unit *c = add_unit(UNIT_CORVUS, 20, 30);
    c->team = TEAM_SHARDED;
    c->angle = 0;
    Unit *f = add_unit(UNIT_FORTRESS, 60, 30);   /* 40 tiles away: inside its 460 */
    f->target_unit = -1;
    int32_t cx0 = 0;
    int fired = -1, moved = 0;
    int32_t fx = f->x, fy = f->y;
    for (t = 0; t < 200 && f->alive; t++) {
        f->x = fx; f->y = fy;   /* it would walk off the line during the charge */
        run(1);
        if (c->burst && !cx0) cx0 = c->x;
        if (cx0 && c->burst && c->x != cx0) moved = 1;
        if (fired < 0 && f->health < unit_defs[UNIT_FORTRESS].health) fired = t;
    }
    printf("  corvus: el laser llega a los %d ticks\n", fired);
    CHECK(fired >= 80 && fired <= 90 && !moved);

    /* the oct: its field heals our units and takes the enemy bullets */
    flat_world();
    w.spawn_x = 60; w.spawn_y = 60;
    Unit *o = add_unit(UNIT_OCT, 30, 30), *d = add_unit(UNIT_DAGGER, 32, 30);
    o->team = d->team = TEAM_SHARDED;
    d->health = 30;
    run(REPAIR_FIELD_RELOAD + 1);
    printf("  oct: escudo %d, dagger curado a %d\n", o->shield, d->health);
    CHECK(o->shield >= FORCE_FIELD_REGEN * REPAIR_FIELD_RELOAD && d->health == unit_defs[UNIT_DAGGER].health);
    CHECK(o->task_x == (int8_t)(d - w.units));
    int before = o->shield;
    Unit *e = add_unit(UNIT_DAGGER, 38, 30);
    for (t = 0; t < 120; t++) run(1);
    printf("  oct: escudo %d tras recibir disparos, dagger %d\n", o->shield, d->health);
    CHECK(o->shield < before + FORCE_FIELD_REGEN * 120 && d->health == unit_defs[UNIT_DAGGER].health);
    (void)e;
}


/* the list of buildings, mended where blocks are placed and taken down,
 * is always the one a scan of the whole map gives */
/* a massive base: past 255 graphs the machines used to get no power */
static void test_power_many_graphs(void) {
    printf("energia: mas de 255 redes\n");
    flat_world();
    int placed = 0;
    for (int y = 4; y < 4 + 3 * 20; y += 3)
        for (int x = 4; x < 4 + 3 * 20; x += 3) {
            w.core_items[ITEM_COPPER] = 2000;
            w.core_items[ITEM_LEAD] = 2000;
            placed += world_place(&w, BLOCK_SILICON_SMELTER, x, y, 0) == BUILD_OK;
        }
    CHECK(placed > 300);
    w.core_items[ITEM_COPPER] = 2000;
    w.core_items[ITEM_LEAD] = 2000;
    CHECK(world_place(&w, BLOCK_SILICON_SMELTER, 30, 230, 0) == BUILD_OK);
    CHECK(world_place(&w, BLOCK_COMBUSTION_GENERATOR, 32, 230, 0) == BUILD_OK);
    Tile *sm = world_tile(&w, 30, 230), *gen = world_tile(&w, 32, 230);
    sm->progress = 10; sm->aux = 10;
    CHECK(accept_coal_ok(gen));
    run(2);
    CHECK(world_power_graph_at(&w, 230 * WORLD_W + 30) > 255);
    CHECK(world_smelter_working(&w, 30, 230));
    CHECK(!world_smelter_working(&w, 4, 4));
}

/* a big base: the slow machines work every other tick, two ticks at a
 * time; what they make is about the same as tick by tick */
static void half_rate_chain(int half, uint32_t *graphite, int *kiln_glass, int *silicon, int *drill_ore) {
    world_set_half_rate(half ? 0 : 1 << 30);
    /* coal drill -> belts -> press -> belts -> core */
    flat_world();
    w.core_items[ITEM_COPPER] = 1000;
    w.core_items[ITEM_LEAD] = 100;
    set_ore(0, 10, 2, ORE_COAL);
    world_place(&w, BLOCK_DRILL, 0, 10, 0);
    for (int x = 2; x <= 4; x++) world_place(&w, BLOCK_CONVEYOR, x, 10, 0);
    world_place(&w, BLOCK_GRAPHITE_PRESS, 5, 10, 0);
    world_place(&w, BLOCK_CONVEYOR, 7, 10, 0);
    world_place(&w, BLOCK_CONVEYOR, 8, 10, 0);
    /* a laser drill on copper, powered by a generator, into the core */
    give_all();
    set_ore(12, 9, 3, ORE_COPPER);
    world_place(&w, BLOCK_LASER_DRILL, 12, 9, 0);   /* next to the core */
    world_place(&w, BLOCK_COMBUSTION_GENERATOR, 15, 9, 0);
    /* a kiln and a silicon smelter, each with its generator */
    world_place(&w, BLOCK_KILN, 30, 30, 0);
    world_place(&w, BLOCK_COMBUSTION_GENERATOR, 32, 30, 0);
    world_place(&w, BLOCK_SILICON_SMELTER, 30, 40, 0);
    world_place(&w, BLOCK_COMBUSTION_GENERATOR, 32, 40, 0);
    Tile *kiln = world_tile(&w, 30, 30), *sm = world_tile(&w, 30, 40);
    uint32_t copper0 = w.core_items[ITEM_COPPER], graphite0 = w.core_items[ITEM_GRAPHITE];
    int glass = 0, si = 0;
    for (int i = 0; i < 3600; i++) {
        accept_coal_ok(world_tile(&w, 32, 30));
        accept_coal_ok(world_tile(&w, 32, 40));
        accept_coal_ok(world_tile(&w, 15, 9));
        kiln->slot_item[0] = kiln->slot_item[1] = 10;
        sm->progress = sm->aux = 10;
        glass += kiln->item; kiln->item = 0;
        si += sm->item; sm->item = 0;
        run(1);
    }
    *graphite = w.core_items[ITEM_GRAPHITE] - graphite0;
    *kiln_glass = glass;
    *silicon = si;
    *drill_ore = (int)(w.core_items[ITEM_COPPER] - copper0);
    world_set_half_rate(1500);
}

/* building_update() names the turret blocks one by one (walls and the
 * like no longer look for a TurretDef each tick): a new turret needs its
 * case there, and this count changes with it */
static void test_turret_cases(void) {
    printf("torretas en building_update\n");
    int n = 0;
    for (int b = 0; b < BLOCK_COUNT; b++) n += turret_def(b) != 0;
    CHECK(n == 18);
}

static void test_half_rate(void) {
    printf("base grande: maquinas cada dos ticks\n");
    uint32_t g1, g2;
    int k1, k2, s1, s2, d1, d2;
    half_rate_chain(0, &g1, &k1, &s1, &d1);
    half_rate_chain(1, &g2, &k2, &s2, &d2);
    printf("  tick a tick: grafito %u, vidrio %d, silicio %d, cobre %d\n", (unsigned)g1, k1, s1, d1);
    printf("  cada dos:    grafito %u, vidrio %d, silicio %d, cobre %d\n", (unsigned)g2, k2, s2, d2);
    #define NEAR(a, b) ((a) * 100 >= (b) * 95 - 200 && (b) * 100 >= (a) * 95 - 200)
    CHECK(g1 > 5 && NEAR((int)g1, (int)g2));
    CHECK(k1 > 50 && NEAR(k1, k2));
    CHECK(s1 > 50 && NEAR(s1, s2));
    CHECK(d1 > 5 && NEAR(d1, d2));
    #undef NEAR
}

static void test_building_list(void) {
    printf("lista de edificios al construir y derribar\n");
    static Campaign c;
    campaign_init(&c);
    sector_start(&w, &c, SECTOR_GROUND_ZERO);
    for (int b = 0; b < BLOCK_COUNT; b++) w.unlocked[b] = 1;
    uint32_t r = 12345;
    int bad = 0;
    for (int n = 0; n < 3000 && !bad; n++) {
        r = r * 1103515245u + 12345u;
        int x = w.core_x + (int)((r >> 8) % 31) - 15, y = w.core_y + (int)((r >> 16) % 31) - 15;
        for (int i = 0; i < ITEM_COUNT; i++) w.core_items[i] = 5000;
        Tile *t = world_tile(&w, x, y);
        if (r >> 30) world_place(&w, (BlockId)((r >> 4) % BUILDABLE_COUNT), x, y, 0);
        else if (t && t->block != BLOCK_CORE) world_remove(&w, x, y);
        if (n % 3 == 0) world_update(&w);
        int count, k = 0;
        const int32_t *list = world_buildings(&w, &count);
        for (int i = 0; i < WORLD_W * WORLD_H && !bad; i++) {
            const Tile *q = &w.tiles[i];
            if (q->part || q->block == BLOCK_AIR || q->block == BLOCK_ROCK || q->block == BLOCK_SPAWN ||
                world_derelict(&w, i % WORLD_W, i / WORLD_W))
                continue;
            if (k >= count || list[k] != i) bad = 1;
            k++;
        }
        if (k != count) bad = 1;
    }
    CHECK(!bad);
}

/* The Serpulo campaign: the four sector maps, their waves at every spawn,
 * capturing, the sector objectives and the shared research */
static void test_derelict(void) {
    printf("edificios abandonados de los mapas\n");
    static Campaign c;
    campaign_init(&c);
    sector_start(&w, &c, SECTOR_GROUND_ZERO);
    int walls = 0, belts = 0, bx = -1, by = -1;
    for (int y = 0; y < WORLD_H; y++)
        for (int x = 0; x < WORLD_W; x++) {
            Tile *t = world_tile(&w, x, y);
            if (!world_derelict(&w, x, y) || t->part) continue;
            if (t->block == BLOCK_SCRAP_WALL || t->block == BLOCK_SCRAP_WALL_LARGE) walls++;
            if (t->block == BLOCK_CONVEYOR) { belts++; bx = x; by = y; }
        }
    printf("  %d muros de chatarra y %d cintas abandonadas en Ground Zero\n", walls, belts);
    CHECK(walls == 33 && belts == 18);
    /* an abandoned conveyor takes nothing and moves nothing */
    Tile *b = world_tile(&w, bx, by);
    b->item = ITEM_COPPER;
    b->progress = PROGRESS_MAX;
    run(60);
    CHECK(b->item == ITEM_COPPER && b->progress == PROGRESS_MAX);
    /* building over it (after taking it down) makes it ours */
    CHECK(world_place(&w, BLOCK_CONVEYOR, bx, by, 0) == BUILD_OCCUPIED);
    world_remove(&w, bx, by);
    w.core_items[ITEM_COPPER] = 10;
    BuildResult br = world_place(&w, BLOCK_CONVEYOR, bx, by, 0);
    CHECK(br == BUILD_OK && !world_derelict(&w, bx, by));
}

static void test_campaign(void) {
    printf("campana de Serpulo\n");
    static Campaign c, c2;
    WorldEvent e;
    campaign_init(&c);
    CHECK(campaign_sector_open(&c, SECTOR_GROUND_ZERO));
    CHECK(!campaign_sector_open(&c, SECTOR_FROZEN_FOREST));
    for (int s = 0; s < SECTOR_COUNT; s++) {
        sector_start(&w, &c, (SectorId)s);
        const SectorMap *m = &sector_maps[s];
        CHECK(world_tile(&w, w.core_x, w.core_y)->block == BLOCK_CORE);
        CHECK(w.sector.id == s + 1 && w.sector.spawn_count == m->spawn_count);
        for (int i = 0; i < m->spawn_count; i++) {
            int x = m->spawn_x[i], y = m->spawn_y[i];
            CHECK(x >= 0 && y >= 0 && x < WORLD_W && y < WORLD_H);
            CHECK(world_tile(&w, x, y)->block != BLOCK_ROCK);
            CHECK(w.flow[y * WORLD_W + x] != FLOW_IMPASSABLE);   /* a path to the core */
        }
        CHECK(save_validate(&w));
        CHECK(world_wave_spacing(&w) == m->wave_spacing && w.wave_timer == m->first_wave);
        /* the waves come from the sector's groups, at every spawn */
        int units = 0;
        for (int k = 0; k < 6 && !units; k++) { world_next_wave(&w); units = world_unit_count(&w, TEAM_CRUX); }
        CHECK(units > 0);
        int near[MAX_SPAWNS] = { 0 };
        for (int i = 0; i < MAX_UNITS; i++) {
            const Unit *u = &w.units[i];
            if (!u->alive || u->team != TEAM_CRUX) continue;
            for (int k = 0; k < m->spawn_count; k++) {
                int dx = u->x / SUB_PER_TILE - m->spawn_x[k], dy = u->y / SUB_PER_TILE - m->spawn_y[k];
                if (dx * dx + dy * dy <= 16) near[k] = 1;
            }
        }
        for (int k = 0; k < m->spawn_count; k++) CHECK(near[k]);
        printf("  %-16s %d aparicion(es), %d enemigos en la primera oleada\n", sector_defs[s].label, m->spawn_count, units);
    }

    /* capturing Ground Zero: survive to its winWave with no enemies */
    sector_start(&w, &c, SECTOR_GROUND_ZERO);
    while (world_poll_event(&e)) {}
    int cap = world_sector_capture_wave(&w);
    CHECK(cap == 10);
    w.wave = cap - 2;
    combat_update(&w);
    CHECK(!w.sector.captured);
    w.wave = cap - 1;
    for (int i = 0; i < MAX_UNITS; i++) if (w.units[i].team == TEAM_CRUX) w.units[i].alive = 0;
    combat_update(&w);
    CHECK(w.sector.captured && (w.sector.done & 1));
    int seen = 0;
    while (world_poll_event(&e)) if (e.type == EV_CAPTURED && e.arg == SECTOR_GROUND_ZERO) seen = 1;
    CHECK(seen);
    world_next_wave(&w);   /* no more waves once captured */
    CHECK(world_unit_count(&w, TEAM_CRUX) == 0 && w.wave == cap - 1);

    /* the research is shared: the next sector needs junction and router */
    campaign_store(&c, &w);
    CHECK(c.captured[SECTOR_GROUND_ZERO]);
    char why[48];
    campaign_sector_missing(&c, SECTOR_FROZEN_FOREST, why, sizeof(why));
    CHECK(!campaign_sector_open(&c, SECTOR_FROZEN_FOREST) && strncmp(why, "Investigar", 10) == 0);
    w.unlocked[BLOCK_JUNCTION] = w.unlocked[BLOCK_ROUTER] = 1;
    campaign_store(&c, &w);
    CHECK(campaign_sector_open(&c, SECTOR_FROZEN_FOREST));
    campaign_sector_missing(&c, SECTOR_CRATERS, why, sizeof(why));
    CHECK(!campaign_sector_open(&c, SECTOR_CRATERS) && strcmp(why, "Capturar Frozen Forest") == 0);
    sector_start(&w, &c, SECTOR_FROZEN_FOREST);
    CHECK(w.unlocked[BLOCK_JUNCTION] && w.sector.done == 1 && !w.sector.captured);

    /* sector objectives in the tech tree: only in the campaign */
    TechContent drill = BLOCK_PNEUMATIC_DRILL;
    w.unlocked[tech_tree[drill].requires] = 1;
    CHECK(world_sector_missing(&w, drill) == SECTOR_FROZEN_FOREST && !world_tech_selectable(&w, drill));
    w.sector.done |= 1u << SECTOR_FROZEN_FOREST;
    CHECK(world_sector_missing(&w, drill) < 0 && world_tech_selectable(&w, drill));
    w.sector.id = 0;   /* a free game has no sectors */
    w.sector.done = 0;
    CHECK(world_tech_selectable(&w, drill));

    /* the campaign file */
    const char *path = "test_campaign.cam";
    CHECK(campaign_write(&c, path) == SAVE_OK);
    CHECK(campaign_read(&c2, path) == SAVE_OK && memcmp(&c, &c2, sizeof(c)) == 0);
    FILE *f = fopen(path, "r+b");
    if (f) { fseek(f, 20, SEEK_SET); fputc(0x55, f); fclose(f); }
    CHECK(campaign_read(&c2, path) == SAVE_CORRUPT);
    remove(path);
}

/* The whole tech tree fits techview's grid (main.c draws it 64x64 cells
 * at a time; the tree is wider than that) and no two nodes overlap. */
static void test_tech_grid(void) {
    static TechLayoutNode n[TECH_NODE_COUNT];
    tech_layout(n);
    int x0 = 0, x1 = 0, y0 = 0, y1 = 0;
    for (int i = 0; i < TECH_NODE_COUNT; i++) {
        if (n[i].x < x0) x0 = n[i].x;
        if (n[i].x > x1) x1 = n[i].x;
        if (n[i].y < y0) y0 = n[i].y;
        if (n[i].y > y1) y1 = n[i].y;
    }
    /* techview_init's origin: the tree centred on the grid */
    int ox = TECHVIEW_W / 2 - (x0 + x1) / 2, oy = TECHVIEW_H / 2 - (y0 + y1) / 2, half = TECH_NODE_CELLS / 2;
    CHECK(x1 - x0 + 1 > TECHVIEW_PLANE);   /* why the window: one plane would not hold it */
    CHECK(ox + x0 - half >= 0 && ox + x1 + half <= TECHVIEW_W);
    CHECK(oy + y0 - half >= 0 && oy + y1 + half <= TECHVIEW_H);
    int overlaps = 0;
    for (int i = 0; i < TECH_NODE_COUNT; i++)
        for (int j = i + 1; j < TECH_NODE_COUNT; j++)
            if (abs(n[i].x - n[j].x) < TECH_NODE_CELLS && abs(n[i].y - n[j].y) < TECH_NODE_CELLS) overlaps++;
    CHECK(overlaps == 0);
    printf("rama de tecnologia: %dx%d casillas, cabe\n", x1 - x0 + TECH_NODE_CELLS, y1 - y0 + TECH_NODE_CELLS);
}

/* The information screen: every block's lines fit the screen, and the
 * Scatter's stats are the original's (range 220 world units, reload 18
 * ticks with 2 shots, lead flak: 3 damage, 40 in 15 world units). */
static const InfoLine *info_find(const InfoText *t, const char *label) {
    for (int i = 0; i < t->count; i++)
        if (!strncmp(t->lines[i].label, label, strlen(label))) return &t->lines[i];
    return NULL;
}

static void test_infoview(void) {
    static InfoText t;
    for (int b = BLOCK_AIR + 1; b < BLOCK_COUNT; b++) {
        if (!block_defs[b].buildable) continue;
        infoview_build((BlockId)b, &t);
        CHECK(t.count > 3 && t.count < INFO_MAX_LINES);
        for (int i = 0; i < t.count; i++) {
            const InfoLine *l = &t.lines[i];
            CHECK(l->indent + (l->item ? 2 : 0) + (int)strlen(l->label) + (int)strlen(l->value) <= INFO_W);
        }
    }
    infoview_build(BLOCK_SCATTER, &t);
    const InfoLine *l = info_find(&t, "Alcance: ");
    CHECK(l && !strcmp(l->value, "27.5 bloques"));
    CHECK((l = info_find(&t, "Cadencia de tiro: ")) && !strcmp(l->value, "6.67/seg"));
    CHECK((l = info_find(&t, "Apunta al aire: ")) && !strcmp(l->value, "Si"));
    CHECK(info_find(&t, "40 dano en area ~"));
    CHECK(info_find(&t, "Objetivo"));
    printf("informacion: %d lineas de la Scatter\n", t.count);
}

int main(void) {
    printf("sizeof(World) = %u bytes\n", (unsigned)sizeof(World));
    test_generate();
    test_derelict();
    test_power_many_graphs();
    test_half_rate();
    test_turret_cases();
    test_building_list();
    test_build_rules();
    test_construction();
    test_dominant_item();
    test_mining_chain();
    test_conveyor_direction();
    test_router_split();
    test_core_capacity();
    test_conveyor_line();
    test_junction();
    test_sorter();
    test_graphite_press();
    test_conveyor_blend();
    test_waves();
    test_daggers_attack_core();
    test_duo_defends();
    test_duo_ammo_from_belt();
    test_destroy_and_path();
    test_crawler();
    test_flare();
    test_buildable_count();
    test_scatter_hail();
    test_new_turrets();
    test_big_turrets();
    test_serpulo_rest();
    test_stack_and_driver();
    test_core_upgrade();
    test_thermal_and_scrap();
    test_tier4();
    test_tier5();
    test_campaign();
    test_drills_and_crafters();
    test_player();
    test_bridge();
    test_overflow_gates();
    test_power_smelter();
    test_silicon_ammo_and_large_wall();
    test_serpulo_blocks();
    test_events();
    test_tech_tree();
    test_tech_layout();
    test_liquids();
    test_liquid_crafting();
    test_reactor_and_wave();
    test_unit_factory();
    test_armor();
    test_own_units();
    test_support_units();
    test_new_enemies();
    test_naval();
    test_payload_and_pads();
    test_logic();
    test_logicview();
    test_tech_grid();
    test_infoview();
    test_save_load();
    if (failures) { printf("%d comprobaciones fallidas\n", failures); return 1; }
    printf("todas las pruebas pasaron\n");
    return 0;
}
