/*
 * Mindustry DSi - the fields of World, included twice: by world.h for the
 * World of now, and by save.c with the old sizes (save version 12 and
 * before), to read old saves field by field. Before including it, define
 * WORLD_BRIDGES, WORLD_STORAGE, WORLD_PLANS and WORLD_PLAN_COUNT (the type
 * of plan_count). No include guard: that is the point.
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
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
    BridgeBuffer bridges[WORLD_BRIDGES];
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
    StorageBuffer storages[WORLD_STORAGE];
    /* liquids made so far (their nodes in the tree; water always is) */
    uint8_t liquids_unlocked[8];
    /* blocks of ours that were destroyed: the poly builds them again
     * (TeamData.plans), the oldest first */
    struct { int16_t x, y; uint8_t block, rot, pad[2]; } rebuild[MAX_REBUILD];
    uint8_t rebuild_count;
    /* the ship's build plans (BuilderComp.plans), the next one first */
    BuildPlan plans[WORLD_PLANS];
    WORLD_PLAN_COUNT plan_count;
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
