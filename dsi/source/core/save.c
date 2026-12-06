/*
 * Mindustry DSi - saving and loading a game (see save.h).
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include "save.h"
#include "sector.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SAVE_MAGIC "MDSI"

typedef struct {
    char magic[4];
    uint32_t version;
    uint32_t size;      /* sizeof(World) */
    uint32_t checksum;  /* FNV-1a of the World bytes */
} SaveHeader;

/* Version 7 (the last before the titanium / thorium age): 7 items, 21
 * blocks, bullets without the piercing mask. The same layout as World
 * otherwise; versions 4 to 6 are version 7 without the arrays added later
 * at its end. */
/* tiles before version 9 (no liquid fields) */
typedef struct {
    uint8_t floor, ore, block, part, rot, item, progress, aux;
    uint16_t timer, health;
    uint8_t slot_item[4], slot_time[4];
} TileV8;

/* units and bullets before version 10 (one weapon, 48 units, 96 bullets) */
#define V9_MAX_UNITS   48
#define V9_MAX_BULLETS 96
typedef struct {
    int32_t x, y;
    int16_t vx, vy;
    int16_t health, shield;
    uint8_t alive, team, type, angle, reload, gun, retarget, burst;
    int8_t target_x, target_y, target_unit;
    uint8_t burst_timer;
} UnitV9;
typedef struct {
    int32_t x, y, vx, vy;
    uint8_t alive, type, team, life;
    int8_t aim_x, aim_y;
    uint8_t pad[2];
    uint32_t hit_lo, hit_hi;
} BulletV9;

#define V7_ITEM_COUNT  7
#define V7_BLOCK_COUNT 21
typedef struct {
    int32_t x, y, vx, vy;
    uint8_t alive, type, team, life;
    int8_t aim_x, aim_y;
} BulletV7;
typedef struct {
    TileV8 tiles[WORLD_W * WORLD_H];
    uint32_t core_items[V7_ITEM_COUNT];
    int core_x, core_y;
    uint32_t tick;
    UnitV9 units[V9_MAX_UNITS];
    BulletV7 bullets[V9_MAX_BULLETS];
    uint16_t flow[WORLD_W * WORLD_H];
    uint8_t flow_dirty;
    uint8_t game_over;
    int spawn_x, spawn_y;
    int wave;
    int32_t wave_timer;
    uint32_t rng;
    int32_t goal_x, goal_y;
    int8_t mine_x, mine_y;
    uint8_t stack_item;
    uint8_t stack_amount;
    uint16_t mine_timer;
    uint16_t respawn_timer;
    BridgeBuffer bridges[MAX_BRIDGES];
    uint8_t power_graph[WORLD_W * WORLD_H];
    uint8_t power_sat[MAX_POWER_GRAPHS + 1];
    uint8_t power_dirty;
    uint8_t unlocked[V7_BLOCK_COUNT];
    uint16_t research_done[V7_BLOCK_COUNT][V7_ITEM_COUNT];
    uint8_t items_unlocked[V7_ITEM_COUNT];
} WorldV7;

/* Version 8 (the last before the arrays sized for all of Serpulo): 12
 * items, 37 blocks, tiles without the liquid fields, no storage. */
#define V8_ITEM_COUNT  12
#define V8_BLOCK_COUNT 37
typedef struct {
    TileV8 tiles[WORLD_W * WORLD_H];
    uint32_t core_items[V8_ITEM_COUNT];
    int core_x, core_y;
    uint32_t tick;
    UnitV9 units[V9_MAX_UNITS];
    BulletV9 bullets[V9_MAX_BULLETS];
    uint16_t flow[WORLD_W * WORLD_H];
    uint8_t flow_dirty;
    uint8_t game_over;
    int spawn_x, spawn_y;
    int wave;
    int32_t wave_timer;
    uint32_t rng;
    int32_t goal_x, goal_y;
    int8_t mine_x, mine_y;
    uint8_t stack_item;
    uint8_t stack_amount;
    uint16_t mine_timer;
    uint16_t respawn_timer;
    BridgeBuffer bridges[MAX_BRIDGES];
    uint8_t power_graph[WORLD_W * WORLD_H];
    uint8_t power_sat[MAX_POWER_GRAPHS + 1];
    uint8_t power_dirty;
    uint8_t unlocked[V8_BLOCK_COUNT];
    uint16_t research_done[V8_BLOCK_COUNT][V8_ITEM_COUNT];
    uint8_t items_unlocked[V8_ITEM_COUNT];
} WorldV8;

/* Version 9 (the last before unit factories): World with the old units
 * and bullets, without the rebuild plans */
typedef struct {
    Tile tiles[WORLD_W * WORLD_H];
    uint32_t core_items[ITEM_SLOTS];
    int core_x, core_y;
    uint32_t tick;
    UnitV9 units[V9_MAX_UNITS];
    BulletV9 bullets[V9_MAX_BULLETS];
    uint16_t flow[WORLD_W * WORLD_H];
    uint8_t flow_dirty;
    uint8_t game_over;
    int spawn_x, spawn_y;
    int wave;
    int32_t wave_timer;
    uint32_t rng;
    int32_t goal_x, goal_y;
    int8_t mine_x, mine_y;
    uint8_t stack_item;
    uint8_t stack_amount;
    uint16_t mine_timer;
    uint16_t respawn_timer;
    BridgeBuffer bridges[MAX_BRIDGES];
    uint8_t power_graph[WORLD_W * WORLD_H];
    uint8_t power_sat[MAX_POWER_GRAPHS + 1];
    uint8_t power_dirty;
    uint8_t unlocked[BLOCK_SLOTS];
    uint16_t research_done[BLOCK_SLOTS][ITEM_SLOTS];
    uint8_t items_unlocked[ITEM_SLOTS];
    StorageBuffer storages[MAX_STORAGE];
    uint8_t liquids_unlocked[8];
    uint8_t reserved[2040];
} WorldV9;

/* the world is read here, so a bad file never touches the game in
 * progress. Allocated while reading: too big for the DS stack, and as
 * static data it would not fit in the DS's RAM beside the rest */
typedef union {
    World now;
    WorldV9 v9;
    WorldV8 v8;
    WorldV7 v7;
} Scratch;

/* an old save, upgraded one version at a time */
typedef struct {
    WorldV7 v7;
    WorldV8 v8;
    WorldV9 v9;
} Upgrade;

static uint32_t fnv1a(const void *data, size_t n) {
    const uint8_t *p = data;
    uint32_t h = 2166136261u;
    while (n--) { h ^= *p++; h *= 16777619u; }
    return h;
}

static SaveResult write_file(const char *path, const char *magic, uint32_t version, const void *data, size_t size) {
    char tmp[256];
    if (snprintf(tmp, sizeof(tmp), "%s.tmp", path) >= (int)sizeof(tmp)) return SAVE_IO_ERROR;

    SaveHeader h;
    memcpy(h.magic, magic, 4);
    h.version = version;
    h.size = (uint32_t)size;
    h.checksum = fnv1a(data, size);

    FILE *f = fopen(tmp, "wb");
    if (!f) return SAVE_IO_ERROR;
    int ok = fwrite(&h, sizeof(h), 1, f) == 1 && fwrite(data, size, 1, f) == 1;
    if (fclose(f) != 0) ok = 0;
    if (!ok) { remove(tmp); return SAVE_IO_ERROR; }

    remove(path);   /* rename() over an existing file is not portable (FAT) */
    if (rename(tmp, path) != 0) return SAVE_IO_ERROR;
    return SAVE_OK;
}

SaveResult save_write(const World *w, const char *path) {
    return write_file(path, SAVE_MAGIC, SAVE_VERSION, w, sizeof(World));
}

#define CAMPAIGN_MAGIC "MDCA"
#define CAMPAIGN_VERSION 1

SaveResult campaign_write(const Campaign *c, const char *path) {
    return write_file(path, CAMPAIGN_MAGIC, CAMPAIGN_VERSION, c, sizeof(Campaign));
}

SaveResult campaign_read(Campaign *c, const char *path) {
    static Campaign tmp;
    FILE *f = fopen(path, "rb");
    if (!f) return SAVE_NO_FILE;
    SaveHeader h;
    int ok = fread(&h, sizeof(h), 1, f) == 1;
    if (!ok || memcmp(h.magic, CAMPAIGN_MAGIC, 4) != 0 || h.version != CAMPAIGN_VERSION ||
        h.size != sizeof(Campaign)) {
        fclose(f);
        return SAVE_BAD_FORMAT;
    }
    ok = fread(&tmp, sizeof(tmp), 1, f) == 1;
    fclose(f);
    if (!ok) return SAVE_IO_ERROR;
    if (fnv1a(&tmp, sizeof(tmp)) != h.checksum) return SAVE_CORRUPT;
    for (int s = 0; s < SECTOR_COUNT; s++)
        if (tmp.captured[s] > 1) return SAVE_CORRUPT;
    for (int b = 0; b < BLOCK_COUNT; b++)
        for (int i = 0; i < ITEM_COUNT; i++)
            if ((uint32_t)tmp.research_done[b][i] * RESEARCH_SCALE(b, i) > tech_tree[b].cost[i]) return SAVE_CORRUPT;
    *c = tmp;
    return SAVE_OK;
}

/* Versions 4 to 6 had OLD_BLOCK_COUNT blocks and lack the fields added
 * later at the end (v5 research_done, v6 items_unlocked): move their
 * per-block arrays to their version 7 place. */
#define OLD_SIZE(end) (((end) + _Alignof(WorldV7) - 1) / _Alignof(WorldV7) * _Alignof(WorldV7))
#define OLD_BLOCK_COUNT 19
static size_t v4_done_off(void) { return (offsetof(WorldV7, unlocked) + OLD_BLOCK_COUNT + 1) & ~(size_t)1; }
static size_t v4_done_size(void) { return (size_t)OLD_BLOCK_COUNT * V7_ITEM_COUNT * sizeof(uint16_t); }

static size_t old_size(uint32_t version) {
    size_t items_off = v4_done_off() + v4_done_size();
    switch (version) {
        case 4: return OLD_SIZE(offsetof(WorldV7, unlocked) + OLD_BLOCK_COUNT);
        case 5: return OLD_SIZE(items_off);
        case 6: return OLD_SIZE(items_off + V7_ITEM_COUNT);
        case 7: return sizeof(WorldV7);
        default: return 0;
    }
}

static void upgrade_v4(WorldV7 *v, int version) {
    uint8_t *raw = (uint8_t *)v;
    size_t done_off = v4_done_off(), done_size = v4_done_size();
    uint8_t items[V7_ITEM_COUNT] = {0};
    if (version >= 6) memcpy(items, raw + done_off + done_size, V7_ITEM_COUNT);
    if (version >= 5) memmove(v->research_done, raw + done_off, done_size);
    else memset(v->research_done, 0, done_size);
    memset(v->unlocked + OLD_BLOCK_COUNT, 0, V7_BLOCK_COUNT - OLD_BLOCK_COUNT);
    memset(v->research_done[OLD_BLOCK_COUNT], 0, (V7_BLOCK_COUNT - OLD_BLOCK_COUNT) * sizeof(v->research_done[0]));
    memcpy(v->items_unlocked, items, V7_ITEM_COUNT);
}

/* version 7 -> version 8 (into `w`, which must not overlap `v`).
 * New items, blocks and bullet types were added after the old ones, so the
 * numbers stay valid. Turrets kept their target in slot_item[2], now an
 * ammo slot: they find their target again. */
static void upgrade_v7(WorldV8 *w, const WorldV7 *v) {
    memset(w, 0, sizeof(*w));
    memcpy(w->tiles, v->tiles, sizeof(w->tiles));
    for (int i = 0; i < WORLD_W * WORLD_H; i++) {
        TileV8 *t = &w->tiles[i];
        if (t->part == 0 && (t->block == BLOCK_DUO || t->block == BLOCK_SCATTER || t->block == BLOCK_HAIL)) {
            t->slot_item[2] = 0;
            t->aux = 0;
            t->progress = 0;
        }
    }
    memcpy(w->core_items, v->core_items, sizeof(v->core_items));
    w->core_x = v->core_x;
    w->core_y = v->core_y;
    w->tick = v->tick;
    memcpy(w->units, v->units, sizeof(w->units));
    for (int i = 0; i < V9_MAX_BULLETS; i++) {
        const BulletV7 *o = &v->bullets[i];
        BulletV9 *b = &w->bullets[i];
        b->x = o->x; b->y = o->y; b->vx = o->vx; b->vy = o->vy;
        b->alive = o->alive; b->type = o->type; b->team = o->team; b->life = o->life;
        b->aim_x = o->aim_x; b->aim_y = o->aim_y;
    }
    memcpy(w->flow, v->flow, sizeof(w->flow));
    w->flow_dirty = 1;
    w->game_over = v->game_over;
    w->spawn_x = v->spawn_x;
    w->spawn_y = v->spawn_y;
    w->wave = v->wave;
    w->wave_timer = v->wave_timer;
    w->rng = v->rng;
    w->goal_x = v->goal_x;
    w->goal_y = v->goal_y;
    w->mine_x = v->mine_x;
    w->mine_y = v->mine_y;
    w->stack_item = v->stack_item;
    w->stack_amount = v->stack_amount;
    w->mine_timer = v->mine_timer;
    w->respawn_timer = v->respawn_timer;
    memcpy(w->bridges, v->bridges, sizeof(w->bridges));
    memcpy(w->power_graph, v->power_graph, sizeof(w->power_graph));
    memcpy(w->power_sat, v->power_sat, sizeof(w->power_sat));
    w->power_dirty = 1;
    memcpy(w->unlocked, v->unlocked, V7_BLOCK_COUNT);
    for (int b = 0; b < V7_BLOCK_COUNT; b++) memcpy(w->research_done[b], v->research_done[b], sizeof(v->research_done[b]));
    memcpy(w->items_unlocked, v->items_unlocked, V7_ITEM_COUNT);
}

/* version 8 -> version 9. Items and blocks keep their numbers; crafters
 * move their output from slot_item[3] to `item`. */
static void upgrade_v8(WorldV9 *w, const WorldV8 *v) {
    memset(w, 0, sizeof(*w));
    for (int i = 0; i < WORLD_W * WORLD_H; i++) {
        const TileV8 *o = &v->tiles[i];
        Tile *t = &w->tiles[i];
        t->floor = o->floor; t->ore = o->ore; t->block = o->block; t->part = o->part;
        t->rot = o->rot; t->item = o->item; t->progress = o->progress; t->aux = o->aux;
        t->timer = o->timer; t->health = o->health;
        memcpy(t->slot_item, o->slot_item, 4);
        memcpy(t->slot_time, o->slot_time, 4);
        if (t->part == 0 && crafter_def(t->block)) {
            t->item = t->slot_item[3];
            t->slot_item[3] = 0;
        }
    }
    memcpy(w->core_items, v->core_items, sizeof(v->core_items));
    w->core_x = v->core_x;
    w->core_y = v->core_y;
    w->tick = v->tick;
    memcpy(w->units, v->units, sizeof(w->units));
    memcpy(w->bullets, v->bullets, sizeof(w->bullets));
    memcpy(w->flow, v->flow, sizeof(w->flow));
    w->flow_dirty = 1;
    w->game_over = v->game_over;
    w->spawn_x = v->spawn_x;
    w->spawn_y = v->spawn_y;
    w->wave = v->wave;
    w->wave_timer = v->wave_timer;
    w->rng = v->rng;
    w->goal_x = v->goal_x;
    w->goal_y = v->goal_y;
    w->mine_x = v->mine_x;
    w->mine_y = v->mine_y;
    w->stack_item = v->stack_item;
    w->stack_amount = v->stack_amount;
    w->mine_timer = v->mine_timer;
    w->respawn_timer = v->respawn_timer;
    memcpy(w->bridges, v->bridges, sizeof(w->bridges));
    memcpy(w->power_graph, v->power_graph, sizeof(w->power_graph));
    memcpy(w->power_sat, v->power_sat, sizeof(w->power_sat));
    w->power_dirty = 1;
    memcpy(w->unlocked, v->unlocked, V8_BLOCK_COUNT);
    for (int b = 0; b < V8_BLOCK_COUNT; b++) memcpy(w->research_done[b], v->research_done[b], sizeof(v->research_done[b]));
    memcpy(w->items_unlocked, v->items_unlocked, V8_ITEM_COUNT);
}

/* the fields units and bullets had before version 10; the rest start
 * empty (no second weapon, no task) */
void save_unit_from_v9(Unit *u, const void *old) {
    const UnitV9 *o = old;
    memset(u, 0, sizeof(*u));
    u->x = o->x; u->y = o->y; u->vx = o->vx; u->vy = o->vy;
    u->health = o->health; u->shield = o->shield;
    u->alive = o->alive; u->team = o->team; u->type = o->type; u->angle = o->angle;
    u->reload = o->reload; u->gun = o->gun; u->retarget = o->retarget; u->burst = o->burst;
    u->target_x = o->target_x; u->target_y = o->target_y; u->target_unit = o->target_unit;
    u->burst_timer = o->burst_timer;
    u->task_x = u->task_y = -1;
}

/* version 9 -> the current World (into `w`, which must not overlap `v`) */
static void upgrade_v9(World *w, const WorldV9 *v) {
    memset(w, 0, sizeof(*w));
    memcpy(w->tiles, v->tiles, sizeof(w->tiles));
    memcpy(w->core_items, v->core_items, sizeof(w->core_items));
    w->core_x = v->core_x;
    w->core_y = v->core_y;
    w->tick = v->tick;
    for (int i = 0; i < V9_MAX_UNITS; i++) save_unit_from_v9(&w->units[i], &v->units[i]);
    for (int i = V9_MAX_UNITS; i < MAX_UNITS; i++) w->units[i].task_x = w->units[i].task_y = -1;
    for (int i = 0; i < V9_MAX_BULLETS; i++) {
        const BulletV9 *o = &v->bullets[i];
        Bullet *b = &w->bullets[i];
        b->x = o->x; b->y = o->y; b->vx = o->vx; b->vy = o->vy;
        b->alive = o->alive; b->type = o->type; b->team = o->team; b->life = o->life;
        b->aim_x = o->aim_x; b->aim_y = o->aim_y;
        b->hit[0] = o->hit_lo;
        b->hit[1] = o->hit_hi;
    }
    memcpy(w->flow, v->flow, sizeof(w->flow));
    w->flow_dirty = 1;
    w->game_over = v->game_over;
    w->spawn_x = v->spawn_x;
    w->spawn_y = v->spawn_y;
    w->wave = v->wave;
    w->wave_timer = v->wave_timer;
    w->rng = v->rng;
    w->goal_x = v->goal_x;
    w->goal_y = v->goal_y;
    w->mine_x = v->mine_x;
    w->mine_y = v->mine_y;
    w->stack_item = v->stack_item;
    w->stack_amount = v->stack_amount;
    w->mine_timer = v->mine_timer;
    w->respawn_timer = v->respawn_timer;
    memcpy(w->bridges, v->bridges, sizeof(w->bridges));
    memcpy(w->power_graph, v->power_graph, sizeof(w->power_graph));
    memcpy(w->power_sat, v->power_sat, sizeof(w->power_sat));
    w->power_dirty = 1;
    memcpy(w->unlocked, v->unlocked, sizeof(w->unlocked));
    memcpy(w->research_done, v->research_done, sizeof(w->research_done));
    memcpy(w->items_unlocked, v->items_unlocked, sizeof(w->items_unlocked));
    memcpy(w->storages, v->storages, sizeof(w->storages));
    memcpy(w->liquids_unlocked, v->liquids_unlocked, sizeof(w->liquids_unlocked));
}

SaveResult save_read(World *w, const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return SAVE_NO_FILE;
    SaveHeader h;
    if (fread(&h, sizeof(h), 1, f) != 1) { fclose(f); return SAVE_BAD_FORMAT; }
    int current = h.version == SAVE_VERSION && h.size == sizeof(World);
    int old = h.version >= 4 && h.version <= 7 && h.size == old_size(h.version) ? (int)h.version
            : h.version == 8 && h.size == sizeof(WorldV8) ? 8
            : h.version == 9 && h.size == sizeof(WorldV9) ? 9 : 0;
    if (memcmp(h.magic, SAVE_MAGIC, 4) != 0 || (!current && !old)) {
        fclose(f);
        return SAVE_BAD_FORMAT;
    }
    Scratch *scratch = calloc(1, sizeof(Scratch));
    if (!scratch) { fclose(f); return SAVE_IO_ERROR; }
    int ok = fread(scratch, h.size, 1, f) == 1;
    fclose(f);
    SaveResult r = SAVE_OK;
    if (!ok) r = SAVE_IO_ERROR;
    else if (fnv1a(scratch, h.size) != h.checksum) r = SAVE_CORRUPT;
    else if (old) {
        Upgrade *u = malloc(sizeof(Upgrade));
        if (!u) {
            r = SAVE_IO_ERROR;
        } else {
            if (old < 9) {
                if (old < 8) {
                    u->v7 = scratch->v7;
                    if (old < 7) upgrade_v4(&u->v7, old);
                    upgrade_v7(&u->v8, &u->v7);
                } else {
                    u->v8 = scratch->v8;
                }
                upgrade_v8(&u->v9, &u->v8);
            } else {
                u->v9 = scratch->v9;
            }
            upgrade_v9(&scratch->now, &u->v9);
            free(u);
            if (old < 6) world_sync_unlocks(&scratch->now);
        }
    }
    if (r == SAVE_OK && !save_validate(&scratch->now)) r = SAVE_CORRUPT;
    if (r == SAVE_OK) memcpy(w, &scratch->now, sizeof(World));
    free(scratch);
    return r;
}

static int in_map(int x, int y) { return x >= 0 && y >= 0 && x < WORLD_W && y < WORLD_H; }

int save_validate(const World *w) {
    for (int i = 0; i < WORLD_W * WORLD_H; i++) {
        const Tile *t = &w->tiles[i];
        if (t->floor >= FLOOR_COUNT || t->ore >= ORE_COUNT || t->block >= BLOCK_COUNT ||
            t->item >= ITEM_COUNT)
            return 0;
        int size = block_defs[t->block].size;
        if (size < 1) size = 1;
        if (t->part >= size * size) return 0;
        /* every part of a multi-tile block must point at a real origin */
        int ox = i % WORLD_W - t->part % size, oy = i / WORLD_W - t->part / size;
        if (!in_map(ox, oy) || w->tiles[oy * WORLD_W + ox].block != t->block) return 0;
        if ((block_is_sorter(t->block) || t->block == BLOCK_UNLOADER) && t->aux >= ITEM_COUNT) return 0;
        if (uses_storage(t->block) && t->part == 0 && t->timer >= MAX_STORAGE) return 0;
        if (t->block == BLOCK_MASS_DRIVER && t->part == 0 &&
            (t->aux > DRIVER_SHOOTING || t->progress > DRIVER_RELOAD || t->slot_item[0] > WORLD_W ||
             t->slot_item[1] >= WORLD_H))
            return 0;
        if (t->block == BLOCK_PLASTANIUM_CONVEYOR && (t->progress > STACK_CAPACITY || t->aux > 5 ||
                                                     t->timer > STACK_RECHARGE))
            return 0;
        if (block_is_item_bridge(t->block) && t->part == 0 &&
            (t->timer >= MAX_BRIDGES || t->rot > 3 || t->aux > bridge_range(t->block)))
            return 0;
        if (t->block == BLOCK_COMBUSTION_GENERATOR && t->item >= ITEM_COUNT) return 0;
        if (t->liquid >= LIQUID_COUNT) return 0;
        if (block_is_liquid_bridge(t->block) && (t->rot > 3 || t->aux > bridge_range(t->block))) return 0;
        if (t->block == BLOCK_THORIUM_REACTOR && t->part == 0 && t->timer > 10000) return 0;
        if (t->block == BLOCK_IMPACT_REACTOR && t->part == 0 && t->timer > IMPACT_WARMUP_MAX) return 0;
        /* a construction site: a buildable block of its size */
        if (block_is_construct(t->block) && t->part == 0 &&
            (t->aux >= BLOCK_COUNT || !block_defs[t->aux].buildable || block_defs[t->aux].size != size ||
             ((uint32_t)t->timer << 8 | t->slot_time[0]) > CONSTRUCT_MAX))
            return 0;
        /* a unit inside a factory or reconstructor, and the plan */
        if ((factory_def(t->block) || reconstructor_def(t->block)) && t->part == 0 &&
            (t->progress > UNIT_TYPE_COUNT || (factory_def(t->block) && t->aux >= factory_def(t->block)->plan_count)))
            return 0;
    }
    if (!in_map(w->core_x, w->core_y) || !in_map(w->spawn_x, w->spawn_y)) return 0;
    if (w->sector.id > SECTOR_COUNT || w->sector.captured > 1 || w->sector.spawn_count > MAX_SPAWNS ||
        w->sector.done >> SECTOR_COUNT)
        return 0;
    for (int i = 0; i + 1 < w->sector.spawn_count; i++)
        if (!in_map(w->sector.spawn_x[i], w->sector.spawn_y[i])) return 0;
    for (int i = 0; i < MAX_UNITS; i++) {
        const Unit *u = &w->units[i];
        if (u->alive && (!in_map(u->x / SUB_PER_TILE, u->y / SUB_PER_TILE) || u->x < 0 || u->y < 0 ||
                         u->type >= UNIT_TYPE_COUNT))
            return 0;
        if (u->task_x >= WORLD_W || u->task_y >= WORLD_H || (u->alive && u->item >= ITEM_COUNT))
            return 0;
        if (u->target_unit >= MAX_UNITS || !in_map(u->target_x < 0 ? 0 : u->target_x, u->target_y < 0 ? 0 : u->target_y))
            return 0;
    }
    for (int i = 0; i < MAX_BRIDGES; i++)
        if (w->bridges[i].head >= BRIDGE_BUFFER || w->bridges[i].count > BRIDGE_BUFFER) return 0;
    for (int i = 0; i < MAX_BRIDGES; i++)
        for (int k = 0; k < BRIDGE_BUFFER; k++)
            if (w->bridges[i].items[k] >= ITEM_COUNT) return 0;
    for (int i = 0; i < MAX_BULLETS; i++)
        if (w->bullets[i].alive && w->bullets[i].type >= BULLET_TYPE_COUNT) return 0;
    for (int i = 0; i < MAX_DRIVER_SHOTS; i++) {
        const DriverShot *s = &w->shots[i];
        if (s->used && (!in_map(s->fx, s->fy) || !in_map(s->tx, s->ty) ||
                        (s->bullet != SHOT_NO_BULLET && s->bullet >= MAX_BULLETS)))
            return 0;
    }
    if (w->rebuild_count > MAX_REBUILD || w->plan_count > MAX_PLANS) return 0;
    for (int i = 0; i < w->plan_count; i++)
        if (!in_map(w->plans[i].x, w->plans[i].y) || w->plans[i].block >= BLOCK_COUNT ||
            w->plans[i].config >= ITEM_COUNT ||
            (!(w->plans[i].flags & PLAN_BREAKING) && !block_defs[w->plans[i].block].buildable))
            return 0;
    for (int i = 0; i < w->rebuild_count; i++)
        if (!in_map(w->rebuild[i].x, w->rebuild[i].y) || w->rebuild[i].block >= BLOCK_COUNT ||
            !block_defs[w->rebuild[i].block].buildable || w->rebuild[i].rot > 3)
            return 0;
    if (w->mine_x >= WORLD_W || w->mine_y >= WORLD_H || w->stack_item >= ITEM_COUNT ||
        w->stack_amount > SHIP_ITEM_CAPACITY_MAX)
        return 0;
    for (int i = 0; i < ITEM_SLOTS; i++)
        if (w->core_items[i] > CORE_CAPACITY_MAX || (i >= ITEM_COUNT && w->core_items[i])) return 0;
    for (int b = 0; b < BLOCK_COUNT; b++)
        for (int i = 0; i < ITEM_COUNT; i++)
            if ((uint32_t)w->research_done[b][i] * RESEARCH_SCALE(b, i) > tech_tree[b].cost[i]) return 0;
    return w->wave >= 0;
}

const char *save_result_text(SaveResult r) {
    switch (r) {
        case SAVE_OK:         return "Partida guardada";
        case SAVE_NO_FILE:    return "No hay partida guardada";
        case SAVE_IO_ERROR:   return "Error al escribir la tarjeta";
        case SAVE_BAD_FORMAT: return "Guardado de otra version";
        case SAVE_CORRUPT:    return "Guardado danado";
    }
    return "";
}
