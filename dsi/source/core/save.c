/*
 * Mindustry DSi - saving and loading a game (see save.h).
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include "save.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#define SAVE_MAGIC "MDSI"

typedef struct {
    char magic[4];
    uint32_t version;
    uint32_t size;      /* sizeof(World) */
    uint32_t checksum;  /* FNV-1a of the World bytes */
} SaveHeader;

/* the world is copied here while reading, so a bad file never touches the
 * game in progress (static: too big for the DS stack) */
static World scratch;

static uint32_t fnv1a(const void *data, size_t n) {
    const uint8_t *p = data;
    uint32_t h = 2166136261u;
    while (n--) { h ^= *p++; h *= 16777619u; }
    return h;
}

SaveResult save_write(const World *w, const char *path) {
    char tmp[256];
    if (snprintf(tmp, sizeof(tmp), "%s.tmp", path) >= (int)sizeof(tmp)) return SAVE_IO_ERROR;

    SaveHeader h;
    memcpy(h.magic, SAVE_MAGIC, 4);
    h.version = SAVE_VERSION;
    h.size = (uint32_t)sizeof(World);
    h.checksum = fnv1a(w, sizeof(World));

    FILE *f = fopen(tmp, "wb");
    if (!f) return SAVE_IO_ERROR;
    int ok = fwrite(&h, sizeof(h), 1, f) == 1 && fwrite(w, sizeof(World), 1, f) == 1;
    if (fclose(f) != 0) ok = 0;
    if (!ok) { remove(tmp); return SAVE_IO_ERROR; }

    remove(path);   /* rename() over an existing file is not portable (FAT) */
    if (rename(tmp, path) != 0) return SAVE_IO_ERROR;
    return SAVE_OK;
}

SaveResult save_read(World *w, const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return SAVE_NO_FILE;
    SaveHeader h;
    if (fread(&h, sizeof(h), 1, f) != 1) { fclose(f); return SAVE_BAD_FORMAT; }
    /* version 4 is the same World without research_done (its last field) */
    size_t v4_size = (offsetof(World, unlocked) + BLOCK_COUNT + _Alignof(World) - 1) / _Alignof(World) *
                     _Alignof(World);
    int current = h.version == SAVE_VERSION && h.size == sizeof(World);
    int v4 = h.version == 4 && h.size == v4_size;
    if (memcmp(h.magic, SAVE_MAGIC, 4) != 0 || (!current && !v4)) {
        fclose(f);
        return SAVE_BAD_FORMAT;
    }
    memset(&scratch, 0, sizeof(scratch));
    int ok = fread(&scratch, h.size, 1, f) == 1;
    fclose(f);
    if (!ok) return SAVE_IO_ERROR;
    if (fnv1a(&scratch, h.size) != h.checksum) return SAVE_CORRUPT;
    if (v4) memset(scratch.research_done, 0, sizeof(scratch.research_done));
    if (!save_validate(&scratch)) return SAVE_CORRUPT;
    memcpy(w, &scratch, sizeof(World));
    return SAVE_OK;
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
        if (t->block == BLOCK_SORTER && t->aux >= ITEM_COUNT) return 0;
        if (t->block == BLOCK_BRIDGE && t->part == 0 &&
            (t->timer >= MAX_BRIDGES || t->rot > 3 || t->aux > BRIDGE_RANGE))
            return 0;
        if (t->block == BLOCK_COMBUSTION_GENERATOR && t->item >= ITEM_COUNT) return 0;
    }
    if (!in_map(w->core_x, w->core_y) || !in_map(w->spawn_x, w->spawn_y)) return 0;
    for (int i = 0; i < MAX_UNITS; i++) {
        const Unit *u = &w->units[i];
        if (u->alive && (!in_map(u->x / SUB_PER_TILE, u->y / SUB_PER_TILE) || u->x < 0 || u->y < 0 ||
                         u->type >= UNIT_TYPE_COUNT))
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
    if (w->mine_x >= WORLD_W || w->mine_y >= WORLD_H || w->stack_item >= ITEM_COUNT ||
        w->stack_amount > ALPHA_ITEM_CAPACITY)
        return 0;
    for (int i = 0; i < ITEM_COUNT; i++)
        if (w->core_items[i] > CORE_CAPACITY) return 0;
    for (int b = 0; b < BLOCK_COUNT; b++)
        for (int i = 0; i < ITEM_COUNT; i++)
            if (w->research_done[b][i] > tech_tree[b].cost[i]) return 0;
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
