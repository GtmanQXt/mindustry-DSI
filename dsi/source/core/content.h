/*
 * Mindustry DSi - content definitions (items, floors, ores, blocks).
 *
 * C port of the content classes from the original Mindustry project:
 *   core/src/mindustry/content/Items.java
 *   core/src/mindustry/content/Blocks.java
 * Original project: https://github.com/Anuken/Mindustry (GPLv3)
 *
 * This file is part of Mindustry DSi and is distributed under the
 * GNU General Public License v3.0. See LICENSE in the repository root.
 */
#ifndef MDSI_CONTENT_H
#define MDSI_CONTENT_H

#include <stdint.h>

typedef enum {
    ITEM_NONE = 0,
    ITEM_COPPER,
    ITEM_LEAD,
    ITEM_SAND,
    ITEM_COAL,
    ITEM_GRAPHITE,    /* crafted only, like everything after it (drills never mine them) */
    ITEM_SILICON,
    ITEM_TITANIUM,    /* mined (hardness 3: pneumatic drill) */
    ITEM_THORIUM,     /* mined (hardness 4: laser drill) */
    ITEM_PLASTANIUM,
    ITEM_PHASE_FABRIC,
    ITEM_PYRATITE,
    ITEM_METAGLASS,
    ITEM_SCRAP,       /* mined from scrap ore */
    ITEM_SPORE_POD,
    ITEM_BLAST_COMPOUND,
    ITEM_SURGE_ALLOY,
    ITEM_COUNT
} ItemId;

/* Liquids.java (Serpulo's four) */
typedef enum {
    LIQUID_NONE = 0,
    LIQUID_WATER,
    LIQUID_SLAG,
    LIQUID_OIL,
    LIQUID_CRYOFLUID,
    LIQUID_COUNT
} LiquidId;

typedef struct {
    const char *name;
    const char *label;
    uint32_t color;       /* 0xRRGGBB */
    uint8_t heat_capacity;/* x100 */
    uint8_t temperature;  /* x100 */
    uint8_t flammability; /* x100 */
    uint8_t coolant;      /* usable as turret coolant (ConsumeCoolant) */
} LiquidDef;
extern const LiquidDef liquid_defs[LIQUID_COUNT];

/* Liquid amounts are kept in 1/32 of the original's units (a tank's 1800
 * still fits in 16 bits); rates are per second, LIQ() of the original's
 * per-tick amount times 60, and liquid_per_tick() spreads them over the
 * ticks exactly. */
#define LIQ_UNIT 32
#define LIQ(x)   ((int)((x) * LIQ_UNIT + 0.5f))
#define LIQ_RATE(per_tick) ((int)((per_tick) * 60 * LIQ_UNIT + 0.5f))
static inline int liquid_per_tick(int per_second, uint32_t tick) {
    uint32_t t = tick % 60;
    return (int)((uint32_t)per_second * (t + 1) / 60 - (uint32_t)per_second * t / 60);
}

/* Floors: the first ones have variants and can hold ores; the liquid ones
 * (Blocks.java water, deepwater, tar, sandWater, darksandWater) have one
 * picture and no ores */
typedef enum {
    FLOOR_STONE = 0,
    FLOOR_SAND,
    FLOOR_DARKSAND,
    FLOOR_SHALLOW_WATER,
    FLOOR_DEEP_WATER,
    FLOOR_TAR,
    FLOOR_SAND_WATER,
    FLOOR_DARKSAND_WATER,
    FLOOR_BASALT,         /* around the hot rocks */
    FLOOR_HOTROCK,
    FLOOR_MAGMAROCK,
    FLOOR_SNOW,           /* the campaign maps' floors (their ores are drawn over */
    FLOOR_ICE,            /* them at run time, gfx_floor_edge) */
    FLOOR_MOSS,
    FLOOR_COUNT
} FloorId;
/* the look of a rock (BLOCK_ROCK): Tile.aux. The campaign maps' static
 * walls: stone-wall, snow-wall, ice-wall, spore-wall, dune-wall */
enum { ROCK_STONE = 0, ROCK_SNOW, ROCK_ICE, ROCK_SPORE, ROCK_DUNE, ROCK_STYLES };
#define FLOOR_ORE_COUNT 3   /* floors with variants and ores */

typedef struct {
    const char *name;
    uint8_t liquid;       /* liquidDrop (pumps) */
    uint8_t liquid_mul;   /* liquidMultiplier x100 */
    uint8_t deep;         /* isDeep: nothing is built there, ground units go round */
    uint8_t speed;        /* speedMultiplier x100 for ground units */
    uint8_t oil;          /* Attribute.oil x100 (oil extractor) */
    uint8_t heat;         /* Attribute.heat x100 (thermal generator) */
} FloorDef;
extern const FloorDef floor_defs[FLOOR_COUNT];

typedef enum {
    ORE_NONE = 0,
    ORE_COPPER,
    ORE_LEAD,
    ORE_COAL,
    ORE_TITANIUM,
    ORE_THORIUM,
    ORE_SCRAP,
    ORE_COUNT
} OreId;

typedef enum {
    BLOCK_AIR = 0,
    BLOCK_ROCK,       /* static environment wall, not buildable */
    BLOCK_CORE,       /* core shard, 3x3; every tile of it is BLOCK_CORE */
    BLOCK_CONVEYOR,
    BLOCK_JUNCTION,
    BLOCK_ROUTER,
    BLOCK_SORTER,     /* configured with an item (Tile.aux) */
    BLOCK_DRILL,      /* mechanical drill, 2x2 */
    BLOCK_GRAPHITE_PRESS, /* 2x2, 2 coal -> 1 graphite */
    BLOCK_WALL_COPPER,
    BLOCK_DUO,        /* turret, shoots copper or graphite */
    BLOCK_SPAWN,      /* enemy spawn point (an overlay in the original) */
    BLOCK_BRIDGE,     /* bridge conveyor: rot = link direction, aux = link distance */
    BLOCK_OVERFLOW_GATE,
    BLOCK_UNDERFLOW_GATE,
    BLOCK_WALL_COPPER_LARGE, /* 2x2 */
    BLOCK_COMBUSTION_GENERATOR,
    BLOCK_POWER_NODE,
    BLOCK_SILICON_SMELTER,   /* 2x2, coal + 2 sand + power -> silicon */
    BLOCK_SCATTER,    /* 2x2 turret, air only: flak from lead */
    BLOCK_HAIL,       /* artillery turret, ground only: graphite or silicon shells */
    BLOCK_PNEUMATIC_DRILL,   /* 2x2, tier 3 (titanium) */
    BLOCK_LASER_DRILL,       /* 3x3, tier 4 (thorium), needs power */
    BLOCK_PYRATITE_MIXER,    /* 2x2: coal + 2 lead + 2 sand + power -> pyratite */
    BLOCK_PLASTANIUM_COMPRESSOR, /* 2x2: 2 titanium + power -> plastanium */
    BLOCK_PHASE_WEAVER,      /* 2x2: 4 thorium + 10 sand + power -> phase fabric */
    BLOCK_SCORCH,     /* flamethrower, coal */
    BLOCK_ARC,        /* lightning, power */
    BLOCK_LANCER,     /* 2x2, charged laser, power */
    BLOCK_PARALLAX,   /* 2x2, tractor beam on air units, power */
    BLOCK_SEGMENT,    /* 2x2, point defense: shoots down bullets, power */
    BLOCK_SALVO,      /* 2x2, salvos of 4 */
    BLOCK_RIPPLE,     /* 3x3, artillery, 4 shells */
    BLOCK_FUSE,       /* 3x3, shrapnel, titanium or thorium */
    BLOCK_SWARMER,    /* 2x2, homing missiles, pyratite */
    BLOCK_CYCLONE,    /* 3x3, flak, plastanium */
    /* walls (Wall): only health; phase walls deflect bullets, surge walls
     * shoot lightning when hit */
    BLOCK_TITANIUM_WALL,
    BLOCK_TITANIUM_WALL_LARGE,
    BLOCK_PLASTANIUM_WALL,
    BLOCK_PLASTANIUM_WALL_LARGE,
    BLOCK_THORIUM_WALL,
    BLOCK_THORIUM_WALL_LARGE,
    BLOCK_PHASE_WALL,
    BLOCK_PHASE_WALL_LARGE,
    BLOCK_SURGE_WALL,
    BLOCK_SURGE_WALL_LARGE,
    BLOCK_DOOR,       /* aux: open (units walk through) */
    BLOCK_DOOR_LARGE,
    /* effect */
    BLOCK_MENDER,     /* MendProjector: heals blocks around it */
    BLOCK_MEND_PROJECTOR,
    BLOCK_OVERDRIVE_PROJECTOR, /* speeds up the blocks around it */
    BLOCK_FORCE_PROJECTOR,     /* shield that stops enemy bullets */
    BLOCK_SHOCK_MINE,
    BLOCK_CONTAINER,  /* StorageBlock: timer = storage slot */
    BLOCK_VAULT,
    /* distribution */
    BLOCK_TITANIUM_CONVEYOR,
    BLOCK_INVERTED_SORTER,
    BLOCK_UNLOADER,   /* aux: item to take (0 = any) */
    /* crafting */
    BLOCK_KILN,
    BLOCK_PULVERIZER,
    BLOCK_SURGE_SMELTER,
    BLOCK_BLAST_MIXER,
    BLOCK_INCINERATOR,
    BLOCK_SILICON_CRUCIBLE,
    /* power */
    BLOCK_SOLAR_PANEL,
    BLOCK_LARGE_SOLAR_PANEL,
    BLOCK_BATTERY,    /* timer: stored power units, progress: hundredths */
    BLOCK_BATTERY_LARGE,
    BLOCK_POWER_NODE_LARGE,
    BLOCK_SURGE_TOWER,
    BLOCK_RTG_GENERATOR,
    /* liquids: amounts in Tile.liquid / liquid_amount; blocks that take one
     * liquid and give another keep the output in the tile of part 1 */
    BLOCK_MECHANICAL_PUMP,
    BLOCK_ROTARY_PUMP,
    BLOCK_IMPULSE_PUMP,
    BLOCK_CONDUIT,
    BLOCK_PULSE_CONDUIT,
    BLOCK_PLATED_CONDUIT,
    BLOCK_LIQUID_ROUTER,
    BLOCK_LIQUID_CONTAINER,
    BLOCK_LIQUID_TANK,
    BLOCK_LIQUID_JUNCTION,
    BLOCK_BRIDGE_CONDUIT, /* rot = link direction, aux = link distance */
    BLOCK_PHASE_CONDUIT,
    BLOCK_WATER_EXTRACTOR,
    BLOCK_CULTIVATOR,
    BLOCK_OIL_EXTRACTOR,
    BLOCK_SPORE_PRESS,
    BLOCK_MELTER,
    BLOCK_SEPARATOR,      /* slot_item[0..3]: the results made */
    BLOCK_DISASSEMBLER,
    BLOCK_CRYOFLUID_MIXER,
    BLOCK_COAL_CENTRIFUGE,
    BLOCK_STEAM_GENERATOR,
    BLOCK_DIFFERENTIAL_GENERATOR,
    BLOCK_THORIUM_REACTOR,/* timer: heat x10000, progress: thorium */
    BLOCK_WAVE,           /* liquid turrets: the liquid is the ammo */
    BLOCK_TSUNAMI,
    /* units (UnitFactory, Reconstructor): rot = output direction; the
     * origin keeps the plan in aux, the progress in timer (ticks, the
     * hundredths in slot_time[1]), the items in slot_item[] (by the slots of
     * factory_def / reconstructor_def) and the unit inside (UnitTypeId + 1)
     * in progress; a reconstructor sets slot_time[0] when it is done */
    BLOCK_GROUND_FACTORY,
    BLOCK_AIR_FACTORY,
    BLOCK_ADDITIVE_RECONSTRUCTOR,
    BLOCK_MULTIPLICATIVE_RECONSTRUCTOR,   /* 5x5 */
    /* the 4x4 turrets */
    BLOCK_SPECTRE,
    BLOCK_MELTDOWN,       /* LaserTurret: slot_time[3] = firing ticks left */
    BLOCK_FORESHADOW,
    /* the rest of Serpulo, part 1 */
    BLOCK_DISTRIBUTOR,    /* 2x2 Router: item in the origin; aux = side it came
                             from (dump_around position + 1) */
    BLOCK_ARMORED_CONVEYOR,
    BLOCK_PHASE_CONVEYOR, /* ItemBridge: like the bridge conveyor, with power */
    BLOCK_MULTI_PRESS,
    BLOCK_OVERDRIVE_DOME, /* slot_item[0] phase fabric, [1] silicon; timer: use */
    BLOCK_BLAST_DRILL,
    BLOCK_IMPACT_REACTOR, /* timer: warmup (IMPACT_WARMUP_MAX = 1); progress:
                             blast compound; slot_time[0..1]: item use ticks */
    BLOCK_REPAIR_POINT,   /* RepairTurret: rot = head angle, aux = unit + 1,
                             timer = healing x100, slot_time[0] = strength % */
    BLOCK_REPAIR_TURRET,
    BLOCK_DIODE,          /* PowerDiode: moves battery charge from back to front */
    /* ConstructBlock (one per size, like the original's consBlocks): a
     * block being built or taken down. Origin tile: aux = the block, rot =
     * its rotation, item = its configuration (sorter filter), timer << 8 |
     * slot_time[0] = progress (0..CONSTRUCT_MAX), flags & CONSTRUCT_BREAKING
     * while it is taken down; health out of 10 */
    BLOCK_CONSTRUCT1,
    BLOCK_CONSTRUCT2,
    BLOCK_CONSTRUCT3,
    BLOCK_CONSTRUCT4,
    BLOCK_CONSTRUCT5,
    /* more of Serpulo (after the sites, so saved ids do not move) */
    BLOCK_PLASTANIUM_CONVEYOR, /* StackConveyor: item = the stack's item, progress =
                                  how many, timer = cooldown (STACK_*), aux = link
                                  (0 none, 1 itself, 2 + d: came from direction d) */
    BLOCK_MASS_DRIVER,    /* 3x3; timer = storage slot, aux = state (DRIVER_*),
                             slot_item[0] / [1] = link x + 1 / y, slot_item[2..3] /
                             slot_time[2..3] = shooters waiting (x + 1, y),
                             progress = reload ticks left, liquid_amount = head
                             angle (65536 a turn, 0 right) */
    BLOCK_CORE_FOUNDATION,/* core upgrades (CoreBlock): placed over a smaller */
    BLOCK_CORE_NUCLEUS,   /* core, which they replace at once */
    BLOCK_THERMAL_GENERATOR,
    BLOCK_SCRAP_WALL,
    BLOCK_SCRAP_WALL_LARGE,
    BLOCK_SCRAP_WALL_HUGE,
    BLOCK_SCRAP_WALL_GIGANTIC,
    BLOCK_EXPONENTIAL_RECONSTRUCTOR,
    BLOCK_TETRATIVE_RECONSTRUCTOR,
    BLOCK_NAVAL_FACTORY,  /* UnitFactory (floating): risso, retusa */
    /* payload blocks (units only): origin aux = unit + 1, timer = ticks
     * along the block (0..PAYLOAD_MOVE), slot_item[0] = side it came in by
     * (direction from the center), slot_item[1] = router: output picked
     * (0xff not yet) */
    BLOCK_PAYLOAD_CONVEYOR,
    BLOCK_PAYLOAD_ROUTER,
    /* LaunchPad: item = the item it holds, timer = items, slot_time[0..1] =
     * launch counter; the destination is World.launch_dest */
    BLOCK_ADVANCED_LAUNCH_PAD,
    BLOCK_LANDING_PAD,    /* aux = item to receive + 1, timer = state ticks,
                             progress = state (LANDING_*), item/slot: stock */
    BLOCK_INTERPLANETARY_ACCELERATOR, /* slot_item[] / slot_time[]: items (hundreds,
                             units), timer = charge, progress = charge %, aux = done */
    /* logic (logic.h): processors, memory and messages keep their slot of
     * World.logic in timer (slot + 1, 0 = none yet) */
    BLOCK_MESSAGE,
    BLOCK_SWITCH,         /* aux = on */
    BLOCK_MICRO_PROCESSOR,
    BLOCK_LOGIC_PROCESSOR,
    BLOCK_HYPER_PROCESSOR,
    BLOCK_MEMORY_CELL,
    BLOCK_MEMORY_BANK,
    BLOCK_LOGIC_DISPLAY,  /* the picture is not saved (logic.c keeps it) */
    BLOCK_LARGE_LOGIC_DISPLAY,
    BLOCK_TILE_LOGIC_DISPLAY,
    BLOCK_ILLUMINATOR,    /* aux = off; slot_item[0..2] = colour, [3] = colour set */
    BLOCK_COUNT
} BlockId;

typedef struct {
    const char *name;     /* internal name, same as the original content name */
    const char *label;    /* name shown in the UI (Spanish) */
    uint8_t buildable;    /* can the player place it */
    uint8_t rotatable;
    uint8_t size;         /* width/height in tiles (multiblocks: 2, 3) */
    uint8_t solid;        /* units cannot walk through it */
    uint8_t under_bullets;/* bullets fly over it unless aimed at it */
    uint16_t health;      /* 0 = indestructible */
    uint16_t cost[ITEM_COUNT];
} BlockDef;

typedef struct {
    const char *name;
    const char *label;
    uint32_t color;       /* 0xRRGGBB, from Items.java */
    uint8_t hardness;     /* from Items.java, slows drills down */
    uint8_t flammability; /* x100, burned by combustion generators */
    uint8_t minable;      /* found as ore or floor (drills, the ship) */
} ItemDef;

extern const BlockDef block_defs[BLOCK_COUNT];
/* blocks with buildable = 1 (all but air, rock, the core, the spawn and
 * the construction sites) */
#define BUILDABLE_COUNT (BLOCK_COUNT - 9)
#define block_is_construct(b) ((b) >= BLOCK_CONSTRUCT1 && (b) <= BLOCK_CONSTRUCT5)
#define CONSTRUCT_HEALTH 10                     /* ConstructBlock: health = 10 */
#define CONSTRUCT_MAX ((uint32_t)60000 << 8)    /* progress when finished */
#define CONSTRUCT_BREAKING 1                    /* Tile.flags */
#define TILE_DERELICT 0x40                      /* Tile.flags: every tile of an abandoned building (Team.derelict) */
#define TILE_BOULDER 0x80                       /* Tile.flags: a boulder prop on an air tile (Prop, breakable by building) */
#define BUILD_RANGE WU(220)                     /* Vars.buildingRange */
/* Block.buildTime in tenths of a tick: the items' Item.cost times their
 * amounts (20 ticks with none), times buildCostMultiplier */
int32_t block_build_time10(int block);
extern const ItemDef item_defs[ITEM_COUNT];

/* Category of the placement menu (Category.java), in the original's order
 * (logic has no blocks in this port). */
typedef enum {
    CAT_TURRET = 0,
    CAT_PRODUCTION,
    CAT_DISTRIBUTION,
    CAT_LIQUID,
    CAT_POWER,
    CAT_DEFENSE,
    CAT_CRAFTING,
    CAT_UNITS,
    CAT_EFFECT,
    CAT_LOGIC,
    CAT_COUNT
} CategoryId;
extern const uint8_t block_category[BLOCK_COUNT];   /* CategoryId of buildable blocks */
extern const char *const category_labels[CAT_COUNT];

/* Tech tree (SerpuloTechTree.java, the part with this port's blocks).
 * parent == BLOCK_CORE and no cost: unlocked from the start. parent ==
 * BLOCK_AIR: not in the tree (not buildable). The cost is the original's
 * Block.researchRequirements(): round(60 + amount^1.11 * 20, 10), rounded
 * again by UI.roundAmount, times researchCostMultiplier. */
/* The campaign's sectors (SectorPresets.java, the ones of this port) */
typedef enum {
    SECTOR_GROUND_ZERO = 0,
    SECTOR_FROZEN_FOREST,
    SECTOR_CRATERS,           /* crateredBattleground */
    SECTOR_BIOMASS_FACILITY,
    SECTOR_COUNT
} SectorId;

typedef struct {
    uint8_t parent;               /* BlockId */
    uint32_t cost[ITEM_COUNT];   /* World.research_done counts the ones over 65535 in hundreds */
    uint16_t requires;            /* Research objective: TechContent to research first, 0 = none */
    uint8_t sector;               /* SectorComplete objective (campaign only): SectorId + 1, 0 = none */
} TechNode;
extern const TechNode tech_tree[BLOCK_COUNT];
#define RESEARCH_SCALE(b, i) (tech_tree[b].cost[i] > 0xffffu ? 100 : 1)

/* What a tech tree node holds: a block (its BlockId), or an item
 * (TECH_ITEM + ItemId) like the original's nodeProduce(), unlocked when the
 * item first reaches the core. */
typedef uint16_t TechContent;
#define TECH_ITEM 256
#define TECH_LIQUID (TECH_ITEM + 32)   /* + LiquidId: nodeProduce(Liquids.*) */
#define TECH_END (TECH_LIQUID + LIQUID_COUNT)
#define TECH_IS_ITEM(c) ((c) >= TECH_ITEM && (c) < TECH_LIQUID)
#define TECH_IS_LIQUID(c) ((c) >= TECH_LIQUID)
#define TECH_IS_PRODUCE(c) ((c) >= TECH_ITEM)   /* an item or a liquid: unlocked by getting it */
_Static_assert(ITEM_COUNT <= 32, "items overlap liquids in TechContent");
extern const TechContent liquid_tech_parent[LIQUID_COUNT];
const char *tech_label(TechContent c);
extern const TechContent item_tech_parent[ITEM_COUNT];   /* TechContent; 0 = not in the tree */
/* parent node of a block or item (BLOCK_CORE under the root), 0 if none */
TechContent tech_parent(TechContent c);
/* The tree's nodes in the original's order (the core first): children are
 * laid out in this order. */
#define THERMAL_POWER 180   /* ThermalGenerator.powerProduction 1.8 per unit of heat */
#define TECH_NODE_COUNT 159
extern const TechContent tech_order[TECH_NODE_COUNT];
/* Item.cost x10 (copper 0.5, lead 0.7...): weighs each item in the
 * research progress percentage */
extern const uint8_t item_research_weight[ITEM_COUNT];

/* Item a drill extracts from a floor/ore combination (ITEM_NONE if nothing). */
ItemId content_drop(FloorId floor, OreId ore);

/* Drills (Drill.java): tier = hardest item mined, drillTime, power use
 * (hundredths per tick, 0 = none) */
typedef struct {
    uint8_t tier;
    uint16_t drill_time;
    uint16_t power;
    uint8_t capacity;     /* itemCapacity (0 = DRILL_CAPACITY) */
} DrillDef;
const DrillDef *drill_def(int block);    /* NULL if not a drill */

/* GenericCrafter: inputs (up to 4 items), power, craft time, output item.
 * The origin tile keeps the inputs in slot_item[0..3] and slot_time[0..3]
 * (crafters with 4 inputs), the output in `item` and the craft progress in
 * timer. A liquid input is used while it works (per second, LIQ_RATE), in
 * the origin tile; a liquid output is made while it works, in the origin
 * tile, or in part 1 when there is also a liquid input. */
#define CRAFTER_INPUTS 4
typedef struct {
    uint8_t in_item[CRAFTER_INPUTS], in_amount[CRAFTER_INPUTS];
    uint16_t power;       /* hundredths per tick */
    uint16_t craft_time;
    uint8_t out_item, out_amount;
    uint8_t capacity;     /* itemCapacity */
    uint8_t in_liquid, out_liquid;
    uint16_t in_rate, out_rate;   /* LIQ_RATE */
    uint8_t oil_floor;    /* Fracker: speed from Attribute.oil of the floor under it */
} CrafterDef;
const CrafterDef *crafter_def(int block);  /* NULL for other blocks */

/* Power blocks (PowerNode, Battery, SolarGenerator, ConsumeGenerator) */
typedef struct {
    uint8_t range;        /* laserRange, tiles */
    uint8_t links;        /* maxNodes */
} NodeDef;
const NodeDef *node_def(int block);         /* NULL if not a power node */
int power_production(int block);            /* constant producers (solar), hundredths per tick */
int battery_capacity(int block);            /* power units, 0 if not a battery */
int storage_capacity(int block);            /* items of each kind, 0 if not storage */
int block_power_use(int block);             /* constant consumers, hundredths per tick */

/* Liquid blocks. Capacity in whole units (liquidCapacity), pressure x1000
 * (liquidPressure). */
int liquid_capacity(int block);             /* 0 = no liquids */
int liquid_pressure(int block);
int block_is_conduit(int block);            /* Conduit: moves its liquid forward */
int block_is_liquid_bridge(int block);
int bridge_range(int block);                /* item and liquid bridges */
/* Pump (per tile with the liquid) and SolidPump/Fracker output, LIQ_RATE;
 * pump power use */
int pump_rate(int block);
int pump_power(int block);
/* Separator: results with their weights */
typedef struct {
    uint8_t item[4], weight[4];
    uint8_t in_item;      /* scrap for the disassembler */
    uint16_t slag_rate;   /* LIQ_RATE */
    uint16_t power, craft_time;
    uint8_t capacity;
} SeparatorDef;
const SeparatorDef *separator_def(int block);
/* ConsumeGenerator with a liquid: item (0 = flammable ones), its duration,
 * power, liquid used */
typedef struct {
    uint8_t item;
    uint16_t duration;
    uint16_t power;       /* hundredths per tick */
    uint8_t liquid;
    uint16_t rate;        /* LIQ_RATE */
} LiquidGeneratorDef;
const LiquidGeneratorDef *liquid_generator_def(int block);

/* MendProjector: every reload ticks, heals the blocks in range by
 * heal_percent of their health; the boost item adds boost_percent and
 * boost_range, one item every 400 ticks. */
typedef struct {
    uint16_t reload, range;   /* range in sub units */
    uint8_t heal_percent, boost_percent;
    uint16_t boost_range;
    uint8_t boost_item;
    uint16_t power;
} MendDef;
const MendDef *mend_def(int block);

/* generic blocks: is it a wall (Wall, Door), its door state */
int block_is_wall(int block);
int block_is_door(int block);
int block_is_conveyor(int block);
int block_is_sorter(int block);

/* Simulation constants (ticks are 1/60 s, like the original). */
#define PROGRESS_MAX        64   /* a conveyor's front item, as Tile.progress */
/* Conveyor.java: up to 3 items on a tile (capacity), at least itemSpace
 * 0.4 of a tile apart, moving `speed` of a tile a tick; positions in
 * hundredths of a tile */
#define CONVEYOR_CAPACITY    3
#define CONVEYOR_ONE       100   /* a whole tile */
#define CONVEYOR_SPACE      40   /* itemSpace 0.4 */
#define CONVEYOR_SPEED       3   /* speed 0.03 (displayed 4.2 items/s) */
#define DRILL_TIME         600   /* Drill.drillTime of the mechanical drill */
#define DRILL_HARDNESS_MUL  50   /* Drill.hardnessDrillMultiplier */
#define DRILL_CAPACITY      10   /* itemCapacity of the mechanical drill */
#define ROUTER_DELAY         8   /* ticks an item waits inside a router */
#define JUNCTION_DELAY      16   /* ticks an item spends crossing a junction */
#define PRESS_CRAFT_TIME    90   /* graphite press craftTime */
#define PRESS_COAL_USE       2   /* coal consumed per craft */
#define PRESS_CAPACITY      10   /* itemCapacity of the graphite press */
#define CORE_CAPACITY     4000   /* itemCapacity of core shard */
#define CORE_CAPACITY_MAX 1000000 /* with every storage block linked to it */
#define CORE_SIZE            3   /* the shard's */
/* the cores (CoreBlock): shard, foundation, nucleus */
int block_is_core(int block);
int core_capacity(int block);    /* itemCapacity */
int core_unit(int block);        /* unitType: the player's ship */
int core_unit_cap(int block);    /* unitCapModifier */
#define MAX_BLOCK_SIZE       5

/* Bridge conveyor (BufferedItemBridge "bridge-conveyor"); the phase
 * conveyor (ItemBridge) moves one item every PHASE_TRANSPORT_TIME ticks
 * with power, at most BRIDGE_CAPACITY inside */
#define PHASE_TRANSPORT_TIME 2
#define PHASE_CONVEYOR_POWER 30
int block_is_item_bridge(int block);
#define BRIDGE_RANGE         4   /* range: tiles to the linked bridge */
#define MAX_BRIDGE_RANGE    12   /* the phase conduit's */
#define BRIDGE_TIME         74   /* speed: ticks an item spends in the buffer */
#define BRIDGE_BUFFER       14   /* bufferCapacity */
#define BRIDGE_CAPACITY     10   /* itemCapacity: items waiting to enter the buffer */
#define BRIDGE_MOVE_TIME     4   /* timerAccept: one item out every 4 ticks */
#define MAX_BRIDGES        512   /* bridges with a buffer (64 up to save version 12) */

/* Plastanium conveyor (StackConveyor): speed 4/60, recharge 2; the
 * cooldown counts in 1/STACK_ONE */
#define STACK_ONE         6000
#define STACK_RECHARGE   (2 * STACK_ONE)
#define STACK_SPEED        400   /* 4/60 of STACK_ONE a tick */
#define STACK_CAPACITY      10
enum { STACK_MOVE = 0, STACK_LOAD = 1, STACK_UNLOAD = 2 };

/* Mass driver: itemCapacity 120, reload 200, range 440, minDistribute 10,
 * rotateSpeed 5, bullet speed 5.5 and lifetime 200, consumePower(1.75) */
#define DRIVER_CAPACITY    120
#define DRIVER_RELOAD      200
#define DRIVER_RANGE       WU(440)
#define DRIVER_MIN          10
#define DRIVER_POWER       175
#define DRIVER_ROTATE_SPEED 910  /* 5 degrees in 1/65536 of a turn */
#define DRIVER_NEAR        364   /* Angles.near(.., 2 degrees) */
#define DRIVER_TRANSLATION WU(7)
#define DRIVER_HIT_DST     WU(7)
#define DRIVER_BOLT_SPEED  WU(5.5f)
#define DRIVER_BOLT_LIFE   200
enum { DRIVER_IDLE = 0, DRIVER_ACCEPTING = 1, DRIVER_SHOOTING = 2 };

/* Power, in hundredths of a power unit per tick (the original's units) */
#define GENERATOR_POWER    100   /* combustion generator powerProduction = 1 */
#define GENERATOR_ITEM_DURATION 120
#define GENERATOR_CAPACITY  10
#define NODE_LASER_RANGE     6   /* power node laserRange, tiles */
#define NODE_MAX_LINKS      10   /* maxNodes */
#define SMELTER_POWER       50   /* consumePower(0.5) */
#define SMELTER_CRAFT_TIME  40
#define SMELTER_COAL_USE     1
#define SMELTER_SAND_USE     2
#define SMELTER_CAPACITY    10
#define TITANIUM_CONVEYOR_SPEED 8    /* speed 0.08 (displayed 11 items/s) */

/* ShockMine (Blocks.java shockMine) */
#define SHOCK_MINE_COOLDOWN    80
#define SHOCK_MINE_DAMAGE      25
#define SHOCK_MINE_TILE_DAMAGE  7
#define SHOCK_MINE_LENGTH      10
#define SHOCK_MINE_TENDRILS     4

/* ForceProjector (Blocks.java forceProjector), x10 */
#define SHIELD_RADIUS        WU(101.7f)
#define SHIELD_PHASE_RADIUS  WU(80)
#define SHIELD_HEALTH        7500
#define SHIELD_PHASE_HEALTH  4000
#define SHIELD_COOLDOWN        15   /* cooldownNormal 1.5 */
#define SHIELD_COOLDOWN_BROKEN  4   /* cooldownBrokenBase 0.35 */
#define SHIELD_PHASE_USE      350   /* phaseUseTime */
/* OverdriveProjector */
#define OVERDRIVE_RANGE      WU(80)
#define OVERDRIVE_PHASE_RANGE WU(20)
#define OVERDRIVE_BOOST       150   /* speedBoost, % */
#define OVERDRIVE_PHASE_BOOST  75
#define BOOST_USE_TIME        400   /* useTime of the boost items */
/* the overdrive dome: speedBoost 2.5, range 200, needs phase fabric and
 * silicon (one of each every 300 ticks) */
#define DOME_RANGE           WU(200)
#define DOME_BOOST            250
#define DOME_USE_TIME         300
#define DOME_POWER           1000
#define DOME_CAPACITY          10
/* ImpactReactor: needs 25 power a tick, blast compound (one every 140
 * ticks) and cryofluid (0.25 a tick) to warm up (lerp 0.001 a tick
 * towards 1, back 0.01 a tick otherwise); makes 130 * warmup^5 */
#define IMPACT_WARMUP_MAX   60000
#define IMPACT_POWER        13000
#define IMPACT_POWER_USE     2500
#define IMPACT_ITEM_DURATION  140
#define IMPACT_CAPACITY        10
#define IMPACT_EXPLOSION_RADIUS 23  /* tiles; explodes with warmup >= 0.3 */
#define IMPACT_EXPLOSION_DAMAGE (1900 * 4)
/* RepairTurret: repairSpeed x100, range, power (repair point, repair turret) */
typedef struct {
    uint16_t speed;       /* repairSpeed x100, health a tick */
    int32_t range;        /* repairRadius, sub */
    uint16_t power;       /* hundredths a tick */
    uint8_t coolant_mul;  /* coolantMultiplier x10 (0 = no coolant) */
    uint16_t coolant;     /* coolantUse, LIQ_RATE */
} RepairDef;
const RepairDef *repair_def(int block);
/* RTG generator: powerProduction 4.5, itemDuration 14 s (phase fabric 21 s) */
#define RTG_POWER             450
#define RTG_THORIUM_TIME      840
#define RTG_PHASE_TIME      12600
#define UNLOADER_DELAY          5   /* speed 60 / 11 ticks */
/* NuclearReactor (thorium reactor) */
#define REACTOR_POWER        1500   /* powerProduction 15 x fullness */
#define REACTOR_CAPACITY       30   /* itemCapacity */
#define REACTOR_ITEM_DURATION 360
#define REACTOR_HEATING        50   /* 0.005 per tick x fullness, heat x10000 */
#define REACTOR_COOLANT_POWER  1250 /* 0.125 heat per unit of coolant, x10000 */
#define REACTOR_EXPLOSION_RADIUS 19 /* tiles */
#define REACTOR_EXPLOSION_DAMAGE 5000
/* LiquidTurret / LiquidBulletType: knockback pushes units away */
#define LIQUID_MIX_LIMIT  LIQ(0.2f) /* another liquid is only taken over less than this */

/* ------------------------------------------------------------------ */
/* Combat (UnitTypes.java, Blocks.java duo, Waves.java)                */
/*                                                                     */
/* Positions use "sub" units: 256 per tile. The original uses world    */
/* units with 8 per tile, so 1 world unit = 32 sub.                    */
/* ------------------------------------------------------------------ */
#define SUB_PER_TILE   256
#define WU(x)          ((int)((x) * 32))   /* world units -> sub */

typedef enum { TEAM_SHARDED = 0, TEAM_CRUX = 1 } TeamId;

typedef enum {
    BULLET_COPPER = 0,    /* duo + copper */
    BULLET_GRAPHITE,      /* duo + graphite */
    BULLET_STANDARD,      /* dagger */
    BULLET_FLARE,         /* flare: same bullet, shorter lifetime */
    BULLET_SILICON,       /* duo + silicon */
    BULLET_BOLT,          /* alpha: LaserBoltBulletType, no building damage */
    BULLET_FLAK_LEAD,     /* scatter + lead: FlakBulletType */
    BULLET_SHELL_GRAPHITE,/* hail + graphite: ArtilleryBulletType */
    BULLET_SHELL_SILICON, /* hail + silicon */
    BULLET_SHELL_PYRATITE,/* hail + pyratite */
    BULLET_FLAME_COAL,    /* scorch: short, piercing, ground only */
    BULLET_FLAME_PYRATITE,
    BULLET_SALVO_COPPER,
    BULLET_SALVO_GRAPHITE,
    BULLET_SALVO_PYRATITE,
    BULLET_SALVO_SILICON,
    BULLET_SALVO_THORIUM,
    BULLET_RIPPLE_GRAPHITE,
    BULLET_RIPPLE_SILICON,
    BULLET_RIPPLE_PYRATITE,
    BULLET_RIPPLE_PLASTANIUM,
    BULLET_FRAG_RIPPLE,   /* plastanium shell fragments */
    BULLET_MISSILE_PYRATITE, /* swarmer */
    BULLET_FLAK_PLASTANIUM,  /* cyclone */
    BULLET_FRAG_CYCLONE,
    BULLET_WAVE_WATER,    /* LiquidBulletType: wave, then tsunami, by LiquidId order */
    BULLET_WAVE_SLAG,
    BULLET_WAVE_OIL,
    BULLET_WAVE_CRYOFLUID,
    BULLET_TSUNAMI_WATER,
    BULLET_TSUNAMI_SLAG,
    BULLET_TSUNAMI_OIL,
    BULLET_TSUNAMI_CRYOFLUID,
    /* unit weapons (UnitTypes.java) */
    BULLET_MACE_FLAME,
    BULLET_FORTRESS_SHELL,
    BULLET_NOVA_BOLT,     /* LaserBoltBulletType: heals our buildings */
    BULLET_ATRAX_SLAG,    /* LiquidBulletType(slag) */
    BULLET_HORIZON_BOMB,  /* BombBulletType: drops, explodes where it stops */
    BULLET_ZENITH_MISSILE,
    BULLET_POLY_MISSILE,  /* heals */
    BULLET_MEGA_BOLT,     /* heals */
    BULLET_MEGA_BOLT_SMALL,
    BULLET_SPECTRE_GRAPHITE,
    BULLET_SPECTRE_THORIUM,
    BULLET_SPECTRE_PYRATITE,
    BULLET_RAIL_SURGE,    /* foreshadow: RailBulletType, never spawned (an instant line) */
    BULLET_DRIVER,        /* MassDriverBolt: carries the items (World.shots) */
    BULLET_BETA_BOLT,     /* LaserBoltBulletType of the beta and the gamma */
    BULLET_GAMMA_BOLT,
    BULLET_SCEPTER,       /* with lightning where it hits */
    BULLET_SCEPTER_SMALL,
    BULLET_ARKYID_SHELL,  /* ArtilleryBulletType, lightning where it lands */
    BULLET_ANTUMBRA_MISSILE,
    BULLET_ANTUMBRA_BULLET,
    BULLET_QUAD_BOMB,     /* stays where it drops; heals our buildings around */
    BULLET_REIGN,         /* pierces, bursts into fragments where it ends */
    BULLET_REIGN_FRAG,
    BULLET_TOXOPID_SHELL, /* ArtilleryBulletType with 9 fragments */
    BULLET_TOXOPID_FRAG,
    BULLET_ECLIPSE_FLAK,
    BULLET_RISSO_MISSILE, /* MissileBulletType, homing, splash */
    BULLET_RETUSA_BOLT,   /* LaserBoltBulletType, heals our buildings */
    BULLET_RETUSA_TORPEDO,/* underwater: ground only, homing, splash, heals */
    BULLET_TYPE_COUNT
} BulletTypeId;

/* what a bullet hits (collidesGround / collidesAir) */
#define HITS_GROUND 1
#define HITS_AIR    2

typedef struct {
    int speed;            /* sub per tick */
    int damage;
    int lifetime;         /* ticks */
    int ammo_multiplier;  /* shots per item (turret ammo) */
    int reload_percent;   /* reloadMultiplier * 100 */
    int range_change;     /* extra turret range, sub */
    uint8_t hits;         /* HITS_*: units it collides with (0: flies over everything) */
    uint8_t splash_hits;  /* HITS_*: units its splash damage reaches */
    int splash_damage;
    int splash_radius;    /* sub */
    uint8_t flak;         /* FlakBulletType: explodes near units it can hit (splash_hits) */
    uint8_t scale_life;   /* ArtilleryBulletType: lands where it was aimed */
    uint8_t pierce;       /* goes through units, hitting each once */
    uint8_t homing;       /* homingPower x100 */
    int homing_range;     /* sub */
    int hit_size;         /* sub, 0 = the default */
    int explode_range;    /* flak, sub (0 = FLAK_EXPLODE_RANGE) */
    uint8_t frag;         /* BulletTypeId of fragments (0 = none) */
    uint8_t frag_count;
    uint8_t knockback;    /* x100: pushes the units it hits */
    uint8_t liquid;       /* LiquidBulletType: its LiquidId */
    uint8_t pierce_cap;   /* pierce: units it goes through at most (0 = all) */
    uint8_t heal;         /* healPercent x10: heals the buildings of its team it hits */
    uint8_t lightning;    /* lightning bolts where it hits */
    uint8_t lightning_length;
    uint8_t lightning_damage;
} BulletType;

extern const BulletType bullet_types[BULLET_TYPE_COUNT];

/* FlakBulletType: every flakInterval ticks it looks for air units within
 * explodeRange, then explodes explodeDelay ticks later */
#define FLAK_EXPLODE_RANGE WU(30)
#define FLAK_INTERVAL      6
#define FLAK_DELAY         5

/* Turrets. Item turrets (ItemTurret) keep their ammo in the origin tile:
 * ammo slot 0..3 in slot_item[0..3], slot 4 in `progress`; `aux` is the
 * target (unit + 1, or bullet + 1 for point defense). The strongest ammo
 * is used first. Power turrets shoot their own kind of shot. */
typedef enum {
    TURRET_ITEM = 0,
    TURRET_LIGHTNING,     /* arc: LightningBulletType */
    TURRET_LASER,         /* lancer: LaserBulletType, after a charge */
    TURRET_TRACTOR,       /* parallax: TractorBeamTurret */
    TURRET_POINT,         /* segment: PointDefenseTurret */
    TURRET_SHRAPNEL,      /* fuse: item turret whose ammo is ShrapnelBulletType */
    TURRET_LIQUID,        /* wave, tsunami: liquid ammo, bullet = first + LiquidId - 1 */
    TURRET_CONTINUOUS,    /* meltdown: LaserTurret, a laser that lasts `duration` ticks;
                             it reloads only with coolant */
    TURRET_RAIL           /* foreshadow: item turret whose ammo is a RailBulletType */
} TurretKind;

typedef struct {
    uint8_t item;         /* ItemId, ITEM_NONE = unused entry */
    uint8_t bullet;       /* BulletTypeId (fuse: index in shrapnel_types) */
    uint8_t slot;         /* 0..4 */
} TurretAmmo;

#define TURRET_AMMO_KINDS 5

typedef struct {
    uint8_t kind;         /* TurretKind */
    int range;            /* sub */
    int min_range;        /* sub (artillery) */
    int reload;           /* ticks */
    int max_ammo;
    uint8_t rotate_speed; /* binary degrees per tick */
    uint8_t shoot_cone;   /* binary degrees */
    uint8_t inaccuracy;   /* binary degrees, either side */
    uint8_t shots;        /* shoot.shots, shoot.shotDelay ticks apart */
    uint8_t shot_delay;
    uint8_t first_delay;  /* shoot.firstShotDelay: the lancer's charge */
    uint8_t spread;       /* ShootSpread: binary degrees between shots fired at once */
    uint8_t targets;      /* HITS_*: targetGround / targetAir */
    uint8_t ammo_per_shot;/* ammoPerShot (0 = 1) */
    uint8_t ammo_each;    /* consumeAmmoOnce = false: every bullet uses ammo, not every salvo */
    uint8_t velocity_rnd; /* x100 */
    int shoot_y;          /* sub, from the centre along the barrel */
    uint8_t barrels;      /* ShootAlternate / ShootBarrel: barrels used in turn (0 = one) */
    int barrel_x[3];      /* sub, across the barrel */
    int power;            /* hundredths of power per tick (power turrets) */
    int damage;           /* lightning, laser, point defense (per shot); tractor: x100 per tick */
    int length;           /* lightning segments; laser length (sub) */
    int force, scaled_force; /* tractor beam, x100 */
    uint16_t coolant;     /* consumeCoolant, LIQ_RATE (0 = none) */
    uint8_t coolant_mul;  /* coolantMultiplier x10 */
    uint8_t liquid_bullet;/* TURRET_LIQUID: bullet of water (then slag, oil, cryofluid) */
    uint8_t ammo_cost;    /* TURRET_LIQUID: liquid per shot, LIQ (1 / ammoMultiplier) */
    uint8_t duration;     /* TURRET_CONTINUOUS: shootDuration, ticks */
    uint8_t strongest;    /* unitSort = UnitSorts.strongest (else the closest) */
    TurretAmmo ammo[TURRET_AMMO_KINDS];
} TurretDef;

/* ShrapnelBulletType (fuse): an instant line of damage */
typedef struct {
    int damage, length, ammo_multiplier, reload_percent;
} ShrapnelType;
extern const ShrapnelType shrapnel_types[2];

/* NULL for blocks that are not turrets */
const TurretDef *turret_def(int block);

/* Units (UnitTypes.java). Speeds are per tick, sizes and ranges in sub.
 * New types go at the end: saves keep the numbers. */
typedef enum {
    UNIT_DAGGER = 0,
    UNIT_CRAWLER,
    UNIT_FLARE,
    UNIT_ALPHA,           /* the player's ship */
    UNIT_MACE,
    UNIT_FORTRESS,
    UNIT_NOVA,
    UNIT_PULSAR,
    UNIT_QUASAR,
    UNIT_ATRAX,
    UNIT_SPIROCT,
    UNIT_HORIZON,
    UNIT_ZENITH,
    UNIT_MONO,
    UNIT_POLY,
    UNIT_MEGA,
    UNIT_BETA,            /* the player's ship from a foundation */
    UNIT_GAMMA,           /* from a nucleus */
    UNIT_SCEPTER,         /* tier 4 (exponential reconstructor) */
    UNIT_VELA,
    UNIT_ARKYID,
    UNIT_ANTUMBRA,
    UNIT_QUAD,
    UNIT_REIGN,           /* tier 5 (tetrative reconstructor) */
    UNIT_CORVUS,
    UNIT_TOXOPID,
    UNIT_ECLIPSE,
    UNIT_OCT,
    UNIT_RISSO,           /* naval (UnitWaterMove): only on liquid floors */
    UNIT_RETUSA,
    UNIT_TYPE_COUNT
} UnitTypeId;

/* AI of a unit type (the classes in ai/types, and the default commands) */
typedef enum {
    AI_GROUND = 0,        /* GroundAI: walks the path field, shoots what is in range */
    AI_SUICIDE,           /* SuicideAI (crawler) */
    AI_FLYING,            /* FlyingAI */
    AI_PLAYER,            /* the alpha, steered by the player */
    AI_MINER,             /* MinerAI (mono): mines copper or lead for the core */
    AI_BUILDER,           /* BuilderAI with the rebuild command (poly) */
    AI_REPAIR,            /* RepairAI (mega): heals damaged buildings */
    AI_DEFENDER           /* DefenderAI (oct): follows the strongest of its team, else the core */
} UnitAi;

typedef enum {
    WEAPON_BULLET = 0,
    WEAPON_LIGHTNING,     /* LightningBulletType: damage, length = segments */
    WEAPON_LASER,         /* LaserBulletType: damage along `length` (sub) */
    WEAPON_SAP,           /* SapBulletType: hits the target within `length`, heals the shooter */
    WEAPON_CONTINUOUS,    /* ContinuousLaserBulletType: `shots` pulses of damage along `length`,
                             one every CONTINUOUS_INTERVAL ticks, after `charge` (0 = CONTINUOUS_CHARGE) */
    WEAPON_SHRAPNEL       /* ShrapnelBulletType: an instant line of `damage` along `length` */
} WeaponKind;

typedef struct {
    uint8_t kind;         /* WeaponKind */
    uint8_t bullet;       /* BulletTypeId (WEAPON_BULLET) */
    uint8_t reload;       /* ticks */
    uint8_t shots;        /* shoot.shots, fired at once (0 = 1) */
    uint8_t inaccuracy;   /* binary degrees, either side */
    uint8_t velocity_rnd; /* x100 */
    uint8_t mirror;       /* a gun at -x and +x */
    uint8_t alternate;    /* the two guns fire in turn, reload / 2 apart */
    uint8_t rotate;       /* turns on its own: fires whatever way the unit faces */
    uint8_t heal;         /* lasers: healPercent x10 on our buildings */
    uint8_t sap;          /* SapBulletType.sapStrength x100 */
    uint8_t spread;       /* ShootSpread: binary degrees between the `shots` */
    uint8_t charge;       /* continuous: ticks of charge before it fires (shoot.firstShotDelay) */
    uint8_t lightning;    /* continuous: lightning bolts of this damage along the beam */
    uint8_t stop;         /* shootStatus unmoving: the unit stands still while it fires */
    int x, y;             /* sub, from the centre: across and along the facing */
    int damage, length;   /* bullets: length = maxRange (0 = how far the bullet goes) */
} WeaponDef;
#define CONTINUOUS_INTERVAL 5    /* ContinuousBulletType.damageInterval */
#define CONTINUOUS_CHARGE   39   /* vela: Fx.greenLaserChargeSmall.lifetime - 1 */
#define MAX_WEAPONS 4

typedef struct {
    const char *name;
    int health;
    int speed;            /* sub per tick */
    int hit_size;         /* sub */
    int flying;
    int range;            /* targeting range, sub */
    uint8_t ai;           /* UnitAi */
    uint8_t legs;         /* LegsUnit: walks over buildings and water */
    uint8_t naval;        /* UnitWaterMove: moves only over liquid floors */
    uint8_t armor;        /* every hit loses this much (at least a tenth stays) */
    uint8_t targets;      /* HITS_*: targetGround / targetAir */
    uint8_t rotate_speed; /* binary degrees per tick */
    uint8_t accel, drag;  /* flying: x100 */
    uint8_t circle;       /* circleTarget: flies past the target and turns */
    uint8_t mine_tier;
    uint8_t mine_speed;   /* x10 */
    uint8_t item_capacity;
    uint8_t build_speed;  /* x100 */
    uint8_t weapon_count;
    uint8_t shield_field; /* ShieldRegenFieldAbility (scepter) */
    uint8_t force_field;  /* ForceFieldAbility + RepairFieldAbility (oct) */
    WeaponDef weapon[MAX_WEAPONS];
} UnitDef;
/* ShieldRegenFieldAbility(25, 250, 60, 60): every second, our units around
 * get 25 of shield, up to 250 */
#define SHIELD_FIELD_AMOUNT 25
#define SHIELD_FIELD_MAX    250
#define SHIELD_FIELD_RELOAD 60
#define SHIELD_FIELD_RANGE  WU(60)
/* oct: ForceFieldAbility(140, 4, 7000, 60 * 8): a shield of radius 140
 * around it takes the enemy bullets that come in, up to 7000 (the unit's
 * own shield, which also covers its health); it regains 4 a tick, and
 * once broken it falls to -8 * 60 * 4 first. RepairFieldAbility(130, 120,
 * 140): every 2 s, our units within 140 get 130 of health. */
#define FORCE_FIELD_RADIUS  WU(140)
#define FORCE_FIELD_MAX     7000
#define FORCE_FIELD_REGEN   4
#define FORCE_FIELD_COOLDOWN (60 * 8)
#define REPAIR_FIELD_AMOUNT 130
#define REPAIR_FIELD_RELOAD 120
#define REPAIR_FIELD_RANGE  WU(140)

extern const UnitDef unit_defs[UNIT_TYPE_COUNT];

/* flying movement (UnitType.accel / drag): velocity moves towards the
 * wanted one by accel * speed per tick, then loses `drag` of itself */
#define FLARE_ACCEL_X100   8
#define FLARE_DRAG_X100    4
#define FLARE_TURN         4    /* rotateSpeed 5 deg/tick, binary degrees */
#define FLARE_CIRCLE       WU(60)  /* circleTargetRadius */
#define FLARE_SHOTS        3    /* shoot.shots, shotDelay 3 */
#define FLARE_SHOT_DELAY   3
#define FLARE_MIN_SHOOT_SPEED WU(2)
#define FLARE_SHOOT_CONE   7    /* 10 degrees */
#define ALPHA_ACCEL_X100   10
#define ALPHA_DRAG_X100    5

/* Crawler (SuicideAI + a BulletType with splash damage, killShooter) */
#define CRAWLER_TRIGGER    WU(25)   /* rangeOverride */
#define CRAWLER_SPLASH_RADIUS WU(44)
#define CRAWLER_SPLASH_DAMAGE 80
#define CRAWLER_BUILDING_DAMAGE_X100 68  /* buildingDamageMultiplier */

/* The player's ship mining (MinerComp): mineTier, mineSpeed, itemCapacity
 * in its UnitDef (alpha 1, 6.5, 30; beta 1, 7, 50; gamma 2, 8, 70) */
#define ALPHA_MINE_RANGE   WU(70)    /* UnitType.mineRange */
#define SHIP_ITEM_CAPACITY_MAX 70
#define MINE_TRANSFER_RANGE WU(220)  /* Vars.mineTransferRange */
#define ALPHA_RESPAWN_TIME 120       /* ticks before a new alpha leaves the core */

/* Player units: the core shard's unitCapModifier is 8 of each type; on the
 * DS, at most UNIT_CAP_TOTAL in all, so the waves always find room */
#define UNIT_CAP            8
#define UNIT_CAP_TOTAL     40
/* Rules.dropZoneRadius (300 world units on maps far bigger than these):
 * a wave kills our units within it, and they stop DROP_ZONE_STOP away */
#define DROP_ZONE_RADIUS   WU(40)
#define DROP_ZONE_STOP     (DROP_ZONE_RADIUS + WU(40))
/* rebuild plans kept for the poly (TeamData.plans) */
#define MAX_REBUILD 16

/* UnitFactory: what it makes, in how long, from what */
typedef struct {
    uint8_t unit;         /* UnitTypeId */
    uint16_t time;        /* ticks */
    uint8_t amount[4];    /* by the slots of FactoryDef.items */
} UnitPlan;
typedef struct {
    uint8_t items[4];     /* the items of all its plans: slot_item[] holds them */
    uint8_t capacity[4];
    uint8_t plan_count;
    UnitPlan plans[3];
    uint16_t power;       /* hundredths per tick */
} FactoryDef;
const FactoryDef *factory_def(int block);   /* NULL if not a unit factory */

/* Reconstructor: upgrades a unit that comes in (from[i] -> to[i]) */
typedef struct {
    uint8_t items[4];
    uint16_t amount[4], capacity[4];   /* over 255: kept in the timers of parts 1-4 */
    uint16_t time, power;
    uint8_t liquid;       /* consumeLiquid: LiquidId, and how much per tick (x100) */
    uint16_t liquid_use;
    uint8_t count;
    uint8_t from[7], to[7];
} ReconstructorDef;
const ReconstructorDef *reconstructor_def(int block);
int reconstructor_upgrade(int block, int unit);   /* UnitTypeId, -1 if none */
const char *unit_label(int unit);

#define RETARGET_TIME   20      /* ticks between target searches */
#define WAVE_SPACING    (2 * 60 * 60)   /* Rules.waveSpacing: 2 minutes */
#define FIRST_WAVE_TIME (2 * WAVE_SPACING)

/* SpawnGroup (Waves.java defaults, only the unit types of this port).
 * `wave` counts from 0, like state.wave - 1 in Logic.runWave(). */
typedef struct {
    UnitTypeId type;
    int begin, end, amount, spacing, max, scaling_x10, shield_scaling, shields;
} SpawnGroup;

extern const SpawnGroup spawn_groups[];
extern const int spawn_group_count;
int spawn_group_units(const SpawnGroup *g, int wave);   /* getSpawned() */
int spawn_group_shield(const SpawnGroup *g, int wave);  /* getShield() */

/* Total units of a type in a wave (all groups). */
int wave_units(int wave, UnitTypeId type);
#endif
