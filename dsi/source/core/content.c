/*
 * Mindustry DSi - content definitions.
 * Values taken from core/src/mindustry/content/{Items,Blocks}.java of
 * https://github.com/Anuken/Mindustry (GPLv3).
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include "content.h"

const ItemDef item_defs[ITEM_COUNT] = {
    [ITEM_NONE]   = { "none",   "-",     0x000000, 0, 0 },
    [ITEM_COPPER] = { "copper", "Cobre", 0xd99d73, 1, 0 },
    [ITEM_LEAD]   = { "lead",   "Plomo", 0x8c7fa9, 1, 0 },
    [ITEM_SAND]   = { "sand",   "Arena", 0xf7cba4, 0, 0 },
    [ITEM_COAL]   = { "coal",   "Carbon", 0x272727, 2, 100 },
    [ITEM_GRAPHITE] = { "graphite", "Grafito", 0xb2c6d2, 1, 0 },
    [ITEM_SILICON]  = { "silicon",  "Silicio", 0x53565c, 0, 0 },
};

const BlockDef block_defs[BLOCK_COUNT] = {
    /*                     name               label            build rot size solid under health */
    [BLOCK_AIR]         = { "air",             "Vacio",         0, 0, 1, 0, 0,    0, {0} },
    [BLOCK_ROCK]        = { "stone-wall",      "Roca",          0, 0, 1, 1, 0,    0, {0} },
    [BLOCK_CORE]        = { "core-shard",      "Nucleo",        0, 0, 3, 1, 0, 1100, {0} },
    [BLOCK_CONVEYOR]    = { "conveyor",        "Cinta",         1, 1, 1, 0, 1,   45, { [ITEM_COPPER] = 1 } },
    [BLOCK_JUNCTION]    = { "junction",        "Cruce",         1, 0, 1, 0, 1,   30, { [ITEM_COPPER] = 3 } },
    [BLOCK_ROUTER]      = { "router",          "Enrutador",     1, 0, 1, 0, 1,   40, { [ITEM_COPPER] = 3 } },
    [BLOCK_SORTER]      = { "sorter",          "Clasificador",  1, 0, 1, 0, 1,   40, { [ITEM_COPPER] = 2, [ITEM_LEAD] = 2 } },
    [BLOCK_DRILL]       = { "mechanical-drill","Taladro",       1, 0, 2, 1, 0,  160, { [ITEM_COPPER] = 12 } },
    [BLOCK_GRAPHITE_PRESS] = { "graphite-press", "Prensa grafito", 1, 0, 2, 1, 0, 160, { [ITEM_COPPER] = 75, [ITEM_LEAD] = 30 } },
    [BLOCK_WALL_COPPER] = { "copper-wall",     "Muro de cobre", 1, 0, 1, 1, 0,  320, { [ITEM_COPPER] = 6 } },
    [BLOCK_DUO]         = { "duo",             "Torreta Duo",   1, 0, 1, 1, 0,  250, { [ITEM_COPPER] = 35 } },
    [BLOCK_SPAWN]       = { "spawn",           "Aparicion",     0, 0, 1, 0, 1,    0, {0} },
    [BLOCK_BRIDGE]      = { "bridge-conveyor", "Puente cintas", 1, 0, 1, 1, 1,   40, { [ITEM_COPPER] = 6, [ITEM_LEAD] = 6 } },
    [BLOCK_OVERFLOW_GATE]  = { "overflow-gate",  "Desborde",    1, 0, 1, 0, 1,   40, { [ITEM_COPPER] = 4, [ITEM_LEAD] = 2 } },
    [BLOCK_UNDERFLOW_GATE] = { "underflow-gate", "Desb. inverso", 1, 0, 1, 0, 1, 40, { [ITEM_COPPER] = 4, [ITEM_LEAD] = 2 } },
    [BLOCK_WALL_COPPER_LARGE] = { "copper-wall-large", "Muro cobre 2x2", 1, 0, 2, 1, 0, 1280, { [ITEM_COPPER] = 24 } },
    [BLOCK_COMBUSTION_GENERATOR] = { "combustion-generator", "Generador", 1, 0, 1, 1, 0, 40, { [ITEM_COPPER] = 25, [ITEM_LEAD] = 15 } },
    [BLOCK_POWER_NODE]  = { "power-node",      "Nodo energia",  1, 0, 1, 1, 1,   40, { [ITEM_COPPER] = 2, [ITEM_LEAD] = 6 } },
    [BLOCK_SILICON_SMELTER] = { "silicon-smelter", "Fundidora Si", 1, 0, 2, 1, 0, 160, { [ITEM_COPPER] = 30, [ITEM_LEAD] = 25 } },
};

const uint8_t block_category[BLOCK_COUNT] = {
    [BLOCK_DUO] = CAT_TURRET,
    [BLOCK_DRILL] = CAT_PRODUCTION,
    [BLOCK_CONVEYOR] = CAT_DISTRIBUTION, [BLOCK_JUNCTION] = CAT_DISTRIBUTION, [BLOCK_ROUTER] = CAT_DISTRIBUTION,
    [BLOCK_SORTER] = CAT_DISTRIBUTION, [BLOCK_BRIDGE] = CAT_DISTRIBUTION,
    [BLOCK_OVERFLOW_GATE] = CAT_DISTRIBUTION, [BLOCK_UNDERFLOW_GATE] = CAT_DISTRIBUTION,
    [BLOCK_COMBUSTION_GENERATOR] = CAT_POWER, [BLOCK_POWER_NODE] = CAT_POWER,
    [BLOCK_WALL_COPPER] = CAT_DEFENSE, [BLOCK_WALL_COPPER_LARGE] = CAT_DEFENSE,
    [BLOCK_GRAPHITE_PRESS] = CAT_CRAFTING, [BLOCK_SILICON_SMELTER] = CAT_CRAFTING,
};

const char *const category_labels[CAT_COUNT] = {
    "Torretas", "Produccion", "Distribucion", "Energia", "Defensa", "Fabricacion"
};

const TechNode tech_tree[BLOCK_COUNT] = {
    /* free at the start: the first things researched in the original */
    [BLOCK_CONVEYOR]      = { BLOCK_CORE, {0} },
    [BLOCK_DRILL]         = { BLOCK_CORE, {0} },   /* researchCost = 10 copper */
    [BLOCK_DUO]           = { BLOCK_CORE, {0} },
    [BLOCK_JUNCTION]      = { BLOCK_CONVEYOR, { [ITEM_COPPER] = 100 } },
    [BLOCK_ROUTER]        = { BLOCK_JUNCTION, { [ITEM_COPPER] = 100 } },
    [BLOCK_SORTER]        = { BLOCK_ROUTER, { [ITEM_COPPER] = 100, [ITEM_LEAD] = 100 } },
    [BLOCK_OVERFLOW_GATE] = { BLOCK_SORTER, { [ITEM_COPPER] = 200, [ITEM_LEAD] = 100 } },
    [BLOCK_UNDERFLOW_GATE] = { BLOCK_OVERFLOW_GATE, { [ITEM_COPPER] = 200, [ITEM_LEAD] = 100 } },
    [BLOCK_BRIDGE]        = { BLOCK_ROUTER, { [ITEM_COPPER] = 200, [ITEM_LEAD] = 200 } },
    [BLOCK_GRAPHITE_PRESS] = { BLOCK_DRILL, { [ITEM_COPPER] = 2500, [ITEM_LEAD] = 900 } },
    [BLOCK_SILICON_SMELTER] = { BLOCK_GRAPHITE_PRESS, { [ITEM_COPPER] = 900, [ITEM_LEAD] = 800 } },
    /* node(combustionGenerator, Seq.with(new Research(Items.coal))) */
    [BLOCK_COMBUSTION_GENERATOR] = { BLOCK_DRILL, { [ITEM_COPPER] = 800, [ITEM_LEAD] = 500 }, TECH_ITEM + ITEM_COAL },
    [BLOCK_POWER_NODE]    = { BLOCK_COMBUSTION_GENERATOR, { [ITEM_COPPER] = 100, [ITEM_LEAD] = 200 } },
    [BLOCK_WALL_COPPER]   = { BLOCK_DUO, { [ITEM_COPPER] = 20 } },   /* researchCostMultiplier 0.1 */
    [BLOCK_WALL_COPPER_LARGE] = { BLOCK_WALL_COPPER, { [ITEM_COPPER] = 700 } },
};

/* nodeProduce(Items.copper, ...) at the end of SerpuloTechTree: copper ->
 * lead, sand -> coal -> graphite -> silicon */
const uint8_t item_tech_parent[ITEM_COUNT] = {
    [ITEM_COPPER] = BLOCK_CORE,
    [ITEM_LEAD] = TECH_ITEM + ITEM_COPPER,
    [ITEM_SAND] = TECH_ITEM + ITEM_COPPER,
    [ITEM_COAL] = TECH_ITEM + ITEM_SAND,
    [ITEM_GRAPHITE] = TECH_ITEM + ITEM_COAL,
    [ITEM_SILICON] = TECH_ITEM + ITEM_GRAPHITE,
};

TechContent tech_parent(TechContent c) {
    if (TECH_IS_ITEM(c)) return c - TECH_ITEM < ITEM_COUNT ? item_tech_parent[c - TECH_ITEM] : 0;
    return c < BLOCK_COUNT ? tech_tree[c].parent : 0;
}

const TechContent tech_order[TECH_NODE_COUNT] = {
    BLOCK_CORE,
    BLOCK_CONVEYOR, BLOCK_JUNCTION, BLOCK_ROUTER, BLOCK_SORTER, BLOCK_OVERFLOW_GATE,
    BLOCK_UNDERFLOW_GATE, BLOCK_BRIDGE,
    BLOCK_DRILL, BLOCK_GRAPHITE_PRESS, BLOCK_SILICON_SMELTER, BLOCK_COMBUSTION_GENERATOR,
    BLOCK_POWER_NODE,
    BLOCK_DUO, BLOCK_WALL_COPPER, BLOCK_WALL_COPPER_LARGE,
    TECH_ITEM + ITEM_COPPER, TECH_ITEM + ITEM_LEAD, TECH_ITEM + ITEM_SAND, TECH_ITEM + ITEM_COAL,
    TECH_ITEM + ITEM_GRAPHITE, TECH_ITEM + ITEM_SILICON,
};

const uint8_t item_research_weight[ITEM_COUNT] = {
    [ITEM_COPPER] = 5, [ITEM_LEAD] = 7, [ITEM_SAND] = 10, [ITEM_COAL] = 10,
    [ITEM_GRAPHITE] = 10, [ITEM_SILICON] = 8,
};

/*                                   speed       dmg life ammo reload range */
const BulletType bullet_types[BULLET_TYPE_COUNT] = {
    [BULLET_COPPER]   = { WU(2.5f), 9,  60, 2, 100, 0 },
    [BULLET_GRAPHITE] = { WU(3.5f), 18, 60, 4,  80, WU(16) },
    [BULLET_STANDARD] = { WU(2.5f), 9,  60, 1, 100, 0 },
    [BULLET_FLARE]    = { WU(2.5f), 9,  32, 2, 100, 0 },
    /* homingPower 0.2 is not ported */
    [BULLET_SILICON]  = { WU(3),    12, 60, 5, 150, 0 },
    /* buildingDamageMultiplier = 0: player bullets never hit buildings here */
    [BULLET_BOLT]     = { WU(2.5f), 11, 60, 1, 100, 0 },
};

/* UnitTypes.java: dagger, crawler, flare, alpha. range = bullet speed *
 * lifetime, or the unit's own `range` (crawler). */
const UnitDef unit_defs[UNIT_TYPE_COUNT] = {
    [UNIT_DAGGER]  = { "dagger",  150, WU(0.5f), WU(8), 0, WU(2.5f * 60), 13, WU(4),     BULLET_STANDARD },
    [UNIT_CRAWLER] = { "crawler", 150, WU(1),    WU(8), 0, WU(40),        24, 0,         BULLET_STANDARD },
    [UNIT_FLARE]   = { "flare",    70, WU(2.7f), WU(9), 1, WU(2.5f * 32), 80, 0,         BULLET_FLARE },
    [UNIT_ALPHA]   = { "alpha",   150, WU(3),    WU(8), 1, WU(2.5f * 60), 17, WU(2.75f), BULLET_BOLT },
};

#define NEVER 1000000
/* Waves.java default groups for dagger, crawler and flare. The "effect"
 * (overdrive) and "items" of some groups are not ported. */
const SpawnGroup spawn_groups[] = {
    { UNIT_DAGGER,  0,  10,    1, 1, 30, 20,  0,   0 },
    { UNIT_CRAWLER, 4,  13,    2, 1, 40, 15,  0,   0 },
    { UNIT_FLARE,   12, 16,    1, 1, 40, 10,  0,   0 },
    { UNIT_DAGGER,  11, NEVER, 1, 2, 4,  17, 25,   0 },
    { UNIT_DAGGER,  12, NEVER, 4, 2, 14, 10, 20,   0 },
    { UNIT_FLARE,   16, NEVER, 1, 2, 20, 10, 20,   0 },
    { UNIT_DAGGER,  42, 130,   4, 3, 30, 10,  0,   0 },
    { UNIT_FLARE,   50, NEVER, 4, 5, 20, 30, 10, 100 },
};
const int spawn_group_count = (int)(sizeof(spawn_groups) / sizeof(spawn_groups[0]));

/* min(unitAmount + (wave - begin) / spacing / unitScaling, max), only for
 * begin <= wave <= end and (wave - begin) % spacing == 0 */
int spawn_group_units(const SpawnGroup *g, int wave) {
    if (wave < g->begin || wave > g->end || (wave - g->begin) % g->spacing) return 0;
    int n = g->amount + ((wave - g->begin) / g->spacing) * 10 / g->scaling_x10;
    return n < g->max ? n : g->max;
}

int spawn_group_shield(const SpawnGroup *g, int wave) {
    int s = g->shields + g->shield_scaling * (wave - g->begin);
    return s > 0 ? s : 0;
}

int wave_units(int wave, UnitTypeId type) {
    int n = 0;
    for (int i = 0; i < spawn_group_count; i++)
        if (spawn_groups[i].type == type) n += spawn_group_units(&spawn_groups[i], wave);
    return n;
}

ItemId content_drop(FloorId floor, OreId ore) {
    switch (ore) {
        case ORE_COPPER: return ITEM_COPPER;
        case ORE_LEAD:   return ITEM_LEAD;
        case ORE_COAL:   return ITEM_COAL;
        default: break;
    }
    switch (floor) {
        case FLOOR_SAND:
        case FLOOR_DARKSAND: return ITEM_SAND;
        default: return ITEM_NONE;
    }
}
