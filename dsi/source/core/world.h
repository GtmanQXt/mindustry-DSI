/*
 * Mindustry DSi - world: tile grid, map generation, building and simulation.
 *
 * Plays the role of mindustry.core.World, mindustry.world.Tile and the
 * update() logic of the Building classes (Conveyor, Router, Drill, CoreBlock)
 * of https://github.com/Anuken/Mindustry (GPLv3), rewritten in plain C with
 * no FPU; the big scratch tables are allocated once (the DSi has 16 MB).
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#ifndef MDSI_WORLD_H
#define MDSI_WORLD_H

#include <stddef.h>
#include <stdint.h>
#include "content.h"
#include "logic.h"

/* the original sector maps' size: 200 to 256 tiles a side (tile
 * coordinates need int16_t; indices, int32_t) */
#define WORLD_W 256
#define WORLD_H 256

/* Directions use Mindustry's rotation order: 0 right, 1 up, 2 left, 3 down.
 * Screen y grows downwards, so "up" is -y. */
extern const int8_t dir_dx[4];
extern const int8_t dir_dy[4];
#define DIR_OPPOSITE(d) (((d) + 2) & 3)

/* Multi-tile blocks (drill 2x2, core 3x3) store the block id in every tile
 * they cover; `part` is the tile's index inside the block (dy*size + dx), so
 * part 0 is the top-left "origin" tile, which holds the block's state. */
typedef struct {
    uint8_t floor;    /* FloorId */
    uint8_t ore;      /* OreId */
    uint8_t block;    /* BlockId */
    uint8_t part;     /* index inside a multi-tile block, 0 = origin */
    uint8_t rot;      /* rotation; round-robin index for router/drill/press;
                         sorter: which side gets the next item */
    uint8_t item;     /* ItemId carried (conveyor/router) or mined (drill) */
    uint8_t progress; /* conveyor: 0..PROGRESS_MAX; drill: items buffered;
                         press: coal stored */
    uint8_t aux;      /* router: side the item came from; drill: ore tiles;
                         sorter: filter item; press: graphite stored */
    uint16_t timer;   /* drill progress / router delay / press craft time /
                         turret reload (x100) */
    uint16_t health;  /* building health (origin tile for multi-tile blocks) */
    uint8_t slot_item[4]; /* junction: item crossing in each direction;
                             duo: [0] copper shots, [1] graphite shots,
                                  [2] target unit + 1 */
    uint8_t slot_time[4]; /* junction: ticks spent by that item;
                             duo: [0] retarget timer, [1] next barrel */
    uint8_t liquid;       /* LiquidId held (blocks with a second liquid: in part 1) */
    uint8_t flags;        /* reserved */
    uint16_t liquid_amount; /* in 1/LIQ_UNIT of a unit */
} Tile;
/* Duo: `rot` is the turret head angle (binary degrees, 64 = up). */

#define MAX_UNITS   96
#define MAX_PLANS   250     /* the ship's build plans */

/* BuildPlan: a block to build (or, PLAN_BREAKING, the building at x,y to
 * take down) in the ship's queue. It is only a plan until the ship comes
 * in range and begins it (Build.beginPlace / beginBreak): then the tiles
 * become a construction site. */
#define PLAN_ROT      3
#define PLAN_BREAKING 4
#define PLAN_STUCK    8      /* it could not go on last time (BuildPlan.stuck) */
typedef struct { int16_t x, y; uint8_t block, flags, config, pad; } BuildPlan;
#define MAX_BULLETS 128

typedef struct {
    int32_t x, y;         /* position in sub units (256 per tile) */
    int16_t vx, vy;       /* flying units: velocity, sub per tick */
    int16_t health, shield;
    uint8_t alive;
    uint8_t team;         /* TeamId */
    uint8_t type;         /* UnitTypeId */
    uint8_t angle;        /* facing, binary degrees (64 = up) */
    uint8_t reload;       /* ticks until the next shot */
    uint8_t gun;          /* which gun fires next */
    uint8_t retarget;     /* ticks until the next target search */
    uint8_t burst;        /* flare: shots left in the current salvo */
    int16_t target_x, target_y; /* targeted building tile, -1 = none */
    int8_t target_unit;   /* targeted unit index, -1 = none */
    uint8_t burst_timer;
    uint8_t reload2, gun2;/* the second weapon */
    uint8_t item, amount; /* items carried (mono) */
    int16_t task_x, task_y;/* tile mined, block rebuilt or healed; -1 = none */
    uint8_t state;        /* miner: 1 = taking its items to the core */
    uint8_t stuck;        /* ticks without moving (ground units) */
    uint16_t timer;       /* mining x10, building progress */
    uint8_t reload3, reload4; /* the third and fourth weapons */
} Unit;
_Static_assert(MAX_UNITS <= 96, "Bullet.hit has 96 bits");

/* units[PLAYER_UNIT] is always the player's alpha; enemies use the rest. */
#define PLAYER_UNIT 0

typedef struct {
    int32_t x, y, vx, vy; /* sub, sub per tick */
    uint8_t alive, type, team, life;
    int16_t aim_x, aim_y; /* tile it was aimed at (to hit underBullets blocks) */
    uint8_t pierced;      /* units gone through so far */
    uint8_t pad;          /* a mass driver's bolt: its shot + 1 */
    uint8_t spare[2];
    uint32_t hit[3];      /* piercing bullets: units already hit (bit = index) */
} Bullet;

#define FLOW_IMPASSABLE 0xffff


/* Items in transit inside a bridge (ItemBuffer): a ring of items with the
 * tick they entered. Bridge tiles keep their slot number in Tile.timer. */
typedef struct {
    uint8_t used, head, count, pad;
    uint8_t items[BRIDGE_BUFFER];
    uint16_t enter[BRIDGE_BUFFER];
} BridgeBuffer;

/* Power graphs (PowerGraph): buildings joined by touching each other or by
 * power node lasers. 0 = not part of any graph. */
#define MAX_POWER_GRAPHS 4095   /* the graphs are kept in world.c */
#define OLD_POWER_GRAPHS 255    /* World's unused fields, for the saves' layout */

/* Storage blocks (StorageBlock: container, vault) keep their items here;
 * the block's origin tile has the slot number in Tile.timer. */
#define MAX_STORAGE 32
typedef struct {
    uint8_t used, pad;
    uint16_t items[24];
} StorageBuffer;

/* World arrays are sized for the whole of Serpulo, so adding content does
 * not change the save layout */
#define ITEM_SLOTS  24
#define BLOCK_SLOTS 256
_Static_assert(ITEM_COUNT <= ITEM_SLOTS && BLOCK_COUNT <= BLOCK_SLOTS, "raise ITEM_SLOTS / BLOCK_SLOTS");

/* A mass driver's shot in flight (MassDriver.DriverBulletData): the bolt
 * is bullets[bullet] (its pad = index + 1); `arrive` counts down the
 * ticks until the target stops waiting for it (Time.run(timeToArrive)) */
#define MAX_DRIVER_SHOTS 16
#define SHOT_NO_BULLET 0xff
typedef struct {
    uint8_t used, bullet;
    int16_t fx, fy, tx, ty;  /* origins of the shooter and the target */
    uint8_t arrive, pad;
    uint8_t items[ITEM_SLOTS];
} DriverShot;

typedef enum {
    BUILD_OK = 0,
    BUILD_OUT_OF_BOUNDS,
    BUILD_OCCUPIED,
    BUILD_NOT_BUILDABLE,
    BUILD_NO_RESOURCES,
    BUILD_NO_ORE,
    BUILD_PROTECTED,
    BUILD_LIMIT,          /* no free bridge buffer */
    BUILD_NO_LIQUID,      /* a pump with no liquid under it */
    BUILD_DEEP            /* deep water */
} BuildResult;

/* A campaign game: which sector, its extra enemy spawns (the first is
 * spawn_x, spawn_y) and the sectors captured so far */
#define MAX_SPAWNS 4
typedef struct {
    uint8_t id;           /* SectorId + 1; 0 = a free game (random map) */
    uint8_t captured;     /* this sector is captured: no more waves */
    uint8_t done;         /* bit mask of the captured sectors (SectorComplete) */
    uint8_t spawn_count;  /* enemy spawns, 1 to MAX_SPAWNS */
    int16_t spawn_x[MAX_SPAWNS - 1], spawn_y[MAX_SPAWNS - 1];   /* the 2nd to 4th */
} SectorState;

typedef struct {
    Tile tiles[WORLD_W * WORLD_H];
    uint32_t core_items[ITEM_SLOTS];
    int core_x, core_y;   /* centre tile of the core */
    uint32_t tick;

    /* combat */
    Unit units[MAX_UNITS];
    Bullet bullets[MAX_BULLETS];
    uint16_t flow[WORLD_W * WORLD_H]; /* ground path cost to the core */
    uint8_t flow_dirty;
    uint8_t game_over;
    int spawn_x, spawn_y;
    int wave;             /* waves spawned so far */
    int32_t wave_timer;   /* ticks until the next wave */
    uint32_t rng;         /* random numbers of the combat code */

    /* the player's ship (units[PLAYER_UNIT]) */
    int32_t goal_x, goal_y;   /* where it flies, sub */
    int16_t mine_x, mine_y;   /* ore tile being mined, -1 = none */
    uint8_t stack_item;       /* items carried (ItemId) and how many */
    uint8_t stack_amount;
    uint16_t mine_timer;      /* x10 */
    uint16_t respawn_timer;   /* ticks until a new ship leaves the core */

    /* bridges and power */
    BridgeBuffer bridges[MAX_BRIDGES];
    uint8_t power_graph[WORLD_W * WORLD_H];   /* unused: the graphs are in world.c */
    uint8_t power_sat[OLD_POWER_GRAPHS + 1];  /* unused */
    uint8_t power_dirty;                      /* graphs must be rebuilt */
    uint8_t unlocked[BLOCK_SLOTS];            /* researched in the tech tree */
    /* items already paid towards each block's research (the original's
     * TechNode.finishedRequirements) */
    uint16_t research_done[BLOCK_SLOTS][ITEM_SLOTS];
    /* items that have reached the core (unlocked, the item nodes of the
     * tree) */
    uint8_t items_unlocked[ITEM_SLOTS];
    StorageBuffer storages[MAX_STORAGE];
    /* liquids made so far (their nodes in the tree; water always is) */
    uint8_t liquids_unlocked[8];
    /* blocks of ours that were destroyed: the poly builds them again
     * (TeamData.plans), the oldest first */
    struct { int16_t x, y; uint8_t block, rot, pad[2]; } rebuild[MAX_REBUILD];
    uint8_t rebuild_count;
    /* the ship's build plans (BuilderComp.plans), the next one first */
    BuildPlan plans[MAX_PLANS];
    uint8_t plan_count;
    /* mass driver shots in flight (zero in old saves: none) */
    DriverShot shots[MAX_DRIVER_SHOTS];
    /* the campaign (zero in a free game and in old saves) */
    SectorState sector;
    /* the map's size: the rest of the world is rock (0: all of it) */
    uint16_t map_w, map_h;
    /* launch pads (zero in old saves): the sector their items go to
     * (SectorId + 1, 0 = none), the items launched and not yet sent to
     * the campaign (campaign_store) and the items waiting for this
     * sector's landing pads (a copy of the campaign's) */
    uint8_t launch_dest, accel_done, pad_[2];
    uint32_t exports[ITEM_SLOTS];
    uint32_t imports[ITEM_SLOTS];
    /* zero for now: room for later additions without a new layout */
    uint8_t reserved[256 - 4 - 8 * ITEM_SLOTS];
    /* processors, memory and messages (save version 12; a version 11 save
     * loads with all of it zero) */
    LogicState logic;
} World;
#define WORLD_V11_SIZE offsetof(World, logic)

void world_generate(World *w, uint32_t seed);

/* The buildings' origin tiles (indices, in map order), instead of looking
 * through the whole map. Call world_blocks_changed() after putting a block
 * on the map or taking one away by hand. */
const int32_t *world_buildings(World *w, int *count);
void world_blocks_changed(void);
/* the power graph of a building's origin tile (0: none), and whether it
 * has power */
int world_power_graph_at(const World *w, int index);
int world_powered_at(const World *w, int index);
/* the same, when only the square of `size` tiles at (x, y) changed */
void world_blocks_changed_at(int x, int y, int size);
/* counts world_blocks_changed() calls: the terrain may differ when it moves */
uint32_t world_blocks_gen(void);
/* the same, but only world_blocks_changed(): the rocks may differ (a
 * building placed or taken down leaves them as they were) */
uint32_t world_terrain_gen(void);

/* *p = a zeroed table of `bytes`, the first time (aborts with no memory) */
void world_table(void **p, size_t bytes);

Tile *world_tile(World *w, int x, int y);   /* NULL when out of bounds */
const Tile *world_tile_c(const World *w, int x, int y);

/* The map's size (a sector map can be smaller than the world) */
static inline int world_map_w(const World *w) { return w->map_w ? w->map_w : WORLD_W; }
static inline int world_map_h(const World *w) { return w->map_h ? w->map_h : WORLD_H; }

/* Origin (top-left) tile of the block covering (x,y). */
void world_origin(const World *w, int x, int y, int *ox, int *oy);

/* Item a drill placed with its origin at (x,y) would mine, and on how many
 * of its tiles (the "dominant item" of Drill.java). */
ItemId world_drill_ore(const World *w, int x, int y, int size, int *count);

/* Drill.getDrillTime(): progress needed per item. Each tick a drill adds one
 * unit of progress per ore tile it covers. */
uint32_t drill_delay(ItemId item);
/* the same for any drill block, and the ore it would mine with its tier */
uint32_t drill_delay_for(int block, ItemId item);
ItemId world_drill_ore_tier(const World *w, int x, int y, int size, int tier, int *count);

/* (x,y) is the origin (top-left) of the block for multi-tile blocks;
 * world_remove and world_rotate accept any tile of the block. */
BuildResult world_can_place(const World *w, BlockId block, int x, int y);
BuildResult world_place(World *w, BlockId block, int x, int y, int rot);
/* a map's own building, free and of any block; `derelict`: abandoned
 * (Team.derelict: it does nothing, no one aims at it, enemies go round it) */
BuildResult world_place_map(World *w, BlockId block, int x, int y, int rot, int derelict);
int world_derelict(const World *w, int x, int y);
BuildResult world_remove(World *w, int x, int y);

/* The construction system (ConstructBlock, BuilderComp, InputHandler).
 * world_place / world_remove above are instant (map setup, tests).
 *   world_can_plan: InputHandler.validPlace(): the tiles are free (or a
 *   site of that block), with no other plan over them; the core need not
 *   have the items
 *   world_plan_build: adds a plan at the end of the ship's queue (one at
 *   the same place is replaced); config: the sorter's filter
 *   world_plan_remove: on a plan, takes it out of the queue; on a building
 *   or a site, adds a plan to take it down (Build.validBreak)
 *   world_plan_at: the plan over (x,y), -1 if none */
BuildResult world_can_plan(const World *w, BlockId block, int x, int y);
BuildResult world_plan_build(World *w, BlockId block, int x, int y, int rot, int config);
BuildResult world_plan_remove(World *w, int x, int y);
int world_plan_at(const World *w, int x, int y);
/* the plan over (x,y) (to build or to take down) out of the queue: 1 if
 * there was one; and every plan out (sites already started stay) */
int world_plan_cancel(World *w, int x, int y);
void world_plans_clear(World *w);
/* A builder works on a plan for a tick (BuilderComp.updateBuildLogic()):
 * begins it if it is not a site yet, then builds or takes it down with
 * buildSpeed `speed` (x100), paying the items as the work goes on (or
 * giving half back). */
enum { PLAN_INVALID = -1, PLAN_WAITING = 0, PLAN_WORKING = 1, PLAN_DONE = 2 };
int world_work_plan(World *w, BuildPlan *p, int speed);
/* the same on the site covering (x,y) (breaking: take it down) */
int world_build_step(World *w, int x, int y, int speed, int breaking);
/* the site covering (x,y): its block, progress 0..100 and whether it was
 * being taken down; 0 when there is no site */
int world_construct_info(const World *w, int x, int y, int *block, int *percent, int *breaking);
/* the plan the ship is working on now (index), -1 if none in range */
int world_build_current(const World *w);
void world_rotate(World *w, int x, int y, int rot);

/* Set the item a sorter lets through (ITEM_NONE: send everything aside),
 * or the one an unloader takes (ITEM_NONE: all). */
void world_configure(World *w, int x, int y, ItemId item);

/* Doors: open ones let units through. world_solid: units cannot walk on
 * the tile (solid blocks, closed doors, outside the map). */
int world_door_open(const World *w, int x, int y);
int world_toggle_door(World *w, int x, int y);
int world_solid(const World *w, int x, int y);

/* The core (shard, foundation or nucleus) covering (core_x, core_y): its
 * block, size, origin, centre (sub) and the ship it makes */
int world_core_block(const World *w);
int world_core_size(const World *w);
void world_core_origin(const World *w, int *ox, int *oy);
void world_core_center(const World *w, int32_t *x, int32_t *y);
int world_ship_type(const World *w);

/* Items the core can hold: the shard's, plus storage blocks touching it. */
uint32_t world_core_capacity(const World *w);
/* items in a storage block not linked to the core, -1 otherwise */
int world_storage_items(const World *w, int x, int y);
/* battery charge 0..100, -1 if not a battery */
int world_battery_percent(const World *w, int x, int y);
int world_rtg_working(const World *w, int x, int y);
int world_impact_warmup(const World *w, int x, int y);   /* percent */

/* OverdriveProjector: speed of the building at (x,y) in % (100 = normal) */
int world_boost(const World *w, int x, int y);
/* ForceProjector: radius of the shield of the projector with origin (x,y)
 * (sub units, 0 = none or broken); a shield takes an enemy bullet at (x,y)
 * (returns 1). The projectors are listed every few ticks. */
int world_shield_radius(const World *w, int x, int y);
int world_shield_absorb(World *w, int32_t x, int32_t y, int damage);
int world_shield_count(void);
int world_shield_at(int i, int *x, int *y);

/* Conveyor autotiling, as Autotiler.buildBlending() in the original:
 * returns which conveyor sprite to use (0 straight, 1 curve, 2 T with back
 * input, 3 inputs on all sides, 4 inputs on both sides but not the back)
 * and whether it must be mirrored across the belt (*flip). */
int world_conveyor_blend(World *w, int x, int y, int *flip);
/* the items on a conveyor tile, from the back one to the front one, and
 * their positions (0..CONVEYOR_ONE, the front edge); returns how many */
int world_conveyor_items(const Tile *t, uint8_t *items, uint8_t *pos);

/* Is the graphite press with origin (x,y) crafting right now? */
int world_press_working(const World *w, int x, int y);
/* Is the silicon smelter / combustion generator with origin (x,y) working? */
int world_smelter_working(const World *w, int x, int y);
int world_generator_working(const World *w, int x, int y);
int world_crafter_working(const World *w, int x, int y);

/* Power satisfaction (0..100) of the building covering (x,y); -1 if it is
 * not connected to any power graph. Also how much the graph makes and
 * needs, in hundredths of power per tick. */
int world_power_status(World *w, int x, int y, int *produced, int *needed);

/* Liquids: what the block covering (x,y) holds (its first or only tank),
 * the amount in 1/LIQ_UNIT and its capacity (whole units); returns the
 * LiquidId, 0 if empty or no tank. world_liquid_out: the second tank of
 * blocks with an input and an output liquid. */
int world_liquid(const World *w, int x, int y, int *amount, int *capacity);
int world_liquid_out(const World *w, int x, int y, int *amount, int *capacity);
/* LiquidId pumps would give at (x,y) for a block of `size` there, and on
 * how many of its tiles */
int world_pump_liquid(const World *w, int x, int y, int size, int *count);
/* thorium reactor heat 0..100 */
int world_reactor_heat(const World *w, int x, int y);
/* units walking on (x,y) go at this % of their speed (shallow water...) */
int world_thermal_power(const World *w, int x, int y);   /* origin; hundredths per tick */
int world_floor_speed(const World *w, int x, int y);

/* blocks keeping their items in World.storages (containers, mass drivers) */
int uses_storage(int block);

/* Plastanium conveyor at (x,y): its state (STACK_*) and which sides join
 * it (bit i: relative direction i, 0 front, 1 right, 2 back, 3 left: the
 * edges are drawn where they do not); -1 if not one */
int world_stack_state(World *w, int x, int y, int *blend);
/* where its stack is drawn: from the tile it came from (dx, dy) to the
 * centre, at `percent` of the way */
int world_stack_pos(const World *w, int x, int y, int *dx, int *dy, int *percent);

/* Mass drivers: link the one covering (x,y) to the one covering (tx,ty)
 * (MassDriverBuild.onConfigureBuildTapped): 1 linked, 0 unlinked (the
 * same one, or the link it had), -1 not a mass driver or out of range */
int world_driver_configure(World *w, int x, int y, int tx, int ty);
/* its link (origin; 0 if none), items, state and head angle (65536 a turn) */
int world_driver_info(const World *w, int x, int y, int *lx, int *ly, int *items, int *state, int *angle);

/* Bridge covering (x,y): the tile it sends to, or 0 when it has no link. */
int world_bridge_link(const World *w, int x, int y, int *lx, int *ly);
/* Number of items inside a bridge. */
int world_bridge_items(const World *w, int x, int y);

/* Advance the simulation by one tick (1/60 s). */
void world_update(World *w);
/* what the game is doing (a short text, for the crash and hang reports on
 * the DS): world_update sets it at each step, the DS's main loop at its own */
extern const char *volatile mdsi_phase;
/* called (if set) before the game gives up, e.g. out of memory: the DS
 * shows what happened instead of going back to the system's menu */
extern void (*world_fatal)(const char *what);

const char *build_result_text(BuildResult r);

/* ---- tech tree ---- */
typedef enum {
    RESEARCH_OK = 0,      /* paid in full: researched */
    RESEARCH_PROGRESS,    /* part paid with what the core had */
    RESEARCH_DONE,        /* already researched */
    RESEARCH_PARENT,      /* research the block before it first */
    RESEARCH_OBJECTIVE,   /* something else must be researched first (Research objective) */
    RESEARCH_ITEMS,       /* the core has none of the items still needed */
    RESEARCH_NONE         /* not in the tree */
} ResearchResult;
int world_unlocked(const World *w, BlockId b);
/* Research a block like the original's ResearchDialog.spend(): the core
 * pays as much of each missing item as it has; the block is researched
 * once everything is paid. */
ResearchResult world_research(World *w, BlockId b);
/* canSpend(): some missing item is in the core (or nothing is missing) */
int world_research_can_spend(const World *w, BlockId b);
/* how many of an item are still missing */
int world_research_left(const World *w, BlockId b, ItemId item);
/* paid so far, 0..99 % weighted by item cost, or -1 if nothing yet */
int world_research_percent(const World *w, BlockId b);
/* Nodes of any kind (TechContent): researched / unlocked; selectable (its
 * objectives are complete: otherwise the original shows a lock and "???");
 * shown in the tree (the core, and anything whose parent is researched). */
int world_tech_unlocked(const World *w, TechContent c);
/* the sector to capture first (SectorComplete objective, campaign only), -1 = none */
int world_sector_missing(const World *w, TechContent c);
int world_tech_selectable(const World *w, TechContent c);
int world_research_visible(const World *w, TechContent c);
/* items that reached the core unlock their node (CoreBuild.handleItem) */
void world_sync_unlocks(World *w);
const char *research_result_text(ResearchResult r);

/* ---- events, for effects and sounds ----
 * The simulation reports what happened; the DS front end turns it into
 * Fx and sounds (in the original they are spawned from the same places).
 * A small ring: old events are dropped when nobody reads them. */
typedef enum {
    EV_NONE = 0,
    EV_SHOOT,            /* arg = UnitTypeId of the shooter, UNIT_TYPE_COUNT for a Duo */
    EV_HIT,              /* a bullet hit something */
    EV_UNIT_HIT,         /* arg = index of the unit that took damage */
    EV_UNIT_DIED,        /* arg = UnitTypeId */
    EV_EXPLOSION,        /* a crawler blew up */
    EV_BLOCK_DESTROYED,  /* arg = block size, arg2 = BlockId; x,y = centre */
    EV_CORE_DESTROYED,
    EV_WAVE,             /* a wave arrived */
    EV_CAPTURED,         /* the sector is captured; arg = SectorId */
    EV_BEAM,             /* a line from (x, y) to (x2, y2), arg = BeamKind */
    EV_HEAL,             /* a mender healed around it, arg = its size */
    EV_UNIT_CREATED,     /* a factory or reconstructor let a unit out, arg = UnitTypeId */
    EV_BUILT,            /* a site was finished (arg = size) or taken down (arg2 = 1) */
    EV_LAUNCH,           /* a launch pad sent its items */
    EV_LAND              /* a pod came down on a landing pad */
} EventType;

typedef struct {
    uint8_t type, arg, arg2;
    int32_t x, y;        /* sub units */
    int32_t x2, y2;      /* EV_BEAM: the other end */
} WorldEvent;

/* lines drawn for an instant: lightning (arc), laser (lancer), shrapnel
 * (fuse), tractor beam (parallax, every tick), point defense (segment) */
typedef enum { BEAM_LIGHTNING = 0, BEAM_LASER, BEAM_SHRAPNEL, BEAM_TRACTOR, BEAM_POINT,
               BEAM_SAP,            /* spiroct */
               BEAM_HEAL_LASER,     /* quasar */
               BEAM_HEAL_LIGHTNING, /* pulsar */
               BEAM_MELTDOWN,       /* ContinuousLaserBulletType, drawn again every 5 ticks */
               BEAM_RAIL,           /* foreshadow: RailBulletType */
               BEAM_REPAIR,         /* repair point / turret: RepairTurret's beam */
               BEAM_BUILD,          /* a builder at work (Drawf.buildBeam, Pal.accent) */
               BEAM_KINDS } BeamKind;

#define MAX_EVENTS 128
void world_emit(EventType type, int32_t x, int32_t y, int arg, int arg2);
void world_emit_beam(BeamKind kind, int32_t x, int32_t y, int32_t x2, int32_t y2);
/* Take the oldest pending event; 0 when there is none. */
int world_poll_event(WorldEvent *e);

/* ---- combat (combat.c) ---- */

/* Damage the building covering (x,y); destroys it at 0 health. */
void world_damage_building(World *w, int x, int y, int damage);
/* Spawn the next wave now (the "skip wave" button of the original). */
void world_next_wave(World *w);
int world_unit_count(const World *w, TeamId team);
/* living units of a type and team */
int world_unit_type_count(const World *w, TeamId team, int type);

/* Unit factories and reconstructors (the block covering (x,y)): what it
 * makes now (UnitTypeId, -1 if none), its progress 0..100; choosing the
 * next plan of a factory (UnitFactory.configure) returns the new unit or
 * -1 if (x,y) is not a factory */
int world_factory_unit(const World *w, int x, int y);
int world_unit_block_items(World *w, int x, int y, int slot);   /* items in a unit block's slot */
int world_factory_progress(const World *w, int x, int y);
int world_factory_next_plan(World *w, int x, int y);

/* Payload conveyors and routers (units only): the unit on the block whose
 * origin is (x,y) and where it is (sub units, facing), -1 if none */
#define PAYLOAD_MOVE 45     /* PayloadConveyor.moveTime */
int block_is_payload(int block);
int world_payload(const World *w, int x, int y, int32_t *px, int32_t *py, int *angle);

/* Launch pads (LaunchPad, LandingPad) and the interplanetary accelerator */
#define LAUNCH_CAPACITY 100   /* itemCapacity */
#define LAUNCH_TIME 1800      /* launchTime, ticks */
#define LAUNCH_POWER 800      /* consumePower(8), hundredths a tick */
#define LANDING_WATER 1500    /* consumeLiquid per landing */
#define LANDING_TIME 150      /* arrivalDuration, and the cooldown */
enum { LANDING_IDLE = 0, LANDING_ARRIVING, LANDING_UNLOADING, LANDING_COOLING };
#define ACCEL_POWER 1000      /* consumePower(10) */
#define ACCEL_CHARGE 6000     /* power satisfaction (x100) for 1% of the charge */
/* chooses the next destination of the launch pads among the captured
 * sectors (0 = none, only in a campaign); returns it */
int world_launch_next_dest(World *w);
/* the accelerator's slot: items it holds (-1: no such slot), how many it
 * needs and which */
int world_accel_items(const World *w, int x, int y, int slot, int *need, ItemId *item);
/* items of a kind a building holds (core, containers, launch pads) */
int world_block_item(World *w, int x, int y, ItemId item);

/* ---- logic (logic.c, logic.h) ---- */
#define LOGIC_PX_PER_TILE 16      /* a display's picture: 16 px a tile */
#define ILLUMINATOR_POWER 5       /* consumePower(0.05) */
int block_is_processor(int block);
int block_is_display(int block);
int logic_display_size(int block);   /* LogicDisplay.displaySize */
int logic_ipt(int block);            /* instructionsPerTick */
/* the processor / message / memory of the block at (x,y), given a slot of
 * World.logic the first time when create; NULL if none (or no free slot) */
LogicProc *world_logic_proc(World *w, int x, int y, int create);
char *world_message(World *w, int x, int y, int create);           /* LOGIC_MESSAGE_LEN bytes */
double *world_memory(World *w, int x, int y, int create, int *capacity);
int world_switch_toggle(World *w, int x, int y);   /* new state, -1 if not a switch */
int world_illuminator_lit(const World *w, int x, int y);
/* runs ipt instructions of the processor at (x,y) */
void logic_proc_update(World *w, int x, int y, int ipt);
/* the editor: a name's index + 1 (added if new; 0 when full), and after
 * changing the code (names resolved, the program starts again) */
int logic_name(LogicProc *p, const char *text);
void logic_code_changed(World *w, LogicProc *p);
void logic_instr_text(const LogicProc *p, int i, char *out, int size);
void logic_value_text(const World *w, const LogicProc *p, LogicValue v, char *out, int size);
/* the links of a processor (tile indices), how many */
int logic_links(World *w, LogicProc *p, int32_t *tiles, int max);
/* a display's picture (res x res, RGB332, rows down) and a number that
 * changes with each drawflush; NULL before the first one */
const uint8_t *logic_display_pixels(const World *w, int x, int y, int *res, int *version);
/* forget the pictures and the processors' drawing and links: after
 * loading or making a map (w may be NULL) */
void logic_reset_runtime(World *w);

/* Player: fly the ship towards a tile; it mines that tile when it is copper
 * or lead ore with nothing built on it (like tapping ore on mobile). It
 * shoots the closest enemy by itself. NULL while it is being rebuilt. */
void world_player_goal(World *w, int tile_x, int tile_y);
const Unit *world_player(const World *w);
/* Can the ship mine this tile at all (ore and tier, nothing built)? */
int world_player_can_mine(const World *w, int x, int y);
/* Health of the core, 0 once destroyed. */
int world_core_health(World *w);

#endif
