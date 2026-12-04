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
    /* scaledHealth 200 * size^2 */
    [BLOCK_SCATTER]     = { "scatter",         "Scatter",       1, 0, 2, 1, 0, 800, { [ITEM_COPPER] = 85, [ITEM_LEAD] = 45 } },
    [BLOCK_HAIL]        = { "hail",            "Hail",          1, 0, 1, 1, 0,  260, { [ITEM_COPPER] = 40, [ITEM_GRAPHITE] = 17 } },
};

const uint8_t block_category[BLOCK_COUNT] = {
    [BLOCK_DUO] = CAT_TURRET, [BLOCK_SCATTER] = CAT_TURRET, [BLOCK_HAIL] = CAT_TURRET,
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
    [BLOCK_SCATTER]       = { BLOCK_DUO, { [ITEM_COPPER] = 100, [ITEM_LEAD] = 70 } },   /* researchCostMultiplier 0.05 */
    /* the original also asks for the Craters sector to be complete: this
     * port has no sectors */
    [BLOCK_HAIL]          = { BLOCK_SCATTER, { [ITEM_COPPER] = 1300, [ITEM_GRAPHITE] = 500 } },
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
    BLOCK_DUO, BLOCK_WALL_COPPER, BLOCK_WALL_COPPER_LARGE, BLOCK_SCATTER, BLOCK_HAIL,
    TECH_ITEM + ITEM_COPPER, TECH_ITEM + ITEM_LEAD, TECH_ITEM + ITEM_SAND, TECH_ITEM + ITEM_COAL,
    TECH_ITEM + ITEM_GRAPHITE, TECH_ITEM + ITEM_SILICON,
};

const uint8_t item_research_weight[ITEM_COUNT] = {
    [ITEM_COPPER] = 5, [ITEM_LEAD] = 7, [ITEM_SAND] = 10, [ITEM_COAL] = 10,
    [ITEM_GRAPHITE] = 10, [ITEM_SILICON] = 8,
};

#define BOTH (HITS_GROUND | HITS_AIR)
const BulletType bullet_types[BULLET_TYPE_COUNT] = {
    [BULLET_COPPER]   = { .speed = WU(2.5f), .damage = 9,  .lifetime = 60, .ammo_multiplier = 2, .reload_percent = 100, .hits = BOTH },
    [BULLET_GRAPHITE] = { .speed = WU(3.5f), .damage = 18, .lifetime = 60, .ammo_multiplier = 4, .reload_percent = 80,
                          .range_change = WU(16), .hits = BOTH },
    [BULLET_STANDARD] = { .speed = WU(2.5f), .damage = 9,  .lifetime = 60, .ammo_multiplier = 1, .reload_percent = 100, .hits = BOTH },
    [BULLET_FLARE]    = { .speed = WU(2.5f), .damage = 9,  .lifetime = 32, .ammo_multiplier = 2, .reload_percent = 100, .hits = BOTH },
    /* homingPower 0.2 is not ported */
    [BULLET_SILICON]  = { .speed = WU(3),    .damage = 12, .lifetime = 60, .ammo_multiplier = 5, .reload_percent = 150, .hits = BOTH },
    /* buildingDamageMultiplier = 0: player bullets never hit buildings here */
    [BULLET_BOLT]     = { .speed = WU(2.5f), .damage = 11, .lifetime = 60, .ammo_multiplier = 1, .reload_percent = 100, .hits = BOTH },
    /* FlakBulletType(4.2, 3): collidesGround = false; lifetime from
     * limitRange(2): (220 + 2 + 10) / 4.2 */
    [BULLET_FLAK_LEAD] = { .speed = WU(4.2f), .damage = 3, .lifetime = 55, .ammo_multiplier = 4, .reload_percent = 100,
                           .hits = HITS_AIR, .splash_hits = HITS_AIR, .splash_damage = 40, .splash_radius = WU(15),
                           .flak = 1 },
    /* ArtilleryBulletType(3, 20): collides = false, only the splash hurts,
     * and only on the ground; lifetime from limitRange(0): (235 + 10) / 3 */
    [BULLET_SHELL_GRAPHITE] = { .speed = WU(3), .damage = 20, .lifetime = 81, .ammo_multiplier = 2, .reload_percent = 100,
                                .splash_hits = HITS_GROUND, .splash_damage = 33, .splash_radius = WU(25 * 0.75f),
                                .scale_life = 1 },
    /* homingPower 0.08 is not ported */
    [BULLET_SHELL_SILICON]  = { .speed = WU(3), .damage = 20, .lifetime = 81, .ammo_multiplier = 3, .reload_percent = 120,
                                .splash_hits = HITS_GROUND, .splash_damage = 33, .splash_radius = WU(25 * 0.75f),
                                .scale_life = 1 },
};

/* degrees -> binary degrees (256 per turn) */
#define BDEG(d) ((int)((d) * 256 / 360.0f + 0.5f))

/* Blocks.java duo, scatter, hail */
static const TurretDef duo_def = {
    .range = WU(160), .reload = 20, .max_ammo = 30, .rotate_speed = 4, .shoot_cone = 11, .inaccuracy = 0,
    .shots = 1, .targets = BOTH, .shoot_y = WU(3), .alternate = WU(3.5f / 2),
    .ammo = { { ITEM_GRAPHITE, BULLET_GRAPHITE, 1 }, { ITEM_SILICON, BULLET_SILICON, 3 }, { ITEM_COPPER, BULLET_COPPER, 0 } },
};
static const TurretDef scatter_def = {
    .range = WU(220), .reload = 18, .max_ammo = 30, .rotate_speed = BDEG(15), .shoot_cone = BDEG(35),
    .inaccuracy = BDEG(17), .shots = 2, .shot_delay = 5, .targets = HITS_AIR, .shoot_y = WU(8),
    .ammo = { { ITEM_LEAD, BULLET_FLAK_LEAD, 0 } },
};
static const TurretDef hail_def = {
    .range = WU(235), .reload = 60, .max_ammo = 30, .rotate_speed = BDEG(5), .shoot_cone = BDEG(10),
    .inaccuracy = BDEG(1), .shots = 1, .targets = HITS_GROUND, .shoot_y = WU(4),
    .ammo = { { ITEM_GRAPHITE, BULLET_SHELL_GRAPHITE, 1 }, { ITEM_SILICON, BULLET_SHELL_SILICON, 3 } },
};

const TurretDef *turret_def(int block) {
    switch (block) {
        case BLOCK_DUO:     return &duo_def;
        case BLOCK_SCATTER: return &scatter_def;
        case BLOCK_HAIL:    return &hail_def;
        default:            return 0;
    }
}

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
