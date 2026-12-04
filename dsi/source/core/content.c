/*
 * Mindustry DSi - content definitions.
 * Values taken from core/src/mindustry/content/{Items,Blocks}.java of
 * https://github.com/Anuken/Mindustry (GPLv3).
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include "content.h"

const ItemDef item_defs[ITEM_COUNT] = {
    [ITEM_NONE]   = { "none",   "-",     0x000000, 0 },
    [ITEM_COPPER] = { "copper", "Cobre", 0xd99d73, 1 },
    [ITEM_LEAD]   = { "lead",   "Plomo", 0x8c7fa9, 1 },
    [ITEM_SAND]   = { "sand",   "Arena", 0xf7cba4, 0 },
    [ITEM_COAL]   = { "coal",   "Carbon", 0x272727, 2 },
    [ITEM_GRAPHITE] = { "graphite", "Grafito", 0xb2c6d2, 1 },
};

const BlockDef block_defs[BLOCK_COUNT] = {
    [BLOCK_AIR]         = { "air",             "Vacio",         0, 0, 1, {0} },
    [BLOCK_ROCK]        = { "stone-wall",      "Roca",          0, 0, 1, {0} },
    [BLOCK_CORE]        = { "core-shard",      "Nucleo",        0, 0, 3, {0} },
    [BLOCK_CONVEYOR]    = { "conveyor",        "Cinta",         1, 1, 1, { [ITEM_COPPER] = 1 } },
    [BLOCK_JUNCTION]    = { "junction",        "Cruce",         1, 0, 1, { [ITEM_COPPER] = 3 } },
    [BLOCK_ROUTER]      = { "router",          "Enrutador",     1, 0, 1, { [ITEM_COPPER] = 3 } },
    [BLOCK_SORTER]      = { "sorter",          "Clasificador",  1, 0, 1, { [ITEM_COPPER] = 2, [ITEM_LEAD] = 2 } },
    [BLOCK_DRILL]       = { "mechanical-drill","Taladro",       1, 0, 2, { [ITEM_COPPER] = 12 } },
    [BLOCK_GRAPHITE_PRESS] = { "graphite-press", "Prensa grafito", 1, 0, 2, { [ITEM_COPPER] = 75, [ITEM_LEAD] = 30 } },
    [BLOCK_WALL_COPPER] = { "copper-wall",     "Muro de cobre", 1, 0, 1, { [ITEM_COPPER] = 6 } },
};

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
