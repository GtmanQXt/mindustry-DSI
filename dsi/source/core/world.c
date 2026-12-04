/*
 * Mindustry DSi - world implementation.
 *
 * Behaviour follows (simplified) the original Java classes of
 * https://github.com/Anuken/Mindustry (GPLv3):
 *   world/blocks/distribution/Conveyor.java  -> conveyor_update()
 *   world/blocks/distribution/Router.java    -> router_update()
 *   world/blocks/production/Drill.java       -> drill_update()
 *   world/blocks/distribution/Junction.java  -> junction_update()
 *   world/blocks/distribution/Sorter.java    -> accept_item() for BLOCK_SORTER
 *   world/blocks/production/GenericCrafter.java (graphite press) -> press_update()
 *   world/blocks/storage/CoreBlock.java      -> accept_item() for BLOCK_CORE
 *   world/blocks/Autotiler.java              -> world_conveyor_blend()
 *
 * Simplifications for the DSi (documented in dsi/README.md):
 *   - one item per conveyor tile instead of a queue of up to 4
 *   - drills and crafters have no warm-up and always run at full speed
 *   - junctions hold one item per direction instead of six
 *   - integer math only (the DSi has no FPU)
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include "world.h"
#include "combat.h"

#include <string.h>

const int8_t dir_dx[4] = { 1, 0, -1, 0 };
const int8_t dir_dy[4] = { 0, -1, 0, 1 };

/* ------------------------------------------------------------------ */
/* Random numbers and noise (integer only)                             */
/* ------------------------------------------------------------------ */

static uint32_t rng_state;

static uint32_t rng_next(void) {
    uint32_t x = rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng_state = x;
    return x;
}

static int rng_range(int lo, int hi) { /* inclusive */
    return lo + (int)(rng_next() % (uint32_t)(hi - lo + 1));
}

#define NOISE_CELL 8
#define NOISE_N (WORLD_W / NOISE_CELL + 2)

typedef struct { uint8_t v[NOISE_N][NOISE_N]; } Noise;

static void noise_init(Noise *n) {
    for (int y = 0; y < NOISE_N; y++)
        for (int x = 0; x < NOISE_N; x++)
            n->v[y][x] = (uint8_t)(rng_next() & 0xff);
}

/* Bilinear value noise, result 0..255. */
static int noise_get(const Noise *n, int x, int y) {
    int cx = x / NOISE_CELL, cy = y / NOISE_CELL;
    int fx = x % NOISE_CELL, fy = y % NOISE_CELL;
    int a = n->v[cy][cx], b = n->v[cy][cx + 1];
    int c = n->v[cy + 1][cx], d = n->v[cy + 1][cx + 1];
    int top = a * (NOISE_CELL - fx) + b * fx;
    int bot = c * (NOISE_CELL - fx) + d * fx;
    return (top * (NOISE_CELL - fy) + bot * fy) / (NOISE_CELL * NOISE_CELL);
}

/* ------------------------------------------------------------------ */
/* Basic accessors                                                     */
/* ------------------------------------------------------------------ */

Tile *world_tile(World *w, int x, int y) {
    if (x < 0 || y < 0 || x >= WORLD_W || y >= WORLD_H) return 0;
    return &w->tiles[y * WORLD_W + x];
}

static const Tile *world_tile_c(const World *w, int x, int y) {
    if (x < 0 || y < 0 || x >= WORLD_W || y >= WORLD_H) return 0;
    return &w->tiles[y * WORLD_W + x];
}

static void ore_blob(World *w, int cx, int cy, int r, OreId ore) {
    for (int y = cy - r; y <= cy + r; y++)
        for (int x = cx - r; x <= cx + r; x++) {
            Tile *t = world_tile(w, x, y);
            int dx = x - cx, dy = y - cy;
            if (!t || dx * dx + dy * dy > r * r + 1) continue;
            t->ore = (uint8_t)ore;
            if (t->block == BLOCK_ROCK) t->block = BLOCK_AIR;
        }
}

/* ------------------------------------------------------------------ */
/* Map generation                                                      */
/* ------------------------------------------------------------------ */

void world_generate(World *w, uint32_t seed) {
    memset(w, 0, sizeof(*w));
    rng_state = seed ? seed : 0x9e3779b9u;

    Noise floor_noise, rock_noise;
    noise_init(&floor_noise);
    noise_init(&rock_noise);

    for (int y = 0; y < WORLD_H; y++)
        for (int x = 0; x < WORLD_W; x++) {
            Tile *t = world_tile(w, x, y);
            int n = noise_get(&floor_noise, x, y);
            t->floor = n < 90 ? FLOOR_SAND : n > 170 ? FLOOR_DARKSAND : FLOOR_STONE;
            int border = x < 2 || y < 2 || x >= WORLD_W - 2 || y >= WORLD_H - 2;
            if (border || noise_get(&rock_noise, x, y) > 175) t->block = BLOCK_ROCK;
        }

    for (int i = 0; i < 16; i++) {
        uint32_t r = rng_next() % 10;
        OreId ore = r < 5 ? ORE_COPPER : r < 8 ? ORE_LEAD : ORE_COAL;
        ore_blob(w, rng_range(4, WORLD_W - 5), rng_range(4, WORLD_H - 5),
                 rng_range(1, 3), ore);
    }

    for (int b = 0; b < BLOCK_COUNT; b++)
        w->unlocked[b] = tech_tree[b].parent == BLOCK_CORE;

    /* Core in the centre with a clear area around it. */
    w->core_x = WORLD_W / 2;
    w->core_y = WORLD_H / 2;
    for (int y = w->core_y - 6; y <= w->core_y + 6; y++)
        for (int x = w->core_x - 6; x <= w->core_x + 6; x++) {
            Tile *t = world_tile(w, x, y);
            t->block = BLOCK_AIR;
            t->ore = ORE_NONE;
        }

    /* titanium and thorium, away from the core (only better drills mine them) */
    for (int i = 0; i < 6; i++) {
        int x, y, tries = 0;
        do {
            x = rng_range(4, WORLD_W - 5);
            y = rng_range(4, WORLD_H - 5);
        } while (++tries < 20 && (x - w->core_x) * (x - w->core_x) + (y - w->core_y) * (y - w->core_y) < 12 * 12);
        ore_blob(w, x, y, rng_range(1, 3), i < 4 ? ORE_TITANIUM : ORE_THORIUM);
    }

    /* Guaranteed starting ores near the core. */
    ore_blob(w, w->core_x + 6, w->core_y - 1, 2, ORE_COPPER);
    ore_blob(w, w->core_x - 6, w->core_y + 4, 2, ORE_LEAD);
    ore_blob(w, w->core_x + 1, w->core_y + 8, 2, ORE_COAL);

    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
            Tile *t = world_tile(w, w->core_x + dx, w->core_y + dy);
            t->block = BLOCK_CORE;
            t->ore = ORE_NONE;
            t->part = (uint8_t)((dy + 1) * CORE_SIZE + (dx + 1));
        }

    world_tile(w, w->core_x - 1, w->core_y - 1)->health = block_defs[BLOCK_CORE].health;
    w->core_items[ITEM_COPPER] = 200;
    world_sync_unlocks(w);
    combat_init(w, rng_next());
}

/* ------------------------------------------------------------------ */
/* Building                                                            */
/* ------------------------------------------------------------------ */

void world_origin(const World *w, int x, int y, int *ox, int *oy) {
    const Tile *t = world_tile_c(w, x, y);
    int size = t ? block_defs[t->block].size : 1;
    *ox = x;
    *oy = y;
    if (t && size > 1) {
        *ox = x - t->part % size;
        *oy = y - t->part / size;
    }
}

ItemId world_drill_ore(const World *w, int x, int y, int size, int *count) {
    return world_drill_ore_tier(w, x, y, size, 2, count);
}

/* Drill.countOre(): only the ores the drill's tier can mine count */
ItemId world_drill_ore_tier(const World *w, int x, int y, int size, int tier, int *count) {
    int counts[ITEM_COUNT] = {0};
    for (int dy = 0; dy < size; dy++)
        for (int dx = 0; dx < size; dx++) {
            const Tile *t = world_tile_c(w, x + dx, y + dy);
            if (!t) continue;
            ItemId d = content_drop((FloorId)t->floor, (OreId)t->ore);
            if (item_defs[d].hardness <= tier) counts[d]++;
        }
    int best = ITEM_NONE, best_count = 0;
    for (int i = ITEM_COPPER; i < ITEM_COUNT; i++)
        if (counts[i] > best_count) { best = i; best_count = counts[i]; }
    *count = best_count;
    return (ItemId)best;
}

uint32_t drill_delay(ItemId item) {
    return DRILL_TIME + DRILL_HARDNESS_MUL * item_defs[item].hardness;
}

uint32_t drill_delay_for(int block, ItemId item) {
    const DrillDef *d = drill_def(block);
    return (d ? d->drill_time : DRILL_TIME) + DRILL_HARDNESS_MUL * item_defs[item].hardness;
}

static int bridge_slot_free(const World *w) {
    for (int i = 0; i < MAX_BRIDGES; i++)
        if (!w->bridges[i].used) return i;
    return -1;
}

static int is_power_block(int block) {
    const TurretDef *td = turret_def(block);
    const DrillDef *dd = drill_def(block);
    return block == BLOCK_COMBUSTION_GENERATOR || block == BLOCK_POWER_NODE ||
           block == BLOCK_SILICON_SMELTER || crafter_def(block) || (td && td->power) || (dd && dd->power);
}

/* the bridge `k` tiles away from (x,y) in direction d, or NULL */
static Tile *bridge_at(World *w, int x, int y, int d, int k) {
    Tile *t = world_tile(w, x + dir_dx[d] * k, y + dir_dy[d] * k);
    return t && t->block == BLOCK_BRIDGE ? t : 0;
}

/* ItemBridge linking, done when a bridge is placed (the original links the
 * last placed bridge to the new one): an unlinked bridge behind the new one
 * (against `rot`) links to it, and the new one links to a bridge ahead. */
static void bridge_link_new(World *w, int x, int y, int rot) {
    Tile *t = world_tile(w, x, y);
    int back = DIR_OPPOSITE(rot);
    for (int k = 1; k <= BRIDGE_RANGE; k++) {
        Tile *b = bridge_at(w, x, y, back, k);
        if (!b) continue;
        if (b->aux == 0) { b->rot = (uint8_t)rot; b->aux = (uint8_t)k; }
        break;
    }
    for (int k = 1; k <= BRIDGE_RANGE; k++) {
        Tile *b = bridge_at(w, x, y, rot, k);
        if (!b) continue;
        if (!(b->aux == k && b->rot == back)) { t->rot = (uint8_t)rot; t->aux = (uint8_t)k; }
        break;
    }
}

BuildResult world_can_place(const World *w, BlockId block, int x, int y) {
    if (block >= BLOCK_COUNT || !block_defs[block].buildable) return BUILD_NOT_BUILDABLE;
    int size = block_defs[block].size;
    for (int dy = 0; dy < size; dy++)
        for (int dx = 0; dx < size; dx++) {
            const Tile *t = world_tile_c(w, x + dx, y + dy);
            if (!t) return BUILD_OUT_OF_BOUNDS;
            if (t->block != BLOCK_AIR) return BUILD_OCCUPIED;
        }
    if (drill_def(block)) {
        int count;
        if (world_drill_ore_tier(w, x, y, size, drill_def(block)->tier, &count) == ITEM_NONE) return BUILD_NO_ORE;
    }
    for (int i = 0; i < ITEM_COUNT; i++)
        if (w->core_items[i] < block_defs[block].cost[i]) return BUILD_NO_RESOURCES;
    if (block == BLOCK_BRIDGE && bridge_slot_free(w) < 0) return BUILD_LIMIT;
    return BUILD_OK;
}

static void clear_state(Tile *t) {
    t->rot = t->item = t->progress = t->aux = 0;
    t->timer = 0;
    memset(t->slot_item, 0, sizeof(t->slot_item));
    memset(t->slot_time, 0, sizeof(t->slot_time));
}

BuildResult world_place(World *w, BlockId block, int x, int y, int rot) {
    BuildResult r = world_can_place(w, block, x, y);
    if (r != BUILD_OK) return r;
    for (int i = 0; i < ITEM_COUNT; i++) w->core_items[i] -= block_defs[block].cost[i];
    int size = block_defs[block].size;
    for (int dy = 0; dy < size; dy++)
        for (int dx = 0; dx < size; dx++) {
            Tile *t = world_tile(w, x + dx, y + dy);
            clear_state(t);
            t->block = (uint8_t)block;
            t->part = (uint8_t)(dy * size + dx);
        }
    Tile *o = world_tile(w, x, y);
    o->health = block_defs[block].health;
    if (block_defs[block].rotatable) o->rot = (uint8_t)(rot & 3);
    if (turret_def(block)) o->rot = 64;   /* head points up */
    w->flow_dirty = 1;
    if (is_power_block(block)) w->power_dirty = 1;
    if (block == BLOCK_BRIDGE) {
        int slot = bridge_slot_free(w);
        memset(&w->bridges[slot], 0, sizeof(BridgeBuffer));
        w->bridges[slot].used = 1;
        o->timer = (uint16_t)slot;
        o->rot = 0;
        bridge_link_new(w, x, y, rot & 3);
    }
    if (drill_def(block)) {
        int count;
        o->item = (uint8_t)world_drill_ore_tier(w, x, y, size, drill_def(block)->tier, &count);
        o->aux = (uint8_t)count;
    }
    return BUILD_OK;
}

static void clear_block(World *w, int x, int y) {
    Tile *t = world_tile(w, x, y);
    int ox, oy, size = block_defs[t->block].size;
    world_origin(w, x, y, &ox, &oy);
    if (t->block == BLOCK_BRIDGE && t->timer < MAX_BRIDGES) w->bridges[t->timer].used = 0;
    if (is_power_block(t->block)) w->power_dirty = 1;
    for (int dy = 0; dy < size; dy++)
        for (int dx = 0; dx < size; dx++) {
            Tile *p = world_tile(w, ox + dx, oy + dy);
            clear_state(p);
            p->block = BLOCK_AIR;
            p->part = 0;
            p->health = 0;
        }
    w->flow_dirty = 1;
}

BuildResult world_remove(World *w, int x, int y) {
    Tile *t = world_tile(w, x, y);
    if (!t) return BUILD_OUT_OF_BOUNDS;
    if (t->block == BLOCK_CORE) return BUILD_PROTECTED;
    if (!block_defs[t->block].buildable) return BUILD_NOT_BUILDABLE;
    BlockId block = (BlockId)t->block;
    /* deconstructRefundMultiplier = 0.5 in the original */
    for (int i = 0; i < ITEM_COUNT; i++) {
        uint32_t v = w->core_items[i] + block_defs[block].cost[i] / 2;
        w->core_items[i] = v > CORE_CAPACITY ? CORE_CAPACITY : v;
    }
    clear_block(w, x, y);
    return BUILD_OK;
}

/* events: a ring buffer outside the World (they are not saved) */
static WorldEvent events[MAX_EVENTS];
static int ev_head, ev_count;

void world_emit(EventType type, int32_t x, int32_t y, int arg, int arg2) {
    if (ev_count == MAX_EVENTS) {          /* drop the oldest */
        ev_head = (ev_head + 1) % MAX_EVENTS;
        ev_count--;
    }
    WorldEvent *e = &events[(ev_head + ev_count) % MAX_EVENTS];
    e->type = (uint8_t)type;
    e->arg = (uint8_t)arg;
    e->arg2 = (uint8_t)arg2;
    e->x = x;
    e->y = y;
    e->x2 = e->y2 = 0;
    ev_count++;
}

void world_emit_beam(BeamKind kind, int32_t x, int32_t y, int32_t x2, int32_t y2) {
    world_emit(EV_BEAM, x, y, kind, 0);
    WorldEvent *e = &events[(ev_head + ev_count - 1) % MAX_EVENTS];
    e->x2 = x2;
    e->y2 = y2;
}

int world_poll_event(WorldEvent *e) {
    if (ev_count == 0) return 0;
    *e = events[ev_head];
    ev_head = (ev_head + 1) % MAX_EVENTS;
    ev_count--;
    return 1;
}

void world_destroy_block(World *w, int x, int y) {
    Tile *t = world_tile(w, x, y);
    if (!t || t->block == BLOCK_AIR) return;
    int ox, oy, size = block_defs[t->block].size;
    world_origin(w, x, y, &ox, &oy);
    int32_t cx = ox * SUB_PER_TILE + size * SUB_PER_TILE / 2, cy = oy * SUB_PER_TILE + size * SUB_PER_TILE / 2;
    if (t->block == BLOCK_CORE) {
        w->game_over = 1;   /* the core is never removed, the game just ends */
        world_emit(EV_CORE_DESTROYED, cx, cy, size, BLOCK_CORE);
        return;
    }
    world_emit(EV_BLOCK_DESTROYED, cx, cy, size, t->block);
    clear_block(w, x, y);
}

void world_rotate(World *w, int x, int y, int rot) {
    Tile *t = world_tile(w, x, y);
    if (t && block_defs[t->block].rotatable) t->rot = (uint8_t)(rot & 3);
}

void world_configure(World *w, int x, int y, ItemId item) {
    Tile *t = world_tile(w, x, y);
    if (t && t->block == BLOCK_SORTER && item < ITEM_COUNT) t->aux = (uint8_t)item;
}

static int outputs_items(int block) {
    if (drill_def(block) || crafter_def(block)) return 1;
    switch (block) {
        case BLOCK_CONVEYOR: case BLOCK_JUNCTION: case BLOCK_ROUTER:
        case BLOCK_SORTER: case BLOCK_DRILL: case BLOCK_GRAPHITE_PRESS:
        case BLOCK_BRIDGE: case BLOCK_OVERFLOW_GATE: case BLOCK_UNDERFLOW_GATE:
        case BLOCK_SILICON_SMELTER:
            return 1;
        default:
            return 0;
    }
}

/* Autotiler.blends(): does the neighbour in relative direction i (0 front,
 * 1 right, 2 back, 3 left) feed this conveyor? */
static int conveyor_blends(World *w, int x, int y, int rot, int i) {
    int d = (rot - i) & 3;
    int nx = x + dir_dx[d], ny = y + dir_dy[d];
    Tile *o = world_tile(w, nx, ny);
    if (!o) return 0;
    if (o->block == BLOCK_CONVEYOR)   /* only if it points at us */
        return nx + dir_dx[o->rot] == x && ny + dir_dy[o->rot] == y;
    return outputs_items(o->block);
}

int world_conveyor_blend(World *w, int x, int y, int *flip) {
    Tile *t = world_tile(w, x, y);
    *flip = 0;
    if (!t || t->block != BLOCK_CONVEYOR) return 0;
    int right = conveyor_blends(w, x, y, t->rot, 1);
    int back  = conveyor_blends(w, x, y, t->rot, 2);
    int left  = conveyor_blends(w, x, y, t->rot, 3);
    /* same order of cases as Autotiler.buildBlending + transformCase */
    if (back && right && left) return 3;
    if (right && left) return 4;
    if (right && back) return 2;
    if (left && back) { *flip = 1; return 2; }
    if (right) { *flip = 1; return 1; }
    if (left) return 1;
    return 0;
}

int world_unlocked(const World *w, BlockId b) {
    return b < BLOCK_COUNT && w->unlocked[b];
}

static int in_tree(BlockId b) {
    return b < BLOCK_COUNT && b != BLOCK_CORE && tech_tree[b].parent != BLOCK_AIR;
}

int world_research_left(const World *w, BlockId b, ItemId item) {
    if (!in_tree(b) || w->unlocked[b]) return 0;
    int left = tech_tree[b].cost[item] - w->research_done[b][item];
    return left > 0 ? left : 0;
}

int world_research_can_spend(const World *w, BlockId b) {
    if (!in_tree(b) || w->unlocked[b]) return 0;
    BlockId parent = (BlockId)tech_tree[b].parent;
    if (parent != BLOCK_CORE && !w->unlocked[parent]) return 0;
    if (!world_tech_selectable(w, b)) return 0;
    int missing = 0;
    for (int i = 0; i < ITEM_COUNT; i++) {
        if (!world_research_left(w, b, (ItemId)i)) continue;
        missing = 1;
        if (w->core_items[i] > 0) return 1;
    }
    return !missing;
}

int world_research_percent(const World *w, BlockId b) {
    if (!in_tree(b)) return -1;
    int sum = 0, used = 0;
    for (int i = 0; i < ITEM_COUNT; i++) {
        sum += tech_tree[b].cost[i] * item_research_weight[i];
        used += w->research_done[b][i] * item_research_weight[i];
    }
    if (!used || !sum) return -1;
    int pct = used * 100 / sum;
    return pct > 99 ? 99 : pct;
}

int world_tech_unlocked(const World *w, TechContent c) {
    if (TECH_IS_ITEM(c)) return c - TECH_ITEM < ITEM_COUNT && w->items_unlocked[c - TECH_ITEM];
    return c == BLOCK_CORE || (c < BLOCK_COUNT && w->unlocked[c]);
}

int world_tech_selectable(const World *w, TechContent c) {
    if (world_tech_unlocked(w, c)) return 1;
    if (TECH_IS_ITEM(c)) return 0;   /* Produce objective: get the item */
    return c < BLOCK_COUNT && (!tech_tree[c].requires || world_tech_unlocked(w, tech_tree[c].requires));
}

int world_research_visible(const World *w, TechContent c) {
    if (c == BLOCK_CORE) return 1;
    TechContent parent = tech_parent(c);
    if (!parent) return 0;
    return parent == BLOCK_CORE || (world_tech_unlocked(w, parent) && world_research_visible(w, parent));
}

void world_sync_unlocks(World *w) {
    for (int i = ITEM_COPPER; i < ITEM_COUNT; i++)
        if (w->core_items[i]) w->items_unlocked[i] = 1;
}

ResearchResult world_research(World *w, BlockId b) {
    if (!in_tree(b)) return RESEARCH_NONE;
    if (w->unlocked[b]) return RESEARCH_DONE;
    BlockId parent = (BlockId)tech_tree[b].parent;
    if (parent != BLOCK_CORE && !w->unlocked[parent]) return RESEARCH_PARENT;
    if (!world_tech_selectable(w, b)) return RESEARCH_OBJECTIVE;
    if (!world_research_can_spend(w, b)) return RESEARCH_ITEMS;
    int complete = 1;
    for (int i = 0; i < ITEM_COUNT; i++) {
        int left = world_research_left(w, b, (ItemId)i);
        int have = (int)w->core_items[i];
        int used = left < have ? left : have;
        w->core_items[i] -= (uint32_t)used;
        w->research_done[b][i] += used;
        if (used < left) complete = 0;
    }
    if (!complete) return RESEARCH_PROGRESS;
    w->unlocked[b] = 1;
    memset(w->research_done[b], 0, sizeof(w->research_done[b]));
    return RESEARCH_OK;
}

const char *research_result_text(ResearchResult r) {
    switch (r) {
        case RESEARCH_OK:     return "Investigado";
        case RESEARCH_PROGRESS: return "Pagado en parte";
        case RESEARCH_DONE:   return "Ya investigado";
        case RESEARCH_PARENT: return "Investiga antes el anterior";
        case RESEARCH_OBJECTIVE: return "Falta un requisito";
        case RESEARCH_ITEMS:  return "Faltan recursos";
        case RESEARCH_NONE:   return "No investigable";
    }
    return "?";
}

const char *build_result_text(BuildResult r) {
    switch (r) {
        case BUILD_OK:            return "Construido";
        case BUILD_OUT_OF_BOUNDS: return "Fuera del mapa";
        case BUILD_OCCUPIED:      return "Casilla ocupada";
        case BUILD_NOT_BUILDABLE: return "No construible";
        case BUILD_NO_RESOURCES:  return "Faltan recursos";
        case BUILD_NO_ORE:        return "No hay mineral";
        case BUILD_PROTECTED:     return "No se puede quitar";
        case BUILD_LIMIT:         return "Demasiados puentes";
    }
    return "?";
}

/* ------------------------------------------------------------------ */
/* Simulation                                                          */
/* ------------------------------------------------------------------ */

/* Building.acceptItem + handleItem: offer `item`, travelling in direction
 * `dir`, to the block at (x,y). With commit = 0 it only checks.
 * `from_sorter` stops chains of sorters, like Sorter.isSame() does. */
static int accept_item(World *w, int x, int y, int dir, ItemId item, int commit, int from_sorter);

/* Block.instantTransfer: items cannot jump between two of these at once */
static int is_instant(int block) {
    return block == BLOCK_SORTER || block == BLOCK_OVERFLOW_GATE || block == BLOCK_UNDERFLOW_GATE;
}

static int sorter_accept(World *w, Tile *t, int x, int y, int dir, ItemId item,
                         int commit, int from_sorter) {
    if (item == t->aux) {
        int nx = x + dir_dx[dir], ny = y + dir_dy[dir];
        Tile *n = world_tile(w, nx, ny);
        if (!n || (from_sorter && is_instant(n->block))) return 0;
        return accept_item(w, nx, ny, dir, item, commit, 1);
    }
    int da = (dir + 3) & 3, db = (dir + 1) & 3; /* the two sides */
    Tile *a = world_tile(w, x + dir_dx[da], y + dir_dy[da]);
    Tile *b = world_tile(w, x + dir_dx[db], y + dir_dy[db]);
    int ac = a && !(from_sorter && is_instant(a->block)) &&
             accept_item(w, x + dir_dx[da], y + dir_dy[da], da, item, 0, 1);
    int bc = b && !(from_sorter && is_instant(b->block)) &&
             accept_item(w, x + dir_dx[db], y + dir_dy[db], db, item, 0, 1);
    int to;
    if (ac && !bc) to = da;
    else if (bc && !ac) to = db;
    else if (!bc) return 0;
    else {
        /* both free: alternate, remembering the side per input direction */
        to = (t->rot & (1 << dir)) ? db : da;
        if (commit) t->rot ^= (uint8_t)(1 << dir);
    }
    if (!commit) return 1;
    return accept_item(w, x + dir_dx[to], y + dir_dy[to], to, item, 1, 1);
}

/* OverflowGate.getTileTarget(): front first, sides (alternating) when the
 * front is blocked; the underflow gate (invert) tries the sides first. */
static int gate_accept(World *w, Tile *t, int x, int y, int dir, ItemId item,
                       int commit, int from_inst, int invert) {
    int fx = x + dir_dx[dir], fy = y + dir_dy[dir];
    Tile *f = world_tile(w, fx, fy);
    int can_forward = f && !(from_inst && is_instant(f->block)) &&
                      accept_item(w, fx, fy, dir, item, 0, 1);
    int to = dir;
    if (!can_forward || invert) {
        int da = (dir + 3) & 3, db = (dir + 1) & 3;
        Tile *a = world_tile(w, x + dir_dx[da], y + dir_dy[da]);
        Tile *b = world_tile(w, x + dir_dx[db], y + dir_dy[db]);
        int ac = a && !(from_inst && is_instant(a->block)) &&
                 accept_item(w, x + dir_dx[da], y + dir_dy[da], da, item, 0, 1);
        int bc = b && !(from_inst && is_instant(b->block)) &&
                 accept_item(w, x + dir_dx[db], y + dir_dy[db], db, item, 0, 1);
        if (!ac && !bc) {
            if (!(invert && can_forward)) return 0;
        } else if (ac && !bc) {
            to = da;
        } else if (bc && !ac) {
            to = db;
        } else {
            int from = DIR_OPPOSITE(dir);
            to = (t->rot & (1 << from)) ? db : da;
            if (commit) t->rot ^= (uint8_t)(1 << from);
        }
    }
    if (!commit) return 1;
    return accept_item(w, x + dir_dx[to], y + dir_dy[to], to, item, 1, 1);
}

/* ---- bridges ---- */

static BridgeBuffer *bridge_buf(World *w, Tile *t) {
    return t->timer < MAX_BRIDGES ? &w->bridges[t->timer] : 0;
}

/* does a bridge in direction d (1..range away) send to (x,y)? */
static int bridge_incoming(World *w, int x, int y, int d) {
    for (int k = 1; k <= BRIDGE_RANGE; k++) {
        Tile *b = bridge_at(w, x, y, d, k);
        if (b && b->aux == k && b->rot == DIR_OPPOSITE(d)) return 1;
    }
    return 0;
}

static int bridge_link_valid(World *w, Tile *t, int x, int y) {
    if (t->aux == 0) return 0;
    if (!bridge_at(w, x, y, t->rot, t->aux)) { t->aux = 0; return 0; }   /* removed */
    return 1;
}

/* ItemBridge.acceptItem / checkAccept: a linked bridge takes items from any
 * side except the one it sends to; an unlinked one only from bridges. */
static int bridge_accept(World *w, Tile *t, int x, int y, int dir, ItemId item, int commit) {
    BridgeBuffer *b = bridge_buf(w, t);
    if (!b) return 0;
    int from = DIR_OPPOSITE(dir);
    int from_bridge = bridge_incoming(w, x, y, from);
    if (bridge_link_valid(w, t, x, y)) {
        if (!from_bridge && from == t->rot) return 0;
        if (b->count >= BRIDGE_BUFFER) return 0;
    } else {
        if (!from_bridge || b->count >= BRIDGE_CAPACITY) return 0;
    }
    if (commit) {
        int i = (b->head + b->count) % BRIDGE_BUFFER;
        b->items[i] = (uint8_t)item;
        b->enter[i] = (uint16_t)w->tick;
        b->count++;
    }
    return 1;
}

static int accept_item(World *w, int x, int y, int dir, ItemId item, int commit, int from_sorter) {
    Tile *t = world_tile(w, x, y);
    if (!t) return 0;
    switch (t->block) {
        case BLOCK_CORE:
            if (w->core_items[item] >= CORE_CAPACITY) return 0;
            if (commit) {
                w->core_items[item]++;
                w->items_unlocked[item] = 1;
            }
            return 1;
        case BLOCK_CONVEYOR:
            /* cannot be fed from the tile it points at */
            if (t->item != ITEM_NONE || t->rot == DIR_OPPOSITE(dir)) return 0;
            if (commit) { t->item = (uint8_t)item; t->progress = 0; }
            return 1;
        case BLOCK_ROUTER:
            if (t->item != ITEM_NONE) return 0;
            if (commit) {
                t->item = (uint8_t)item;
                t->timer = 0;
                t->aux = (uint8_t)DIR_OPPOSITE(dir); /* side it came from */
            }
            return 1;
        case BLOCK_JUNCTION: {
            /* Junction.acceptItem: there must be a building on the far side */
            Tile *next = world_tile(w, x + dir_dx[dir], y + dir_dy[dir]);
            if (t->slot_item[dir] != ITEM_NONE || !next ||
                next->block == BLOCK_AIR || next->block == BLOCK_ROCK || next->block == BLOCK_SPAWN)
                return 0;
            if (commit) { t->slot_item[dir] = (uint8_t)item; t->slot_time[dir] = 0; }
            return 1;
        }
        case BLOCK_SORTER:
            return sorter_accept(w, t, x, y, dir, item, commit, from_sorter);
        case BLOCK_OVERFLOW_GATE:
            return gate_accept(w, t, x, y, dir, item, commit, from_sorter, 0);
        case BLOCK_UNDERFLOW_GATE:
            return gate_accept(w, t, x, y, dir, item, commit, from_sorter, 1);
        case BLOCK_BRIDGE:
            return bridge_accept(w, t, x, y, dir, item, commit);
        case BLOCK_COMBUSTION_GENERATOR:
            /* ConsumeItemFlammable: flammability >= 0.2 */
            if (item_defs[item].flammability < 20 || t->progress >= GENERATOR_CAPACITY) return 0;
            if (commit) { t->progress++; t->item = (uint8_t)item; }
            return 1;
        case BLOCK_SILICON_SMELTER: {
            int ox, oy;
            world_origin(w, x, y, &ox, &oy);
            Tile *o = world_tile(w, ox, oy);
            uint8_t *store = item == ITEM_COAL ? &o->progress : item == ITEM_SAND ? &o->aux : 0;
            if (!store || *store >= SMELTER_CAPACITY) return 0;
            if (commit) (*store)++;
            return 1;
        }
        case BLOCK_GRAPHITE_PRESS: {
            int ox, oy;
            world_origin(w, x, y, &ox, &oy);
            Tile *o = world_tile(w, ox, oy);
            if (item != ITEM_COAL || o->progress >= PRESS_CAPACITY) return 0;
            if (commit) o->progress++;
            return 1;
        }
        default: {
            int ox, oy;
            world_origin(w, x, y, &ox, &oy);
            Tile *o = world_tile(w, ox, oy);
            const CrafterDef *c = crafter_def(t->block);
            if (c) {
                for (int i = 0; i < 3; i++)
                    if (c->in_amount[i] && c->in_item[i] == item) {
                        if (o->slot_item[i] >= c->capacity) return 0;
                        if (commit) o->slot_item[i]++;
                        return 1;
                    }
                return 0;
            }
            if (turret_def(t->block)) return turret_accept(o, item, commit);
            return 0;
        }
    }
}

static int give(World *w, int x, int y, int dir, ItemId item) {
    return accept_item(w, x, y, dir, item, 1, 0);
}

/* Building.dump(): hand one item to the tiles around a size x size block,
 * round-robin (*rr keeps the position between calls). */
static int dump_around(World *w, int x, int y, int size, uint8_t *rr, ItemId item) {
    int sides = 4 * size;
    for (int i = 0; i < sides; i++) {
        int k = (*rr + i) % sides;
        int d = k / size, j = k % size, nx, ny;
        switch (d) {
            case 0:  nx = x + size; ny = y + j;    break; /* right */
            case 1:  nx = x + j;    ny = y - 1;    break; /* up */
            case 2:  nx = x - 1;    ny = y + j;    break; /* left */
            default: nx = x + j;    ny = y + size; break; /* down */
        }
        if (give(w, nx, ny, d, item)) {
            *rr = (uint8_t)((k + 1) % sides);
            return 1;
        }
    }
    return 0;
}

static void conveyor_update(World *w, Tile *t, int x, int y) {
    if (t->item == ITEM_NONE) return;
    if (t->progress < PROGRESS_MAX) {
        int p = t->progress + CONVEYOR_SPEED;
        t->progress = (uint8_t)(p > PROGRESS_MAX ? PROGRESS_MAX : p);
        return;
    }
    if (give(w, x + dir_dx[t->rot], y + dir_dy[t->rot], t->rot, (ItemId)t->item)) {
        t->item = ITEM_NONE;
        t->progress = 0;
    }
}

static void router_update(World *w, Tile *t, int x, int y) {
    if (t->item == ITEM_NONE) return;
    if (t->timer < ROUTER_DELAY) { t->timer++; return; }
    for (int i = 0; i < 4; i++) {
        int d = (t->rot + i) & 3;
        if (d == t->aux) continue; /* do not send it back */
        if (give(w, x + dir_dx[d], y + dir_dy[d], d, (ItemId)t->item)) {
            t->item = ITEM_NONE;
            t->rot = (uint8_t)((d + 1) & 3);
            return;
        }
    }
}

/* Junction: items keep their direction and cross after a short delay. */
static void junction_update(World *w, Tile *t, int x, int y) {
    for (int d = 0; d < 4; d++) {
        if (t->slot_item[d] == ITEM_NONE) continue;
        if (t->slot_time[d] < JUNCTION_DELAY) { t->slot_time[d]++; continue; }
        if (give(w, x + dir_dx[d], y + dir_dy[d], d, (ItemId)t->slot_item[d]))
            t->slot_item[d] = ITEM_NONE;
    }
}

/* Drill.updateTile(): progress grows by the number of ore tiles under the
 * drill; every getDrillTime() units one item is mined, up to itemCapacity. */
static int power_use(World *w, int x, int y, int amount);

static void drill_update(World *w, Tile *t, int x, int y) {
    ItemId drop = (ItemId)t->item;
    if (drop == ITEM_NONE) return;
    const DrillDef *d = drill_def(t->block);
    uint32_t delay = drill_delay_for(t->block, drop);
    if (t->progress < DRILL_CAPACITY) {
        if (d->power) {
            /* the laser drill: progress x100, slowed down by its power */
            int sat = power_use(w, x, y, d->power);
            t->timer = (uint16_t)(t->timer + t->aux * sat);
            delay *= 100;
        } else {
            t->timer = (uint16_t)(t->timer + t->aux);
        }
        if (t->timer >= delay) {
            t->timer = (uint16_t)(t->timer - delay);
            t->progress++;
        }
    }
    if (t->progress > 0 && dump_around(w, x, y, block_defs[t->block].size, &t->rot, drop))
        t->progress--;
}

/* GenericCrafter (pyratite mixer, plastanium compressor, phase weaver):
 * inputs in slot_item[0..2], output in slot_item[3], timer = progress x100 */
static int crafter_can_craft(const Tile *t) {
    const CrafterDef *c = crafter_def(t->block);
    for (int i = 0; i < 3; i++)
        if (t->slot_item[i] < c->in_amount[i]) return 0;
    return t->slot_item[3] < c->capacity;
}

static void crafter_update(World *w, Tile *t, int x, int y) {
    const CrafterDef *c = crafter_def(t->block);
    if (crafter_can_craft(t)) {
        int sat = power_use(w, x, y, c->power);
        t->timer = (uint16_t)(t->timer + sat);
        if (t->timer >= c->craft_time * 100) {
            t->timer = 0;
            for (int i = 0; i < 3; i++) t->slot_item[i] = (uint8_t)(t->slot_item[i] - c->in_amount[i]);
            t->slot_item[3]++;
        }
    }
    if (t->slot_item[3] > 0 && dump_around(w, x, y, block_defs[t->block].size, &t->rot, (ItemId)c->out_item))
        t->slot_item[3]--;
}

/* GenericCrafter (graphite press): 2 coal -> 1 graphite every 90 ticks. */
static void press_update(World *w, Tile *t, int x, int y) {
    if (t->progress >= PRESS_COAL_USE && t->aux < PRESS_CAPACITY) {
        if (++t->timer >= PRESS_CRAFT_TIME) {
            t->timer = 0;
            t->progress -= PRESS_COAL_USE;
            t->aux++;
        }
    }
    if (t->aux > 0 &&
        dump_around(w, x, y, block_defs[BLOCK_GRAPHITE_PRESS].size, &t->rot, ITEM_GRAPHITE))
        t->aux--;
}

/* BufferedItemBridge.updateTransport(): an item leaves the buffer once it
 * has spent BRIDGE_TIME ticks inside, at most one every 4 ticks. An
 * unlinked bridge (the end of a chain) dumps its items around instead,
 * except back towards the bridges that feed it. */
static void bridge_update(World *w, Tile *t, int x, int y) {
    BridgeBuffer *b = bridge_buf(w, t);
    if (!b || b->count == 0) return;
    ItemId item = (ItemId)b->items[b->head];
    int sent = 0;
    if (bridge_link_valid(w, t, x, y)) {
        if ((uint16_t)(w->tick - b->enter[b->head]) >= BRIDGE_TIME && (w->tick % BRIDGE_MOVE_TIME) == 0) {
            int lx = x + dir_dx[t->rot] * t->aux, ly = y + dir_dy[t->rot] * t->aux;
            sent = give(w, lx, ly, t->rot, item);
        }
    } else {
        for (int i = 0; i < 4 && !sent; i++) {
            int d = (t->slot_item[0] + i) & 3;
            if (bridge_incoming(w, x, y, d)) continue;
            if (give(w, x + dir_dx[d], y + dir_dy[d], d, item)) {
                sent = 1;
                t->slot_item[0] = (uint8_t)((d + 1) & 3);
            }
        }
    }
    if (sent) {
        b->head = (uint8_t)((b->head + 1) % BRIDGE_BUFFER);
        b->count--;
    }
}

int world_bridge_link(const World *w, int x, int y, int *lx, int *ly) {
    const Tile *t = world_tile_c(w, x, y);
    if (!t || t->block != BLOCK_BRIDGE || t->aux == 0) return 0;
    *lx = x + dir_dx[t->rot] * t->aux;
    *ly = y + dir_dy[t->rot] * t->aux;
    const Tile *o = world_tile_c(w, *lx, *ly);
    return o && o->block == BLOCK_BRIDGE;
}

int world_bridge_items(const World *w, int x, int y) {
    const Tile *t = world_tile_c(w, x, y);
    if (!t || t->block != BLOCK_BRIDGE || t->timer >= MAX_BRIDGES) return 0;
    return w->bridges[t->timer].count;
}

/* ---- power ---- */

/* union-find over origin tiles, used only while rebuilding the graphs */
static int16_t uf_parent[WORLD_W * WORLD_H];

static int uf_find(int i) {
    while (uf_parent[i] != i) {
        uf_parent[i] = uf_parent[uf_parent[i]];
        i = uf_parent[i];
    }
    return i;
}

static void uf_union(int a, int b) {
    a = uf_find(a);
    b = uf_find(b);
    if (a != b) uf_parent[a > b ? a : b] = (int16_t)(a < b ? a : b);
}

static int origin_index(World *w, int x, int y) {
    int ox, oy;
    world_origin(w, x, y, &ox, &oy);
    return oy * WORLD_W + ox;
}

/* PowerNode.overlaps(): the laser circle around the node touches the
 * building's square. Half-tile units. */
static int node_reaches(int nx, int ny, int ox, int oy, int size) {
    int cx = 2 * nx + 1, cy = 2 * ny + 1;
    int px = cx < 2 * ox ? 2 * ox : cx > 2 * (ox + size) ? 2 * (ox + size) : cx;
    int py = cy < 2 * oy ? 2 * oy : cy > 2 * (oy + size) ? 2 * (oy + size) : cy;
    int r = 2 * NODE_LASER_RANGE;
    return (px - cx) * (px - cx) + (py - cy) * (py - cy) <= r * r;
}

/* PowerGraph: buildings that touch are connected (connectedPower), and each
 * node links to the closest NODE_MAX_LINKS power buildings in laser range
 * (the original links them when the node is placed). */
static void power_rebuild(World *w) {
    for (int i = 0; i < WORLD_W * WORLD_H; i++) uf_parent[i] = (int16_t)i;
    for (int y = 0; y < WORLD_H; y++)
        for (int x = 0; x < WORLD_W; x++) {
            Tile *t = &w->tiles[y * WORLD_W + x];
            if (!is_power_block(t->block)) continue;
            int me = origin_index(w, x, y);
            /* touching neighbours (right and down are enough) */
            for (int d = 0; d < 4; d += 3) {
                Tile *n = world_tile(w, x + dir_dx[d], y + dir_dy[d]);
                if (n && is_power_block(n->block)) uf_union(me, origin_index(w, x + dir_dx[d], y + dir_dy[d]));
            }
            if (t->block != BLOCK_POWER_NODE) continue;
            /* laser links: rings of growing distance, closest first */
            int links = 0;
            for (int r = 1; r <= NODE_LASER_RANGE + 2 && links < NODE_MAX_LINKS; r++)
                for (int dy = -r; dy <= r && links < NODE_MAX_LINKS; dy++)
                    for (int dx = -r; dx <= r && links < NODE_MAX_LINKS; dx++) {
                        if (dx > -r && dx < r && dy > -r && dy < r) continue;   /* ring only */
                        Tile *o = world_tile(w, x + dx, y + dy);
                        if (!o || !is_power_block(o->block) || o->part != 0) continue;
                        int size = block_defs[o->block].size;
                        if (!node_reaches(x, y, x + dx, y + dy, size)) continue;
                        uf_union(me, (y + dy) * WORLD_W + x + dx);
                        links++;
                    }
        }
    /* number the graphs */
    static uint8_t root_id[WORLD_W * WORLD_H];
    memset(root_id, 0, sizeof(root_id));
    int next = 1;
    for (int i = 0; i < WORLD_W * WORLD_H; i++) {
        Tile *t = &w->tiles[i];
        w->power_graph[i] = 0;
        if (!is_power_block(t->block) || t->part != 0) continue;
        int r = uf_find(i);
        if (!root_id[r] && next <= MAX_POWER_GRAPHS) root_id[r] = (uint8_t)next++;
        w->power_graph[i] = root_id[r];
    }
    w->power_dirty = 0;
}

/* this tick's production and demand of each graph (hundredths per tick) */
static uint32_t power_made[MAX_POWER_GRAPHS + 1], power_needed[MAX_POWER_GRAPHS + 1];

static int graph_of(World *w, int x, int y) { return w->power_graph[y * WORLD_W + x]; }

/* ConsumeGenerator burning a flammable item: 1 item per 120 ticks gives
 * powerProduction * flammability while it burns. */
static void generator_update(World *w, Tile *t, int x, int y) {
    if (t->timer == 0 && t->progress > 0) {
        t->progress--;
        t->slot_item[0] = (uint8_t)item_defs[t->item].flammability;
        t->timer = GENERATOR_ITEM_DURATION;
    }
    if (t->timer > 0) {
        t->timer--;
        power_made[graph_of(w, x, y)] += GENERATOR_POWER * t->slot_item[0] / 100;
    }
}

int world_generator_working(const World *w, int x, int y) {
    const Tile *t = world_tile_c(w, x, y);
    return t && t->block == BLOCK_COMBUSTION_GENERATOR && t->timer > 0;
}

/* GenericCrafter: 1 coal + 2 sand -> 1 silicon in 40 ticks, slowed down by
 * the power satisfaction of its graph. progress = coal, aux = sand,
 * item = silicon made, timer = craft progress x100. */
static int smelter_can_craft(const Tile *t) {
    return t->progress >= SMELTER_COAL_USE && t->aux >= SMELTER_SAND_USE && t->item < SMELTER_CAPACITY;
}

static void smelter_update(World *w, Tile *t, int x, int y) {
    int g = graph_of(w, x, y);
    if (smelter_can_craft(t)) {
        power_needed[g] += SMELTER_POWER;
        t->timer = (uint16_t)(t->timer + (g ? w->power_sat[g] : 0));
        if (t->timer >= SMELTER_CRAFT_TIME * 100) {
            t->timer = 0;
            t->progress -= SMELTER_COAL_USE;
            t->aux -= SMELTER_SAND_USE;
            t->item++;
        }
    }
    if (t->item > 0 &&
        dump_around(w, x, y, block_defs[BLOCK_SILICON_SMELTER].size, &t->rot, ITEM_SILICON))
        t->item--;
}

int world_crafter_working(const World *w, int x, int y) {
    const Tile *t = world_tile_c(w, x, y);
    if (!t || !crafter_def(t->block) || !crafter_can_craft(t)) return 0;
    int g = w->power_graph[y * WORLD_W + x];
    return g && w->power_sat[g] > 0;
}

/* A consumer asks for power this tick: it gets the satisfaction (0..100)
 * its graph had last tick (no graph: none) */
static int power_use(World *w, int x, int y, int amount) {
    int g = graph_of(w, x, y);
    power_needed[g] += (uint32_t)amount;
    return g ? w->power_sat[g] : 0;
}

int world_power_use(World *w, int x, int y, int amount) { return power_use(w, x, y, amount); }

int world_smelter_working(const World *w, int x, int y) {
    const Tile *t = world_tile_c(w, x, y);
    if (!t || t->block != BLOCK_SILICON_SMELTER || !smelter_can_craft(t)) return 0;
    int g = w->power_graph[y * WORLD_W + x];
    return g && w->power_sat[g] > 0;
}

/* PowerGraph.update(): satisfaction = produced / needed, at most 1 */
static void power_settle(World *w) {
    for (int g = 1; g <= MAX_POWER_GRAPHS; g++) {
        uint32_t need = power_needed[g], made = power_made[g];
        w->power_sat[g] = (uint8_t)(need == 0 ? 100 : made >= need ? 100 : made * 100 / need);
    }
    w->power_sat[0] = 0;
}

int world_power_status(World *w, int x, int y, int *produced, int *needed) {
    Tile *t = world_tile(w, x, y);
    if (!t || !is_power_block(t->block)) return -1;
    int ox, oy;
    world_origin(w, x, y, &ox, &oy);
    int g = graph_of(w, ox, oy);
    if (!g) return -1;
    if (produced) *produced = (int)power_made[g];
    if (needed) *needed = (int)power_needed[g];
    return w->power_sat[g];
}

int world_press_working(const World *w, int x, int y) {
    const Tile *t = world_tile_c(w, x, y);
    return t && t->progress >= PRESS_COAL_USE && t->aux < PRESS_CAPACITY;
}

void world_update(World *w) {
    if (w->game_over) return;
    world_sync_unlocks(w);   /* items given by other ways (refunds, the ship) */
    if (w->power_dirty) power_rebuild(w);
    memset(power_made, 0, sizeof(power_made));
    memset(power_needed, 0, sizeof(power_needed));
    for (int y = 0; y < WORLD_H; y++)
        for (int x = 0; x < WORLD_W; x++) {
            Tile *t = &w->tiles[y * WORLD_W + x];
            switch (t->block) {
                case BLOCK_CONVEYOR: conveyor_update(w, t, x, y); break;
                case BLOCK_ROUTER:   router_update(w, t, x, y); break;
                case BLOCK_JUNCTION: junction_update(w, t, x, y); break;
                case BLOCK_DRILL:
                case BLOCK_PNEUMATIC_DRILL:
                case BLOCK_LASER_DRILL: if (t->part == 0) drill_update(w, t, x, y); break;
                case BLOCK_PYRATITE_MIXER:
                case BLOCK_PLASTANIUM_COMPRESSOR:
                case BLOCK_PHASE_WEAVER: if (t->part == 0) crafter_update(w, t, x, y); break;
                case BLOCK_GRAPHITE_PRESS: if (t->part == 0) press_update(w, t, x, y); break;
                case BLOCK_BRIDGE:   bridge_update(w, t, x, y); break;
                case BLOCK_COMBUSTION_GENERATOR: generator_update(w, t, x, y); break;
                case BLOCK_SILICON_SMELTER: if (t->part == 0) smelter_update(w, t, x, y); break;
                default:
                    if (t->part == 0 && turret_def(t->block)) turret_update(w, t, x, y);
                    break;
            }
        }
    power_settle(w);
    combat_update(w);
    w->tick++;
}
