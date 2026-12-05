/*
 * Mindustry DSi - content definitions.
 * Values taken from core/src/mindustry/content/{Items,Blocks}.java of
 * https://github.com/Anuken/Mindustry (GPLv3).
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include "content.h"

const ItemDef item_defs[ITEM_COUNT] = {
    [ITEM_NONE]   = { "none",   "-",     0x000000, 0, 0, 0 },
    [ITEM_COPPER] = { "copper", "Cobre", 0xd99d73, 1, 0, 1 },
    [ITEM_LEAD]   = { "lead",   "Plomo", 0x8c7fa9, 1, 0, 1 },
    [ITEM_SAND]   = { "sand",   "Arena", 0xf7cba4, 0, 0, 1 },
    [ITEM_COAL]   = { "coal",   "Carbon", 0x272727, 2, 100, 1 },
    [ITEM_GRAPHITE] = { "graphite", "Grafito", 0xb2c6d2, 1, 0, 0 },
    [ITEM_SILICON]  = { "silicon",  "Silicio", 0x53565c, 0, 0, 0 },
    [ITEM_TITANIUM] = { "titanium", "Titanio", 0x8da1e3, 3, 0, 1 },
    [ITEM_THORIUM]  = { "thorium",  "Torio",   0xf9a3c7, 4, 0, 1 },
    [ITEM_PLASTANIUM] = { "plastanium", "Plastanio", 0xcbd97f, 0, 10, 0 },
    [ITEM_PHASE_FABRIC] = { "phase-fabric", "Tejido fase", 0xf4ba6e, 0, 0, 0 },
    [ITEM_PYRATITE] = { "pyratite", "Pirotita", 0xffaa5f, 0, 140, 0 },
    [ITEM_METAGLASS] = { "metaglass", "Metacristal", 0xebeef5, 0, 0, 0 },
    [ITEM_SCRAP]     = { "scrap", "Chatarra", 0x777777, 0, 0, 1 },
    [ITEM_SPORE_POD] = { "spore-pod", "Esporas", 0x7457ce, 0, 115, 0 },
    [ITEM_BLAST_COMPOUND] = { "blast-compound", "Explosivo", 0xff795e, 0, 40, 0 },
    [ITEM_SURGE_ALLOY] = { "surge-alloy", "Aleacion sobrec.", 0xf3e979, 0, 0, 0 },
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
    [BLOCK_PNEUMATIC_DRILL] = { "pneumatic-drill", "Taladro neum.", 1, 0, 2, 1, 0, 160, { [ITEM_COPPER] = 18, [ITEM_GRAPHITE] = 10 } },
    [BLOCK_LASER_DRILL] = { "laser-drill", "Taladro laser", 1, 0, 3, 1, 0, 360,
                            { [ITEM_COPPER] = 35, [ITEM_GRAPHITE] = 30, [ITEM_SILICON] = 30, [ITEM_TITANIUM] = 20 } },
    [BLOCK_PYRATITE_MIXER] = { "pyratite-mixer", "Mezcl.pirotita", 1, 0, 2, 1, 0, 160, { [ITEM_COPPER] = 50, [ITEM_LEAD] = 25 } },
    [BLOCK_PLASTANIUM_COMPRESSOR] = { "plastanium-compressor", "Compr.plastan.", 1, 0, 2, 1, 0, 320,
                            { [ITEM_SILICON] = 80, [ITEM_LEAD] = 115, [ITEM_GRAPHITE] = 60, [ITEM_TITANIUM] = 80 } },
    [BLOCK_PHASE_WEAVER] = { "phase-weaver", "Tejedor fase", 1, 0, 2, 1, 0, 160,
                            { [ITEM_SILICON] = 130, [ITEM_LEAD] = 120, [ITEM_THORIUM] = 75 } },
    [BLOCK_SCORCH]      = { "scorch",   "Scorch",   1, 0, 1, 1, 0,  400, { [ITEM_COPPER] = 25, [ITEM_GRAPHITE] = 22 } },
    [BLOCK_ARC]         = { "arc",      "Arc",      1, 0, 1, 1, 0,  260, { [ITEM_COPPER] = 50, [ITEM_LEAD] = 50 } },
    [BLOCK_LANCER]      = { "lancer",   "Lancer",   1, 0, 2, 1, 0, 1120,
                            { [ITEM_COPPER] = 60, [ITEM_LEAD] = 70, [ITEM_SILICON] = 60, [ITEM_TITANIUM] = 30 } },
    [BLOCK_PARALLAX]    = { "parallax", "Parallax", 1, 0, 2, 1, 0,  640,
                            { [ITEM_SILICON] = 160, [ITEM_TITANIUM] = 110, [ITEM_GRAPHITE] = 50 } },
    [BLOCK_SEGMENT]     = { "segment",  "Segment",  1, 0, 2, 1, 0, 1000,
                            { [ITEM_SILICON] = 130, [ITEM_THORIUM] = 80, [ITEM_PHASE_FABRIC] = 40, [ITEM_TITANIUM] = 40 } },
    [BLOCK_SALVO]       = { "salvo",    "Salvo",    1, 0, 2, 1, 0,  960, { [ITEM_COPPER] = 100, [ITEM_GRAPHITE] = 80, [ITEM_TITANIUM] = 50 } },
    [BLOCK_RIPPLE]      = { "ripple",   "Ripple",   1, 0, 3, 1, 0, 1170, { [ITEM_COPPER] = 150, [ITEM_GRAPHITE] = 135, [ITEM_TITANIUM] = 60 } },
    [BLOCK_FUSE]        = { "fuse",     "Fuse",     1, 0, 3, 1, 0, 1980, { [ITEM_COPPER] = 225, [ITEM_GRAPHITE] = 225, [ITEM_THORIUM] = 100 } },
    [BLOCK_SWARMER]     = { "swarmer",  "Swarmer",  1, 0, 2, 1, 0, 1200,
                            { [ITEM_GRAPHITE] = 35, [ITEM_TITANIUM] = 35, [ITEM_PLASTANIUM] = 45, [ITEM_SILICON] = 30 } },
    [BLOCK_CYCLONE]     = { "cyclone",  "Cyclone",  1, 0, 3, 1, 0, 1305, { [ITEM_COPPER] = 200, [ITEM_TITANIUM] = 125, [ITEM_PLASTANIUM] = 80 } },
    /* walls: health * wallHealthMultiplier (4), large ones * 4 again */
    [BLOCK_TITANIUM_WALL]       = { "titanium-wall", "Muro titanio", 1, 0, 1, 1, 0, 440, { [ITEM_TITANIUM] = 6 } },
    [BLOCK_TITANIUM_WALL_LARGE] = { "titanium-wall-large", "Muro titanio 2x2", 1, 0, 2, 1, 0, 1760, { [ITEM_TITANIUM] = 24 } },
    [BLOCK_PLASTANIUM_WALL]     = { "plastanium-wall", "Muro plastanio", 1, 0, 1, 1, 0, 500,
                                    { [ITEM_PLASTANIUM] = 5, [ITEM_METAGLASS] = 2 } },
    [BLOCK_PLASTANIUM_WALL_LARGE] = { "plastanium-wall-large", "Muro plast. 2x2", 1, 0, 2, 1, 0, 2000,
                                    { [ITEM_PLASTANIUM] = 20, [ITEM_METAGLASS] = 8 } },
    [BLOCK_THORIUM_WALL]        = { "thorium-wall", "Muro torio", 1, 0, 1, 1, 0, 800, { [ITEM_THORIUM] = 6 } },
    [BLOCK_THORIUM_WALL_LARGE]  = { "thorium-wall-large", "Muro torio 2x2", 1, 0, 2, 1, 0, 3200, { [ITEM_THORIUM] = 24 } },
    [BLOCK_PHASE_WALL]          = { "phase-wall", "Muro de fase", 1, 0, 1, 1, 0, 600, { [ITEM_PHASE_FABRIC] = 6 } },
    [BLOCK_PHASE_WALL_LARGE]    = { "phase-wall-large", "Muro fase 2x2", 1, 0, 2, 1, 0, 2400, { [ITEM_PHASE_FABRIC] = 24 } },
    [BLOCK_SURGE_WALL]          = { "surge-wall", "Muro sobrecarga", 1, 0, 1, 1, 0, 920, { [ITEM_SURGE_ALLOY] = 6 } },
    [BLOCK_SURGE_WALL_LARGE]    = { "surge-wall-large", "Muro sobrec. 2x2", 1, 0, 2, 1, 0, 3680, { [ITEM_SURGE_ALLOY] = 24 } },
    [BLOCK_DOOR]                = { "door", "Puerta", 1, 0, 1, 1, 0, 400, { [ITEM_TITANIUM] = 6, [ITEM_SILICON] = 4 } },
    [BLOCK_DOOR_LARGE]          = { "door-large", "Puerta 2x2", 1, 0, 2, 1, 0, 1600, { [ITEM_TITANIUM] = 24, [ITEM_SILICON] = 16 } },
    [BLOCK_MENDER]              = { "mender", "Reparador", 1, 0, 1, 1, 0, 80, { [ITEM_LEAD] = 30, [ITEM_COPPER] = 25 } },
    [BLOCK_MEND_PROJECTOR]      = { "mend-projector", "Proyector repar.", 1, 0, 2, 1, 0, 320,
                                    { [ITEM_LEAD] = 100, [ITEM_TITANIUM] = 25, [ITEM_SILICON] = 40, [ITEM_COPPER] = 50 } },
    [BLOCK_OVERDRIVE_PROJECTOR] = { "overdrive-projector", "Proy. sobremarcha", 1, 0, 2, 1, 0, 160,
                                    { [ITEM_LEAD] = 100, [ITEM_TITANIUM] = 75, [ITEM_SILICON] = 75, [ITEM_PLASTANIUM] = 30 } },
    [BLOCK_FORCE_PROJECTOR]     = { "force-projector", "Proyector escudo", 1, 0, 3, 1, 0, 360,
                                    { [ITEM_LEAD] = 100, [ITEM_TITANIUM] = 75, [ITEM_SILICON] = 125 } },
    [BLOCK_SHOCK_MINE]          = { "shock-mine", "Mina electrica", 1, 0, 1, 0, 1, 50, { [ITEM_LEAD] = 25, [ITEM_SILICON] = 12 } },
    [BLOCK_CONTAINER]           = { "container", "Contenedor", 1, 0, 2, 1, 0, 220, { [ITEM_TITANIUM] = 100 } },
    [BLOCK_VAULT]               = { "vault", "Bodega", 1, 0, 3, 1, 0, 495, { [ITEM_TITANIUM] = 250, [ITEM_THORIUM] = 125 } },
    [BLOCK_TITANIUM_CONVEYOR]   = { "titanium-conveyor", "Cinta titanio", 1, 1, 1, 0, 1, 65,
                                    { [ITEM_COPPER] = 1, [ITEM_LEAD] = 1, [ITEM_TITANIUM] = 1 } },
    [BLOCK_INVERTED_SORTER]     = { "inverted-sorter", "Clasif. invertido", 1, 0, 1, 0, 1, 40, { [ITEM_LEAD] = 2, [ITEM_COPPER] = 2 } },
    [BLOCK_UNLOADER]            = { "unloader", "Descargador", 1, 0, 1, 1, 0, 70, { [ITEM_TITANIUM] = 25, [ITEM_SILICON] = 30 } },
    [BLOCK_KILN]                = { "kiln", "Horno", 1, 0, 2, 1, 0, 160, { [ITEM_COPPER] = 60, [ITEM_GRAPHITE] = 30, [ITEM_LEAD] = 30 } },
    [BLOCK_PULVERIZER]          = { "pulverizer", "Pulverizador", 1, 0, 1, 1, 0, 40, { [ITEM_COPPER] = 30, [ITEM_LEAD] = 25 } },
    [BLOCK_SURGE_SMELTER]       = { "surge-smelter", "Fundidora sobrec.", 1, 0, 3, 1, 0, 360,
                                    { [ITEM_SILICON] = 80, [ITEM_LEAD] = 80, [ITEM_THORIUM] = 70 } },
    [BLOCK_BLAST_MIXER]         = { "blast-mixer", "Mezcl. explosivo", 1, 0, 2, 1, 0, 160, { [ITEM_LEAD] = 30, [ITEM_TITANIUM] = 20 } },
    [BLOCK_INCINERATOR]         = { "incinerator", "Incinerador", 1, 0, 1, 1, 0, 90, { [ITEM_GRAPHITE] = 5, [ITEM_LEAD] = 15 } },
    [BLOCK_SILICON_CRUCIBLE]    = { "silicon-crucible", "Crisol silicio", 1, 0, 3, 1, 0, 360,
                                    { [ITEM_TITANIUM] = 120, [ITEM_METAGLASS] = 80, [ITEM_PLASTANIUM] = 35, [ITEM_SILICON] = 60 } },
    [BLOCK_SOLAR_PANEL]         = { "solar-panel", "Panel solar", 1, 0, 1, 1, 0, 40, { [ITEM_LEAD] = 10, [ITEM_SILICON] = 8 } },
    [BLOCK_LARGE_SOLAR_PANEL]   = { "solar-panel-large", "Panel solar 3x3", 1, 0, 3, 1, 0, 360,
                                    { [ITEM_LEAD] = 60, [ITEM_SILICON] = 70, [ITEM_PHASE_FABRIC] = 15 } },
    [BLOCK_BATTERY]             = { "battery", "Bateria", 1, 0, 1, 1, 0, 40, { [ITEM_COPPER] = 5, [ITEM_LEAD] = 20 } },
    [BLOCK_BATTERY_LARGE]       = { "battery-large", "Bateria 3x3", 1, 0, 3, 1, 0, 360,
                                    { [ITEM_TITANIUM] = 20, [ITEM_LEAD] = 50, [ITEM_SILICON] = 30 } },
    [BLOCK_POWER_NODE_LARGE]    = { "power-node-large", "Nodo grande", 1, 0, 2, 1, 1, 160,
                                    { [ITEM_TITANIUM] = 5, [ITEM_LEAD] = 10, [ITEM_SILICON] = 3 } },
    [BLOCK_SURGE_TOWER]         = { "surge-tower", "Torre sobrec.", 1, 0, 2, 1, 1, 160,
                                    { [ITEM_TITANIUM] = 7, [ITEM_LEAD] = 10, [ITEM_SILICON] = 15, [ITEM_SURGE_ALLOY] = 15 } },
    [BLOCK_RTG_GENERATOR]       = { "rtg-generator", "Generador RTG", 1, 0, 2, 1, 0, 160,
                                    { [ITEM_LEAD] = 100, [ITEM_SILICON] = 75, [ITEM_PHASE_FABRIC] = 25, [ITEM_PLASTANIUM] = 75,
                                      [ITEM_THORIUM] = 50 } },
};

const uint8_t block_category[BLOCK_COUNT] = {
    [BLOCK_DUO] = CAT_TURRET, [BLOCK_SCATTER] = CAT_TURRET, [BLOCK_HAIL] = CAT_TURRET,
    [BLOCK_SCORCH] = CAT_TURRET, [BLOCK_ARC] = CAT_TURRET, [BLOCK_LANCER] = CAT_TURRET,
    [BLOCK_PARALLAX] = CAT_TURRET, [BLOCK_SEGMENT] = CAT_TURRET, [BLOCK_SALVO] = CAT_TURRET,
    [BLOCK_RIPPLE] = CAT_TURRET, [BLOCK_FUSE] = CAT_TURRET, [BLOCK_SWARMER] = CAT_TURRET,
    [BLOCK_CYCLONE] = CAT_TURRET,
    [BLOCK_DRILL] = CAT_PRODUCTION, [BLOCK_PNEUMATIC_DRILL] = CAT_PRODUCTION, [BLOCK_LASER_DRILL] = CAT_PRODUCTION,
    [BLOCK_PYRATITE_MIXER] = CAT_CRAFTING, [BLOCK_PLASTANIUM_COMPRESSOR] = CAT_CRAFTING,
    [BLOCK_PHASE_WEAVER] = CAT_CRAFTING,
    [BLOCK_CONVEYOR] = CAT_DISTRIBUTION, [BLOCK_JUNCTION] = CAT_DISTRIBUTION, [BLOCK_ROUTER] = CAT_DISTRIBUTION,
    [BLOCK_SORTER] = CAT_DISTRIBUTION, [BLOCK_BRIDGE] = CAT_DISTRIBUTION,
    [BLOCK_OVERFLOW_GATE] = CAT_DISTRIBUTION, [BLOCK_UNDERFLOW_GATE] = CAT_DISTRIBUTION,
    [BLOCK_COMBUSTION_GENERATOR] = CAT_POWER, [BLOCK_POWER_NODE] = CAT_POWER,
    [BLOCK_WALL_COPPER] = CAT_DEFENSE, [BLOCK_WALL_COPPER_LARGE] = CAT_DEFENSE,
    [BLOCK_GRAPHITE_PRESS] = CAT_CRAFTING, [BLOCK_SILICON_SMELTER] = CAT_CRAFTING,
    [BLOCK_TITANIUM_WALL] = CAT_DEFENSE, [BLOCK_TITANIUM_WALL_LARGE] = CAT_DEFENSE,
    [BLOCK_PLASTANIUM_WALL] = CAT_DEFENSE, [BLOCK_PLASTANIUM_WALL_LARGE] = CAT_DEFENSE,
    [BLOCK_THORIUM_WALL] = CAT_DEFENSE, [BLOCK_THORIUM_WALL_LARGE] = CAT_DEFENSE,
    [BLOCK_PHASE_WALL] = CAT_DEFENSE, [BLOCK_PHASE_WALL_LARGE] = CAT_DEFENSE,
    [BLOCK_SURGE_WALL] = CAT_DEFENSE, [BLOCK_SURGE_WALL_LARGE] = CAT_DEFENSE,
    [BLOCK_DOOR] = CAT_DEFENSE, [BLOCK_DOOR_LARGE] = CAT_DEFENSE,
    [BLOCK_MENDER] = CAT_EFFECT, [BLOCK_MEND_PROJECTOR] = CAT_EFFECT, [BLOCK_OVERDRIVE_PROJECTOR] = CAT_EFFECT,
    [BLOCK_FORCE_PROJECTOR] = CAT_EFFECT, [BLOCK_SHOCK_MINE] = CAT_EFFECT,
    [BLOCK_CONTAINER] = CAT_EFFECT, [BLOCK_VAULT] = CAT_EFFECT,
    [BLOCK_TITANIUM_CONVEYOR] = CAT_DISTRIBUTION, [BLOCK_INVERTED_SORTER] = CAT_DISTRIBUTION,
    [BLOCK_UNLOADER] = CAT_DISTRIBUTION,
    [BLOCK_KILN] = CAT_CRAFTING, [BLOCK_PULVERIZER] = CAT_CRAFTING, [BLOCK_SURGE_SMELTER] = CAT_CRAFTING,
    [BLOCK_BLAST_MIXER] = CAT_CRAFTING, [BLOCK_INCINERATOR] = CAT_CRAFTING, [BLOCK_SILICON_CRUCIBLE] = CAT_CRAFTING,
    [BLOCK_SOLAR_PANEL] = CAT_POWER, [BLOCK_LARGE_SOLAR_PANEL] = CAT_POWER, [BLOCK_BATTERY] = CAT_POWER,
    [BLOCK_BATTERY_LARGE] = CAT_POWER, [BLOCK_POWER_NODE_LARGE] = CAT_POWER, [BLOCK_SURGE_TOWER] = CAT_POWER,
    [BLOCK_RTG_GENERATOR] = CAT_POWER,
};

const char *const category_labels[CAT_COUNT] = {
    "Torretas", "Produccion", "Distribucion", "Liquidos", "Energia", "Defensa", "Fabricacion", "Unidades",
    "Efecto"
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
    [BLOCK_SALVO]         = { BLOCK_HAIL, { [ITEM_COPPER] = 3400, [ITEM_GRAPHITE] = 2700, [ITEM_TITANIUM] = 1600 } },
    [BLOCK_SWARMER]       = { BLOCK_SALVO, { [ITEM_GRAPHITE] = 1100, [ITEM_TITANIUM] = 1100, [ITEM_PLASTANIUM] = 1400, [ITEM_SILICON] = 900 } },
    [BLOCK_CYCLONE]       = { BLOCK_SWARMER, { [ITEM_COPPER] = 7200, [ITEM_TITANIUM] = 4300, [ITEM_PLASTANIUM] = 2700 } },
    [BLOCK_RIPPLE]        = { BLOCK_SALVO, { [ITEM_COPPER] = 5300, [ITEM_GRAPHITE] = 4700, [ITEM_TITANIUM] = 1900 } },
    [BLOCK_FUSE]          = { BLOCK_RIPPLE, { [ITEM_COPPER] = 8200, [ITEM_GRAPHITE] = 8200, [ITEM_THORIUM] = 3400 } },
    [BLOCK_ARC]           = { BLOCK_DUO, { [ITEM_COPPER] = 500, [ITEM_LEAD] = 500 } },   /* researchCostMultiplier 1/3 */
    [BLOCK_SCORCH]        = { BLOCK_ARC, { [ITEM_COPPER] = 800, [ITEM_GRAPHITE] = 700 } },
    /* the original has the wave (liquids) between scorch and parallax */
    [BLOCK_PARALLAX]      = { BLOCK_SCORCH, { [ITEM_SILICON] = 5700, [ITEM_TITANIUM] = 3800, [ITEM_GRAPHITE] = 1600 } },
    [BLOCK_SEGMENT]       = { BLOCK_PARALLAX, { [ITEM_SILICON] = 4500, [ITEM_THORIUM] = 2700, [ITEM_PHASE_FABRIC] = 1300, [ITEM_TITANIUM] = 1300 } },
    [BLOCK_LANCER]        = { BLOCK_SCORCH, { [ITEM_COPPER] = 1900, [ITEM_LEAD] = 2300, [ITEM_SILICON] = 1900, [ITEM_TITANIUM] = 900 } },
    [BLOCK_PNEUMATIC_DRILL] = { BLOCK_GRAPHITE_PRESS, { [ITEM_COPPER] = 600, [ITEM_GRAPHITE] = 300 } },
    [BLOCK_LASER_DRILL]   = { BLOCK_PNEUMATIC_DRILL, { [ITEM_COPPER] = 1100, [ITEM_GRAPHITE] = 900, [ITEM_SILICON] = 900, [ITEM_TITANIUM] = 600 } },
    [BLOCK_PYRATITE_MIXER] = { BLOCK_GRAPHITE_PRESS, { [ITEM_COPPER] = 1600, [ITEM_LEAD] = 800 } },
    [BLOCK_PLASTANIUM_COMPRESSOR] = { BLOCK_SILICON_SMELTER,
                              { [ITEM_SILICON] = 2700, [ITEM_LEAD] = 3900, [ITEM_GRAPHITE] = 1900, [ITEM_TITANIUM] = 2700 } },
    [BLOCK_PHASE_WEAVER]  = { BLOCK_PLASTANIUM_COMPRESSOR, { [ITEM_SILICON] = 4500, [ITEM_LEAD] = 4100, [ITEM_THORIUM] = 2500 } },
    /* SerpuloTechTree; the sector objectives are left out (no sectors) */
    [BLOCK_INVERTED_SORTER] = { BLOCK_SORTER, { [ITEM_LEAD] = 100, [ITEM_COPPER] = 100 } },
    [BLOCK_CONTAINER]     = { BLOCK_ROUTER, { [ITEM_TITANIUM] = 3400 } },
    [BLOCK_UNLOADER]      = { BLOCK_CONTAINER, { [ITEM_TITANIUM] = 800, [ITEM_SILICON] = 900 } },
    [BLOCK_VAULT]         = { BLOCK_CONTAINER, { [ITEM_TITANIUM] = 9200, [ITEM_THORIUM] = 4300 } },
    [BLOCK_TITANIUM_CONVEYOR] = { BLOCK_BRIDGE, { [ITEM_COPPER] = 80, [ITEM_LEAD] = 80, [ITEM_TITANIUM] = 80 } },
    [BLOCK_BLAST_MIXER]   = { BLOCK_PYRATITE_MIXER, { [ITEM_LEAD] = 900, [ITEM_TITANIUM] = 600 } },
    [BLOCK_SILICON_CRUCIBLE] = { BLOCK_SILICON_SMELTER,
                              { [ITEM_TITANIUM] = 4100, [ITEM_METAGLASS] = 2700, [ITEM_PLASTANIUM] = 1100, [ITEM_SILICON] = 1900 } },
    [BLOCK_KILN]          = { BLOCK_GRAPHITE_PRESS, { [ITEM_COPPER] = 1900, [ITEM_GRAPHITE] = 900, [ITEM_LEAD] = 900 } },
    [BLOCK_PULVERIZER]    = { BLOCK_KILN, { [ITEM_COPPER] = 900, [ITEM_LEAD] = 800 } },
    [BLOCK_INCINERATOR]   = { BLOCK_PULVERIZER, { [ITEM_GRAPHITE] = 200, [ITEM_LEAD] = 500 } },
    /* under the melter in the original (liquids) */
    [BLOCK_SURGE_SMELTER] = { BLOCK_INCINERATOR, { [ITEM_SILICON] = 2700, [ITEM_LEAD] = 2700, [ITEM_THORIUM] = 2300 } },
    [BLOCK_POWER_NODE_LARGE] = { BLOCK_POWER_NODE, { [ITEM_TITANIUM] = 200, [ITEM_LEAD] = 300, [ITEM_SILICON] = 100 } },
    /* under the diode in the original */
    [BLOCK_SURGE_TOWER]   = { BLOCK_POWER_NODE_LARGE,
                              { [ITEM_TITANIUM] = 200, [ITEM_LEAD] = 300, [ITEM_SILICON] = 500, [ITEM_SURGE_ALLOY] = 500 } },
    [BLOCK_BATTERY]       = { BLOCK_POWER_NODE, { [ITEM_COPPER] = 200, [ITEM_LEAD] = 600 } },
    [BLOCK_BATTERY_LARGE] = { BLOCK_BATTERY, { [ITEM_TITANIUM] = 600, [ITEM_LEAD] = 1600, [ITEM_SILICON] = 900 } },
    [BLOCK_MENDER]        = { BLOCK_POWER_NODE, { [ITEM_LEAD] = 900, [ITEM_COPPER] = 800 } },
    [BLOCK_MEND_PROJECTOR] = { BLOCK_MENDER,
                              { [ITEM_LEAD] = 3400, [ITEM_TITANIUM] = 800, [ITEM_SILICON] = 1300, [ITEM_COPPER] = 1600 } },
    [BLOCK_FORCE_PROJECTOR] = { BLOCK_MEND_PROJECTOR, { [ITEM_LEAD] = 3400, [ITEM_TITANIUM] = 2500, [ITEM_SILICON] = 4300 } },
    [BLOCK_OVERDRIVE_PROJECTOR] = { BLOCK_FORCE_PROJECTOR,
                              { [ITEM_LEAD] = 3400, [ITEM_TITANIUM] = 2500, [ITEM_SILICON] = 2500, [ITEM_PLASTANIUM] = 900 } },
    /* under the differential generator (liquids) in the original */
    [BLOCK_RTG_GENERATOR] = { BLOCK_COMBUSTION_GENERATOR,
                              { [ITEM_LEAD] = 3400, [ITEM_SILICON] = 2500, [ITEM_PHASE_FABRIC] = 800, [ITEM_PLASTANIUM] = 2500,
                                [ITEM_THORIUM] = 1600 } },
    [BLOCK_SOLAR_PANEL]   = { BLOCK_POWER_NODE, { [ITEM_LEAD] = 300, [ITEM_SILICON] = 300 } },
    [BLOCK_LARGE_SOLAR_PANEL] = { BLOCK_SOLAR_PANEL, { [ITEM_LEAD] = 1900, [ITEM_SILICON] = 2300, [ITEM_PHASE_FABRIC] = 500 } },
    [BLOCK_TITANIUM_WALL] = { BLOCK_WALL_COPPER_LARGE, { [ITEM_TITANIUM] = 200 } },
    [BLOCK_TITANIUM_WALL_LARGE] = { BLOCK_TITANIUM_WALL, { [ITEM_TITANIUM] = 700 } },
    [BLOCK_DOOR]          = { BLOCK_TITANIUM_WALL, { [ITEM_TITANIUM] = 200, [ITEM_SILICON] = 200 } },
    [BLOCK_DOOR_LARGE]    = { BLOCK_DOOR, { [ITEM_TITANIUM] = 700, [ITEM_SILICON] = 500 } },
    [BLOCK_PLASTANIUM_WALL] = { BLOCK_TITANIUM_WALL, { [ITEM_PLASTANIUM] = 200, [ITEM_METAGLASS] = 100 } },
    [BLOCK_PLASTANIUM_WALL_LARGE] = { BLOCK_PLASTANIUM_WALL, { [ITEM_PLASTANIUM] = 600, [ITEM_METAGLASS] = 300 } },
    [BLOCK_THORIUM_WALL]  = { BLOCK_TITANIUM_WALL, { [ITEM_THORIUM] = 200 } },
    [BLOCK_THORIUM_WALL_LARGE] = { BLOCK_THORIUM_WALL, { [ITEM_THORIUM] = 700 } },
    [BLOCK_SURGE_WALL]    = { BLOCK_THORIUM_WALL, { [ITEM_SURGE_ALLOY] = 200 } },
    [BLOCK_SURGE_WALL_LARGE] = { BLOCK_SURGE_WALL, { [ITEM_SURGE_ALLOY] = 700 } },
    [BLOCK_PHASE_WALL]    = { BLOCK_SURGE_WALL, { [ITEM_PHASE_FABRIC] = 200 } },
    [BLOCK_PHASE_WALL_LARGE] = { BLOCK_PHASE_WALL, { [ITEM_PHASE_FABRIC] = 700 } },
    [BLOCK_SHOCK_MINE]    = { BLOCK_LANCER, { [ITEM_LEAD] = 800, [ITEM_SILICON] = 400 } },
};

/* nodeProduce(Items.copper, ...) at the end of SerpuloTechTree: copper ->
 * lead, sand -> coal -> graphite -> silicon */
const TechContent item_tech_parent[ITEM_COUNT] = {
    [ITEM_COPPER] = BLOCK_CORE,
    [ITEM_LEAD] = TECH_ITEM + ITEM_COPPER,
    [ITEM_SAND] = TECH_ITEM + ITEM_COPPER,
    [ITEM_COAL] = TECH_ITEM + ITEM_SAND,
    [ITEM_GRAPHITE] = TECH_ITEM + ITEM_COAL,
    [ITEM_SILICON] = TECH_ITEM + ITEM_GRAPHITE,
    [ITEM_TITANIUM] = TECH_ITEM + ITEM_LEAD,
    [ITEM_THORIUM] = TECH_ITEM + ITEM_TITANIUM,
    [ITEM_PHASE_FABRIC] = TECH_ITEM + ITEM_THORIUM,
    [ITEM_PYRATITE] = TECH_ITEM + ITEM_COAL,
    [ITEM_PLASTANIUM] = TECH_ITEM + ITEM_COAL,   /* under oil in the original */
    [ITEM_METAGLASS] = TECH_ITEM + ITEM_LEAD,
    [ITEM_SCRAP] = TECH_ITEM + ITEM_SAND,
    [ITEM_SURGE_ALLOY] = TECH_ITEM + ITEM_THORIUM,
    [ITEM_BLAST_COMPOUND] = TECH_ITEM + ITEM_PYRATITE,
    [ITEM_SPORE_POD] = TECH_ITEM + ITEM_COAL,
};

TechContent tech_parent(TechContent c) {
    if (TECH_IS_ITEM(c)) return c - TECH_ITEM < ITEM_COUNT ? item_tech_parent[c - TECH_ITEM] : 0;
    return c < BLOCK_COUNT ? tech_tree[c].parent : 0;
}

const TechContent tech_order[TECH_NODE_COUNT] = {
    BLOCK_CORE,
    BLOCK_CONVEYOR, BLOCK_JUNCTION, BLOCK_ROUTER, BLOCK_SORTER, BLOCK_OVERFLOW_GATE,
    BLOCK_INVERTED_SORTER, BLOCK_UNDERFLOW_GATE, BLOCK_CONTAINER, BLOCK_UNLOADER, BLOCK_VAULT,
    BLOCK_BRIDGE, BLOCK_TITANIUM_CONVEYOR,
    BLOCK_DRILL, BLOCK_GRAPHITE_PRESS, BLOCK_PNEUMATIC_DRILL, BLOCK_LASER_DRILL, BLOCK_PYRATITE_MIXER,
    BLOCK_BLAST_MIXER, BLOCK_SILICON_SMELTER, BLOCK_SILICON_CRUCIBLE, BLOCK_PLASTANIUM_COMPRESSOR, BLOCK_PHASE_WEAVER,
    BLOCK_KILN, BLOCK_PULVERIZER, BLOCK_INCINERATOR, BLOCK_SURGE_SMELTER,
    BLOCK_COMBUSTION_GENERATOR, BLOCK_POWER_NODE, BLOCK_POWER_NODE_LARGE, BLOCK_SURGE_TOWER,
    BLOCK_BATTERY, BLOCK_BATTERY_LARGE, BLOCK_MENDER, BLOCK_MEND_PROJECTOR, BLOCK_FORCE_PROJECTOR,
    BLOCK_OVERDRIVE_PROJECTOR, BLOCK_RTG_GENERATOR, BLOCK_SOLAR_PANEL, BLOCK_LARGE_SOLAR_PANEL,
    BLOCK_DUO, BLOCK_WALL_COPPER, BLOCK_WALL_COPPER_LARGE, BLOCK_TITANIUM_WALL, BLOCK_TITANIUM_WALL_LARGE,
    BLOCK_DOOR, BLOCK_DOOR_LARGE, BLOCK_PLASTANIUM_WALL, BLOCK_PLASTANIUM_WALL_LARGE, BLOCK_THORIUM_WALL,
    BLOCK_THORIUM_WALL_LARGE, BLOCK_SURGE_WALL, BLOCK_SURGE_WALL_LARGE, BLOCK_PHASE_WALL, BLOCK_PHASE_WALL_LARGE,
    BLOCK_SCATTER, BLOCK_HAIL,
    BLOCK_SALVO, BLOCK_SWARMER, BLOCK_CYCLONE, BLOCK_RIPPLE, BLOCK_FUSE,
    BLOCK_ARC, BLOCK_SCORCH, BLOCK_PARALLAX, BLOCK_SEGMENT, BLOCK_LANCER, BLOCK_SHOCK_MINE,
    TECH_ITEM + ITEM_COPPER, TECH_ITEM + ITEM_LEAD, TECH_ITEM + ITEM_TITANIUM, TECH_ITEM + ITEM_THORIUM,
    TECH_ITEM + ITEM_SURGE_ALLOY, TECH_ITEM + ITEM_PHASE_FABRIC, TECH_ITEM + ITEM_METAGLASS,
    TECH_ITEM + ITEM_SAND, TECH_ITEM + ITEM_SCRAP, TECH_ITEM + ITEM_COAL,
    TECH_ITEM + ITEM_GRAPHITE, TECH_ITEM + ITEM_SILICON, TECH_ITEM + ITEM_PYRATITE, TECH_ITEM + ITEM_BLAST_COMPOUND,
    TECH_ITEM + ITEM_SPORE_POD, TECH_ITEM + ITEM_PLASTANIUM,
};

const uint8_t item_research_weight[ITEM_COUNT] = {
    [ITEM_COPPER] = 5, [ITEM_LEAD] = 7, [ITEM_SAND] = 10, [ITEM_COAL] = 10,
    [ITEM_GRAPHITE] = 10, [ITEM_SILICON] = 8, [ITEM_TITANIUM] = 10, [ITEM_THORIUM] = 11,
    [ITEM_PLASTANIUM] = 13, [ITEM_PHASE_FABRIC] = 13, [ITEM_PYRATITE] = 10,
    [ITEM_METAGLASS] = 15, [ITEM_SCRAP] = 5, [ITEM_SPORE_POD] = 10, [ITEM_BLAST_COMPOUND] = 10,
    [ITEM_SURGE_ALLOY] = 12,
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
    /* burning (makeFire, status) is not ported */
    [BULLET_SHELL_PYRATITE] = { .speed = WU(3), .damage = 25, .lifetime = 81, .ammo_multiplier = 4, .reload_percent = 100,
                                .splash_hits = HITS_GROUND, .splash_damage = 45, .splash_radius = WU(25 * 0.75f),
                                .scale_life = 1 },
    /* scorch: BulletType(3.35, 17), pierce, collidesAir = false, hitSize 7 */
    [BULLET_FLAME_COAL]     = { .speed = WU(3.35f), .damage = 17, .lifetime = 18, .ammo_multiplier = 3, .reload_percent = 100,
                                .hits = HITS_GROUND, .pierce = 1, .hit_size = WU(7) },
    [BULLET_FLAME_PYRATITE] = { .speed = WU(4), .damage = 30, .lifetime = 18, .ammo_multiplier = 10, .reload_percent = 100,
                                .hits = HITS_GROUND, .pierce = 1, .hit_size = WU(7) },
    /* salvo: lifetime from limitRange(): (190 + rangeChange + 9 + 10) / speed */
    [BULLET_SALVO_COPPER]   = { .speed = WU(2.5f), .damage = 15, .lifetime = 84, .ammo_multiplier = 5, .reload_percent = 100, .hits = BOTH },
    [BULLET_SALVO_GRAPHITE] = { .speed = WU(3.5f), .damage = 31, .lifetime = 69, .ammo_multiplier = 4, .reload_percent = 80,
                                .range_change = WU(32), .hits = BOTH },
    [BULLET_SALVO_PYRATITE] = { .speed = WU(3.2f), .damage = 25, .lifetime = 65, .ammo_multiplier = 5, .reload_percent = 100,
                                .hits = BOTH, .splash_hits = BOTH, .splash_damage = 15, .splash_radius = WU(22) },
    [BULLET_SALVO_SILICON]  = { .speed = WU(3),    .damage = 23, .lifetime = 70, .ammo_multiplier = 5, .reload_percent = 150,
                                .hits = BOTH, .homing = 20, .homing_range = WU(50) },
    [BULLET_SALVO_THORIUM]  = { .speed = WU(4),    .damage = 28, .lifetime = 52, .ammo_multiplier = 4, .reload_percent = 100, .hits = BOTH },
    /* ripple: ArtilleryBulletType(3, 40), only the splash hurts */
    [BULLET_RIPPLE_GRAPHITE] = { .speed = WU(3), .damage = 40, .lifetime = 80, .ammo_multiplier = 2, .reload_percent = 100,
                                 .splash_hits = HITS_GROUND, .splash_damage = 70, .splash_radius = WU(30 * 0.75f), .scale_life = 1 },
    [BULLET_RIPPLE_SILICON]  = { .speed = WU(3), .damage = 40, .lifetime = 80, .ammo_multiplier = 3, .reload_percent = 120,
                                 .splash_hits = HITS_GROUND, .splash_damage = 70, .splash_radius = WU(30 * 0.75f), .scale_life = 1,
                                 .homing = 8, .homing_range = WU(50) },
    [BULLET_RIPPLE_PYRATITE] = { .speed = WU(3), .damage = 48, .lifetime = 80, .ammo_multiplier = 4, .reload_percent = 100,
                                 .splash_hits = HITS_GROUND, .splash_damage = 90, .splash_radius = WU(30 * 0.75f), .scale_life = 1 },
    [BULLET_RIPPLE_PLASTANIUM] = { .speed = WU(3.4f), .damage = 40, .lifetime = 80, .ammo_multiplier = 2, .reload_percent = 100,
                                 .splash_hits = HITS_GROUND, .splash_damage = 90, .splash_radius = WU(40 * 0.75f), .scale_life = 1,
                                 .frag = BULLET_FRAG_RIPPLE, .frag_count = 15 },
    [BULLET_FRAG_RIPPLE]    = { .speed = WU(2.5f), .damage = 14, .lifetime = 15, .ammo_multiplier = 1, .reload_percent = 100,
                                .hits = HITS_GROUND },
    /* swarmer: MissileBulletType(3.7, 12), lifetime from limitRange(5) */
    [BULLET_MISSILE_PYRATITE] = { .speed = WU(3.7f), .damage = 12, .lifetime = 69, .ammo_multiplier = 5, .reload_percent = 100,
                                  .hits = BOTH, .splash_hits = BOTH, .splash_damage = 45, .splash_radius = WU(20),
                                  .homing = 8, .homing_range = WU(50) },
    /* cyclone: FlakBulletType(4, 8) with collidesGround, lifetime from limitRange() */
    [BULLET_FLAK_PLASTANIUM] = { .speed = WU(4), .damage = 8, .lifetime = 55, .ammo_multiplier = 4, .reload_percent = 100,
                                 .hits = BOTH, .splash_hits = BOTH, .splash_damage = 37, .splash_radius = WU(40),
                                 .flak = 1, .explode_range = WU(20), .frag = BULLET_FRAG_CYCLONE, .frag_count = 6 },
    [BULLET_FRAG_CYCLONE]   = { .speed = WU(2.5f), .damage = 12, .lifetime = 15, .ammo_multiplier = 1, .reload_percent = 100,
                                .hits = BOTH },
};

/* fuse: ShrapnelBulletType, length = range + 10 */
const ShrapnelType shrapnel_types[2] = {
    { 66,  WU(100), 4, 130 },   /* titanium */
    { 105, WU(100), 5, 100 },   /* thorium */
};

/* degrees -> binary degrees (256 per turn) */
#define BDEG(d) ((int)((d) * 256 / 360.0f + 0.5f))

/* Blocks.java. shootY defaults to size * 4 world units. */
static const TurretDef duo_def = {
    .range = WU(160), .reload = 20, .max_ammo = 30, .rotate_speed = 4, .shoot_cone = 11, .inaccuracy = 0,
    .shots = 1, .targets = BOTH, .shoot_y = WU(3), .barrels = 2, .barrel_x = { -WU(1.75f), WU(1.75f) },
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
    .ammo = { { ITEM_PYRATITE, BULLET_SHELL_PYRATITE, 2 }, { ITEM_GRAPHITE, BULLET_SHELL_GRAPHITE, 1 },
              { ITEM_SILICON, BULLET_SHELL_SILICON, 3 } },
};
static const TurretDef scorch_def = {
    .range = WU(60), .reload = 6, .max_ammo = 30, .rotate_speed = BDEG(5), .shoot_cone = BDEG(50),
    .shots = 1, .targets = HITS_GROUND, .shoot_y = WU(3),
    .ammo = { { ITEM_PYRATITE, BULLET_FLAME_PYRATITE, 1 }, { ITEM_COAL, BULLET_FLAME_COAL, 0 } },
};
static const TurretDef arc_def = {
    .kind = TURRET_LIGHTNING, .range = WU(90), .reload = 35, .rotate_speed = BDEG(8), .shoot_cone = BDEG(40),
    .shots = 1, .targets = HITS_GROUND, .shoot_y = WU(4), .power = 330, .damage = 12, .length = 25,
};
static const TurretDef lancer_def = {
    .kind = TURRET_LASER, .range = WU(165), .reload = 80, .rotate_speed = BDEG(5), .shoot_cone = BDEG(8),
    .shots = 1, .first_delay = 40, .targets = HITS_GROUND, .shoot_y = WU(8), .power = 600,
    .damage = 140, .length = WU(173),
};
static const TurretDef parallax_def = {
    .kind = TURRET_TRACTOR, .range = WU(300), .rotate_speed = BDEG(12), .shoot_cone = BDEG(6),
    .targets = HITS_AIR, .shoot_y = WU(8), .power = 330, .damage = 50, .force = 1600, .scaled_force = 900,
};
static const TurretDef segment_def = {
    .kind = TURRET_POINT, .range = WU(180), .reload = 8, .rotate_speed = BDEG(20), .shoot_cone = BDEG(5),
    .shoot_y = WU(5), .power = 800, .damage = 30,
};
static const TurretDef salvo_def = {
    .range = WU(190), .reload = 29, .max_ammo = 30, .rotate_speed = BDEG(5), .shoot_cone = BDEG(8),
    .shots = 4, .shot_delay = 3, .ammo_each = 1, .targets = BOTH, .shoot_y = WU(8),
    .ammo = { { ITEM_GRAPHITE, BULLET_SALVO_GRAPHITE, 1 }, { ITEM_THORIUM, BULLET_SALVO_THORIUM, 4 },
              { ITEM_PYRATITE, BULLET_SALVO_PYRATITE, 2 }, { ITEM_SILICON, BULLET_SALVO_SILICON, 3 },
              { ITEM_COPPER, BULLET_SALVO_COPPER, 0 } },
};
static const TurretDef ripple_def = {
    .range = WU(290), .min_range = WU(50), .reload = 120, .max_ammo = 30, .rotate_speed = BDEG(5),
    .shoot_cone = BDEG(8), .inaccuracy = BDEG(11), .shots = 4, .targets = HITS_GROUND, .shoot_y = WU(12),
    .velocity_rnd = 20, .ammo_per_shot = 2,
    .ammo = { { ITEM_PLASTANIUM, BULLET_RIPPLE_PLASTANIUM, 4 }, { ITEM_PYRATITE, BULLET_RIPPLE_PYRATITE, 2 },
              { ITEM_GRAPHITE, BULLET_RIPPLE_GRAPHITE, 1 }, { ITEM_SILICON, BULLET_RIPPLE_SILICON, 3 } },
};
static const TurretDef fuse_def = {
    .kind = TURRET_SHRAPNEL, .range = WU(90), .reload = 35, .max_ammo = 30, .rotate_speed = BDEG(5),
    .shoot_cone = BDEG(30), .shots = 3, .spread = BDEG(20), .targets = BOTH, .shoot_y = WU(12),
    .ammo = { { ITEM_THORIUM, 1, 1 }, { ITEM_TITANIUM, 0, 0 } },
};
static const TurretDef swarmer_def = {
    .range = WU(240), .reload = 34, .max_ammo = 30, .rotate_speed = BDEG(4), .shoot_cone = BDEG(8),
    .inaccuracy = BDEG(10), .shots = 4, .shot_delay = 5, .ammo_each = 1, .targets = BOTH, .shoot_y = WU(4.5f),
    .barrels = 3, .barrel_x = { -WU(4), 0, WU(4) },
    .ammo = { { ITEM_PYRATITE, BULLET_MISSILE_PYRATITE, 0 } },
};
static const TurretDef cyclone_def = {
    .range = WU(200), .reload = 8, .max_ammo = 30, .rotate_speed = BDEG(7), .shoot_cone = BDEG(30),
    .inaccuracy = BDEG(10), .shots = 1, .targets = BOTH, .shoot_y = WU(10),
    .barrels = 3, .barrel_x = { 0, WU(3), -WU(3) },
    .ammo = { { ITEM_PLASTANIUM, BULLET_FLAK_PLASTANIUM, 0 } },
};

const TurretDef *turret_def(int block) {
    switch (block) {
        case BLOCK_DUO:     return &duo_def;
        case BLOCK_SCATTER: return &scatter_def;
        case BLOCK_HAIL:    return &hail_def;
        case BLOCK_SCORCH:  return &scorch_def;
        case BLOCK_ARC:     return &arc_def;
        case BLOCK_LANCER:  return &lancer_def;
        case BLOCK_PARALLAX: return &parallax_def;
        case BLOCK_SEGMENT: return &segment_def;
        case BLOCK_SALVO:   return &salvo_def;
        case BLOCK_RIPPLE:  return &ripple_def;
        case BLOCK_FUSE:    return &fuse_def;
        case BLOCK_SWARMER: return &swarmer_def;
        case BLOCK_CYCLONE: return &cyclone_def;
        default:            return 0;
    }
}

static const DrillDef drills[3] = {
    { 2, 600, 0 },     /* mechanical */
    { 3, 400, 0 },     /* pneumatic */
    { 4, 280, 110 },   /* laser: consumePower(1.1) */
};
const DrillDef *drill_def(int block) {
    switch (block) {
        case BLOCK_DRILL:           return &drills[0];
        case BLOCK_PNEUMATIC_DRILL: return &drills[1];
        case BLOCK_LASER_DRILL:     return &drills[2];
        default:                    return 0;
    }
}

/* GenericCrafter: craftTime 80 when not set */
#define CRAFTER(i0, a0, i1, a1, i2, a2, i3, a3, pw, t, out, n, cap) \
    { { i0, i1, i2, i3 }, { a0, a1, a2, a3 }, pw, t, out, n, cap }
static const CrafterDef mixer_def = CRAFTER(ITEM_COAL, 1, ITEM_LEAD, 2, ITEM_SAND, 2, 0, 0, 20, 80, ITEM_PYRATITE, 1, 10);
/* the original also uses 0.25 oil per tick: there are no liquids here yet */
static const CrafterDef compressor_def = CRAFTER(ITEM_TITANIUM, 2, 0, 0, 0, 0, 0, 0, 300, 60, ITEM_PLASTANIUM, 1, 10);
static const CrafterDef weaver_def = CRAFTER(ITEM_THORIUM, 4, ITEM_SAND, 10, 0, 0, 0, 0, 500, 120, ITEM_PHASE_FABRIC, 1, 30);
static const CrafterDef kiln_def = CRAFTER(ITEM_LEAD, 1, ITEM_SAND, 1, 0, 0, 0, 0, 60, 30, ITEM_METAGLASS, 1, 10);
static const CrafterDef pulverizer_def = CRAFTER(ITEM_SCRAP, 1, 0, 0, 0, 0, 0, 0, 50, 40, ITEM_SAND, 1, 10);
static const CrafterDef surge_def = CRAFTER(ITEM_COPPER, 3, ITEM_LEAD, 4, ITEM_TITANIUM, 2, ITEM_SILICON, 3,
                                            400, 75, ITEM_SURGE_ALLOY, 1, 20);
static const CrafterDef blast_def = CRAFTER(ITEM_PYRATITE, 1, ITEM_SPORE_POD, 1, 0, 0, 0, 0, 40, 80, ITEM_BLAST_COMPOUND, 1, 10);
/* AttributeCrafter: the heat floors that speed it up are not in this port */
static const CrafterDef crucible_def = CRAFTER(ITEM_COAL, 4, ITEM_SAND, 6, ITEM_PYRATITE, 1, 0, 0,
                                               400, 90, ITEM_SILICON, 8, 30);
const CrafterDef *crafter_def(int block) {
    switch (block) {
        case BLOCK_PYRATITE_MIXER:        return &mixer_def;
        case BLOCK_PLASTANIUM_COMPRESSOR: return &compressor_def;
        case BLOCK_PHASE_WEAVER:          return &weaver_def;
        case BLOCK_KILN:                  return &kiln_def;
        case BLOCK_PULVERIZER:            return &pulverizer_def;
        case BLOCK_SURGE_SMELTER:         return &surge_def;
        case BLOCK_BLAST_MIXER:           return &blast_def;
        case BLOCK_SILICON_CRUCIBLE:      return &crucible_def;
        default:                          return 0;
    }
}

/* PowerNode: laserRange, maxNodes */
static const NodeDef nodes[3] = { { NODE_LASER_RANGE, NODE_MAX_LINKS }, { 15, 15 }, { 40, 2 } };
const NodeDef *node_def(int block) {
    switch (block) {
        case BLOCK_POWER_NODE:       return &nodes[0];
        case BLOCK_POWER_NODE_LARGE: return &nodes[1];
        case BLOCK_SURGE_TOWER:      return &nodes[2];
        default:                     return 0;
    }
}

/* SolarGenerator.powerProduction (the original multiplies it by the
 * sector's light: always full here) */
int power_production(int block) {
    switch (block) {
        case BLOCK_SOLAR_PANEL:       return 12;
        case BLOCK_LARGE_SOLAR_PANEL: return 160;
        default:                      return 0;
    }
}

/* consumePowerBuffered */
int battery_capacity(int block) {
    switch (block) {
        case BLOCK_BATTERY:       return 4000;
        case BLOCK_BATTERY_LARGE: return 50000;
        default:                  return 0;
    }
}

int storage_capacity(int block) {
    switch (block) {
        case BLOCK_CONTAINER: return 300;
        case BLOCK_VAULT:     return 1000;
        default:              return 0;
    }
}

/* consumePower of blocks that use it all the time */
int block_power_use(int block) {
    switch (block) {
        case BLOCK_OVERDRIVE_PROJECTOR: return 350;
        case BLOCK_FORCE_PROJECTOR:     return 400;
        case BLOCK_INCINERATOR:         return 50;
        default:                        return 0;
    }
}

/* MendProjector: reload, range (world units), healPercent, phaseBoost,
 * phaseRangeBoost, the boost item, consumePower */
static const MendDef menders[2] = {
    { 200, WU(40), 4, 4, WU(20), ITEM_SILICON, 30 },
    { 250, WU(85), 11, 15, WU(50), ITEM_PHASE_FABRIC, 150 },
};
const MendDef *mend_def(int block) {
    switch (block) {
        case BLOCK_MENDER:         return &menders[0];
        case BLOCK_MEND_PROJECTOR: return &menders[1];
        default:                   return 0;
    }
}

int block_is_wall(int block) {
    return block == BLOCK_WALL_COPPER || block == BLOCK_WALL_COPPER_LARGE ||
           (block >= BLOCK_TITANIUM_WALL && block <= BLOCK_DOOR_LARGE);
}
int block_is_door(int block) { return block == BLOCK_DOOR || block == BLOCK_DOOR_LARGE; }
int block_is_conveyor(int block) { return block == BLOCK_CONVEYOR || block == BLOCK_TITANIUM_CONVEYOR; }
int block_is_sorter(int block) { return block == BLOCK_SORTER || block == BLOCK_INVERTED_SORTER; }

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
        case ORE_TITANIUM: return ITEM_TITANIUM;
        case ORE_THORIUM:  return ITEM_THORIUM;
        case ORE_SCRAP:    return ITEM_SCRAP;
        default: break;
    }
    switch (floor) {
        case FLOOR_SAND:
        case FLOOR_DARKSAND: return ITEM_SAND;
        default: return ITEM_NONE;
    }
}
