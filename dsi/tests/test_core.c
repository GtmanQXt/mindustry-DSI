/*
 * Mindustry DSi - host tests for the platform-independent core.
 * Build and run on a PC with:  make -C dsi/tests
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include <stdio.h>
#include <string.h>

#include "world.h"
#include "combat.h"
#include "save.h"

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

static Unit *add_dagger(int tx, int ty) {
    for (int i = 0; i < MAX_UNITS; i++) {
        Unit *u = &w.units[i];
        if (u->alive) continue;
        memset(u, 0, sizeof(*u));
        u->alive = 1;
        u->team = TEAM_CRUX;
        u->health = DAGGER_HEALTH;
        u->x = tx * SUB_PER_TILE + 128;
        u->y = ty * SUB_PER_TILE + 128;
        u->target_x = u->target_y = -1;
        return u;
    }
    return NULL;
}

static void test_waves(void) {
    printf("oleadas (Waves.java)\n");
    int shield;
    CHECK(wave_daggers(0, &shield) == 1 && shield == 0);
    CHECK(wave_daggers(4, &shield) == 3);
    CHECK(wave_daggers(10, &shield) == 6);
    CHECK(wave_daggers(12, &shield) == 4);
    CHECK(wave_daggers(13, &shield) == 1 && shield == 50);

    world_generate(&w, 1234);
    CHECK(world_tile(&w, w.spawn_x, w.spawn_y)->block == BLOCK_SPAWN);
    CHECK(w.flow[w.spawn_y * WORLD_W + w.spawn_x] != FLOW_IMPASSABLE);  /* reachable */
    int dx = w.spawn_x - w.core_x, dy = w.spawn_y - w.core_y;
    CHECK(dx * dx + dy * dy >= 24 * 24);
    CHECK(w.wave_timer == FIRST_WAVE_TIME);
    world_next_wave(&w);
    CHECK(w.wave == 1 && world_unit_count(&w, TEAM_CRUX) == 1);
}

static void test_daggers_attack_core(void) {
    printf("sin defensas, los daggers llegan al nucleo y lo destruyen\n");
    world_generate(&w, 777);
    for (int i = 0; i < 4; i++) world_next_wave(&w);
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
    CHECK(duo_accept(duo, ITEM_COPPER, 1) && duo->slot_item[0] == 2);
    duo->slot_item[0] = DUO_MAX_AMMO;
    CHECK(!duo_accept(duo, ITEM_COPPER, 0));   /* full */
    CHECK(!duo_accept(duo, ITEM_LEAD, 0));     /* not ammo */

    Unit *u = add_dagger(30, 5);               /* 20 tiles away, walking to the core */
    int t;
    for (t = 0; t < 60 * 30 && u->alive; t++) world_update(&w);
    printf("  dagger destruido en %d.%d s, municion restante %d\n", t / 60, t % 60 * 10 / 60,
           duo->slot_item[0]);
    CHECK(!u->alive);
    /* 150 health / 9 damage = 17 hits */
    CHECK(duo->slot_item[0] <= DUO_MAX_AMMO - 17);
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
    test_waves();
    test_daggers_attack_core();
    test_duo_defends();
    test_duo_ammo_from_belt();
    test_destroy_and_path();
    test_save_load();
    if (failures) { printf("%d comprobaciones fallidas\n", failures); return 1; }
    printf("todas las pruebas pasaron\n");
    return 0;
}
