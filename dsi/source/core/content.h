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
    ITEM_GRAPHITE,    /* crafted only; must stay last (drills never mine it) */
    ITEM_COUNT
} ItemId;

#define ITEM_MINABLE_COUNT (ITEM_GRAPHITE - 1)  /* copper, lead, sand, coal */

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
} ItemDef;

extern const BlockDef block_defs[BLOCK_COUNT];
extern const ItemDef item_defs[ITEM_COUNT];

/* Item a drill extracts from a floor/ore combination (ITEM_NONE if nothing). */
ItemId content_drop(FloorId floor, OreId ore);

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
#define CORE_SIZE            3
#define MAX_BLOCK_SIZE       3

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
    BULLET_BOLT,          /* alpha: LaserBoltBulletType, no building damage */
    BULLET_TYPE_COUNT
} BulletTypeId;

typedef struct {
    int speed;            /* sub per tick */
    int damage;
    int lifetime;         /* ticks */
    int ammo_multiplier;  /* shots per item (turret ammo) */
    int reload_percent;   /* reloadMultiplier * 100 */
    int range_change;     /* extra turret range, sub */
} BulletType;

extern const BulletType bullet_types[BULLET_TYPE_COUNT];

/* Duo (ItemTurret) */
#define DUO_RANGE       WU(160)
#define DUO_RELOAD      20
#define DUO_MAX_AMMO    30
#define DUO_ROTATE_SPEED 4      /* binary degrees per tick (~5.6 deg, Turret.rotateSpeed 5) */
#define DUO_SHOOT_CONE  11      /* binary degrees (~15 deg) */
#define DUO_SHOOT_Y     WU(3)
#define DUO_ALTERNATE   WU(3.5f / 2)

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
