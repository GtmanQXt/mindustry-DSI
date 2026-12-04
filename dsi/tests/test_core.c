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
            t->aux = (uint8_t)((dy + 1) * 3 + dx + 1);
        }
    w.core_items[ITEM_COPPER] = 200;
}

static void run(int ticks) { while (ticks--) world_update(&w); }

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

    world_tile(&w, 4, 4)->ore = ORE_COPPER;
    CHECK(world_place(&w, BLOCK_DRILL, 4, 4, 0) == BUILD_OK);
    CHECK(w.core_items[ITEM_COPPER] == 187);
    CHECK(world_remove(&w, 4, 4) == BUILD_OK);
    CHECK(w.core_items[ITEM_COPPER] == 193); /* 50% refund */

    w.core_items[ITEM_COPPER] = 2;
    CHECK(world_place(&w, BLOCK_ROUTER, 6, 6, 0) == BUILD_NO_RESOURCES);
}

/* drill -> 3 conveyors -> core */
static void test_mining_chain(void) {
    printf("taladro + cintas -> nucleo\n");
    flat_world();
    world_tile(&w, 4, 10)->ore = ORE_COPPER;
    CHECK(world_place(&w, BLOCK_DRILL, 4, 10, 0) == BUILD_OK);
    for (int x = 5; x <= 8; x++) CHECK(world_place(&w, BLOCK_CONVEYOR, x, 10, 0) == BUILD_OK);
    uint32_t start = w.core_items[ITEM_COPPER];
    run(60 * 30); /* 30 seconds */
    uint32_t got = w.core_items[ITEM_COPPER] - start;
    printf("  cobre entregado en 30 s: %u\n", (unsigned)got);
    /* 1800 ticks / 150 per item = 12 items, minus the transit time */
    CHECK(got >= 10 && got <= 12);
}

static void test_conveyor_direction(void) {
    printf("una cinta no acepta items desde su frente\n");
    flat_world();
    world_tile(&w, 4, 4)->ore = ORE_COPPER;
    world_place(&w, BLOCK_DRILL, 4, 4, 0);
    world_place(&w, BLOCK_CONVEYOR, 5, 4, 2); /* points back at the drill */
    run(DRILL_TIME * 2);
    CHECK(world_tile(&w, 5, 4)->item == ITEM_NONE);
    CHECK(world_tile(&w, 4, 4)->progress == 2); /* stays buffered in drill */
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
    test_mining_chain();
    test_conveyor_direction();
    test_router_split();
    test_core_capacity();
    if (failures) { printf("%d comprobaciones fallidas\n", failures); return 1; }
    printf("todas las pruebas pasaron\n");
    return 0;
}
