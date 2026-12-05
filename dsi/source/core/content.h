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

typedef enum {
    FLOOR_STONE = 0,
    FLOOR_SAND,
    FLOOR_DARKSAND,
    FLOOR_COUNT
} FloorId;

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
/* blocks with buildable = 1 (all but air, rock, the core and the spawn) */
#define BUILDABLE_COUNT (BLOCK_COUNT - 4)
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
    CAT_COUNT
} CategoryId;
extern const uint8_t block_category[BLOCK_COUNT];   /* CategoryId of buildable blocks */
extern const char *const category_labels[CAT_COUNT];

/* Tech tree (SerpuloTechTree.java, the part with this port's blocks).
 * parent == BLOCK_CORE and no cost: unlocked from the start. parent ==
 * BLOCK_AIR: not in the tree (not buildable). The cost is the original's
 * Block.researchRequirements(): round(60 + amount^1.11 * 20, 10), rounded
 * again by UI.roundAmount, times researchCostMultiplier. */
typedef struct {
    uint8_t parent;               /* BlockId */
    uint16_t cost[ITEM_COUNT];
    uint16_t requires;            /* Research objective: TechContent to research first, 0 = none */
} TechNode;
extern const TechNode tech_tree[BLOCK_COUNT];

/* What a tech tree node holds: a block (its BlockId), or an item
 * (TECH_ITEM + ItemId) like the original's nodeProduce(), unlocked when the
 * item first reaches the core. */
typedef uint16_t TechContent;
#define TECH_ITEM 256
#define TECH_IS_ITEM(c) ((c) >= TECH_ITEM)
extern const TechContent item_tech_parent[ITEM_COUNT];   /* TechContent; 0 = not in the tree */
/* parent node of a block or item (BLOCK_CORE under the root), 0 if none */
TechContent tech_parent(TechContent c);
/* The tree's nodes in the original's order (the core first): children are
 * laid out in this order. */
#define TECH_NODE_COUNT 84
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
} DrillDef;
const DrillDef *drill_def(int block);    /* NULL if not a drill */

/* GenericCrafter: inputs (up to 4 items), power, craft time, output item.
 * The origin tile keeps the inputs in slot_item[0..3] and slot_time[0..3]
 * (crafters with 4 inputs), the output in `item` and the craft progress in
 * timer. */
#define CRAFTER_INPUTS 4
typedef struct {
    uint8_t in_item[CRAFTER_INPUTS], in_amount[CRAFTER_INPUTS];
    uint16_t power;       /* hundredths per tick */
    uint16_t craft_time;
    uint8_t out_item, out_amount;
    uint8_t capacity;     /* itemCapacity */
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
#define PROGRESS_MAX        64   /* conveyor progress units per tile */
#define CONVEYOR_SPEED       4   /* progress per tick -> 16 ticks per tile */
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
#define CORE_SIZE            3
#define MAX_BLOCK_SIZE       3

/* Bridge conveyor (BufferedItemBridge "bridge-conveyor") */
#define BRIDGE_RANGE         4   /* range: tiles to the linked bridge */
#define BRIDGE_TIME         74   /* speed: ticks an item spends in the buffer */
#define BRIDGE_BUFFER       14   /* bufferCapacity */
#define BRIDGE_CAPACITY     10   /* itemCapacity: items waiting to enter the buffer */
#define BRIDGE_MOVE_TIME     4   /* timerAccept: one item out every 4 ticks */
#define MAX_BRIDGES         64   /* bridges with a buffer (DS memory) */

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
#define TITANIUM_CONVEYOR_SPEED 11   /* speed 0.08 vs the conveyor's 0.03 (displayed 11 vs 4.2 items/s) */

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
/* RTG generator: powerProduction 4.5, itemDuration 14 s (phase fabric 21 s) */
#define RTG_POWER             450
#define RTG_THORIUM_TIME      840
#define RTG_PHASE_TIME      12600
#define UNLOADER_DELAY          5   /* speed 60 / 11 ticks */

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
    TURRET_SHRAPNEL       /* fuse: item turret whose ammo is ShrapnelBulletType */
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
    TurretAmmo ammo[TURRET_AMMO_KINDS];
} TurretDef;

/* ShrapnelBulletType (fuse): an instant line of damage */
typedef struct {
    int damage, length, ammo_multiplier, reload_percent;
} ShrapnelType;
extern const ShrapnelType shrapnel_types[2];

/* NULL for blocks that are not turrets */
const TurretDef *turret_def(int block);

/* Units (UnitTypes.java). Speeds are per tick, sizes and ranges in sub. */
typedef enum {
    UNIT_DAGGER = 0,
    UNIT_CRAWLER,
    UNIT_FLARE,
    UNIT_ALPHA,           /* the player's ship */
    UNIT_TYPE_COUNT
} UnitTypeId;

typedef struct {
    const char *name;
    int health;
    int speed;            /* sub per tick */
    int hit_size;         /* sub */
    int flying;
    int range;            /* targeting range, sub */
    int reload;           /* ticks per gun */
    int gun_x;            /* weapons mirrored at +-gun_x (0: single weapon) */
    BulletTypeId bullet;
} UnitDef;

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

/* Alpha mining (MinerComp): mineTier 1, mineSpeed 6.5, itemCapacity 30 */
#define ALPHA_MINE_TIER    1
#define ALPHA_MINE_SPEED_X10 65
#define ALPHA_MINE_RANGE   WU(70)    /* UnitType.mineRange */
#define ALPHA_ITEM_CAPACITY 30
#define MINE_TRANSFER_RANGE WU(220)  /* Vars.mineTransferRange */
#define ALPHA_RESPAWN_TIME 120       /* ticks before a new alpha leaves the core */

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
