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

/* Dagger (UnitTypes.dagger) */
#define DAGGER_HEALTH   150
#define DAGGER_SPEED    WU(0.5f)
#define DAGGER_HIT_SIZE WU(8)
#define DAGGER_RELOAD   13      /* per gun; two guns, alternating */
#define DAGGER_GUN_X    WU(4)

#define RETARGET_TIME   20      /* ticks between target searches */
#define WAVE_SPACING    (2 * 60 * 60)   /* Rules.waveSpacing: 2 minutes */
#define FIRST_WAVE_TIME (2 * WAVE_SPACING)

/* Units of each wave, from the dagger spawn groups of Waves.java.
 * `wave` counts from 0. Returns the number of daggers and their shield. */
int wave_daggers(int wave, int *shield);
#endif
