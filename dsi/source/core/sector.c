/*
 * Mindustry DSi - the Serpulo campaign (see sector.h).
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include "sector.h"
#include "combat.h"

#include <stdio.h>
#include <string.h>

/* SerpuloTechTree.java: the sector nodes and their objectives */
const SectorDef sector_defs[SECTOR_COUNT] = {
    [SECTOR_GROUND_ZERO]      = { "Ground Zero", -1, { 0 } },
    [SECTOR_FROZEN_FOREST]    = { "Frozen Forest", SECTOR_GROUND_ZERO, { BLOCK_JUNCTION, BLOCK_ROUTER } },
    [SECTOR_CRATERS]          = { "The Craters", SECTOR_FROZEN_FOREST, { BLOCK_MENDER, BLOCK_COMBUSTION_GENERATOR } },
    [SECTOR_BIOMASS_FACILITY] = { "Biomass Facility", SECTOR_CRATERS,
                                  { BLOCK_POWER_NODE, BLOCK_STEAM_GENERATOR, BLOCK_SCATTER, BLOCK_GRAPHITE_PRESS } },
};

void campaign_init(Campaign *c) {
    memset(c, 0, sizeof(*c));
    for (int b = 0; b < BLOCK_COUNT; b++)
        c->unlocked[b] = tech_tree[b].parent == BLOCK_CORE && !block_is_core(b);
}

int campaign_sector_open(const Campaign *c, SectorId s) {
    const SectorDef *d = &sector_defs[s];
    if (d->after >= 0 && !c->captured[d->after]) return 0;
    for (int i = 0; i < SECTOR_MAX_RESEARCH; i++)
        if (d->research[i] && !c->unlocked[d->research[i]]) return 0;
    return 1;
}

void campaign_sector_missing(const Campaign *c, SectorId s, char *out, int size) {
    const SectorDef *d = &sector_defs[s];
    out[0] = 0;
    if (d->after >= 0 && !c->captured[d->after]) {
        snprintf(out, (size_t)size, "Capturar %s", sector_defs[d->after].label);
        return;
    }
    for (int i = 0; i < SECTOR_MAX_RESEARCH; i++)
        if (d->research[i] && !c->unlocked[d->research[i]]) {
            snprintf(out, (size_t)size, "Investigar %s", block_defs[d->research[i]].label);
            return;
        }
}

static uint8_t done_mask(const Campaign *c) {
    uint8_t m = 0;
    for (int s = 0; s < SECTOR_COUNT; s++)
        if (c->captured[s]) m |= (uint8_t)(1u << s);
    return m;
}

void sector_start(World *w, const Campaign *c, SectorId s) {
    const SectorMap *m = &sector_maps[s];
    memset(w, 0, sizeof(*w));
    world_blocks_changed();
    w->map_w = m->w;
    w->map_h = m->h;
    /* outside the map: rock */
    for (int i = 0; i < WORLD_W * WORLD_H; i++) {
        w->tiles[i].floor = FLOOR_STONE;
        w->tiles[i].block = BLOCK_ROCK;
    }
    const uint8_t *p = m->data;
    for (int pass = 0; pass < 2; pass++)
        for (int n = 0, total = m->w * m->h; n < total; p += 2)
            for (int k = 0; k <= p[0] && n < total; k++, n++) {
                Tile *t = &w->tiles[(n / m->w) * WORLD_W + n % m->w];
                if (pass == 1) { t->ore = p[1] & 0x7f; if (p[1] & 0x80) t->flags |= TILE_BOULDER; continue; }
                t->floor = (uint8_t)(p[1] & 15);
                t->block = p[1] >> 4 ? BLOCK_ROCK : BLOCK_AIR;
                t->aux = (uint8_t)(p[1] >> 4 ? (p[1] >> 4) - 1 : 0);   /* ROCK_* */
            }
    /* the core shard (the converter left its tiles clear) */
    w->core_x = m->core_x;
    w->core_y = m->core_y;
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
            Tile *t = world_tile(w, w->core_x + dx, w->core_y + dy);
            t->block = BLOCK_CORE;
            t->ore = ORE_NONE;
            t->part = (uint8_t)((dy + 1) * CORE_SIZE + (dx + 1));
        }
    world_tile(w, w->core_x - 1, w->core_y - 1)->health = block_defs[BLOCK_CORE].health;
    /* the buildings of the map: the abandoned ones (Team.derelict) and
     * those of ours some maps start with */
    for (int k = 0; k < m->building_count; k++) {
        const MapBuilding *b = &m->buildings[k];
        world_place_map(w, (BlockId)b->block, b->x, b->y, b->rot, b->derelict);
    }
    for (int i = 0; i < ITEM_COUNT; i++) w->core_items[i] = m->loadout[i];

    w->sector.id = (uint8_t)(s + 1);
    campaign_apply(c, w);

    /* the spawns: the first is World.spawn_x, spawn_y */
    w->spawn_x = m->spawn_x[0];
    w->spawn_y = m->spawn_y[0];
    w->sector.spawn_count = m->spawn_count;
    for (int i = 1; i < m->spawn_count && i < MAX_SPAWNS; i++) {
        w->sector.spawn_x[i - 1] = m->spawn_x[i];
        w->sector.spawn_y[i - 1] = m->spawn_y[i];
    }
    combat_init(w, 0x5eed0000u + (uint32_t)s);
}

void campaign_apply(const Campaign *c, World *w) {
    if (!w->sector.id) return;
    memcpy(w->unlocked, c->unlocked, sizeof(w->unlocked));
    memcpy(w->research_done, c->research_done, sizeof(w->research_done));
    memcpy(w->items_unlocked, c->items_unlocked, sizeof(w->items_unlocked));
    memcpy(w->liquids_unlocked, c->liquids_unlocked, sizeof(w->liquids_unlocked));
    w->sector.done = done_mask(c);
    memcpy(w->imports, c->imports[w->sector.id - 1], sizeof(w->imports));
    if (c->captured[w->sector.id - 1]) w->sector.captured = 1;
    world_sync_unlocks(w);
}

void campaign_store(Campaign *c, World *w) {
    if (!w->sector.id) return;
    memcpy(c->unlocked, w->unlocked, sizeof(c->unlocked));
    memcpy(c->research_done, w->research_done, sizeof(c->research_done));
    memcpy(c->items_unlocked, w->items_unlocked, sizeof(c->items_unlocked));
    memcpy(c->liquids_unlocked, w->liquids_unlocked, sizeof(c->liquids_unlocked));
    if (w->sector.captured) c->captured[w->sector.id - 1] = 1;
    memcpy(c->imports[w->sector.id - 1], w->imports, sizeof(w->imports));
    /* LaunchPad: the launched items reach their sector */
    if (w->launch_dest && w->launch_dest <= SECTOR_COUNT)
        for (int i = 0; i < ITEM_SLOTS; i++) {
            c->imports[w->launch_dest - 1][i] += w->exports[i];
            if (w->launch_dest == w->sector.id) w->imports[i] += w->exports[i];
        }
    memset(w->exports, 0, sizeof(w->exports));
}

const SpawnGroup *world_spawn_groups(const World *w, int *count) {
    if (w->sector.id && w->sector.id <= SECTOR_COUNT) {
        *count = sector_maps[w->sector.id - 1].group_count;
        return sector_maps[w->sector.id - 1].groups;
    }
    *count = spawn_group_count;
    return spawn_groups;
}

int world_sector_capture_wave(const World *w) {
    return w->sector.id && w->sector.id <= SECTOR_COUNT ? sector_maps[w->sector.id - 1].capture_wave : 0;
}

int world_wave_spacing(const World *w) {
    return w->sector.id && w->sector.id <= SECTOR_COUNT ? sector_maps[w->sector.id - 1].wave_spacing : WAVE_SPACING;
}
