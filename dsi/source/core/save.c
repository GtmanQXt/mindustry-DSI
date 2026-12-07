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

/* The world is packed: over a 256x256 map it takes 1.6 MB, most of it the
 * same few tiles. Each byte is first XORed with the one sizeof(Tile)
 * before it (a tile like the previous one turns into zeros), then the
 * zeros are run-length coded: a byte n < 128 is followed by n + 1 bytes
 * as they are; n >= 128 stands for n - 127 zeros. */
#define PACK_STRIDE sizeof(Tile)

typedef struct {
    FILE *f;
    uint8_t buf[8192];   /* fewer, bigger writes to the card */
    int n, ok;
} Out;

static void out_byte(Out *o, uint8_t b) {
    o->buf[o->n++] = b;
    if (o->n == (int)sizeof(o->buf)) {
        if (fwrite(o->buf, (size_t)o->n, 1, o->f) != 1) o->ok = 0;
        o->n = 0;
    }
}

static void pack(Out *o, const uint8_t *in, size_t size) {
    uint8_t lit[128];
    int nlit = 0;
    size_t zeros = 0;
    for (size_t i = 0; i <= size; i++) {
        /* most of the map repeats the tile before: whole words of zeros at
         * once (the autosave of each wave stalled the DS byte by byte) */
        if (!nlit && i >= PACK_STRIDE && !(i & 3))
            while (i + 4 <= size) {
                uint32_t a, b;
                memcpy(&a, in + i, 4);
                memcpy(&b, in + i - PACK_STRIDE, 4);
                if (a != b) break;
                zeros += 4;
                i += 4;
            }
        int end = i == size;
        uint8_t b = end ? 0 : (uint8_t)(in[i] ^ (i >= PACK_STRIDE ? in[i - PACK_STRIDE] : 0));
        /* a run of zeros ends, or the literals fill up */
        if (end || b) {
            while (zeros) {
                size_t k = zeros > 128 ? 128 : zeros;
                out_byte(o, (uint8_t)(127 + k));
                zeros -= k;
            }
        }
        if (nlit && (end || !b || nlit == 128)) {
            out_byte(o, (uint8_t)(nlit - 1));
            for (int k = 0; k < nlit; k++) out_byte(o, lit[k]);
            nlit = 0;
        }
        if (end) break;
        if (b) lit[nlit++] = b;
        else zeros++;
    }
}

/* the bytes of `out` (size bytes) from f; 0 if the data is short or wrong */
static int unpack(FILE *f, uint8_t *out, size_t size) {
    size_t i = 0;
    int c;
    while (i < size && (c = fgetc(f)) != EOF) {
        if (c < 128) {
            if (i + (size_t)c + 1 > size || fread(out + i, (size_t)c + 1, 1, f) != 1) return 0;
            i += (size_t)c + 1;
        } else {
            if (i + (size_t)c - 127 > size) return 0;
            memset(out + i, 0, (size_t)c - 127);
            i += (size_t)c - 127;
        }
    }
    if (i != size) return 0;
    for (i = PACK_STRIDE; i < size; i++) out[i] ^= out[i - PACK_STRIDE];
    return 1;
}

SaveResult save_write(const World *w, const char *path) {
    char tmp[256];
    if (snprintf(tmp, sizeof(tmp), "%s.tmp", path) >= (int)sizeof(tmp)) return SAVE_IO_ERROR;
    SaveHeader h;
    memcpy(h.magic, SAVE_MAGIC, 4);
    h.version = SAVE_VERSION;
    h.size = (uint32_t)sizeof(World);
    h.checksum = fnv1a(w, sizeof(World));

    static Out o;   /* not on the stack: the DS's is 16 KB */
    o.f = fopen(tmp, "wb");
    o.n = 0;
    o.ok = 1;
    if (!o.f) return SAVE_IO_ERROR;
    if (fwrite(&h, sizeof(h), 1, o.f) != 1) o.ok = 0;
    pack(&o, (const uint8_t *)w, sizeof(World));
    if (o.n && fwrite(o.buf, (size_t)o.n, 1, o.f) != 1) o.ok = 0;
    if (fclose(o.f) != 0) o.ok = 0;
    if (!o.ok) { remove(tmp); return SAVE_IO_ERROR; }
    remove(path);
    if (rename(tmp, path) != 0) return SAVE_IO_ERROR;
    return SAVE_OK;
}

#define CAMPAIGN_MAGIC "MDCA"
#define CAMPAIGN_VERSION 2
/* version 1: without the imports at the end */
#define CAMPAIGN_V1_SIZE (sizeof(Campaign) - sizeof(((Campaign *)0)->imports))

SaveResult campaign_write(const Campaign *c, const char *path) {
    return write_file(path, CAMPAIGN_MAGIC, CAMPAIGN_VERSION, c, sizeof(Campaign));
}

SaveResult campaign_read(Campaign *c, const char *path) {
    static Campaign tmp;
    FILE *f = fopen(path, "rb");
    if (!f) return SAVE_NO_FILE;
    SaveHeader h;
    int ok = fread(&h, sizeof(h), 1, f) == 1;
    size_t size = !ok ? 0 : h.version == CAMPAIGN_VERSION ? sizeof(Campaign) : h.version == 1 ? CAMPAIGN_V1_SIZE : 0;
    if (!ok || memcmp(h.magic, CAMPAIGN_MAGIC, 4) != 0 || !size || h.size != size) {
        fclose(f);
        return SAVE_BAD_FORMAT;
    }
    memset(&tmp, 0, sizeof(tmp));
    ok = fread(&tmp, size, 1, f) == 1;
    fclose(f);
    if (!ok) return SAVE_IO_ERROR;
    if (fnv1a(&tmp, size) != h.checksum) return SAVE_CORRUPT;
    for (int s = 0; s < SECTOR_COUNT; s++)
        if (tmp.captured[s] > 1) return SAVE_CORRUPT;
    for (int b = 0; b < BLOCK_COUNT; b++)
        for (int i = 0; i < ITEM_COUNT; i++)
            if ((uint32_t)tmp.research_done[b][i] * RESEARCH_SCALE(b, i) > tech_tree[b].cost[i]) return SAVE_CORRUPT;
    *c = tmp;
    return SAVE_OK;
}

SaveResult save_read(World *w, const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return SAVE_NO_FILE;
    SaveHeader h;
    if (fread(&h, sizeof(h), 1, f) != 1) { fclose(f); return SAVE_BAD_FORMAT; }
    /* saves before version 11 are of the 64x64 world: they do not load;
     * version 11 has no logic at the end */
    size_t size = h.version == SAVE_VERSION ? sizeof(World) : h.version == 11 ? WORLD_V11_SIZE : 0;
    if (memcmp(h.magic, SAVE_MAGIC, 4) != 0 || !size || h.size != size) {
        fclose(f);
        return SAVE_BAD_FORMAT;
    }
    /* read aside, so a bad file never touches the game in progress */
    World *tmp = calloc(1, sizeof(World));
    if (!tmp) { fclose(f); return SAVE_IO_ERROR; }
    int ok = unpack(f, (uint8_t *)tmp, size);
    fclose(f);
    SaveResult r = !ok ? SAVE_CORRUPT
                 : fnv1a(tmp, size) != h.checksum || !save_validate(tmp) ? SAVE_CORRUPT
                 : SAVE_OK;
    if (r == SAVE_OK) { memcpy(w, tmp, sizeof(World)); world_blocks_changed(); }
    free(tmp);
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
        if (block_is_conveyor(t->block)) {
            if (t->aux > CONVEYOR_CAPACITY) return 0;
            for (int k = 0; k < t->aux; k++)
                if (t->slot_item[k] >= ITEM_COUNT || t->slot_time[k] > CONVEYOR_ONE) return 0;
        }
        if (uses_storage(t->block) && t->part == 0 && t->timer >= MAX_STORAGE) return 0;
        if (t->block == BLOCK_MASS_DRIVER && t->part == 0 &&
            (t->aux > DRIVER_SHOOTING || t->progress > DRIVER_RELOAD))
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
