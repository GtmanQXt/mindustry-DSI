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

const LiquidDef liquid_defs[LIQUID_COUNT] = {
    [LIQUID_NONE]      = { "none", "-", 0x000000, 0, 0, 0, 0 },
    [LIQUID_WATER]     = { "water", "Agua", 0x596ab8, 40, 50, 0, 1 },
    [LIQUID_SLAG]      = { "slag", "Escoria", 0xffa166, 50, 100, 0, 0 },
    [LIQUID_OIL]       = { "oil", "Petroleo", 0x313131, 70, 50, 120, 0 },
    [LIQUID_CRYOFLUID] = { "cryofluid", "Criofluido", 0x6ecdec, 90, 25, 0, 1 },
};

const FloorDef floor_defs[FLOOR_COUNT] = {
    /*                         name              liquid        mul deep speed oil */
    [FLOOR_STONE]          = { "stone",          LIQUID_NONE,    0, 0, 100,   0 },
    [FLOOR_SAND]           = { "sand-floor",     LIQUID_NONE,    0, 0, 100,  70 },
    [FLOOR_DARKSAND]       = { "darksand",       LIQUID_NONE,    0, 0, 100, 150 },
    [FLOOR_SHALLOW_WATER]  = { "shallow-water",  LIQUID_WATER, 100, 0,  50,   0 },
    [FLOOR_DEEP_WATER]     = { "deep-water",     LIQUID_WATER, 150, 1,  20,   0 },
    [FLOOR_TAR]            = { "tar",            LIQUID_OIL,   100, 0,  19,   0 },
    [FLOOR_SAND_WATER]     = { "sand-water",     LIQUID_WATER, 100, 0,  80,   0 },
    [FLOOR_DARKSAND_WATER] = { "darksand-water", LIQUID_WATER, 100, 0,  80,   0 },
    [FLOOR_BASALT]         = { "basalt",         LIQUID_NONE,    0, 0, 100,   0 },
    [FLOOR_HOTROCK]        = { "hotrock",        LIQUID_NONE,    0, 0, 100,   0, 50 },
    [FLOOR_MAGMAROCK]      = { "magmarock",      LIQUID_NONE,    0, 0, 100,   0, 75 },
    [FLOOR_SNOW]           = { "snow",           LIQUID_NONE,    0, 0, 100,   0 },
    [FLOOR_ICE]            = { "ice",            LIQUID_NONE,    0, 0, 100,   0 },
    [FLOOR_MOSS]           = { "moss",           LIQUID_NONE,    0, 0, 100,   0 },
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
    /* liquids (health: size^2 * 40 unless set) */
    [BLOCK_MECHANICAL_PUMP]     = { "mechanical-pump", "Bomba mecanica", 1, 0, 1, 1, 0, 40, { [ITEM_COPPER] = 15, [ITEM_METAGLASS] = 10 } },
    [BLOCK_ROTARY_PUMP]         = { "rotary-pump", "Bomba rotatoria", 1, 0, 2, 1, 0, 160,
                                    { [ITEM_COPPER] = 70, [ITEM_METAGLASS] = 50, [ITEM_SILICON] = 20, [ITEM_TITANIUM] = 35 } },
    [BLOCK_IMPULSE_PUMP]        = { "impulse-pump", "Bomba de impulso", 1, 0, 3, 1, 0, 360,
                                    { [ITEM_COPPER] = 80, [ITEM_METAGLASS] = 90, [ITEM_SILICON] = 30, [ITEM_TITANIUM] = 40,
                                      [ITEM_THORIUM] = 35 } },
    [BLOCK_CONDUIT]             = { "conduit", "Tuberia", 1, 1, 1, 0, 1, 45, { [ITEM_METAGLASS] = 1 } },
    [BLOCK_PULSE_CONDUIT]       = { "pulse-conduit", "Tuberia pulso", 1, 1, 1, 0, 1, 90, { [ITEM_TITANIUM] = 2, [ITEM_METAGLASS] = 1 } },
    [BLOCK_PLATED_CONDUIT]      = { "plated-conduit", "Tuberia blindada", 1, 1, 1, 0, 1, 220,
                                    { [ITEM_THORIUM] = 2, [ITEM_METAGLASS] = 1, [ITEM_PLASTANIUM] = 1 } },
    [BLOCK_LIQUID_ROUTER]       = { "liquid-router", "Enrutador liq.", 1, 0, 1, 0, 1, 40, { [ITEM_GRAPHITE] = 4, [ITEM_METAGLASS] = 2 } },
    [BLOCK_LIQUID_CONTAINER]    = { "liquid-container", "Contenedor liq.", 1, 0, 2, 1, 0, 160, { [ITEM_TITANIUM] = 10, [ITEM_METAGLASS] = 15 } },
    [BLOCK_LIQUID_TANK]         = { "liquid-tank", "Tanque", 1, 0, 3, 1, 0, 500, { [ITEM_TITANIUM] = 30, [ITEM_METAGLASS] = 40 } },
    [BLOCK_LIQUID_JUNCTION]     = { "liquid-junction", "Cruce liquidos", 1, 0, 1, 0, 1, 40, { [ITEM_GRAPHITE] = 4, [ITEM_METAGLASS] = 8 } },
    [BLOCK_BRIDGE_CONDUIT]      = { "bridge-conduit", "Puente tuberia", 1, 0, 1, 1, 1, 40, { [ITEM_GRAPHITE] = 4, [ITEM_METAGLASS] = 8 } },
    [BLOCK_PHASE_CONDUIT]       = { "phase-conduit", "Tuberia de fase", 1, 0, 1, 1, 1, 40,
                                    { [ITEM_PHASE_FABRIC] = 5, [ITEM_SILICON] = 7, [ITEM_METAGLASS] = 20, [ITEM_TITANIUM] = 10 } },
    [BLOCK_WATER_EXTRACTOR]     = { "water-extractor", "Extractor agua", 1, 0, 2, 1, 0, 160,
                                    { [ITEM_METAGLASS] = 30, [ITEM_GRAPHITE] = 30, [ITEM_LEAD] = 30, [ITEM_COPPER] = 30 } },
    [BLOCK_CULTIVATOR]          = { "cultivator", "Cultivador", 1, 0, 2, 1, 0, 160, { [ITEM_COPPER] = 25, [ITEM_LEAD] = 25, [ITEM_SILICON] = 10 } },
    [BLOCK_OIL_EXTRACTOR]       = { "oil-extractor", "Extractor petroleo", 1, 0, 3, 1, 0, 360,
                                    { [ITEM_COPPER] = 150, [ITEM_GRAPHITE] = 175, [ITEM_LEAD] = 115, [ITEM_THORIUM] = 115,
                                      [ITEM_SILICON] = 75 } },
    [BLOCK_SPORE_PRESS]         = { "spore-press", "Prensa esporas", 1, 0, 2, 1, 0, 320, { [ITEM_LEAD] = 35, [ITEM_SILICON] = 30 } },
    [BLOCK_MELTER]              = { "melter", "Fundidor", 1, 0, 1, 1, 0, 200, { [ITEM_COPPER] = 30, [ITEM_LEAD] = 35, [ITEM_GRAPHITE] = 45 } },
    [BLOCK_SEPARATOR]           = { "separator", "Separador", 1, 0, 2, 1, 0, 160, { [ITEM_COPPER] = 30, [ITEM_TITANIUM] = 25 } },
    [BLOCK_DISASSEMBLER]        = { "disassembler", "Desensamblador", 1, 0, 3, 1, 0, 360,
                                    { [ITEM_PLASTANIUM] = 40, [ITEM_TITANIUM] = 100, [ITEM_SILICON] = 150, [ITEM_THORIUM] = 80 } },
    [BLOCK_CRYOFLUID_MIXER]     = { "cryofluid-mixer", "Mezcl. criofluido", 1, 0, 2, 1, 0, 160,
                                    { [ITEM_LEAD] = 65, [ITEM_SILICON] = 40, [ITEM_TITANIUM] = 60 } },
    [BLOCK_COAL_CENTRIFUGE]     = { "coal-centrifuge", "Centrifuga carbon", 1, 0, 2, 1, 0, 160,
                                    { [ITEM_TITANIUM] = 20, [ITEM_GRAPHITE] = 40, [ITEM_LEAD] = 30 } },
    [BLOCK_STEAM_GENERATOR]     = { "steam-generator", "Generador vapor", 1, 0, 2, 1, 0, 160,
                                    { [ITEM_COPPER] = 35, [ITEM_GRAPHITE] = 25, [ITEM_LEAD] = 40, [ITEM_SILICON] = 30 } },
    [BLOCK_DIFFERENTIAL_GENERATOR] = { "differential-generator", "Gen. diferencial", 1, 0, 3, 1, 0, 360,
                                    { [ITEM_COPPER] = 70, [ITEM_TITANIUM] = 50, [ITEM_LEAD] = 100, [ITEM_SILICON] = 65,
                                      [ITEM_METAGLASS] = 50 } },
    [BLOCK_THORIUM_REACTOR]     = { "thorium-reactor", "Reactor torio", 1, 0, 3, 1, 0, 1400,
                                    { [ITEM_LEAD] = 300, [ITEM_SILICON] = 200, [ITEM_GRAPHITE] = 150, [ITEM_THORIUM] = 150,
                                      [ITEM_METAGLASS] = 50 } },
    [BLOCK_WAVE]                = { "wave", "Wave", 1, 0, 2, 1, 0, 1000, { [ITEM_METAGLASS] = 45, [ITEM_LEAD] = 75, [ITEM_COPPER] = 25 } },
    [BLOCK_TSUNAMI]             = { "tsunami", "Tsunami", 1, 0, 3, 1, 0, 2250,
                                    { [ITEM_METAGLASS] = 100, [ITEM_LEAD] = 400, [ITEM_TITANIUM] = 250, [ITEM_THORIUM] = 100 } },
    /* units (health: size^2 * 40) */
    [BLOCK_GROUND_FACTORY]      = { "ground-factory", "Fabrica terrestre", 1, 1, 3, 1, 0, 360,
                                    { [ITEM_COPPER] = 50, [ITEM_LEAD] = 120, [ITEM_SILICON] = 80 } },
    [BLOCK_AIR_FACTORY]         = { "air-factory", "Fabrica aerea", 1, 1, 3, 1, 0, 360,
                                    { [ITEM_COPPER] = 60, [ITEM_LEAD] = 70, [ITEM_SILICON] = 60 } },
    [BLOCK_ADDITIVE_RECONSTRUCTOR] = { "additive-reconstructor", "Reconstr. aditivo", 1, 1, 3, 1, 0, 360,
                                    { [ITEM_COPPER] = 200, [ITEM_LEAD] = 120, [ITEM_SILICON] = 90 } },
    [BLOCK_MULTIPLICATIVE_RECONSTRUCTOR] = { "multiplicative-reconstructor", "Reconstr. multipl.", 1, 1, 5, 1, 0, 1000,
                                    { [ITEM_LEAD] = 650, [ITEM_SILICON] = 450, [ITEM_TITANIUM] = 350, [ITEM_THORIUM] = 650 } },
    /* scaledHealth * 16 */
    [BLOCK_SPECTRE]     = { "spectre",    "Spectre",    1, 0, 4, 1, 0, 2560,
                            { [ITEM_COPPER] = 900, [ITEM_GRAPHITE] = 300, [ITEM_SURGE_ALLOY] = 250,
                              [ITEM_PLASTANIUM] = 175, [ITEM_THORIUM] = 250 } },
    [BLOCK_MELTDOWN]    = { "meltdown",   "Meltdown",   1, 0, 4, 1, 0, 3200,
                            { [ITEM_COPPER] = 1200, [ITEM_LEAD] = 350, [ITEM_GRAPHITE] = 300,
                              [ITEM_SURGE_ALLOY] = 325, [ITEM_SILICON] = 325 } },
    [BLOCK_FORESHADOW]  = { "foreshadow", "Foreshadow", 1, 0, 4, 1, 0, 2400,
                            { [ITEM_COPPER] = 1000, [ITEM_METAGLASS] = 600, [ITEM_SURGE_ALLOY] = 300,
                              [ITEM_PLASTANIUM] = 200, [ITEM_SILICON] = 600 } },
    /* the rest of Serpulo (health: size^2 * 40 unless set) */
    [BLOCK_DISTRIBUTOR] = { "distributor", "Distribuidor", 1, 0, 2, 0, 1, 160, { [ITEM_LEAD] = 4, [ITEM_COPPER] = 4 } },
    [BLOCK_ARMORED_CONVEYOR] = { "armored-conveyor", "Cinta blindada", 1, 1, 1, 0, 1, 280,
                            { [ITEM_PLASTANIUM] = 1, [ITEM_THORIUM] = 1, [ITEM_METAGLASS] = 1 } },
    [BLOCK_PHASE_CONVEYOR] = { "phase-conveyor", "Cinta de fase", 1, 0, 1, 1, 1, 40,
                            { [ITEM_PHASE_FABRIC] = 5, [ITEM_SILICON] = 7, [ITEM_LEAD] = 10, [ITEM_GRAPHITE] = 10 } },
    [BLOCK_MULTI_PRESS] = { "multi-press", "Multiprensa", 1, 0, 3, 1, 0, 360,
                            { [ITEM_TITANIUM] = 100, [ITEM_SILICON] = 25, [ITEM_LEAD] = 100, [ITEM_GRAPHITE] = 50 } },
    [BLOCK_OVERDRIVE_DOME] = { "overdrive-dome", "Cupula sobrecarga", 1, 0, 3, 1, 0, 360,
                            { [ITEM_LEAD] = 200, [ITEM_TITANIUM] = 130, [ITEM_SILICON] = 130, [ITEM_PLASTANIUM] = 80,
                              [ITEM_SURGE_ALLOY] = 120 } },
    [BLOCK_BLAST_DRILL] = { "blast-drill", "Taladro explosivo", 1, 0, 4, 1, 0, 640,
                            { [ITEM_COPPER] = 65, [ITEM_SILICON] = 60, [ITEM_TITANIUM] = 50, [ITEM_THORIUM] = 75 } },
    [BLOCK_IMPACT_REACTOR] = { "impact-reactor", "Reactor impacto", 1, 0, 4, 1, 0, 900,
                            { [ITEM_LEAD] = 500, [ITEM_SILICON] = 300, [ITEM_GRAPHITE] = 400, [ITEM_THORIUM] = 100,
                              [ITEM_SURGE_ALLOY] = 250, [ITEM_METAGLASS] = 250 } },
    [BLOCK_REPAIR_POINT] = { "repair-point", "Punto reparacion", 1, 0, 1, 1, 0, 40,
                            { [ITEM_LEAD] = 30, [ITEM_COPPER] = 30, [ITEM_SILICON] = 20 } },
    [BLOCK_REPAIR_TURRET] = { "repair-turret", "Torreta reparac.", 1, 0, 2, 1, 0, 160,
                            { [ITEM_SILICON] = 90, [ITEM_THORIUM] = 80, [ITEM_PLASTANIUM] = 60 } },
    [BLOCK_DIODE]       = { "diode", "Diodo", 1, 1, 1, 1, 0, 40,
                            { [ITEM_SILICON] = 10, [ITEM_PLASTANIUM] = 5, [ITEM_METAGLASS] = 10 } },
    [BLOCK_CONSTRUCT1]  = { "build1", "Construyendo", 0, 0, 1, 1, 0, CONSTRUCT_HEALTH, {0} },
    [BLOCK_CONSTRUCT2]  = { "build2", "Construyendo", 0, 0, 2, 1, 0, CONSTRUCT_HEALTH, {0} },
    [BLOCK_CONSTRUCT3]  = { "build3", "Construyendo", 0, 0, 3, 1, 0, CONSTRUCT_HEALTH, {0} },
    [BLOCK_CONSTRUCT4]  = { "build4", "Construyendo", 0, 0, 4, 1, 0, CONSTRUCT_HEALTH, {0} },
    [BLOCK_CONSTRUCT5]  = { "build5", "Construyendo", 0, 0, 5, 1, 0, CONSTRUCT_HEALTH, {0} },
    [BLOCK_PLASTANIUM_CONVEYOR] = { "plastanium-conveyor", "Cinta plastanio", 1, 1, 1, 0, 1, 90,
                            { [ITEM_PLASTANIUM] = 1, [ITEM_SILICON] = 1, [ITEM_GRAPHITE] = 1 } },
    [BLOCK_MASS_DRIVER] = { "mass-driver", "Impulsor de masa", 1, 0, 3, 1, 0, 360,
                            { [ITEM_TITANIUM] = 125, [ITEM_SILICON] = 75, [ITEM_LEAD] = 125, [ITEM_THORIUM] = 50 } },
    [BLOCK_CORE_FOUNDATION] = { "core-foundation", "Nucleo: Fundacion", 1, 0, 4, 1, 0, 3500,
                            { [ITEM_COPPER] = 3000, [ITEM_LEAD] = 3000, [ITEM_SILICON] = 2000 } },
    [BLOCK_CORE_NUCLEUS] = { "core-nucleus", "Nucleo: Nucleo", 1, 0, 5, 1, 0, 6000,
                            { [ITEM_COPPER] = 8000, [ITEM_LEAD] = 8000, [ITEM_SILICON] = 5000, [ITEM_THORIUM] = 4000 } },
    [BLOCK_THERMAL_GENERATOR] = { "thermal-generator", "Gen. termico", 1, 0, 2, 1, 0, 160,
                            { [ITEM_COPPER] = 40, [ITEM_GRAPHITE] = 35, [ITEM_LEAD] = 50, [ITEM_SILICON] = 35,
                              [ITEM_METAGLASS] = 40 } },
    /* Wall: 60 x wallHealthMultiplier (4) per tile */
    [BLOCK_SCRAP_WALL]         = { "scrap-wall", "Muro chatarra", 1, 0, 1, 1, 0, 240, { [ITEM_SCRAP] = 6 } },
    [BLOCK_SCRAP_WALL_LARGE]   = { "scrap-wall-large", "Muro chatarra 2x2", 1, 0, 2, 1, 0, 960, { [ITEM_SCRAP] = 24 } },
    [BLOCK_SCRAP_WALL_HUGE]    = { "scrap-wall-huge", "Muro chatarra 3x3", 1, 0, 3, 1, 0, 2160, { [ITEM_SCRAP] = 54 } },
    [BLOCK_SCRAP_WALL_GIGANTIC] = { "scrap-wall-gigantic", "Muro chatarra 4x4", 1, 0, 4, 1, 0, 3840, { [ITEM_SCRAP] = 96 } },
    [BLOCK_EXPONENTIAL_RECONSTRUCTOR] = { "exponential-reconstructor", "Reconstr. expon.", 1, 1, 7, 1, 0, 1960,
                            { [ITEM_LEAD] = 2000, [ITEM_SILICON] = 1000, [ITEM_TITANIUM] = 2000, [ITEM_THORIUM] = 750,
                              [ITEM_PLASTANIUM] = 450, [ITEM_PHASE_FABRIC] = 600 } },
    [BLOCK_TETRATIVE_RECONSTRUCTOR] = { "tetrative-reconstructor", "Reconstr. tetrat.", 1, 1, 9, 1, 0, 3240,
                            { [ITEM_LEAD] = 4000, [ITEM_SILICON] = 3000, [ITEM_THORIUM] = 1000, [ITEM_PLASTANIUM] = 600,
                              [ITEM_PHASE_FABRIC] = 600, [ITEM_SURGE_ALLOY] = 800 } },
    [BLOCK_NAVAL_FACTORY]       = { "naval-factory", "Fabrica naval", 1, 1, 3, 1, 0, 360,
                            { [ITEM_COPPER] = 150, [ITEM_LEAD] = 130, [ITEM_METAGLASS] = 120 } },
    [BLOCK_PAYLOAD_CONVEYOR]    = { "payload-conveyor", "Cinta de carga", 1, 1, 3, 0, 1, 360,
                            { [ITEM_GRAPHITE] = 10, [ITEM_COPPER] = 10 } },
    [BLOCK_PAYLOAD_ROUTER]      = { "payload-router", "Enrutador carga", 1, 1, 3, 0, 1, 360,
                            { [ITEM_GRAPHITE] = 15, [ITEM_COPPER] = 10 } },
    [BLOCK_ADVANCED_LAUNCH_PAD] = { "advanced-launch-pad", "Lanzadera", 1, 0, 4, 1, 0, 640,
                            { [ITEM_COPPER] = 350, [ITEM_SILICON] = 250, [ITEM_LEAD] = 300, [ITEM_TITANIUM] = 200 } },
    [BLOCK_LANDING_PAD]         = { "landing-pad", "Plat. aterrizaje", 1, 0, 4, 1, 0, 640,
                            { [ITEM_COPPER] = 200, [ITEM_GRAPHITE] = 100, [ITEM_TITANIUM] = 100 } },
    /* scaledHealth 80 */
    [BLOCK_INTERPLANETARY_ACCELERATOR] = { "interplanetary-accelerator", "Acelerador", 1, 0, 7, 1, 0, 3920,
                            { [ITEM_COPPER] = 16000, [ITEM_SILICON] = 11000, [ITEM_THORIUM] = 13000,
                              [ITEM_TITANIUM] = 12000, [ITEM_SURGE_ALLOY] = 3500, [ITEM_PHASE_FABRIC] = 3000 } },
    [BLOCK_MESSAGE]             = { "message", "Mensaje", 1, 0, 1, 1, 0, 40, { [ITEM_GRAPHITE] = 5, [ITEM_COPPER] = 5 } },
    [BLOCK_SWITCH]              = { "switch", "Interruptor", 1, 0, 1, 1, 0, 40, { [ITEM_GRAPHITE] = 5, [ITEM_COPPER] = 5 } },
    [BLOCK_MICRO_PROCESSOR]     = { "micro-processor", "Microprocesador", 1, 0, 1, 1, 0, 40,
                            { [ITEM_COPPER] = 90, [ITEM_LEAD] = 50, [ITEM_SILICON] = 50 } },
    [BLOCK_LOGIC_PROCESSOR]     = { "logic-processor", "Procesador", 1, 0, 2, 1, 0, 160,
                            { [ITEM_LEAD] = 320, [ITEM_SILICON] = 80, [ITEM_GRAPHITE] = 60, [ITEM_THORIUM] = 50 } },
    [BLOCK_HYPER_PROCESSOR]     = { "hyper-processor", "Hiperprocesador", 1, 0, 3, 1, 0, 360,
                            { [ITEM_LEAD] = 450, [ITEM_SILICON] = 150, [ITEM_THORIUM] = 75, [ITEM_SURGE_ALLOY] = 50 } },
    [BLOCK_MEMORY_CELL]         = { "memory-cell", "Celda memoria", 1, 0, 1, 1, 0, 40,
                            { [ITEM_GRAPHITE] = 30, [ITEM_SILICON] = 30, [ITEM_COPPER] = 30 } },
    [BLOCK_MEMORY_BANK]         = { "memory-bank", "Banco memoria", 1, 0, 2, 1, 0, 160,
                            { [ITEM_GRAPHITE] = 80, [ITEM_SILICON] = 80, [ITEM_PHASE_FABRIC] = 30, [ITEM_COPPER] = 30 } },
    [BLOCK_LOGIC_DISPLAY]       = { "logic-display", "Pantalla", 1, 0, 3, 1, 0, 360,
                            { [ITEM_LEAD] = 100, [ITEM_SILICON] = 50, [ITEM_METAGLASS] = 50 } },
    [BLOCK_LARGE_LOGIC_DISPLAY] = { "large-logic-display", "Pantalla grande", 1, 0, 6, 1, 0, 1440,
                            { [ITEM_LEAD] = 200, [ITEM_SILICON] = 150, [ITEM_METAGLASS] = 100, [ITEM_PHASE_FABRIC] = 75 } },
    [BLOCK_TILE_LOGIC_DISPLAY]  = { "tile-logic-display", "Pantalla 1x1", 1, 0, 1, 1, 0, 40,
                            { [ITEM_LEAD] = 8, [ITEM_SILICON] = 8, [ITEM_METAGLASS] = 8, [ITEM_PHASE_FABRIC] = 3 } },
    [BLOCK_ILLUMINATOR]         = { "illuminator", "Iluminador", 1, 0, 1, 1, 0, 40,
                            { [ITEM_GRAPHITE] = 12, [ITEM_SILICON] = 8, [ITEM_LEAD] = 8 } },
};

int32_t block_build_time10(int block) {
    int32_t t = 0;
    for (int i = 0; i < ITEM_COUNT; i++) t += block_defs[block].cost[i] * item_research_weight[i];
    if (!t) t = 200;
    switch (block) {
        /* Wall (doors too): buildCostMultiplier = 6 */
        case BLOCK_WALL_COPPER: case BLOCK_WALL_COPPER_LARGE: case BLOCK_TITANIUM_WALL:
        case BLOCK_TITANIUM_WALL_LARGE: case BLOCK_PLASTANIUM_WALL: case BLOCK_PLASTANIUM_WALL_LARGE:
        case BLOCK_THORIUM_WALL: case BLOCK_THORIUM_WALL_LARGE: case BLOCK_PHASE_WALL: case BLOCK_PHASE_WALL_LARGE:
        case BLOCK_SURGE_WALL: case BLOCK_SURGE_WALL_LARGE: case BLOCK_DOOR: case BLOCK_DOOR_LARGE:
            return t * 6;
        /* the scrap walls set it back to 4 */
        case BLOCK_ROUTER: case BLOCK_SCRAP_WALL: case BLOCK_SCRAP_WALL_LARGE: case BLOCK_SCRAP_WALL_HUGE:
        case BLOCK_SCRAP_WALL_GIGANTIC: return t * 4;
        case BLOCK_JUNCTION: case BLOCK_SORTER: case BLOCK_INVERTED_SORTER: case BLOCK_DISTRIBUTOR:
        case BLOCK_OVERFLOW_GATE: case BLOCK_UNDERFLOW_GATE:
            return t * 3;
        default: return t;
    }
}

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
    [BLOCK_MECHANICAL_PUMP] = CAT_LIQUID, [BLOCK_ROTARY_PUMP] = CAT_LIQUID, [BLOCK_IMPULSE_PUMP] = CAT_LIQUID,
    [BLOCK_CONDUIT] = CAT_LIQUID, [BLOCK_PULSE_CONDUIT] = CAT_LIQUID, [BLOCK_PLATED_CONDUIT] = CAT_LIQUID,
    [BLOCK_LIQUID_ROUTER] = CAT_LIQUID, [BLOCK_LIQUID_CONTAINER] = CAT_LIQUID, [BLOCK_LIQUID_TANK] = CAT_LIQUID,
    [BLOCK_LIQUID_JUNCTION] = CAT_LIQUID, [BLOCK_BRIDGE_CONDUIT] = CAT_LIQUID, [BLOCK_PHASE_CONDUIT] = CAT_LIQUID,
    [BLOCK_WATER_EXTRACTOR] = CAT_PRODUCTION, [BLOCK_CULTIVATOR] = CAT_PRODUCTION, [BLOCK_OIL_EXTRACTOR] = CAT_PRODUCTION,
    [BLOCK_SPORE_PRESS] = CAT_CRAFTING, [BLOCK_MELTER] = CAT_CRAFTING, [BLOCK_SEPARATOR] = CAT_CRAFTING,
    [BLOCK_DISASSEMBLER] = CAT_CRAFTING, [BLOCK_CRYOFLUID_MIXER] = CAT_CRAFTING, [BLOCK_COAL_CENTRIFUGE] = CAT_CRAFTING,
    [BLOCK_STEAM_GENERATOR] = CAT_POWER, [BLOCK_DIFFERENTIAL_GENERATOR] = CAT_POWER, [BLOCK_THORIUM_REACTOR] = CAT_POWER,
    [BLOCK_WAVE] = CAT_TURRET, [BLOCK_TSUNAMI] = CAT_TURRET,
    [BLOCK_GROUND_FACTORY] = CAT_UNITS, [BLOCK_AIR_FACTORY] = CAT_UNITS,
    [BLOCK_ADDITIVE_RECONSTRUCTOR] = CAT_UNITS, [BLOCK_MULTIPLICATIVE_RECONSTRUCTOR] = CAT_UNITS,
    [BLOCK_SPECTRE] = CAT_TURRET, [BLOCK_MELTDOWN] = CAT_TURRET, [BLOCK_FORESHADOW] = CAT_TURRET,
    [BLOCK_DISTRIBUTOR] = CAT_DISTRIBUTION, [BLOCK_ARMORED_CONVEYOR] = CAT_DISTRIBUTION,
    [BLOCK_PHASE_CONVEYOR] = CAT_DISTRIBUTION, [BLOCK_MULTI_PRESS] = CAT_CRAFTING, [BLOCK_OVERDRIVE_DOME] = CAT_EFFECT,
    [BLOCK_BLAST_DRILL] = CAT_PRODUCTION, [BLOCK_IMPACT_REACTOR] = CAT_POWER, [BLOCK_REPAIR_POINT] = CAT_UNITS,
    [BLOCK_REPAIR_TURRET] = CAT_UNITS, [BLOCK_DIODE] = CAT_POWER,
    [BLOCK_PLASTANIUM_CONVEYOR] = CAT_DISTRIBUTION, [BLOCK_MASS_DRIVER] = CAT_DISTRIBUTION,
    [BLOCK_CORE_FOUNDATION] = CAT_EFFECT, [BLOCK_CORE_NUCLEUS] = CAT_EFFECT,
    [BLOCK_THERMAL_GENERATOR] = CAT_POWER, [BLOCK_SCRAP_WALL] = CAT_DEFENSE, [BLOCK_SCRAP_WALL_LARGE] = CAT_DEFENSE,
    [BLOCK_SCRAP_WALL_HUGE] = CAT_DEFENSE, [BLOCK_SCRAP_WALL_GIGANTIC] = CAT_DEFENSE,
    [BLOCK_EXPONENTIAL_RECONSTRUCTOR] = CAT_UNITS, [BLOCK_TETRATIVE_RECONSTRUCTOR] = CAT_UNITS,
    [BLOCK_NAVAL_FACTORY] = CAT_UNITS,
    [BLOCK_PAYLOAD_CONVEYOR] = CAT_UNITS, [BLOCK_PAYLOAD_ROUTER] = CAT_UNITS,
    [BLOCK_ADVANCED_LAUNCH_PAD] = CAT_EFFECT, [BLOCK_LANDING_PAD] = CAT_EFFECT,
    [BLOCK_INTERPLANETARY_ACCELERATOR] = CAT_EFFECT,
    [BLOCK_MESSAGE] = CAT_LOGIC, [BLOCK_SWITCH] = CAT_LOGIC, [BLOCK_MICRO_PROCESSOR] = CAT_LOGIC,
    [BLOCK_LOGIC_PROCESSOR] = CAT_LOGIC, [BLOCK_HYPER_PROCESSOR] = CAT_LOGIC, [BLOCK_MEMORY_CELL] = CAT_LOGIC,
    [BLOCK_MEMORY_BANK] = CAT_LOGIC, [BLOCK_LOGIC_DISPLAY] = CAT_LOGIC, [BLOCK_LARGE_LOGIC_DISPLAY] = CAT_LOGIC,
    [BLOCK_TILE_LOGIC_DISPLAY] = CAT_LOGIC, [BLOCK_ILLUMINATOR] = CAT_EFFECT,
};

const char *const category_labels[CAT_COUNT] = {
    "Torretas", "Produccion", "Distribucion", "Liquidos", "Energia", "Defensa", "Fabricacion", "Unidades",
    "Efecto", "Logica"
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
    [BLOCK_SILICON_SMELTER] = { BLOCK_GRAPHITE_PRESS, { [ITEM_COPPER] = 900, [ITEM_LEAD] = 800 }, .sector = SECTOR_FROZEN_FOREST + 1 },
    /* node(combustionGenerator, Seq.with(new Research(Items.coal))) */
    [BLOCK_COMBUSTION_GENERATOR] = { BLOCK_DRILL, { [ITEM_COPPER] = 800, [ITEM_LEAD] = 500 }, TECH_ITEM + ITEM_COAL },
    [BLOCK_POWER_NODE]    = { BLOCK_COMBUSTION_GENERATOR, { [ITEM_COPPER] = 100, [ITEM_LEAD] = 200 } },
    [BLOCK_WALL_COPPER]   = { BLOCK_DUO, { [ITEM_COPPER] = 20 } },   /* researchCostMultiplier 0.1 */
    [BLOCK_WALL_COPPER_LARGE] = { BLOCK_WALL_COPPER, { [ITEM_COPPER] = 700 } },
    [BLOCK_SCATTER]       = { BLOCK_DUO, { [ITEM_COPPER] = 100, [ITEM_LEAD] = 70 } },   /* researchCostMultiplier 0.05 */
    /* the original also asks for the Craters sector to be complete: this
     * port has no sectors */
    [BLOCK_HAIL]          = { BLOCK_SCATTER, { [ITEM_COPPER] = 1300, [ITEM_GRAPHITE] = 500 }, .sector = SECTOR_CRATERS + 1 },
    [BLOCK_SALVO]         = { BLOCK_HAIL, { [ITEM_COPPER] = 3400, [ITEM_GRAPHITE] = 2700, [ITEM_TITANIUM] = 1600 } },
    [BLOCK_SWARMER]       = { BLOCK_SALVO, { [ITEM_GRAPHITE] = 1100, [ITEM_TITANIUM] = 1100, [ITEM_PLASTANIUM] = 1400, [ITEM_SILICON] = 900 } },
    [BLOCK_CYCLONE]       = { BLOCK_SWARMER, { [ITEM_COPPER] = 7200, [ITEM_TITANIUM] = 4300, [ITEM_PLASTANIUM] = 2700 } },
    [BLOCK_RIPPLE]        = { BLOCK_SALVO, { [ITEM_COPPER] = 5300, [ITEM_GRAPHITE] = 4700, [ITEM_TITANIUM] = 1900 } },
    [BLOCK_FUSE]          = { BLOCK_RIPPLE, { [ITEM_COPPER] = 8200, [ITEM_GRAPHITE] = 8200, [ITEM_THORIUM] = 3400 } },
    [BLOCK_ARC]           = { BLOCK_DUO, { [ITEM_COPPER] = 500, [ITEM_LEAD] = 500 } },   /* researchCostMultiplier 1/3 */
    [BLOCK_SCORCH]        = { BLOCK_ARC, { [ITEM_COPPER] = 800, [ITEM_GRAPHITE] = 700 } },
    [BLOCK_PARALLAX]      = { BLOCK_WAVE, { [ITEM_SILICON] = 5700, [ITEM_TITANIUM] = 3800, [ITEM_GRAPHITE] = 1600 } },
    [BLOCK_SEGMENT]       = { BLOCK_PARALLAX, { [ITEM_SILICON] = 4500, [ITEM_THORIUM] = 2700, [ITEM_PHASE_FABRIC] = 1300, [ITEM_TITANIUM] = 1300 } },
    [BLOCK_LANCER]        = { BLOCK_SCORCH, { [ITEM_COPPER] = 1900, [ITEM_LEAD] = 2300, [ITEM_SILICON] = 1900, [ITEM_TITANIUM] = 900 } },
    [BLOCK_PNEUMATIC_DRILL] = { BLOCK_GRAPHITE_PRESS, { [ITEM_COPPER] = 600, [ITEM_GRAPHITE] = 300 }, .sector = SECTOR_FROZEN_FOREST + 1 },
    [BLOCK_LASER_DRILL]   = { BLOCK_PNEUMATIC_DRILL, { [ITEM_COPPER] = 1100, [ITEM_GRAPHITE] = 900, [ITEM_SILICON] = 900, [ITEM_TITANIUM] = 600 } },
    [BLOCK_PYRATITE_MIXER] = { BLOCK_GRAPHITE_PRESS, { [ITEM_COPPER] = 1600, [ITEM_LEAD] = 800 }, .sector = SECTOR_CRATERS + 1 },
    [BLOCK_PLASTANIUM_COMPRESSOR] = { BLOCK_SPORE_PRESS,
                              { [ITEM_SILICON] = 2700, [ITEM_LEAD] = 3900, [ITEM_GRAPHITE] = 1900, [ITEM_TITANIUM] = 2700 } },
    [BLOCK_PHASE_WEAVER]  = { BLOCK_PLASTANIUM_COMPRESSOR, { [ITEM_SILICON] = 4500, [ITEM_LEAD] = 4100, [ITEM_THORIUM] = 2500 } },
    /* SerpuloTechTree; the sector objectives are left out (no sectors) */
    [BLOCK_INVERTED_SORTER] = { BLOCK_SORTER, { [ITEM_LEAD] = 100, [ITEM_COPPER] = 100 } },
    [BLOCK_CONTAINER]     = { BLOCK_ROUTER, { [ITEM_TITANIUM] = 3400 }, .sector = SECTOR_BIOMASS_FACILITY + 1 },
    [BLOCK_UNLOADER]      = { BLOCK_CONTAINER, { [ITEM_TITANIUM] = 800, [ITEM_SILICON] = 900 } },
    [BLOCK_VAULT]         = { BLOCK_CONTAINER, { [ITEM_TITANIUM] = 9200, [ITEM_THORIUM] = 4300 } },
    [BLOCK_TITANIUM_CONVEYOR] = { BLOCK_BRIDGE, { [ITEM_COPPER] = 80, [ITEM_LEAD] = 80, [ITEM_TITANIUM] = 80 }, .sector = SECTOR_CRATERS + 1 },
    [BLOCK_BLAST_MIXER]   = { BLOCK_PYRATITE_MIXER, { [ITEM_LEAD] = 900, [ITEM_TITANIUM] = 600 } },
    /* under the multi-press (not in this port) in the original */
    [BLOCK_SILICON_CRUCIBLE] = { BLOCK_MULTI_PRESS,
                              { [ITEM_TITANIUM] = 4100, [ITEM_METAGLASS] = 2700, [ITEM_PLASTANIUM] = 1100, [ITEM_SILICON] = 1900 } },
    [BLOCK_KILN]          = { BLOCK_GRAPHITE_PRESS, { [ITEM_COPPER] = 1900, [ITEM_GRAPHITE] = 900, [ITEM_LEAD] = 900 } },
    [BLOCK_PULVERIZER]    = { BLOCK_KILN, { [ITEM_COPPER] = 900, [ITEM_LEAD] = 800 } },
    [BLOCK_INCINERATOR]   = { BLOCK_PULVERIZER, { [ITEM_GRAPHITE] = 200, [ITEM_LEAD] = 500 } },
    [BLOCK_SURGE_SMELTER] = { BLOCK_MELTER, { [ITEM_SILICON] = 2700, [ITEM_LEAD] = 2700, [ITEM_THORIUM] = 2300 } },
    [BLOCK_POWER_NODE_LARGE] = { BLOCK_POWER_NODE, { [ITEM_TITANIUM] = 200, [ITEM_LEAD] = 300, [ITEM_SILICON] = 100 } },
    /* under the diode in the original */
    [BLOCK_SURGE_TOWER]   = { BLOCK_DIODE,
                              { [ITEM_TITANIUM] = 200, [ITEM_LEAD] = 300, [ITEM_SILICON] = 500, [ITEM_SURGE_ALLOY] = 500 } },
    [BLOCK_BATTERY]       = { BLOCK_POWER_NODE, { [ITEM_COPPER] = 200, [ITEM_LEAD] = 600 } },
    [BLOCK_BATTERY_LARGE] = { BLOCK_BATTERY, { [ITEM_TITANIUM] = 600, [ITEM_LEAD] = 1600, [ITEM_SILICON] = 900 } },
    [BLOCK_MENDER]        = { BLOCK_POWER_NODE, { [ITEM_LEAD] = 900, [ITEM_COPPER] = 800 } },
    [BLOCK_MEND_PROJECTOR] = { BLOCK_MENDER,
                              { [ITEM_LEAD] = 3400, [ITEM_TITANIUM] = 800, [ITEM_SILICON] = 1300, [ITEM_COPPER] = 1600 } },
    [BLOCK_FORCE_PROJECTOR] = { BLOCK_MEND_PROJECTOR, { [ITEM_LEAD] = 3400, [ITEM_TITANIUM] = 2500, [ITEM_SILICON] = 4300 } },
    [BLOCK_OVERDRIVE_PROJECTOR] = { BLOCK_FORCE_PROJECTOR,
                              { [ITEM_LEAD] = 3400, [ITEM_TITANIUM] = 2500, [ITEM_SILICON] = 2500, [ITEM_PLASTANIUM] = 900 } },
    [BLOCK_RTG_GENERATOR] = { BLOCK_THORIUM_REACTOR,
                              { [ITEM_LEAD] = 3400, [ITEM_SILICON] = 2500, [ITEM_PHASE_FABRIC] = 800, [ITEM_PLASTANIUM] = 2500,
                                [ITEM_THORIUM] = 1600 } },
    [BLOCK_SOLAR_PANEL]   = { BLOCK_POWER_NODE, { [ITEM_LEAD] = 300, [ITEM_SILICON] = 300 } },
    [BLOCK_LARGE_SOLAR_PANEL] = { BLOCK_SOLAR_PANEL, { [ITEM_LEAD] = 1900, [ITEM_SILICON] = 2300, [ITEM_PHASE_FABRIC] = 500 } },
    [BLOCK_SCRAP_WALL]    = { BLOCK_WALL_COPPER_LARGE, { [ITEM_SCRAP] = 200 } },
    [BLOCK_SCRAP_WALL_LARGE] = { BLOCK_SCRAP_WALL, { [ITEM_SCRAP] = 700 } },
    [BLOCK_SCRAP_WALL_HUGE] = { BLOCK_SCRAP_WALL_LARGE, { [ITEM_SCRAP] = 1700 } },
    [BLOCK_SCRAP_WALL_GIGANTIC] = { BLOCK_SCRAP_WALL_HUGE, { [ITEM_SCRAP] = 3200 } },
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
    /* units: researchCostMultiplier 0.5 for the factories; the units
     * themselves are not nodes here (a factory makes all its plans) */
    [BLOCK_GROUND_FACTORY] = { BLOCK_CORE, { [ITEM_COPPER] = 800, [ITEM_LEAD] = 2100, [ITEM_SILICON] = 1300 } },
    [BLOCK_AIR_FACTORY]   = { BLOCK_GROUND_FACTORY, { [ITEM_COPPER] = 1000, [ITEM_LEAD] = 1200, [ITEM_SILICON] = 1000 } },
    [BLOCK_ADDITIVE_RECONSTRUCTOR] = { BLOCK_GROUND_FACTORY,
                              { [ITEM_COPPER] = 7200, [ITEM_LEAD] = 4100, [ITEM_SILICON] = 3000 } },
    [BLOCK_MULTIPLICATIVE_RECONSTRUCTOR] = { BLOCK_ADDITIVE_RECONSTRUCTOR,
                              { [ITEM_LEAD] = 27000, [ITEM_SILICON] = 18000, [ITEM_TITANIUM] = 13000, [ITEM_THORIUM] = 27000 } },
    [BLOCK_EXPONENTIAL_RECONSTRUCTOR] = { BLOCK_MULTIPLICATIVE_RECONSTRUCTOR,
                              { [ITEM_LEAD] = 92000, [ITEM_SILICON] = 43000, [ITEM_TITANIUM] = 92000, [ITEM_THORIUM] = 31000,
                                [ITEM_PLASTANIUM] = 18000, [ITEM_PHASE_FABRIC] = 24000 } },
    [BLOCK_TETRATIVE_RECONSTRUCTOR] = { BLOCK_EXPONENTIAL_RECONSTRUCTOR,
                              { [ITEM_LEAD] = 199000, [ITEM_SILICON] = 145000, [ITEM_THORIUM] = 43000,
                                [ITEM_PLASTANIUM] = 24000, [ITEM_PHASE_FABRIC] = 24000, [ITEM_SURGE_ALLOY] = 33000 } },
    /* SectorComplete(ruinousShores): a sector this port does not have */
    [BLOCK_NAVAL_FACTORY] = { BLOCK_AIR_FACTORY, { [ITEM_COPPER] = 5300, [ITEM_LEAD] = 4500, [ITEM_METAGLASS] = 4100 } },
    [BLOCK_PAYLOAD_CONVEYOR] = { BLOCK_TITANIUM_CONVEYOR, { [ITEM_GRAPHITE] = 300, [ITEM_COPPER] = 300 } },
    [BLOCK_PAYLOAD_ROUTER] = { BLOCK_PAYLOAD_CONVEYOR, { [ITEM_GRAPHITE] = 500, [ITEM_COPPER] = 300 } },
    /* SectorComplete(extractionOutpost) and (planetaryTerminal): sectors
     * this port does not have */
    [BLOCK_ADVANCED_LAUNCH_PAD] = { BLOCK_ROUTER, { [ITEM_COPPER] = 13000, [ITEM_SILICON] = 9200, [ITEM_LEAD] = 11000,
                                                    [ITEM_TITANIUM] = 7200 } },
    [BLOCK_LANDING_PAD] = { BLOCK_ADVANCED_LAUNCH_PAD, { [ITEM_COPPER] = 7200, [ITEM_GRAPHITE] = 3400, [ITEM_TITANIUM] = 3400 } },
    /* researchCostMultiplier 0.1 */
    [BLOCK_INTERPLANETARY_ACCELERATOR] = { BLOCK_LANDING_PAD,
                              { [ITEM_COPPER] = 93000, [ITEM_SILICON] = 61000, [ITEM_THORIUM] = 74000,
                                [ITEM_TITANIUM] = 67000, [ITEM_SURGE_ALLOY] = 31000, [ITEM_PHASE_FABRIC] = 26000 } },
    /* logic: node(microProcessor, () -> { node(switchBlock, () -> { node(message,
     * () -> { node(logicDisplay, () -> { node(largeLogicDisplay);
     * node(tileLogicDisplay); }); node(memoryCell, () -> { node(memoryBank);
     * }); }); node(logicProcessor, () -> { node(hyperProcessor); }); }); });
     * both (and the illuminator) under the silicon smelter */
    [BLOCK_MICRO_PROCESSOR] = { BLOCK_SILICON_SMELTER, { [ITEM_COPPER] = 3000, [ITEM_LEAD] = 1600, [ITEM_SILICON] = 1600 } },
    [BLOCK_SWITCH] = { BLOCK_MICRO_PROCESSOR, { [ITEM_GRAPHITE] = 200, [ITEM_COPPER] = 200 } },
    [BLOCK_MESSAGE] = { BLOCK_SWITCH, { [ITEM_GRAPHITE] = 200, [ITEM_COPPER] = 200 } },
    [BLOCK_LOGIC_DISPLAY] = { BLOCK_MESSAGE, { [ITEM_LEAD] = 3400, [ITEM_SILICON] = 1600, [ITEM_METAGLASS] = 1600 } },
    [BLOCK_LARGE_LOGIC_DISPLAY] = { BLOCK_LOGIC_DISPLAY, { [ITEM_LEAD] = 7200, [ITEM_SILICON] = 5300,
                                                           [ITEM_METAGLASS] = 3400, [ITEM_PHASE_FABRIC] = 2500 } },
    [BLOCK_TILE_LOGIC_DISPLAY] = { BLOCK_LOGIC_DISPLAY, { [ITEM_LEAD] = 300, [ITEM_SILICON] = 300,
                                                          [ITEM_METAGLASS] = 300, [ITEM_PHASE_FABRIC] = 100 } },
    [BLOCK_MEMORY_CELL] = { BLOCK_MESSAGE, { [ITEM_GRAPHITE] = 900, [ITEM_SILICON] = 900, [ITEM_COPPER] = 900 } },
    [BLOCK_MEMORY_BANK] = { BLOCK_MEMORY_CELL, { [ITEM_GRAPHITE] = 2700, [ITEM_SILICON] = 2700,
                                                 [ITEM_PHASE_FABRIC] = 900, [ITEM_COPPER] = 900 } },
    [BLOCK_LOGIC_PROCESSOR] = { BLOCK_MICRO_PROCESSOR, { [ITEM_LEAD] = 12000, [ITEM_SILICON] = 2700,
                                                         [ITEM_GRAPHITE] = 1900, [ITEM_THORIUM] = 1600 } },
    [BLOCK_HYPER_PROCESSOR] = { BLOCK_LOGIC_PROCESSOR, { [ITEM_LEAD] = 18000, [ITEM_SILICON] = 5300,
                                                         [ITEM_THORIUM] = 2500, [ITEM_SURGE_ALLOY] = 1600 } },
    [BLOCK_ILLUMINATOR] = { BLOCK_SILICON_SMELTER, { [ITEM_GRAPHITE] = 400, [ITEM_SILICON] = 300, [ITEM_LEAD] = 300 } },
    /* the rest of Serpulo */
    [BLOCK_DISTRIBUTOR]   = { BLOCK_ROUTER, { [ITEM_LEAD] = 200, [ITEM_COPPER] = 200 } },
    /* researchCostMultiplier 0.07 and 0.11 */
    [BLOCK_CORE_FOUNDATION] = { BLOCK_CORE, { [ITEM_COPPER] = 10140, [ITEM_LEAD] = 10140, [ITEM_SILICON] = 6460 } },
    [BLOCK_CORE_NUCLEUS]  = { BLOCK_CORE_FOUNDATION,
                              { [ITEM_COPPER] = 47310, [ITEM_LEAD] = 47310, [ITEM_SILICON] = 28080, [ITEM_THORIUM] = 21920 } },
    [BLOCK_PLASTANIUM_CONVEYOR] = { BLOCK_TITANIUM_CONVEYOR,
                              { [ITEM_PLASTANIUM] = 80, [ITEM_SILICON] = 80, [ITEM_GRAPHITE] = 80 } },
    [BLOCK_MASS_DRIVER]   = { BLOCK_TITANIUM_CONVEYOR,
                              { [ITEM_TITANIUM] = 4310, [ITEM_SILICON] = 2470, [ITEM_LEAD] = 4310, [ITEM_THORIUM] = 1600 } },
    [BLOCK_ARMORED_CONVEYOR] = { BLOCK_PLASTANIUM_CONVEYOR, { [ITEM_PLASTANIUM] = 80, [ITEM_THORIUM] = 80, [ITEM_METAGLASS] = 80 } },
    [BLOCK_PHASE_CONVEYOR] = { BLOCK_MASS_DRIVER,
                              { [ITEM_PHASE_FABRIC] = 200, [ITEM_SILICON] = 200, [ITEM_LEAD] = 300, [ITEM_GRAPHITE] = 300 } },
    [BLOCK_MULTI_PRESS]   = { BLOCK_COAL_CENTRIFUGE,
                              { [ITEM_TITANIUM] = 3400, [ITEM_SILICON] = 800, [ITEM_LEAD] = 3400, [ITEM_GRAPHITE] = 1600 } },
    [BLOCK_OVERDRIVE_DOME] = { BLOCK_OVERDRIVE_PROJECTOR,
                              { [ITEM_LEAD] = 7200, [ITEM_TITANIUM] = 4500, [ITEM_SILICON] = 4500, [ITEM_PLASTANIUM] = 2700,
                                [ITEM_SURGE_ALLOY] = 4100 } },
    [BLOCK_BLAST_DRILL]   = { BLOCK_LASER_DRILL,
                              { [ITEM_COPPER] = 2100, [ITEM_SILICON] = 1900, [ITEM_TITANIUM] = 1600, [ITEM_THORIUM] = 2500 } },
    [BLOCK_IMPACT_REACTOR] = { BLOCK_THORIUM_REACTOR,
                              { [ITEM_LEAD] = 20000, [ITEM_SILICON] = 11000, [ITEM_GRAPHITE] = 16000, [ITEM_THORIUM] = 3400,
                                [ITEM_SURGE_ALLOY] = 9200, [ITEM_METAGLASS] = 9200 } },
    [BLOCK_REPAIR_POINT]  = { BLOCK_MEND_PROJECTOR, { [ITEM_LEAD] = 900, [ITEM_COPPER] = 900, [ITEM_SILICON] = 600 } },
    [BLOCK_REPAIR_TURRET] = { BLOCK_REPAIR_POINT, { [ITEM_SILICON] = 3000, [ITEM_THORIUM] = 2700, [ITEM_PLASTANIUM] = 1900 } },
    [BLOCK_DIODE]         = { BLOCK_POWER_NODE_LARGE, { [ITEM_SILICON] = 300, [ITEM_PLASTANIUM] = 200, [ITEM_METAGLASS] = 300 } },
    /* spectre also needs the nuclear production complex (a sector) */
    [BLOCK_SPECTRE]       = { BLOCK_CYCLONE, { [ITEM_COPPER] = 38000, [ITEM_GRAPHITE] = 11000, [ITEM_SURGE_ALLOY] = 9200,
                                               [ITEM_PLASTANIUM] = 6200, [ITEM_THORIUM] = 9200 } },
    [BLOCK_MELTDOWN]      = { BLOCK_LANCER, { [ITEM_COPPER] = 52000, [ITEM_LEAD] = 13000, [ITEM_GRAPHITE] = 11000,
                                              [ITEM_SURGE_ALLOY] = 12000, [ITEM_SILICON] = 12000 } },
    [BLOCK_FORESHADOW]    = { BLOCK_MELTDOWN, { [ITEM_COPPER] = 43000, [ITEM_METAGLASS] = 24000, [ITEM_SURGE_ALLOY] = 11000,
                                                [ITEM_PLASTANIUM] = 7200, [ITEM_SILICON] = 24000 } },
    [BLOCK_MECHANICAL_PUMP] = { BLOCK_DRILL, { [ITEM_COPPER] = 460, [ITEM_METAGLASS] = 320 } },
    [BLOCK_CONDUIT]       = { BLOCK_MECHANICAL_PUMP, { [ITEM_METAGLASS] = 80 } },
    [BLOCK_LIQUID_JUNCTION] = { BLOCK_CONDUIT, { [ITEM_GRAPHITE] = 150, [ITEM_METAGLASS] = 260 } },
    [BLOCK_LIQUID_ROUTER] = { BLOCK_LIQUID_JUNCTION, { [ITEM_GRAPHITE] = 150, [ITEM_METAGLASS] = 100 } },
    [BLOCK_LIQUID_CONTAINER] = { BLOCK_LIQUID_ROUTER, { [ITEM_TITANIUM] = 320, [ITEM_METAGLASS] = 460 } },
    [BLOCK_LIQUID_TANK]   = { BLOCK_LIQUID_CONTAINER, { [ITEM_TITANIUM] = 930, [ITEM_METAGLASS] = 1300 } },
    [BLOCK_BRIDGE_CONDUIT] = { BLOCK_LIQUID_ROUTER, { [ITEM_GRAPHITE] = 150, [ITEM_METAGLASS] = 260 } },
    [BLOCK_PULSE_CONDUIT] = { BLOCK_LIQUID_ROUTER, { [ITEM_TITANIUM] = 100, [ITEM_METAGLASS] = 80 } },
    [BLOCK_PHASE_CONDUIT] = { BLOCK_PULSE_CONDUIT,
                              { [ITEM_PHASE_FABRIC] = 180, [ITEM_SILICON] = 230, [ITEM_METAGLASS] = 620, [ITEM_TITANIUM] = 320 } },
    [BLOCK_PLATED_CONDUIT] = { BLOCK_PULSE_CONDUIT, { [ITEM_THORIUM] = 100, [ITEM_METAGLASS] = 80, [ITEM_PLASTANIUM] = 80 } },
    [BLOCK_ROTARY_PUMP]   = { BLOCK_PULSE_CONDUIT,
                              { [ITEM_COPPER] = 2300, [ITEM_METAGLASS] = 1600, [ITEM_SILICON] = 620, [ITEM_TITANIUM] = 1100 } },
    [BLOCK_IMPULSE_PUMP]  = { BLOCK_ROTARY_PUMP,
                              { [ITEM_COPPER] = 2700, [ITEM_METAGLASS] = 3000, [ITEM_SILICON] = 930, [ITEM_TITANIUM] = 1300,
                                [ITEM_THORIUM] = 1100 } },
    [BLOCK_CULTIVATOR]    = { BLOCK_PNEUMATIC_DRILL, { [ITEM_COPPER] = 770, [ITEM_LEAD] = 770, [ITEM_SILICON] = 320 } },
    [BLOCK_WATER_EXTRACTOR] = { BLOCK_LASER_DRILL,
                              { [ITEM_METAGLASS] = 930, [ITEM_GRAPHITE] = 930, [ITEM_LEAD] = 930, [ITEM_COPPER] = 930 } },
    [BLOCK_OIL_EXTRACTOR] = { BLOCK_WATER_EXTRACTOR,
                              { [ITEM_COPPER] = 5300, [ITEM_GRAPHITE] = 6200, [ITEM_LEAD] = 3900, [ITEM_THORIUM] = 3900,
                                [ITEM_SILICON] = 2500 } },
    [BLOCK_SPORE_PRESS]   = { BLOCK_SILICON_SMELTER, { [ITEM_LEAD] = 1100, [ITEM_SILICON] = 930 } },
    [BLOCK_COAL_CENTRIFUGE] = { BLOCK_SPORE_PRESS, { [ITEM_TITANIUM] = 620, [ITEM_GRAPHITE] = 1300, [ITEM_LEAD] = 930 } },
    [BLOCK_MELTER]        = { BLOCK_INCINERATOR, { [ITEM_COPPER] = 930, [ITEM_LEAD] = 1100, [ITEM_GRAPHITE] = 1400 } },
    [BLOCK_SEPARATOR]     = { BLOCK_MELTER, { [ITEM_COPPER] = 930, [ITEM_TITANIUM] = 770 } },
    [BLOCK_DISASSEMBLER]  = { BLOCK_SEPARATOR,
                              { [ITEM_PLASTANIUM] = 1300, [ITEM_TITANIUM] = 3400, [ITEM_SILICON] = 5300, [ITEM_THORIUM] = 2700 } },
    [BLOCK_CRYOFLUID_MIXER] = { BLOCK_MELTER, { [ITEM_LEAD] = 2100, [ITEM_SILICON] = 1300, [ITEM_TITANIUM] = 1900 } },
    /* under the combustion generator; the thermal generator is not ported */
    [BLOCK_STEAM_GENERATOR] = { BLOCK_COMBUSTION_GENERATOR,
                              { [ITEM_COPPER] = 1100, [ITEM_GRAPHITE] = 770, [ITEM_LEAD] = 1300, [ITEM_SILICON] = 930 }, .sector = SECTOR_CRATERS + 1 },
    [BLOCK_THERMAL_GENERATOR] = { BLOCK_STEAM_GENERATOR,
                              { [ITEM_COPPER] = 1300, [ITEM_GRAPHITE] = 1100, [ITEM_LEAD] = 1600, [ITEM_SILICON] = 1100,
                                [ITEM_METAGLASS] = 1300 } },
    [BLOCK_DIFFERENTIAL_GENERATOR] = { BLOCK_THERMAL_GENERATOR,
                              { [ITEM_COPPER] = 2300, [ITEM_TITANIUM] = 1600, [ITEM_LEAD] = 3400, [ITEM_SILICON] = 2100,
                                [ITEM_METAGLASS] = 1600 } },
    [BLOCK_THORIUM_REACTOR] = { BLOCK_DIFFERENTIAL_GENERATOR,
                              { [ITEM_LEAD] = 11000, [ITEM_SILICON] = 7200, [ITEM_GRAPHITE] = 5300, [ITEM_THORIUM] = 5300,
                                [ITEM_METAGLASS] = 1600 }, TECH_LIQUID + LIQUID_CRYOFLUID },
    [BLOCK_WAVE]          = { BLOCK_SCORCH, { [ITEM_METAGLASS] = 1400, [ITEM_LEAD] = 2500, [ITEM_COPPER] = 770 } },
    [BLOCK_TSUNAMI]       = { BLOCK_WAVE,
                              { [ITEM_METAGLASS] = 3400, [ITEM_LEAD] = 16000, [ITEM_TITANIUM] = 9200, [ITEM_THORIUM] = 3400 } },
};

/* nodeProduce(Liquids.*): water under copper, slag under scrap, oil under
 * coal (plastanium under it), cryofluid under titanium */
const TechContent liquid_tech_parent[LIQUID_COUNT] = {
    [LIQUID_WATER] = TECH_ITEM + ITEM_COPPER,
    [LIQUID_SLAG] = TECH_ITEM + ITEM_SCRAP,
    [LIQUID_OIL] = TECH_ITEM + ITEM_COAL,
    [LIQUID_CRYOFLUID] = TECH_ITEM + ITEM_TITANIUM,
};

const char *tech_label(TechContent c) {
    if (TECH_IS_LIQUID(c)) return c - TECH_LIQUID < LIQUID_COUNT ? liquid_defs[c - TECH_LIQUID].label : "";
    if (TECH_IS_ITEM(c)) return c - TECH_ITEM < ITEM_COUNT ? item_defs[c - TECH_ITEM].label : "";
    return c < BLOCK_COUNT ? block_defs[c].label : "";
}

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
    [ITEM_PLASTANIUM] = TECH_LIQUID + LIQUID_OIL,
    [ITEM_METAGLASS] = TECH_ITEM + ITEM_LEAD,
    [ITEM_SCRAP] = TECH_ITEM + ITEM_SAND,
    [ITEM_SURGE_ALLOY] = TECH_ITEM + ITEM_THORIUM,
    [ITEM_BLAST_COMPOUND] = TECH_ITEM + ITEM_PYRATITE,
    [ITEM_SPORE_POD] = TECH_ITEM + ITEM_COAL,
};

TechContent tech_parent(TechContent c) {
    if (TECH_IS_LIQUID(c)) return c - TECH_LIQUID < LIQUID_COUNT ? liquid_tech_parent[c - TECH_LIQUID] : 0;
    if (TECH_IS_ITEM(c)) return c - TECH_ITEM < ITEM_COUNT ? item_tech_parent[c - TECH_ITEM] : 0;
    return c < BLOCK_COUNT ? tech_tree[c].parent : 0;
}

const TechContent tech_order[TECH_NODE_COUNT] = {
    BLOCK_CORE,
    BLOCK_CONVEYOR, BLOCK_JUNCTION, BLOCK_ROUTER, BLOCK_ADVANCED_LAUNCH_PAD, BLOCK_LANDING_PAD,
    BLOCK_INTERPLANETARY_ACCELERATOR, BLOCK_DISTRIBUTOR, BLOCK_SORTER, BLOCK_OVERFLOW_GATE,
    BLOCK_INVERTED_SORTER, BLOCK_UNDERFLOW_GATE, BLOCK_CONTAINER, BLOCK_UNLOADER, BLOCK_VAULT,
    BLOCK_BRIDGE, BLOCK_TITANIUM_CONVEYOR, BLOCK_MASS_DRIVER, BLOCK_PHASE_CONVEYOR, BLOCK_PAYLOAD_CONVEYOR,
    BLOCK_PAYLOAD_ROUTER, BLOCK_PLASTANIUM_CONVEYOR,
    BLOCK_ARMORED_CONVEYOR,
    BLOCK_CORE_FOUNDATION, BLOCK_CORE_NUCLEUS,
    BLOCK_DRILL, BLOCK_MECHANICAL_PUMP, BLOCK_CONDUIT, BLOCK_LIQUID_JUNCTION, BLOCK_LIQUID_ROUTER,
    BLOCK_LIQUID_CONTAINER, BLOCK_LIQUID_TANK, BLOCK_BRIDGE_CONDUIT, BLOCK_PULSE_CONDUIT, BLOCK_PHASE_CONDUIT,
    BLOCK_PLATED_CONDUIT, BLOCK_ROTARY_PUMP, BLOCK_IMPULSE_PUMP,
    BLOCK_GRAPHITE_PRESS, BLOCK_PNEUMATIC_DRILL, BLOCK_CULTIVATOR, BLOCK_LASER_DRILL, BLOCK_BLAST_DRILL, BLOCK_WATER_EXTRACTOR,
    BLOCK_OIL_EXTRACTOR, BLOCK_PYRATITE_MIXER,
    BLOCK_BLAST_MIXER, BLOCK_SILICON_SMELTER, BLOCK_SPORE_PRESS, BLOCK_COAL_CENTRIFUGE, BLOCK_MULTI_PRESS, BLOCK_SILICON_CRUCIBLE,
    BLOCK_PLASTANIUM_COMPRESSOR, BLOCK_PHASE_WEAVER,
    BLOCK_KILN, BLOCK_PULVERIZER, BLOCK_INCINERATOR, BLOCK_MELTER, BLOCK_SURGE_SMELTER, BLOCK_SEPARATOR,
    BLOCK_DISASSEMBLER, BLOCK_CRYOFLUID_MIXER,
    BLOCK_COMBUSTION_GENERATOR, BLOCK_POWER_NODE, BLOCK_POWER_NODE_LARGE, BLOCK_DIODE, BLOCK_SURGE_TOWER,
    BLOCK_BATTERY, BLOCK_BATTERY_LARGE, BLOCK_MENDER, BLOCK_MEND_PROJECTOR, BLOCK_FORCE_PROJECTOR,
    BLOCK_OVERDRIVE_PROJECTOR, BLOCK_OVERDRIVE_DOME, BLOCK_REPAIR_POINT, BLOCK_REPAIR_TURRET,
    BLOCK_STEAM_GENERATOR, BLOCK_THERMAL_GENERATOR, BLOCK_DIFFERENTIAL_GENERATOR, BLOCK_THORIUM_REACTOR, BLOCK_IMPACT_REACTOR,
    BLOCK_RTG_GENERATOR, BLOCK_SOLAR_PANEL, BLOCK_LARGE_SOLAR_PANEL,
    BLOCK_DUO, BLOCK_WALL_COPPER, BLOCK_WALL_COPPER_LARGE, BLOCK_SCRAP_WALL, BLOCK_SCRAP_WALL_LARGE,
    BLOCK_SCRAP_WALL_HUGE, BLOCK_SCRAP_WALL_GIGANTIC, BLOCK_TITANIUM_WALL, BLOCK_TITANIUM_WALL_LARGE,
    BLOCK_DOOR, BLOCK_DOOR_LARGE, BLOCK_PLASTANIUM_WALL, BLOCK_PLASTANIUM_WALL_LARGE, BLOCK_THORIUM_WALL,
    BLOCK_THORIUM_WALL_LARGE, BLOCK_SURGE_WALL, BLOCK_SURGE_WALL_LARGE, BLOCK_PHASE_WALL, BLOCK_PHASE_WALL_LARGE,
    BLOCK_SCATTER, BLOCK_HAIL,
    BLOCK_SALVO, BLOCK_SWARMER, BLOCK_CYCLONE, BLOCK_SPECTRE, BLOCK_RIPPLE, BLOCK_FUSE,
    BLOCK_ARC, BLOCK_SCORCH, BLOCK_WAVE, BLOCK_PARALLAX, BLOCK_SEGMENT, BLOCK_TSUNAMI, BLOCK_LANCER,
    BLOCK_MELTDOWN, BLOCK_FORESHADOW, BLOCK_SHOCK_MINE,
    BLOCK_GROUND_FACTORY, BLOCK_AIR_FACTORY, BLOCK_NAVAL_FACTORY, BLOCK_ADDITIVE_RECONSTRUCTOR,
    BLOCK_MULTIPLICATIVE_RECONSTRUCTOR, BLOCK_EXPONENTIAL_RECONSTRUCTOR, BLOCK_TETRATIVE_RECONSTRUCTOR,
    BLOCK_MICRO_PROCESSOR, BLOCK_SWITCH, BLOCK_MESSAGE, BLOCK_LOGIC_DISPLAY, BLOCK_LARGE_LOGIC_DISPLAY,
    BLOCK_TILE_LOGIC_DISPLAY, BLOCK_MEMORY_CELL, BLOCK_MEMORY_BANK, BLOCK_LOGIC_PROCESSOR, BLOCK_HYPER_PROCESSOR,
    BLOCK_ILLUMINATOR,
    TECH_ITEM + ITEM_COPPER, TECH_LIQUID + LIQUID_WATER, TECH_ITEM + ITEM_LEAD, TECH_ITEM + ITEM_TITANIUM,
    TECH_LIQUID + LIQUID_CRYOFLUID, TECH_ITEM + ITEM_THORIUM,
    TECH_ITEM + ITEM_SURGE_ALLOY, TECH_ITEM + ITEM_PHASE_FABRIC, TECH_ITEM + ITEM_METAGLASS,
    TECH_ITEM + ITEM_SAND, TECH_ITEM + ITEM_SCRAP, TECH_LIQUID + LIQUID_SLAG, TECH_ITEM + ITEM_COAL,
    TECH_ITEM + ITEM_GRAPHITE, TECH_ITEM + ITEM_SILICON, TECH_ITEM + ITEM_PYRATITE, TECH_ITEM + ITEM_BLAST_COMPOUND,
    TECH_ITEM + ITEM_SPORE_POD, TECH_LIQUID + LIQUID_OIL, TECH_ITEM + ITEM_PLASTANIUM,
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
    /* LiquidBulletType(3.5, 0), lifetime 34, knockback 0.55 (wave water 0.7);
     * the status effects (wet, melting, tarred, freezing) are not ported */
    [BULLET_WAVE_WATER]     = { .speed = WU(3.5f), .damage = 0, .lifetime = 34, .ammo_multiplier = 1, .reload_percent = 100,
                                .hits = BOTH, .knockback = 70, .liquid = LIQUID_WATER },
    [BULLET_WAVE_SLAG]      = { .speed = WU(3.5f), .damage = 4, .lifetime = 34, .ammo_multiplier = 1, .reload_percent = 100,
                                .hits = BOTH, .knockback = 55, .liquid = LIQUID_SLAG },
    [BULLET_WAVE_OIL]       = { .speed = WU(3.5f), .damage = 0, .lifetime = 34, .ammo_multiplier = 1, .reload_percent = 100,
                                .hits = BOTH, .knockback = 55, .liquid = LIQUID_OIL },
    [BULLET_WAVE_CRYOFLUID] = { .speed = WU(3.5f), .damage = 0, .lifetime = 34, .ammo_multiplier = 1, .reload_percent = 100,
                                .hits = BOTH, .knockback = 55, .liquid = LIQUID_CRYOFLUID },
    /* tsunami: speed 4, lifetime 49, knockback 1.7 (water) or 1.3 */
    [BULLET_TSUNAMI_WATER]  = { .speed = WU(4), .damage = 0, .lifetime = 49, .ammo_multiplier = 1, .reload_percent = 100,
                                .hits = BOTH, .knockback = 170, .liquid = LIQUID_WATER },
    [BULLET_TSUNAMI_SLAG]   = { .speed = WU(4), .damage = 5, .lifetime = 49, .ammo_multiplier = 1, .reload_percent = 100,
                                .hits = BOTH, .knockback = 130, .liquid = LIQUID_SLAG },
    [BULLET_TSUNAMI_OIL]    = { .speed = WU(4), .damage = 0, .lifetime = 49, .ammo_multiplier = 1, .reload_percent = 100,
                                .hits = BOTH, .knockback = 130, .liquid = LIQUID_OIL },
    [BULLET_TSUNAMI_CRYOFLUID] = { .speed = WU(4), .damage = 0, .lifetime = 49, .ammo_multiplier = 1, .reload_percent = 100,
                                .hits = BOTH, .knockback = 130, .liquid = LIQUID_CRYOFLUID },
    /* mace: BulletType(4.2, 74), pierceCap 2, hitSize 7 (burning not ported) */
    [BULLET_MACE_FLAME]     = { .speed = WU(4.2f), .damage = 74, .lifetime = 13, .ammo_multiplier = 1, .reload_percent = 100,
                                .hits = BOTH, .pierce = 1, .pierce_cap = 2, .hit_size = WU(7) },
    /* fortress: ArtilleryBulletType(2, 20) with collides = true, maxRange 240 */
    [BULLET_FORTRESS_SHELL] = { .speed = WU(2), .damage = 20, .lifetime = 106, .ammo_multiplier = 1, .reload_percent = 100,
                                .splash_hits = HITS_GROUND, .splash_damage = 80, .splash_radius = WU(35),
                                .scale_life = 1, .knockback = 80 },
    /* nova: LaserBoltBulletType(5.2, 13), healPercent 5, pierceCap 2 */
    [BULLET_NOVA_BOLT]      = { .speed = WU(5.2f), .damage = 13, .lifetime = 30, .ammo_multiplier = 1, .reload_percent = 100,
                                .hits = BOTH, .pierce = 1, .pierce_cap = 2, .heal = 50 },
    /* atrax: LiquidBulletType(slag), speed 2.5, drag 0.009 (here a shorter
     * lifetime: the same reach), collidesAir = false */
    [BULLET_ATRAX_SLAG]     = { .speed = WU(2.5f), .damage = 13, .lifetime = 45, .ammo_multiplier = 1, .reload_percent = 100,
                                .hits = HITS_GROUND, .knockback = 55, .liquid = LIQUID_SLAG },
    /* horizon: BombBulletType(27, 25): never collides, explodes where it ends */
    [BULLET_HORIZON_BOMB]   = { .speed = WU(0.7f), .damage = 0, .lifetime = 30, .ammo_multiplier = 1, .reload_percent = 100,
                                .splash_hits = HITS_GROUND, .splash_damage = 27, .splash_radius = WU(25) },
    /* zenith: MissileBulletType(3, 14), homingRange 60 */
    [BULLET_ZENITH_MISSILE] = { .speed = WU(3), .damage = 14, .lifetime = 50, .ammo_multiplier = 1, .reload_percent = 100,
                                .hits = BOTH, .splash_hits = BOTH, .splash_damage = 15, .splash_radius = WU(25),
                                .homing = 8, .homing_range = WU(60) },
    /* poly: MissileBulletType(4, 12), homingPower 0.08, healPercent 5.5 */
    [BULLET_POLY_MISSILE]   = { .speed = WU(4), .damage = 12, .lifetime = 50, .ammo_multiplier = 1, .reload_percent = 100,
                                .hits = BOTH, .homing = 8, .homing_range = WU(50), .heal = 55 },
    /* mega: LaserBoltBulletType(5.2, 10) healPercent 5.5, and (5.2, 8) 3 */
    [BULLET_MEGA_BOLT]      = { .speed = WU(5.2f), .damage = 10, .lifetime = 35, .ammo_multiplier = 1, .reload_percent = 100,
                                .hits = BOTH, .heal = 55 },
    [BULLET_MEGA_BOLT_SMALL] = { .speed = WU(5.2f), .damage = 8, .lifetime = 35, .ammo_multiplier = 1, .reload_percent = 100,
                                .hits = BOTH, .heal = 30 },
    /* spectre: lifetime from limitRange(): (260 + 9 + 10) / speed; pierceCap
     * 2 (pierceBuilding does not matter: our bullets fly over our blocks) */
    [BULLET_SPECTRE_GRAPHITE] = { .speed = WU(7.5f), .damage = 50, .lifetime = 37, .ammo_multiplier = 4, .reload_percent = 170,
                                  .hits = BOTH, .hit_size = WU(4.8f), .knockback = 30 },
    [BULLET_SPECTRE_THORIUM]  = { .speed = WU(8), .damage = 80, .lifetime = 35, .ammo_multiplier = 2, .reload_percent = 100,
                                  .hits = BOTH, .hit_size = WU(5), .knockback = 70, .pierce = 1, .pierce_cap = 2 },
    /* burning and makeFire are not ported */
    [BULLET_SPECTRE_PYRATITE] = { .speed = WU(7), .damage = 70, .lifetime = 40, .ammo_multiplier = 3, .reload_percent = 100,
                                  .hits = BOTH, .hit_size = WU(5), .knockback = 60, .pierce = 1, .pierce_cap = 2,
                                  .splash_hits = BOTH, .splash_damage = 20, .splash_radius = WU(25) },
    /* foreshadow: RailBulletType, damage 1350 along 500 world units; every
     * unit it goes through takes away its health from the damage left
     * (pierceDamageFactor 1) */
    [BULLET_RAIL_SURGE]       = { .damage = 1350, .ammo_multiplier = 1, .reload_percent = 100, .hits = BOTH },
    /* MassDriverBolt (BasicBulletType(1, 75)): not against buildings; the
     * explosion of the items it carries when it hits a unit is not ported */
    /* beta: LaserBoltBulletType(3, 11); gamma: (3.5, 11), lifetime 70 */
    [BULLET_BETA_BOLT]        = { .speed = WU(3), .damage = 11, .lifetime = 60, .ammo_multiplier = 1, .reload_percent = 100,
                                  .hits = BOTH },
    [BULLET_GAMMA_BOLT]       = { .speed = WU(3.5f), .damage = 11, .lifetime = 70, .ammo_multiplier = 1, .reload_percent = 100,
                                  .hits = BOTH },
    [BULLET_DRIVER]           = { .speed = DRIVER_BOLT_SPEED, .damage = 75, .lifetime = DRIVER_BOLT_LIFE,
                                  .ammo_multiplier = 1, .reload_percent = 100, .hits = BOTH },
    /* scepter: BasicBulletType(8, 70), lightning 2 x 6 (lightningDamage 20);
     * its intervalBullet (small lightning every 4 ticks) is not ported */
    [BULLET_SCEPTER]          = { .speed = WU(8), .damage = 70, .lifetime = 27, .ammo_multiplier = 1, .reload_percent = 100,
                                  .hits = BOTH, .lightning = 2, .lightning_length = 6, .lightning_damage = 20 },
    /* scepter mounts: BasicBulletType(12, 20), lifetime 26 tiles / 12 */
    [BULLET_SCEPTER_SMALL]    = { .speed = WU(12), .damage = 20, .lifetime = 17, .ammo_multiplier = 1, .reload_percent = 100,
                                  .hits = BOTH },
    /* arkyid: ArtilleryBulletType(2, 12), splash 65 in 70, lightning 3 x 10 */
    [BULLET_ARKYID_SHELL]     = { .speed = WU(2), .damage = 12, .lifetime = 70, .ammo_multiplier = 1, .reload_percent = 100,
                                  .splash_hits = HITS_GROUND, .splash_damage = 65, .splash_radius = WU(70),
                                  .scale_life = 1, .knockback = 80, .lightning = 3, .lightning_length = 10,
                                  .lightning_damage = 12 },
    /* antumbra: MissileBulletType(2.7, 18), splash 37 in 20; BasicBulletType(7, 55) */
    [BULLET_ANTUMBRA_MISSILE] = { .speed = WU(2.7f), .damage = 18, .lifetime = 50, .ammo_multiplier = 1, .reload_percent = 100,
                                  .hits = BOTH, .splash_hits = BOTH, .splash_damage = 37, .splash_radius = WU(20) },
    [BULLET_ANTUMBRA_BULLET]  = { .speed = WU(7), .damage = 55, .lifetime = 25, .ammo_multiplier = 1, .reload_percent = 100,
                                  .hits = BOTH },
    /* quad: a bomb of speed 0 that goes off after 70 ticks: splash 220 in
     * 80 on the ground, healPercent 15 */
    [BULLET_QUAD_BOMB]        = { .speed = 0, .damage = 0, .lifetime = 70, .ammo_multiplier = 1, .reload_percent = 100,
                                  .splash_hits = HITS_GROUND, .splash_damage = 220, .splash_radius = WU(80), .heal = 150 },
    /* reign: BasicBulletType(13, 80), pierceCap 10, splash 18 in 13 and
     * 3 fragments BasicBulletType(9, 20) (pierceCap 3, splash 15 in 10) at
     * every hit */
    [BULLET_REIGN]            = { .speed = WU(13), .damage = 80, .lifetime = 15, .ammo_multiplier = 1, .reload_percent = 100,
                                  .hits = BOTH, .pierce = 1, .pierce_cap = 10, .splash_hits = BOTH, .splash_damage = 18,
                                  .splash_radius = WU(13), .frag = BULLET_REIGN_FRAG, .frag_count = 3 },
    [BULLET_REIGN_FRAG]       = { .speed = WU(9), .damage = 20, .lifetime = 20, .ammo_multiplier = 1, .reload_percent = 100,
                                  .hits = BOTH, .pierce = 1, .pierce_cap = 3, .splash_hits = BOTH, .splash_damage = 15,
                                  .splash_radius = WU(10) },
    /* toxopid cannon: ArtilleryBulletType(3, 50) that collides with ground
     * units, splash 75 in 80, lightning 5 x 20 and 9 fragments
     * ArtilleryBulletType(2.3, 30): splash 40 in 70, lightning 2 x 5. The
     * sapped status is not ported. */
    [BULLET_TOXOPID_SHELL]    = { .speed = WU(3), .damage = 50, .lifetime = 80, .ammo_multiplier = 1, .reload_percent = 100,
                                  .hits = HITS_GROUND, .splash_hits = HITS_GROUND, .splash_damage = 75,
                                  .splash_radius = WU(80), .scale_life = 1, .knockback = 80, .lightning = 5,
                                  .lightning_length = 20, .lightning_damage = 50, .frag = BULLET_TOXOPID_FRAG,
                                  .frag_count = 9 },
    [BULLET_TOXOPID_FRAG]     = { .speed = WU(2.3f), .damage = 30, .lifetime = 90, .ammo_multiplier = 1, .reload_percent = 100,
                                  .splash_hits = HITS_GROUND, .splash_damage = 40, .splash_radius = WU(70), .knockback = 80,
                                  .lightning = 2, .lightning_length = 5, .lightning_damage = 30 },
    /* eclipse: FlakBulletType(4, 15) with collidesGround, splash 65 in 25 */
    [BULLET_ECLIPSE_FLAK]     = { .speed = WU(4), .damage = 15, .lifetime = 47, .ammo_multiplier = 1, .reload_percent = 100,
                                  .hits = BOTH, .splash_hits = BOTH, .splash_damage = 65, .splash_radius = WU(25),
                                  .flak = 1 },
    /* risso: MissileBulletType(2.7, 12), splash 10 in 25, homingRange 60 */
    [BULLET_RISSO_MISSILE]    = { .speed = WU(2.7f), .damage = 12, .lifetime = 65, .ammo_multiplier = 1, .reload_percent = 100,
                                  .hits = BOTH, .splash_hits = BOTH, .splash_damage = 10, .splash_radius = WU(25),
                                  .homing = 8, .homing_range = WU(60) },
    /* retusa: LaserBoltBulletType(5.2, 12), healPercent 5.5 */
    [BULLET_RETUSA_BOLT]      = { .speed = WU(5.2f), .damage = 12, .lifetime = 30, .ammo_multiplier = 1, .reload_percent = 100,
                                  .hits = BOTH, .heal = 55 },
    /* retusa's mines: speed 0.7 gaining 1.7 % a tick (drag -0.017) over 87
     * ticks, here an even speed with the same reach; collidesAir = false,
     * splash 40 in 32, homingPower 0.05, healPercent 4 */
    [BULLET_RETUSA_TORPEDO]   = { .speed = WU(1.6f), .damage = 1, .lifetime = 87, .ammo_multiplier = 1, .reload_percent = 100,
                                  .hits = HITS_GROUND, .splash_hits = HITS_GROUND, .splash_damage = 40,
                                  .splash_radius = WU(32), .homing = 5, .homing_range = WU(50), .hit_size = WU(11),
                                  .heal = 40 },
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
    .coolant = LIQ_RATE(0.1f), .coolant_mul = 50,
    .range = WU(160), .reload = 20, .max_ammo = 30, .rotate_speed = 4, .shoot_cone = 11, .inaccuracy = 0,
    .shots = 1, .targets = BOTH, .shoot_y = WU(3), .barrels = 2, .barrel_x = { -WU(1.75f), WU(1.75f) },
    .ammo = { { ITEM_GRAPHITE, BULLET_GRAPHITE, 1 }, { ITEM_SILICON, BULLET_SILICON, 3 }, { ITEM_COPPER, BULLET_COPPER, 0 } },
};
static const TurretDef scatter_def = {
    .coolant = LIQ_RATE(0.2f), .coolant_mul = 50,
    .range = WU(220), .reload = 18, .max_ammo = 30, .rotate_speed = BDEG(15), .shoot_cone = BDEG(35),
    .inaccuracy = BDEG(17), .shots = 2, .shot_delay = 5, .targets = HITS_AIR, .shoot_y = WU(8),
    .ammo = { { ITEM_LEAD, BULLET_FLAK_LEAD, 0 } },
};
static const TurretDef hail_def = {
    .coolant = LIQ_RATE(0.1f), .coolant_mul = 50,
    .range = WU(235), .reload = 60, .max_ammo = 30, .rotate_speed = BDEG(5), .shoot_cone = BDEG(10),
    .inaccuracy = BDEG(1), .shots = 1, .targets = HITS_GROUND, .shoot_y = WU(4),
    .ammo = { { ITEM_PYRATITE, BULLET_SHELL_PYRATITE, 2 }, { ITEM_GRAPHITE, BULLET_SHELL_GRAPHITE, 1 },
              { ITEM_SILICON, BULLET_SHELL_SILICON, 3 } },
};
static const TurretDef scorch_def = {
    .coolant = LIQ_RATE(0.1f), .coolant_mul = 50,
    .range = WU(60), .reload = 6, .max_ammo = 30, .rotate_speed = BDEG(5), .shoot_cone = BDEG(50),
    .shots = 1, .targets = HITS_GROUND, .shoot_y = WU(3),
    .ammo = { { ITEM_PYRATITE, BULLET_FLAME_PYRATITE, 1 }, { ITEM_COAL, BULLET_FLAME_COAL, 0 } },
};
static const TurretDef arc_def = {
    .coolant = LIQ_RATE(0.1f), .coolant_mul = 50,
    .kind = TURRET_LIGHTNING, .range = WU(90), .reload = 35, .rotate_speed = BDEG(8), .shoot_cone = BDEG(40),
    .shots = 1, .targets = HITS_GROUND, .shoot_y = WU(4), .power = 330, .damage = 12, .length = 25,
};
static const TurretDef lancer_def = {
    .coolant = LIQ_RATE(0.2f), .coolant_mul = 50,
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
    .coolant = LIQ_RATE(0.2f), .coolant_mul = 50,
    .range = WU(190), .reload = 29, .max_ammo = 30, .rotate_speed = BDEG(5), .shoot_cone = BDEG(8),
    .shots = 4, .shot_delay = 3, .ammo_each = 1, .targets = BOTH, .shoot_y = WU(8),
    .ammo = { { ITEM_GRAPHITE, BULLET_SALVO_GRAPHITE, 1 }, { ITEM_THORIUM, BULLET_SALVO_THORIUM, 4 },
              { ITEM_PYRATITE, BULLET_SALVO_PYRATITE, 2 }, { ITEM_SILICON, BULLET_SALVO_SILICON, 3 },
              { ITEM_COPPER, BULLET_SALVO_COPPER, 0 } },
};
static const TurretDef ripple_def = {
    .coolant = LIQ_RATE(0.3f), .coolant_mul = 50,
    .range = WU(290), .min_range = WU(50), .reload = 120, .max_ammo = 30, .rotate_speed = BDEG(5),
    .shoot_cone = BDEG(8), .inaccuracy = BDEG(11), .shots = 4, .targets = HITS_GROUND, .shoot_y = WU(12),
    .velocity_rnd = 20, .ammo_per_shot = 2,
    .ammo = { { ITEM_PLASTANIUM, BULLET_RIPPLE_PLASTANIUM, 4 }, { ITEM_PYRATITE, BULLET_RIPPLE_PYRATITE, 2 },
              { ITEM_GRAPHITE, BULLET_RIPPLE_GRAPHITE, 1 }, { ITEM_SILICON, BULLET_RIPPLE_SILICON, 3 } },
};
static const TurretDef fuse_def = {
    .coolant = LIQ_RATE(0.3f), .coolant_mul = 50,
    .kind = TURRET_SHRAPNEL, .range = WU(90), .reload = 35, .max_ammo = 30, .rotate_speed = BDEG(5),
    .shoot_cone = BDEG(30), .shots = 3, .spread = BDEG(20), .targets = BOTH, .shoot_y = WU(12),
    .ammo = { { ITEM_THORIUM, 1, 1 }, { ITEM_TITANIUM, 0, 0 } },
};
static const TurretDef swarmer_def = {
    .coolant = LIQ_RATE(0.3f), .coolant_mul = 50,
    .range = WU(240), .reload = 34, .max_ammo = 30, .rotate_speed = BDEG(4), .shoot_cone = BDEG(8),
    .inaccuracy = BDEG(10), .shots = 4, .shot_delay = 5, .ammo_each = 1, .targets = BOTH, .shoot_y = WU(4.5f),
    .barrels = 3, .barrel_x = { -WU(4), 0, WU(4) },
    .ammo = { { ITEM_PYRATITE, BULLET_MISSILE_PYRATITE, 0 } },
};
static const TurretDef cyclone_def = {
    .coolant = LIQ_RATE(0.3f), .coolant_mul = 50,
    .range = WU(200), .reload = 8, .max_ammo = 30, .rotate_speed = BDEG(7), .shoot_cone = BDEG(30),
    .inaccuracy = BDEG(10), .shots = 1, .targets = BOTH, .shoot_y = WU(10),
    .barrels = 3, .barrel_x = { 0, WU(3), -WU(3) },
    .ammo = { { ITEM_PLASTANIUM, BULLET_FLAK_PLASTANIUM, 0 } },
};

/* LiquidTurret: the liquid is the ammo (1 / ammoMultiplier per shot) */
static const TurretDef wave_def = {
    .kind = TURRET_LIQUID, .range = WU(110), .reload = 3, .rotate_speed = BDEG(5), .shoot_cone = BDEG(50),
    .inaccuracy = BDEG(5), .shots = 1, .targets = BOTH, .shoot_y = WU(8),
    .liquid_bullet = BULLET_WAVE_WATER, .ammo_cost = LIQ(1),
};
static const TurretDef tsunami_def = {
    .kind = TURRET_LIQUID, .range = WU(190), .reload = 3, .rotate_speed = BDEG(5), .shoot_cone = BDEG(45),
    .inaccuracy = BDEG(3), .shots = 2, .targets = BOTH, .shoot_y = WU(12), .velocity_rnd = 10,
    .barrels = 2, .barrel_x = { -WU(2), WU(2) },
    .liquid_bullet = BULLET_TSUNAMI_WATER, .ammo_cost = LIQ(2.5f),
};

/* the 4x4 turrets */
static const TurretDef spectre_def = {
    .coolant = LIQ_RATE(1), .coolant_mul = 5,
    .range = WU(260), .reload = 7, .max_ammo = 30, .rotate_speed = BDEG(4), .shoot_cone = BDEG(24),
    .inaccuracy = BDEG(3), .shots = 1, .targets = BOTH, .shoot_y = WU(16),
    .barrels = 2, .barrel_x = { -WU(4), WU(4) },
    .ammo = { { ITEM_THORIUM, BULLET_SPECTRE_THORIUM, 1 }, { ITEM_PYRATITE, BULLET_SPECTRE_PYRATITE, 2 },
              { ITEM_GRAPHITE, BULLET_SPECTRE_GRAPHITE, 0 } },
};
/* ContinuousLaserBulletType(78): damage every 5 ticks, length 200 */
static const TurretDef meltdown_def = {
    .coolant = LIQ_RATE(0.5f), .coolant_mul = 50,
    .kind = TURRET_CONTINUOUS, .range = WU(195), .reload = 90, .duration = 230, .rotate_speed = BDEG(1.5f),
    .shoot_cone = BDEG(40), .targets = BOTH, .shoot_y = WU(16), .power = 1700, .damage = 78, .length = WU(200),
};
static const TurretDef foreshadow_def = {
    .coolant = LIQ_RATE(1), .coolant_mul = 4,
    .kind = TURRET_RAIL, .range = WU(500), .reload = 200, .max_ammo = 40, .ammo_per_shot = 5,
    .rotate_speed = BDEG(1.5f), .shoot_cone = BDEG(2), .shots = 1, .targets = BOTH, .shoot_y = WU(16),
    .power = 1000, .length = WU(500), .strongest = 1,
    .ammo = { { ITEM_SURGE_ALLOY, BULLET_RAIL_SURGE, 0 } },
};

/* a new turret here needs its case in building_update() (world.c) too */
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
        case BLOCK_WAVE:    return &wave_def;
        case BLOCK_TSUNAMI: return &tsunami_def;
        case BLOCK_SPECTRE: return &spectre_def;
        case BLOCK_MELTDOWN: return &meltdown_def;
        case BLOCK_FORESHADOW: return &foreshadow_def;
        default:            return 0;
    }
}

static const DrillDef drills[4] = {
    { 2, 600, 0, 0 },     /* mechanical */
    { 3, 400, 0, 0 },     /* pneumatic */
    { 4, 280, 110, 0 },   /* laser: consumePower(1.1) */
    { 5, 280, 300, 20 }, /* blast: consumePower(3), itemCapacity 20 (the water boost is not ported) */
};
const DrillDef *drill_def(int block) {
    switch (block) {
        case BLOCK_DRILL:           return &drills[0];
        case BLOCK_PNEUMATIC_DRILL: return &drills[1];
        case BLOCK_LASER_DRILL:     return &drills[2];
        case BLOCK_BLAST_DRILL:     return &drills[3];
        default:                    return 0;
    }
}

/* GenericCrafter: craftTime 80 when not set */
#define CRAFTER(i0, a0, i1, a1, i2, a2, i3, a3, pw, t, out, n, cap) \
    { { i0, i1, i2, i3 }, { a0, a1, a2, a3 }, pw, t, out, n, cap, 0, 0, 0, 0, 0 }
#define LIQUID_CRAFTER(i0, a0, pw, t, out, n, cap, lin, rin, lout, rout) \
    { { i0, 0, 0, 0 }, { a0, 0, 0, 0 }, pw, t, out, n, cap, lin, lout, rin, rout, 0 }
static const CrafterDef mixer_def = CRAFTER(ITEM_COAL, 1, ITEM_LEAD, 2, ITEM_SAND, 2, 0, 0, 20, 80, ITEM_PYRATITE, 1, 10);
static const CrafterDef compressor_def = LIQUID_CRAFTER(ITEM_TITANIUM, 2, 300, 60, ITEM_PLASTANIUM, 1, 10,
                                                        LIQUID_OIL, LIQ_RATE(0.25f), 0, 0);
static const CrafterDef weaver_def = CRAFTER(ITEM_THORIUM, 4, ITEM_SAND, 10, 0, 0, 0, 0, 500, 120, ITEM_PHASE_FABRIC, 1, 30);
static const CrafterDef kiln_def = CRAFTER(ITEM_LEAD, 1, ITEM_SAND, 1, 0, 0, 0, 0, 60, 30, ITEM_METAGLASS, 1, 10);
static const CrafterDef pulverizer_def = CRAFTER(ITEM_SCRAP, 1, 0, 0, 0, 0, 0, 0, 50, 40, ITEM_SAND, 1, 10);
static const CrafterDef surge_def = CRAFTER(ITEM_COPPER, 3, ITEM_LEAD, 4, ITEM_TITANIUM, 2, ITEM_SILICON, 3,
                                            400, 75, ITEM_SURGE_ALLOY, 1, 20);
static const CrafterDef blast_def = CRAFTER(ITEM_PYRATITE, 1, ITEM_SPORE_POD, 1, 0, 0, 0, 0, 40, 80, ITEM_BLAST_COMPOUND, 1, 10);
/* AttributeCrafter: the heat floors that speed it up are not in this port */
static const CrafterDef crucible_def = CRAFTER(ITEM_COAL, 4, ITEM_SAND, 6, ITEM_PYRATITE, 1, 0, 0,
                                               400, 90, ITEM_SILICON, 8, 30);
/* AttributeCrafter (the spore attribute is not ported) */
static const CrafterDef cultivator_def = LIQUID_CRAFTER(0, 0, 133, 100, ITEM_SPORE_POD, 1, 10,
                                                        LIQUID_WATER, LIQ_RATE(18.0f / 60), 0, 0);
/* Fracker: 1 sand every 60 ticks, water, power; oil from the floor */
static const CrafterDef oil_extractor_def = { { ITEM_SAND }, { 1 }, 300, 60, 0, 0, 10,
                                              LIQUID_WATER, LIQUID_OIL, LIQ_RATE(0.15f), LIQ_RATE(0.25f), 1 };
static const CrafterDef spore_press_def = LIQUID_CRAFTER(ITEM_SPORE_POD, 1, 70, 20, 0, 0, 10,
                                                         0, 0, LIQUID_OIL, LIQ_RATE(18.0f / 60));
static const CrafterDef melter_def = LIQUID_CRAFTER(ITEM_SCRAP, 1, 100, 10, 0, 0, 10, 0, 0, LIQUID_SLAG, LIQ_RATE(12.0f / 60));
static const CrafterDef cryo_mixer_def = LIQUID_CRAFTER(ITEM_TITANIUM, 1, 100, 120, 0, 0, 10,
                                                        LIQUID_WATER, LIQ_RATE(12.0f / 60), LIQUID_CRYOFLUID, LIQ_RATE(12.0f / 60));
static const CrafterDef multi_press_def = LIQUID_CRAFTER(ITEM_COAL, 3, 180, 30, ITEM_GRAPHITE, 2, 20,
                                                         LIQUID_WATER, LIQ_RATE(0.1f), 0, 0);
static const CrafterDef centrifuge_def = LIQUID_CRAFTER(0, 0, 70, 30, ITEM_COAL, 1, 10, LIQUID_OIL, LIQ_RATE(0.1f), 0, 0);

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
        case BLOCK_CULTIVATOR:            return &cultivator_def;
        case BLOCK_OIL_EXTRACTOR:         return &oil_extractor_def;
        case BLOCK_SPORE_PRESS:           return &spore_press_def;
        case BLOCK_MELTER:                return &melter_def;
        case BLOCK_CRYOFLUID_MIXER:       return &cryo_mixer_def;
        case BLOCK_COAL_CENTRIFUGE:       return &centrifuge_def;
        case BLOCK_MULTI_PRESS:           return &multi_press_def;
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

/* liquidCapacity (Block.init(): 10 x the largest use per second when not set) */
int liquid_capacity(int block) {
    switch (block) {
        case BLOCK_MECHANICAL_PUMP:  return 20;
        case BLOCK_ROTARY_PUMP:      return 80;
        case BLOCK_IMPULSE_PUMP:     return 200;
        case BLOCK_CONDUIT:          return 20;
        case BLOCK_PULSE_CONDUIT:    return 40;
        case BLOCK_PLATED_CONDUIT:   return 50;
        case BLOCK_LIQUID_ROUTER:    return 120;
        case BLOCK_LIQUID_CONTAINER: return 700;
        case BLOCK_LIQUID_TANK:      return 1800;
        case BLOCK_BRIDGE_CONDUIT:
        case BLOCK_PHASE_CONDUIT:    return 100;
        case BLOCK_WATER_EXTRACTOR:  return 40;
        case BLOCK_CULTIVATOR:       return 80;
        case BLOCK_OIL_EXTRACTOR:    return 40;
        case BLOCK_SPORE_PRESS:      return 60;
        case BLOCK_MELTER:           return 10;
        case BLOCK_SEPARATOR:        return 40;
        case BLOCK_DISASSEMBLER:     return 72;
        case BLOCK_CRYOFLUID_MIXER:  return 36;
        case BLOCK_COAL_CENTRIFUGE:  return 60;
        case BLOCK_STEAM_GENERATOR:
        case BLOCK_DIFFERENTIAL_GENERATOR: return 60;
        case BLOCK_THORIUM_REACTOR:  return 30;
        case BLOCK_MULTI_PRESS:      return 10;
        case BLOCK_IMPACT_REACTOR:   return 80;
        case BLOCK_REPAIR_TURRET:    return 10;
        case BLOCK_PLASTANIUM_COMPRESSOR: return 60;
        case BLOCK_WAVE:             return 10;
        case BLOCK_TSUNAMI:          return 40;
        case BLOCK_EXPONENTIAL_RECONSTRUCTOR: return 600;
        case BLOCK_TETRATIVE_RECONSTRUCTOR:   return 1800;   /* consumeLiquid 3: liquidCapacity 3 * 60 * 10 */
        case BLOCK_ADVANCED_LAUNCH_PAD:       return 90;     /* oil 9/60 a tick */
        /* 3000 in the original: 2000 is what a tile's tank holds here
         * (still more than the 1500 a landing uses) */
        case BLOCK_LANDING_PAD:               return 2000;
        case BLOCK_HYPER_PROCESSOR:           return 48;     /* cryofluid 0.08 a tick */
        default:
            /* turrets with coolant: Turret.liquidCapacity = 20 */
            return turret_def(block) && turret_def(block)->coolant ? 20 : 0;
    }
}

int liquid_pressure(int block) {
    return block == BLOCK_PULSE_CONDUIT || block == BLOCK_PLATED_CONDUIT ? 1025 : 1000;
}

int block_is_conduit(int block) {
    return block == BLOCK_CONDUIT || block == BLOCK_PULSE_CONDUIT || block == BLOCK_PLATED_CONDUIT;
}
int block_is_liquid_bridge(int block) { return block == BLOCK_BRIDGE_CONDUIT || block == BLOCK_PHASE_CONDUIT; }
int bridge_range(int block) { return block == BLOCK_PHASE_CONDUIT || block == BLOCK_PHASE_CONVEYOR ? 12 : BRIDGE_RANGE; }
int block_is_item_bridge(int block) { return block == BLOCK_BRIDGE || block == BLOCK_PHASE_CONVEYOR; }

/* RepairTurret (Blocks.java repairPoint, repairTurret) */
static const RepairDef repairs[2] = {
    { 45, WU(60), 100, 0, 0 },
    { 300, WU(145), 500, 16, LIQ_RATE(0.16f) },
};
const RepairDef *repair_def(int block) {
    return block == BLOCK_REPAIR_POINT ? &repairs[0] : block == BLOCK_REPAIR_TURRET ? &repairs[1] : 0;
}

/* Pump.pumpAmount per tile with the liquid; SolidPump: for the whole block */
int pump_rate(int block) {
    switch (block) {
        case BLOCK_MECHANICAL_PUMP: return LIQ_RATE(7.0f / 60);
        case BLOCK_ROTARY_PUMP:     return LIQ_RATE(0.2f);
        case BLOCK_IMPULSE_PUMP:    return LIQ_RATE(0.22f);
        case BLOCK_WATER_EXTRACTOR: return LIQ_RATE(0.11f);
        default:                    return 0;
    }
}
int pump_power(int block) {
    switch (block) {
        case BLOCK_ROTARY_PUMP:     return 30;
        case BLOCK_IMPULSE_PUMP:    return 130;
        case BLOCK_WATER_EXTRACTOR: return 150;
        case BLOCK_PHASE_CONDUIT:   return 30;
        default:                    return 0;
    }
}

static const SeparatorDef separators[2] = {
    { { ITEM_COPPER, ITEM_LEAD, ITEM_GRAPHITE, ITEM_TITANIUM }, { 5, 3, 2, 2 }, 0, LIQ_RATE(4.0f / 60), 110, 35, 10 },
    { { ITEM_SAND, ITEM_GRAPHITE, ITEM_TITANIUM, ITEM_THORIUM }, { 2, 1, 1, 1 }, ITEM_SCRAP, LIQ_RATE(0.12f), 400, 15, 20 },
};
const SeparatorDef *separator_def(int block) {
    switch (block) {
        case BLOCK_SEPARATOR:    return &separators[0];
        case BLOCK_DISASSEMBLER: return &separators[1];
        default:                 return 0;
    }
}

/* ConsumeGenerator: the steam generator burns flammable items (pyratite
 * lasts 3 times longer), the differential generator pyratite */
static const LiquidGeneratorDef liquid_generators[2] = {
    { 0, 90, 550, LIQUID_WATER, LIQ_RATE(0.1f) },
    { ITEM_PYRATITE, 220, 1800, LIQUID_CRYOFLUID, LIQ_RATE(0.1f) },
};
const LiquidGeneratorDef *liquid_generator_def(int block) {
    switch (block) {
        case BLOCK_STEAM_GENERATOR:        return &liquid_generators[0];
        case BLOCK_DIFFERENTIAL_GENERATOR: return &liquid_generators[1];
        default:                           return 0;
    }
}

int block_is_wall(int block) {
    return block == BLOCK_WALL_COPPER || block == BLOCK_WALL_COPPER_LARGE ||
           (block >= BLOCK_TITANIUM_WALL && block <= BLOCK_DOOR_LARGE) ||
           (block >= BLOCK_SCRAP_WALL && block <= BLOCK_SCRAP_WALL_GIGANTIC);
}
int block_is_door(int block) { return block == BLOCK_DOOR || block == BLOCK_DOOR_LARGE; }
int block_is_conveyor(int block) {
    return block == BLOCK_CONVEYOR || block == BLOCK_TITANIUM_CONVEYOR || block == BLOCK_ARMORED_CONVEYOR;
}
int block_is_sorter(int block) { return block == BLOCK_SORTER || block == BLOCK_INVERTED_SORTER; }

/* UnitTypes.java. range = bullet speed * lifetime, or the unit's own
 * `range`. Weapons: mirrored ones alternate unless said otherwise. */
#define DEG BDEG
#define GUN(b, rl, gx, gy) { .kind = WEAPON_BULLET, .bullet = (b), .reload = (rl), .mirror = 1, .alternate = 1, \
                             .x = WU(gx), .y = WU(gy) }
const UnitDef unit_defs[UNIT_TYPE_COUNT] = {
    [UNIT_DAGGER]  = { "dagger", 150, WU(0.5f), WU(8), 0, WU(2.5f * 60), .ai = AI_GROUND, .targets = BOTH,
                       .rotate_speed = 4, .weapon_count = 1, .weapon = { GUN(BULLET_STANDARD, 13, 4, 2) } },
    [UNIT_CRAWLER] = { "crawler", 150, WU(1), WU(8), 0, WU(40), .ai = AI_SUICIDE, .targets = BOTH, .rotate_speed = 8 },
    [UNIT_FLARE]   = { "flare", 70, WU(2.7f), WU(9), 1, WU(2.5f * 32), .ai = AI_FLYING, .targets = BOTH,
                       .rotate_speed = FLARE_TURN, .accel = 8, .drag = 4, .circle = 1, .weapon_count = 1,
                       .weapon = { { .kind = WEAPON_BULLET, .bullet = BULLET_FLARE, .reload = 80, .shots = FLARE_SHOTS,
                                     .inaccuracy = 3 } } },
    [UNIT_ALPHA]   = { "alpha", 150, WU(3), WU(8), 1, WU(2.5f * 60), .ai = AI_PLAYER, .targets = BOTH,
                       .build_speed = 50, .rotate_speed = 11, .accel = ALPHA_ACCEL_X100, .drag = ALPHA_DRAG_X100,
                       .mine_tier = 1, .mine_speed = 65, .item_capacity = 30, .weapon_count = 1,
                       .weapon = { GUN(BULLET_BOLT, 17, 2.75f, 1) } },
    [UNIT_MACE]    = { "mace", 550, WU(0.5f), WU(10), 0, WU(4.2f * 13), .ai = AI_GROUND, .armor = 4, .targets = BOTH,
                       .rotate_speed = 4, .weapon_count = 1,
                       .weapon = { { .kind = WEAPON_BULLET, .bullet = BULLET_MACE_FLAME, .reload = 22, .y = WU(2) } } },
    [UNIT_FORTRESS] = { "fortress", 900, WU(0.43f), WU(13), 0, WU(240), .ai = AI_GROUND, .armor = 9,
                       .targets = HITS_GROUND, .rotate_speed = 2, .weapon_count = 1,
                       .weapon = { GUN(BULLET_FORTRESS_SHELL, 60, 9, 1) } },
    [UNIT_NOVA]    = { "nova", 200, WU(0.55f), WU(8), 0, WU(5.2f * 30), .ai = AI_GROUND, .armor = 1, .targets = BOTH,
                       .rotate_speed = 4, .weapon_count = 1,
                       .weapon = { { .kind = WEAPON_BULLET, .bullet = BULLET_NOVA_BOLT, .reload = 30, .mirror = 1,
                                     .x = WU(4.5f), .y = WU(2) } } },
    /* LightningBulletType: range (lightningLength + rand / 2) * 6 */
    [UNIT_PULSAR]  = { "pulsar", 320, WU(0.7f), WU(11), 0, WU(69), .ai = AI_GROUND, .armor = 4, .targets = BOTH,
                       .rotate_speed = 4, .weapon_count = 1,
                       .weapon = { { .kind = WEAPON_LIGHTNING, .reload = 36, .shots = 3, .inaccuracy = DEG(35), .mirror = 1,
                                     .alternate = 1, .x = WU(5), .y = WU(3), .damage = 15, .length = 8 } } },
    [UNIT_QUASAR]  = { "quasar", 640, WU(0.5f), WU(13), 0, WU(150), .ai = AI_GROUND, .armor = 9, .targets = BOTH,
                       .rotate_speed = 4, .weapon_count = 1,
                       .weapon = { { .kind = WEAPON_LASER, .reload = 55, .mirror = 1, .alternate = 1, .x = WU(6.5f),
                                     .y = WU(4), .damage = 45, .length = WU(150), .heal = 100 } } },
    [UNIT_ATRAX]   = { "atrax", 600, WU(0.6f), WU(13), 0, WU(112), .ai = AI_GROUND, .legs = 1, .armor = 3,
                       .targets = HITS_GROUND, .rotate_speed = 2, .weapon_count = 1,
                       .weapon = { GUN(BULLET_ATRAX_SLAG, 9, 7, 3) } },
    [UNIT_SPIROCT] = { "spiroct", 1000, WU(0.54f), WU(15), 0, WU(75), .ai = AI_GROUND, .legs = 1, .armor = 9,
                       .targets = BOTH, .rotate_speed = 2, .weapon_count = 2,
                       .weapon = { { .kind = WEAPON_SAP, .reload = 14, .mirror = 1, .alternate = 1, .rotate = 1,
                                     .x = WU(8.5f), .y = WU(2.5f), .damage = 23, .length = WU(75), .sap = 40 },
                                   { .kind = WEAPON_SAP, .reload = 18, .mirror = 1, .alternate = 1, .rotate = 1,
                                     .x = WU(4), .y = WU(3), .damage = 18, .length = WU(40), .sap = 70 } } },
    [UNIT_HORIZON] = { "horizon", 340, WU(1.65f), WU(11), 1, WU(140), .ai = AI_FLYING, .armor = 3,
                       .targets = HITS_GROUND, .rotate_speed = 3, .accel = 8, .drag = 3, .circle = 1, .weapon_count = 1,
                       .weapon = { { .kind = WEAPON_BULLET, .bullet = BULLET_HORIZON_BOMB, .reload = 12, .inaccuracy = DEG(15),
                                     .mirror = 1, .alternate = 1, .rotate = 1, .x = WU(3) } } },
    [UNIT_ZENITH]  = { "zenith", 700, WU(1.7f), WU(20), 1, WU(140), .ai = AI_FLYING, .armor = 5, .targets = BOTH,
                       .rotate_speed = 4, .accel = 4, .drag = 2, .weapon_count = 1,
                       .weapon = { { .kind = WEAPON_BULLET, .bullet = BULLET_ZENITH_MISSILE, .reload = 40, .shots = 2,
                                     .inaccuracy = DEG(5), .velocity_rnd = 20, .mirror = 1, .alternate = 1, .rotate = 1,
                                     .x = WU(7) } } },
    [UNIT_MONO]    = { "mono", 100, WU(1.5f), WU(6), 1, WU(50), .ai = AI_MINER, .rotate_speed = 4, .accel = 12,
                       .drag = 6, .mine_tier = 1, .mine_speed = 25, .item_capacity = 30 },
    [UNIT_POLY]    = { "poly", 400, WU(2.6f), WU(9), 1, WU(130), .ai = AI_BUILDER, .targets = BOTH, .rotate_speed = 11,
                       .accel = 10, .drag = 5, .item_capacity = 40, .build_speed = 40, .weapon_count = 1,
                       .weapon = { { .kind = WEAPON_BULLET, .bullet = BULLET_POLY_MISSILE, .reload = 30, .inaccuracy = DEG(15),
                                     .velocity_rnd = 50, .mirror = 1, .alternate = 1, .x = WU(3.75f), .y = -WU(2.5f) } } },
    [UNIT_MEGA]    = { "mega", 460, WU(2.5f), WU(16), 1, WU(5.2f * 35), .ai = AI_REPAIR, .armor = 3, .targets = BOTH,
                       .rotate_speed = 4, .accel = 6, .drag = 2, .item_capacity = 70, .weapon_count = 2,
                       .weapon = { { .kind = WEAPON_BULLET, .bullet = BULLET_MEGA_BOLT, .reload = 24, .mirror = 1,
                                     .alternate = 1, .rotate = 1, .x = WU(8), .y = -WU(6) },
                                   { .kind = WEAPON_BULLET, .bullet = BULLET_MEGA_BOLT_SMALL, .reload = 15, .mirror = 1,
                                     .alternate = 1, .rotate = 1, .x = WU(4), .y = WU(5) } } },
    /* beta and gamma: like the alpha (rotateSpeed 17 and 19 degrees); the
     * beta's two shots 4 ticks apart and the gamma's spread of 2 come out
     * together here */
    [UNIT_BETA]    = { "beta", 170, WU(3.3f), WU(9), 1, WU(3 * 60), .ai = AI_PLAYER, .targets = BOTH,
                       .build_speed = 75, .rotate_speed = 12, .accel = 10, .drag = 5,
                       .mine_tier = 1, .mine_speed = 70, .item_capacity = 50, .weapon_count = 1,
                       .weapon = { { .kind = WEAPON_BULLET, .bullet = BULLET_BETA_BOLT, .reload = 20, .shots = 2,
                                     .mirror = 1, .alternate = 1, .x = WU(3), .y = WU(1) } } },
    [UNIT_GAMMA]   = { "gamma", 220, WU(3.55f), WU(11), 1, WU(3.5f * 70), .ai = AI_PLAYER, .targets = BOTH,
                       .build_speed = 100, .rotate_speed = 14, .accel = 11, .drag = 5,
                       .mine_tier = 2, .mine_speed = 80, .item_capacity = 70, .weapon_count = 1,
                       .weapon = { { .kind = WEAPON_BULLET, .bullet = BULLET_GAMMA_BOLT, .reload = 15, .shots = 2,
                                     .inaccuracy = 2, .mirror = 1, .alternate = 1, .x = WU(1), .y = WU(2) } } },
    /* tier 4. Scepter: its main gun's 3 shots (4 ticks apart) come out
     * together; ShieldRegenFieldAbility */
    [UNIT_SCEPTER] = { "scepter", 9000, WU(0.36f), WU(22), 0, WU(8 * 27), .ai = AI_GROUND, .armor = 20, .targets = BOTH,
                       .rotate_speed = 1, .shield_field = 1, .weapon_count = 3,
                       .weapon = { { .kind = WEAPON_BULLET, .bullet = BULLET_SCEPTER, .reload = 45, .shots = 3,
                                     .inaccuracy = DEG(3), .mirror = 1, .alternate = 1, .x = WU(16), .y = WU(1) },
                                   { .kind = WEAPON_BULLET, .bullet = BULLET_SCEPTER_SMALL, .reload = 12, .mirror = 1,
                                     .alternate = 1, .rotate = 1, .x = WU(8.5f), .y = WU(6) },
                                   { .kind = WEAPON_BULLET, .bullet = BULLET_SCEPTER_SMALL, .reload = 15, .mirror = 1,
                                     .alternate = 1, .rotate = 1, .x = WU(8.5f), .y = -WU(7) } } },
    /* vela: ContinuousLaserBulletType, 35 every 5 ticks for 160 along 180,
     * healPercent 1 on our buildings. Boosting over walls, the slow while it
     * fires and its repair beam are not ported */
    [UNIT_VELA]    = { "vela", 8200, WU(0.44f), WU(24), 0, WU(180), .ai = AI_GROUND, .armor = 16, .targets = BOTH,
                       .rotate_speed = 1, .weapon_count = 1,
                       .weapon = { { .kind = WEAPON_CONTINUOUS, .reload = 155, .shots = 160 / CONTINUOUS_INTERVAL,
                                     .damage = 35, .length = WU(180), .heal = 10 } } },
    /* arkyid: three sappers (sapStrength 0.85, 40 within 55) and artillery */
    [UNIT_ARKYID]  = { "arkyid", 8000, WU(0.62f), WU(23), 0, WU(2 * 70), .ai = AI_GROUND, .legs = 1, .armor = 14,
                       .targets = BOTH, .rotate_speed = 2, .weapon_count = 4,
                       .weapon = { { .kind = WEAPON_SAP, .reload = 9, .mirror = 1, .alternate = 1, .rotate = 1,
                                     .x = WU(4), .y = WU(8), .damage = 40, .length = WU(55), .sap = 85 },
                                   { .kind = WEAPON_SAP, .reload = 14, .mirror = 1, .alternate = 1, .rotate = 1,
                                     .x = WU(9), .y = WU(6), .damage = 40, .length = WU(55), .sap = 85 },
                                   { .kind = WEAPON_SAP, .reload = 22, .mirror = 1, .alternate = 1, .rotate = 1,
                                     .x = WU(14), .damage = 40, .length = WU(55), .sap = 85 },
                                   { .kind = WEAPON_BULLET, .bullet = BULLET_ARKYID_SHELL, .reload = 45, .mirror = 1,
                                     .alternate = 1, .rotate = 1, .x = WU(9), .y = -WU(7) } } },
    [UNIT_ANTUMBRA] = { "antumbra", 7200, WU(0.8f), WU(46), 1, WU(7 * 25), .ai = AI_FLYING, .armor = 17, .targets = BOTH,
                       .rotate_speed = 1, .accel = 4, .drag = 4, .weapon_count = 3,
                       .weapon = { { .kind = WEAPON_BULLET, .bullet = BULLET_ANTUMBRA_MISSILE, .reload = 20, .mirror = 1,
                                     .alternate = 1, .rotate = 1, .x = WU(17), .y = WU(8) },
                                   { .kind = WEAPON_BULLET, .bullet = BULLET_ANTUMBRA_MISSILE, .reload = 35, .mirror = 1,
                                     .alternate = 1, .rotate = 1, .x = WU(17), .y = -WU(8) },
                                   { .kind = WEAPON_BULLET, .bullet = BULLET_ANTUMBRA_BULLET, .reload = 12, .mirror = 1,
                                     .alternate = 1, .rotate = 1, .x = WU(10), .y = WU(2) } } },
    /* quad: drops its bomb within 30 of a ground target (circleTarget);
     * carrying blocks and units (payloads) is not ported */
    [UNIT_QUAD]    = { "quad", 6000, WU(1.2f), WU(36), 1, WU(140), .ai = AI_FLYING, .armor = 10, .targets = HITS_GROUND,
                       .rotate_speed = 1, .accel = 5, .drag = 2, .circle = 1, .build_speed = 250, .weapon_count = 1,
                       .weapon = { { .kind = WEAPON_BULLET, .bullet = BULLET_QUAD_BOMB, .reload = 55, .length = WU(30) } } },
    /* tier 5. Reign: two big guns firing in turn */
    [UNIT_REIGN]   = { "reign", 24000, WU(0.4f), WU(30), 0, WU(13 * 15), .ai = AI_GROUND, .armor = 30, .targets = BOTH,
                       .rotate_speed = 1, .weapon_count = 1,
                       .weapon = { { .kind = WEAPON_BULLET, .bullet = BULLET_REIGN, .reload = 9, .mirror = 1,
                                     .alternate = 1, .x = WU(21.5f), .y = WU(1) } } },
    /* corvus: after 80 ticks of charge, a LaserBulletType of 560 along 460
     * with lightning (50) every 35 along it; healPercent 25 on our
     * buildings. It stands still while it fires (unmoving). Its reload of
     * 350 does not fit the 8-bit counter: 255. */
    [UNIT_CORVUS]  = { "corvus", 18000, WU(0.3f), WU(29), 0, WU(460), .ai = AI_GROUND, .legs = 1, .armor = 14,
                       .targets = BOTH, .rotate_speed = 1, .weapon_count = 1,
                       .weapon = { { .kind = WEAPON_CONTINUOUS, .reload = 255, .shots = 1, .charge = 80, .stop = 1,
                                     .damage = 560, .length = WU(460), .heal = 250, .lightning = 50 } } },
    /* toxopid: two shotguns (ShootSpread(2, 17)) and the cannon; the
     * splash of its legs is not ported */
    [UNIT_TOXOPID] = { "toxopid", 22000, WU(0.5f), WU(26), 0, WU(3 * 80), .ai = AI_GROUND, .legs = 1, .armor = 22,
                       .targets = BOTH, .rotate_speed = 1, .weapon_count = 2,
                       .weapon = { { .kind = WEAPON_SHRAPNEL, .reload = 30, .shots = 2, .spread = DEG(17), .mirror = 1,
                                     .alternate = 1, .rotate = 1, .x = WU(11), .y = -WU(5), .damage = 110,
                                     .length = WU(90) },
                                   { .kind = WEAPON_BULLET, .bullet = BULLET_TOXOPID_SHELL, .reload = 210, .rotate = 1,
                                     .y = -WU(14) } } },
    /* eclipse: two lasers and four flak guns */
    [UNIT_ECLIPSE] = { "eclipse", 22000, WU(0.54f), WU(58), 1, WU(230), .ai = AI_FLYING, .armor = 22, .targets = BOTH,
                       .rotate_speed = 1, .accel = 4, .drag = 4, .weapon_count = 3,
                       .weapon = { { .kind = WEAPON_LASER, .reload = 45, .mirror = 1, .alternate = 1, .rotate = 1,
                                     .x = WU(18), .y = WU(5), .damage = 115, .length = WU(230) },
                                   { .kind = WEAPON_BULLET, .bullet = BULLET_ECLIPSE_FLAK, .reload = 9, .mirror = 1,
                                     .alternate = 1, .rotate = 1, .x = WU(11), .y = WU(27) },
                                   { .kind = WEAPON_BULLET, .bullet = BULLET_ECLIPSE_FLAK, .reload = 12, .mirror = 1,
                                     .alternate = 1, .rotate = 1, .x = WU(20), .y = -WU(13) } } },
    /* oct: no weapons; a force field and a repair field for the units it
     * follows (DefenderAI). Carrying payloads and building are not ported. */
    [UNIT_OCT]     = { "oct", 24000, WU(0.8f), WU(66), 1, WU(140), .ai = AI_DEFENDER, .armor = 20, .targets = 0,
                       .rotate_speed = 1, .accel = 4, .drag = 2, .force_field = 1 },
    /* naval (UnitTypes risso, retusa): GroundAI over the water. The retusa's
     * repair beam (RepairBeamWeapon) is not ported */
    [UNIT_RISSO]   = { "risso", 280, WU(1.1f), WU(10), 0, WU(175), .ai = AI_GROUND, .naval = 1, .armor = 2,
                       .targets = BOTH, .rotate_speed = 2, .weapon_count = 2,
                       .weapon = { { .kind = WEAPON_BULLET, .bullet = BULLET_STANDARD, .reload = 13, .mirror = 1,
                                     .alternate = 1, .rotate = 1, .x = WU(4), .y = WU(1.5f) },
                                   { .kind = WEAPON_BULLET, .bullet = BULLET_RISSO_MISSILE, .reload = 25, .rotate = 1,
                                     .y = -WU(5) } } },
    [UNIT_RETUSA]  = { "retusa", 270, WU(0.9f), WU(11), 0, WU(100), .ai = AI_GROUND, .naval = 1, .armor = 3,
                       .targets = BOTH, .rotate_speed = 4, .build_speed = 150, .weapon_count = 2,
                       .weapon = { { .kind = WEAPON_BULLET, .bullet = BULLET_RETUSA_BOLT, .reload = 22, .mirror = 1,
                                     .alternate = 1, .rotate = 1, .x = WU(4.5f), .y = -WU(3.5f) },
                                   { .kind = WEAPON_BULLET, .bullet = BULLET_RETUSA_TORPEDO, .reload = 90, .shots = 3,
                                     .inaccuracy = DEG(2), .rotate = 1, .length = WU(50) } } },
};

int block_is_core(int block) {
    return block == BLOCK_CORE || block == BLOCK_CORE_FOUNDATION || block == BLOCK_CORE_NUCLEUS;
}
int core_capacity(int block) {
    return block == BLOCK_CORE_NUCLEUS ? 13000 : block == BLOCK_CORE_FOUNDATION ? 9000 : CORE_CAPACITY;
}
int core_unit(int block) {
    return block == BLOCK_CORE_NUCLEUS ? UNIT_GAMMA : block == BLOCK_CORE_FOUNDATION ? UNIT_BETA : UNIT_ALPHA;
}
int core_unit_cap(int block) {
    return block == BLOCK_CORE_NUCLEUS ? 24 : block == BLOCK_CORE_FOUNDATION ? 16 : UNIT_CAP;
}
#undef GUN

const char *unit_label(int unit) {
    static const char *const labels[UNIT_TYPE_COUNT] = {
        "Dagger", "Crawler", "Flare", "Alpha", "Mace", "Fortress", "Nova", "Pulsar", "Quasar", "Atrax", "Spiroct",
        "Horizon", "Zenith", "Mono", "Poly", "Mega", "Beta", "Gamma", "Scepter", "Vela", "Arkyid", "Antumbra",
        "Quad", "Reign", "Corvus", "Toxopid", "Eclipse", "Oct", "Risso", "Retusa",
    };
    return unit >= 0 && unit < UNIT_TYPE_COUNT ? labels[unit] : "";
}

/* Blocks.java groundFactory, airFactory (UnitPlan: unit, time, cost) */
static const FactoryDef ground_factory = {
    .items = { ITEM_SILICON, ITEM_LEAD, ITEM_COAL, ITEM_TITANIUM }, .capacity = { 60, 40, 20, 40 },
    .plan_count = 3, .power = 120,
    .plans = { { UNIT_DAGGER, 60 * 15, { 10, 10, 0, 0 } }, { UNIT_CRAWLER, 60 * 10, { 8, 0, 10, 0 } },
               { UNIT_NOVA, 60 * 40, { 30, 20, 0, 20 } } },
};
static const FactoryDef air_factory = {
    .items = { ITEM_SILICON, ITEM_LEAD }, .capacity = { 60, 30 }, .plan_count = 2, .power = 120,
    .plans = { { UNIT_FLARE, 60 * 15, { 15, 0 } }, { UNIT_MONO, 60 * 35, { 30, 15 } } },
};
/* navalFactory: capacity twice the most a plan takes */
static const FactoryDef naval_factory = {
    .items = { ITEM_SILICON, ITEM_METAGLASS, ITEM_TITANIUM }, .capacity = { 40, 70, 40 }, .plan_count = 2, .power = 120,
    .plans = { { UNIT_RISSO, 60 * 45, { 20, 35, 0 } }, { UNIT_RETUSA, 60 * 35, { 15, 0, 20 } } },
};
const FactoryDef *factory_def(int block) {
    return block == BLOCK_GROUND_FACTORY ? &ground_factory : block == BLOCK_AIR_FACTORY ? &air_factory
         : block == BLOCK_NAVAL_FACTORY ? &naval_factory : 0;
}

static const ReconstructorDef additive = {
    .items = { ITEM_SILICON, ITEM_GRAPHITE }, .amount = { 40, 40 }, .capacity = { 80, 80 },
    .time = 60 * 10, .power = 300, .count = 5,
    .from = { UNIT_NOVA, UNIT_DAGGER, UNIT_CRAWLER, UNIT_FLARE, UNIT_MONO },
    .to   = { UNIT_PULSAR, UNIT_MACE, UNIT_ATRAX, UNIT_HORIZON, UNIT_POLY },
};
static const ReconstructorDef multiplicative = {
    .items = { ITEM_SILICON, ITEM_TITANIUM, ITEM_METAGLASS }, .amount = { 130, 80, 40 }, .capacity = { 255, 160, 80 },
    .time = 60 * 30, .power = 600, .count = 5,
    .from = { UNIT_HORIZON, UNIT_MACE, UNIT_POLY, UNIT_PULSAR, UNIT_ATRAX },
    .to   = { UNIT_ZENITH, UNIT_FORTRESS, UNIT_MEGA, UNIT_QUASAR, UNIT_SPIROCT },
};
/* the original also turns bryde into sei and cyerce into aegires (naval) */
static const ReconstructorDef exponential = {
    .items = { ITEM_SILICON, ITEM_TITANIUM, ITEM_PLASTANIUM }, .amount = { 850, 750, 650 },
    .capacity = { 1700, 1500, 1300 }, .time = 60 * 60 * 3 / 2, .power = 1300,
    .liquid = LIQUID_CRYOFLUID, .liquid_use = 100, .count = 5,
    .from = { UNIT_ZENITH, UNIT_SPIROCT, UNIT_FORTRESS, UNIT_MEGA, UNIT_QUASAR },
    .to   = { UNIT_ANTUMBRA, UNIT_ARKYID, UNIT_SCEPTER, UNIT_QUAD, UNIT_VELA },
};
/* the original also turns sei into omura and aegires into navanax (naval) */
static const ReconstructorDef tetrative = {
    .items = { ITEM_SILICON, ITEM_PLASTANIUM, ITEM_SURGE_ALLOY, ITEM_PHASE_FABRIC }, .amount = { 1000, 600, 500, 350 },
    .capacity = { 2000, 1200, 1000, 700 }, .time = 60 * 60 * 4, .power = 2500,
    .liquid = LIQUID_CRYOFLUID, .liquid_use = 300, .count = 5,
    .from = { UNIT_ANTUMBRA, UNIT_ARKYID, UNIT_SCEPTER, UNIT_QUAD, UNIT_VELA },
    .to   = { UNIT_ECLIPSE, UNIT_TOXOPID, UNIT_REIGN, UNIT_OCT, UNIT_CORVUS },
};
const ReconstructorDef *reconstructor_def(int block) {
    return block == BLOCK_ADDITIVE_RECONSTRUCTOR ? &additive
         : block == BLOCK_MULTIPLICATIVE_RECONSTRUCTOR ? &multiplicative
         : block == BLOCK_EXPONENTIAL_RECONSTRUCTOR ? &exponential
         : block == BLOCK_TETRATIVE_RECONSTRUCTOR ? &tetrative : 0;
}
int reconstructor_upgrade(int block, int unit) {
    const ReconstructorDef *r = reconstructor_def(block);
    for (int i = 0; r && i < r->count; i++)
        if (r->from[i] == unit) return r->to[i];
    return -1;
}

#define NEVER 1000000
/* Waves.java default groups for the unit types of this port. The "effect"
 * (overdrive) and "items" of some groups are not ported. */
const SpawnGroup spawn_groups[] = {
    /* type        begin end   amount spacing max scaling shieldScaling shields */
    { UNIT_DAGGER,  0,  10,    1, 1, 30, 20,  0,   0 },
    { UNIT_CRAWLER, 4,  13,    2, 1, 40, 15,  0,   0 },
    { UNIT_FLARE,   12, 16,    1, 1, 40, 10,  0,   0 },
    { UNIT_DAGGER,  11, NEVER, 1, 2, 4,  17, 25,   0 },
    { UNIT_PULSAR,  13, NEVER, 1, 3, 25, 5,   0,   0 },
    { UNIT_MACE,    7,  30,    1, 3, 100, 20, 0,   0 },
    { UNIT_DAGGER,  12, NEVER, 4, 2, 14, 10, 20,   0 },
    { UNIT_MACE,    28, 40,    1, 3, 100, 10, 20,  0 },
    { UNIT_SPIROCT, 45, NEVER, 1, 3, 10, 10, 30, 100 },
    { UNIT_PULSAR,  120, NEVER, 5, 2, 100, 30, 0,  0 },
    { UNIT_FLARE,   16, NEVER, 1, 2, 20, 10, 20,   0 },
    { UNIT_QUASAR,  82, NEVER, 4, 3, 100, 30, 30,  0 },
    { UNIT_PULSAR,  41, NEVER, 1, 5, 25, 30, 0,  640 },
    { UNIT_FORTRESS, 40, NEVER, 2, 5, 20, 20, 30,  0 },
    { UNIT_NOVA,    35, 60,    4, 3, 100, NEVER, 0, 0 },
    { UNIT_DAGGER,  42, 130,   4, 3, 30, 10,  0,   0 },
    { UNIT_HORIZON, 40, NEVER, 2, 2, 100, 20, 20,  0 },
    { UNIT_FLARE,   50, NEVER, 4, 5, 20, 30, 10, 100 },
    { UNIT_ZENITH,  50, NEVER, 2, 5, 16, 30, 30,   0 },
    { UNIT_NOVA,    53, NEVER, 2, 4, 100, 30, 30,  0 },
    { UNIT_ATRAX,   31, NEVER, 4, 3, 100, 10, 10,  0 },
    { UNIT_HORIZON, 90, NEVER, 2, 4, 100, 30, 30, 40 },
    { UNIT_SCEPTER, 41, NEVER, 1, 30, 100, 10, 30, 0 },
    { UNIT_ANTUMBRA, 120, NEVER, 1, 40, 100, 10, 30, 0 },
    { UNIT_VELA,    100, NEVER, 1, 30, 100, 10, 30, 0 },
    { UNIT_REIGN,    81, NEVER, 1, 40, 100, 10, 30, 0 },
    { UNIT_CORVUS,  145, NEVER, 1, 35, 100, 10, 30, 100 },
    { UNIT_TOXOPID, 210, NEVER, 1, 35, 100, 10, 35, 1000 },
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
