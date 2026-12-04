/*
 * Mindustry DSi - host tests for the platform-independent core.
 * Build and run on a PC with:  make -C dsi/tests
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include <stdio.h>
#include <string.h>

#include "world.h"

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
}

static void run(int ticks) { while (ticks--) world_update(&w); }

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
        if (u->item) { up++; u->item = 0; }
        if (d->item) { down++; d->item = 0; }
        if (r->item) { right++; r->item = 0; }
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
    world_tile(&w, 5, 4)->item = 0;

    int up = 0, down = 0;
    for (int i = 0; i < 4; i++) {
        feed(3, 4, ITEM_LEAD);
        run(1);
        Tile *u = world_tile(&w, 4, 3), *d = world_tile(&w, 4, 5);
        if (u->item == ITEM_LEAD) { up++; u->item = 0; }
        if (d->item == ITEM_LEAD) { down++; d->item = 0; }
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

int main(void) {
    printf("sizeof(World) = %u bytes\n", (unsigned)sizeof(World));
    test_generate();
    test_build_rules();
    test_dominant_item();
    test_mining_chain();
    test_conveyor_direction();
    test_router_split();
    test_core_capacity();
    test_junction();
    test_sorter();
    test_graphite_press();
    test_conveyor_blend();
    if (failures) { printf("%d comprobaciones fallidas\n", failures); return 1; }
    printf("todas las pruebas pasaron\n");
    return 0;
}
