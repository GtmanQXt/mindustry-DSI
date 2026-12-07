/*
 * Mindustry DSi - combat: enemy waves, units, bullets, item turrets.
 *
 * Port (simplified, integer-only) of these parts of the original
 * https://github.com/Anuken/Mindustry (GPLv3):
 *   ai/Pathfinder.java (costGround, flow field)  -> flow_update()
 *   ai/types/GroundAI.java                       -> ground_update()
 *   ai/types/SuicideAI.java                      -> crawler_update()
 *   ai/types/FlyingAI.java (circleAttack)        -> flying_update()
 *   ai/types/MinerAI, BuilderAI, RepairAI        -> miner/builder/repair_update()
 *   entities/comp/WeaponsComp, type/Weapon       -> weapons_update()
 *   entities/comp/MinerComp.java                 -> player_mine()
 *   entities/Damage.java (damage, tileDamage)    -> explode()
 *   content/UnitTypes.java                       -> unit_defs in content.c
 *   entities/bullet/BasicBulletType.java         -> bullet_update()
 *   world/blocks/defense/turrets/ItemTurret.java -> turret_update(), turret_accept()
 *   entities/bullet/FlakBulletType.java, ArtilleryBulletType.java -> bullet_update()
 *   game/Waves.java, ai/WaveSpawner.java         -> spawn_wave()
 *
 * Simplifications: legs are a cost field, not real legs; healing lasers and
 * lightning of our units only hurt enemies; units only avoid each other
 * with a simple push.
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include "combat.h"
#include "sector.h"
#include "trig.h"

#include <string.h>

#define HALF_TILE (SUB_PER_TILE / 2)
#define MAP_W_SUB (WORLD_W * SUB_PER_TILE)
#define MAP_H_SUB (WORLD_H * SUB_PER_TILE)

static int rnd(World *w, int n) { /* 0..n-1 */
    w->rng = w->rng * 1103515245u + 12345u;
    return (int)((w->rng >> 16) % (uint32_t)n);
}

static void lightning(World *w, int team, int32_t x, int32_t y, int angle, int damage, int length, int hits, int pierce_cap,
                      BeamKind beam);
static void line_damage(World *w, int team, int32_t x, int32_t y, int angle, int32_t length, int damage,
                        int hits, int cap, int32_t width);

static int is_building(const Tile *t) {
    /* an abandoned building is no one's: no unit aims at it */
    return t && t->block != BLOCK_AIR && t->block != BLOCK_ROCK && t->block != BLOCK_SPAWN &&
           !(t->flags & TILE_DERELICT);
}

static int32_t dist2(int32_t ax, int32_t ay, int32_t bx, int32_t by) {
    return dist2_sat(ax - bx, ay - by);
}

/* angle from a to b in binary degrees (64 = up on screen) */
static int angle_to(int32_t ax, int32_t ay, int32_t bx, int32_t by) {
    return trig_atan2(-(by - ay), bx - ax);
}

/* rotate `cur` towards `target` by at most `speed` */
static uint8_t turn_towards(int cur, int target, int speed) {
    int d = (int8_t)(uint8_t)(target - cur);
    if (d > speed) d = speed;
    if (d < -speed) d = -speed;
    return (uint8_t)(cur + d);
}

static int angle_diff(int a, int b) {
    int d = (int8_t)(uint8_t)(a - b);
    return d < 0 ? -d : d;
}

/* ------------------------------------------------------------------ */
/* Path field (Pathfinder.costGround): cost of walking to the core.    */
/* ------------------------------------------------------------------ */

/* Pathfinder.costGround for the enemy: our buildings can be walked
 * "through" by destroying them */
static MDSI_HOT int tile_cost(World *w, int x, int y) {
    /* inline and without bounds checks of each neighbour: it is run for
     * every tile of the map each time the field is made again */
    if ((unsigned)x >= WORLD_W || (unsigned)y >= WORLD_H) return -1;
    const Tile *t = &w->tiles[y * WORLD_W + x];
    if (t->block == BLOCK_ROCK || floor_defs[t->floor].deep) return -1;
    int cost = 1;
    if (floor_defs[t->floor].liquid) cost += 2;   /* Pathfinder: wet floors cost more */
    if (t->block != BLOCK_AIR &&
        (block_is_door(t->block) ? world_solid(w, x, y) : block_defs[t->block].solid)) {
        /* Pathfinder.costGround: a solid derelict building is in the way
         * (no one shoots it down) */
        if (t->flags & TILE_DERELICT) return -1;
        const Tile *o = t;
        if (t->part) {
            int ox, oy;
            world_origin(w, x, y, &ox, &oy);
            o = &w->tiles[oy * WORLD_W + ox];
        }
        cost += 1 + o->health / 20;
    }
    /* nearSolid: the map's edge or a rock next to it */
    if (x == 0 || y == 0 || x == WORLD_W - 1 || y == WORLD_H - 1 || t[1].block == BLOCK_ROCK ||
        t[-1].block == BLOCK_ROCK || t[WORLD_W].block == BLOCK_ROCK || t[-WORLD_W].block == BLOCK_ROCK)
        cost += 2;
    return cost;
}

/* costGround for our units: our own solid buildings are in the way (doors
 * are teamPassable) */
static int tile_cost_ally(World *w, int x, int y) {
    Tile *t = world_tile(w, x, y);
    if (!t || t->block == BLOCK_ROCK || floor_defs[t->floor].deep) return -1;
    if (block_defs[t->block].solid && !block_is_door(t->block)) return -1;
    int cost = 1;
    if (floor_defs[t->floor].liquid) cost += 2;
    for (int d = 0; d < 4; d++) {
        Tile *n = world_tile(w, x + dir_dx[d], y + dir_dy[d]);
        if (!n || n->block == BLOCK_ROCK) { cost += 2; break; }
    }
    return cost;
}

/* Pathfinder.costLegs: over buildings and deep water, round the rocks */
static int tile_cost_legs(World *w, int x, int y) {
    Tile *t = world_tile(w, x, y);
    if (!t || t->block == BLOCK_ROCK) return -1;
    return 1 + (floor_defs[t->floor].deep ? 6 : 0) + (block_defs[t->block].solid ? 5 : 0);
}

/* Pathfinder.costNaval: only liquid floors, round the solid blocks, away
 * from the shore */
static int naval_floor(World *w, int x, int y) {
    Tile *t = world_tile(w, x, y);
    return t && t->block != BLOCK_ROCK && floor_defs[t->floor].liquid;
}
static int tile_cost_naval(World *w, int x, int y) {
    if (!naval_floor(w, x, y) || world_solid(w, x, y)) return -1;
    int cost = 1 + (floor_defs[world_tile(w, x, y)->floor].deep ? 0 : 1);
    for (int d = 0; d < 4; d++)
        if (!naval_floor(w, x + dir_dx[d], y + dir_dy[d]) || world_solid(w, x + dir_dx[d], y + dir_dy[d])) {
            cost += 14;
            break;
        }
    return cost;
}

/* Dijkstra with a bucket queue (Dial's algorithm): edge costs are small
 * integers, so every step is O(1). On the DS this matters: it runs each time
 * something is built or destroyed. Each tile waits in at most one bucket,
 * in a doubly linked list through q_next / q_prev, so the queue needs no
 * more memory than the map. The tables are allocated the first time
 * (world_table): too big for the DS's static data on a 256x256 map. */
#define NTILES (WORLD_W * WORLD_H)
#define BUCKETS 128               /* > largest edge cost */
#define Q_NONE (-1)               /* not queued */

static int8_t *cost;              /* [NTILES]: -1 = impassable */
static uint32_t *dist;            /* [NTILES] */
static int32_t *q_next, *q_prev;  /* [NTILES] */
static int32_t bucket_head[BUCKETS];

/* the other fields (Pathfinder's flow fields per team and cost type), not
 * saved: made again with w->flow */
enum { FIELD_LEGS = 0, FIELD_ALLY, FIELD_ALLY_LEGS, FIELD_NAVAL, FIELD_ALLY_NAVAL, FIELDS };
static uint16_t *fields[FIELDS];  /* [NTILES] each */

static void q_remove(int n) {
    int b = (int)(dist[n] % BUCKETS);
    if (q_prev[n] >= 0) q_next[q_prev[n]] = q_next[n];
    else bucket_head[b] = q_next[n];
    if (q_next[n] >= 0) q_prev[q_next[n]] = q_prev[n];
}

static void q_push(int n, uint32_t d) {
    int b = (int)(d % BUCKETS);
    q_prev[n] = Q_NONE;
    q_next[n] = bucket_head[b];
    if (bucket_head[b] >= 0) q_prev[bucket_head[b]] = n;
    bucket_head[b] = n;
}

/* One field is made by a job: the costs and the start tiles (FLOW_COSTS),
 * then the search (FLOW_SEARCH), then the result is copied out. A job runs
 * to the end at once when a field is needed now (flow_field), or a slice
 * at a time each tick when the map changed (flow_background): on the DS a
 * whole field of a 256x256 map took a few frames, and it was made again
 * every half second while something was being built, so the game stalled.
 * Pathfinder does the same on its own thread; units follow the old field
 * until the new one is ready. */
enum { FLOW_IDLE, FLOW_COSTS, FLOW_SEARCH, FLOW_COPY };
static struct {
    int phase;
    uint16_t *out;
    int (*cost_fn)(World *, int, int);
    int to_spawn;
    int i, pending;
    uint32_t d;
} job;
static uint8_t *queued;   /* [NTILES]: waiting in a bucket */

static void job_begin(uint16_t *out, int (*cost_fn)(World *, int, int), int to_spawn) {
    world_table((void **)&cost, NTILES);
    world_table((void **)&dist, NTILES * sizeof(*dist));
    world_table((void **)&q_next, NTILES * sizeof(*q_next));
    world_table((void **)&q_prev, NTILES * sizeof(*q_prev));
    world_table((void **)&queued, NTILES);
    for (int b = 0; b < BUCKETS; b++) bucket_head[b] = Q_NONE;
    job.phase = FLOW_COSTS;
    job.out = out;
    job.cost_fn = cost_fn;
    job.to_spawn = to_spawn;
    job.i = job.pending = 0;
    job.d = 0;
}

/* Work on the job: `budget` tiles costed, or half as many tiles taken from
 * the queue. 1 when the field is done. */
/* block_is_core, inline: asked for every tile of the map */
static inline int is_core(int block) {
    return block == BLOCK_CORE || block == BLOCK_CORE_FOUNDATION || block == BLOCK_CORE_NUCLEUS;
}

static MDSI_HOT int job_run(World *w, int budget) {
    if (job.phase == FLOW_COSTS) {
        int to_spawn = job.to_spawn, spawn = w->spawn_y * WORLD_W + w->spawn_x;
        int end = job.i + budget < NTILES ? job.i + budget : NTILES;
        int mw = world_map_w(w), mh = world_map_h(w);
        budget -= end - job.i;
        for (int i = job.i, x = i % WORLD_W, y = i / WORLD_W; i < end; i++) {
            /* off the map: nothing to walk */
            int c = x < mw && y < mh ? job.cost_fn(w, x, y) : -1;
            if (++x == WORLD_W) { x = 0; y++; }
            cost[i] = (int8_t)(c >= BUCKETS ? BUCKETS - 1 : c);
            if (to_spawn ? i == spawn : is_core(w->tiles[i].block)) {
                /* a start; to the core, never walked into again (no need
                 * to look at the tiles in the search) */
                if (!to_spawn) cost[i] = -1;
                dist[i] = 0;
                q_push(i, 0);
                queued[i] = 1;
                job.pending++;
            } else {
                dist[i] = UINT32_MAX;
                queued[i] = 0;
            }
        }
        job.i = end;
        if (end < NTILES) return 0;
        job.phase = FLOW_SEARCH;
    }
    while (job.pending > 0) {
        int b = (int)(job.d % BUCKETS);
        if (bucket_head[b] < 0) { job.d++; continue; }
        if (budget <= 0) return 0;
        budget -= 2;
        int n = bucket_head[b];
        bucket_head[b] = q_next[n];
        if (bucket_head[b] >= 0) q_prev[bucket_head[b]] = Q_NONE;
        queued[n] = 0;
        job.pending--;
        int x = n % WORLD_W, y = n / WORLD_W;
        for (int k = 0; k < 4; k++) {
            int nx = x + dir_dx[k], ny = y + dir_dy[k];
            if (nx < 0 || ny < 0 || nx >= WORLD_W || ny >= WORLD_H) continue;
            int m = ny * WORLD_W + nx;
            if (cost[m] < 0) continue;
            uint32_t nd = job.d + (uint32_t)cost[m];
            if (nd < dist[m]) {
                if (queued[m]) q_remove(m);
                else job.pending++;
                dist[m] = nd;
                q_push(m, nd);
                queued[m] = 1;
            }
        }
    }
    /* the result, also a part at a time (all of it at once was a spike) */
    if (job.phase == FLOW_SEARCH) { job.phase = FLOW_COPY; job.i = 0; }
    int chunk = budget <= 0 ? 8 : budget >= NTILES / 8 ? NTILES : 8 * budget;
    int end = job.i + chunk < NTILES ? job.i + chunk : NTILES;
    for (int i = job.i; i < end; i++)
        job.out[i] = dist[i] >= FLOW_IMPASSABLE ? FLOW_IMPASSABLE : (uint16_t)dist[i];
    job.i = end;
    if (end < NTILES) return 0;
    job.phase = FLOW_IDLE;
    return 1;
}

static uint8_t fields_wanted;   /* fields some unit used since they were made */
static uint8_t fields_new;      /* wanted fields not made yet */

/* the fields being made again in slices: bit 0 w->flow, bit 1 + f fields[f] */
static uint8_t flow_todo;

static void field_job(World *w, int f) {
    if (f < 0) { job_begin(w->flow, tile_cost, 0); return; }
    int naval = f == FIELD_NAVAL || f == FIELD_ALLY_NAVAL;
    job_begin(fields[f], naval ? tile_cost_naval : f == FIELD_ALLY ? tile_cost_ally : tile_cost_legs,
              f == FIELD_ALLY || f == FIELD_ALLY_LEGS || f == FIELD_ALLY_NAVAL);
}

/* targets: the core (enemies) or the spawn (our units); made now. A field
 * being made in slices is started again afterwards (the job's tables are
 * shared). */
static void flow_field(World *w, int f) {
    if (flow_todo) {
        flow_todo = 0;
        w->flow_dirty = 1;
    }
    field_job(w, f);
    job_run(w, 1 << 30);
}

static void flow_update(World *w) {
    flow_field(w, -1);
    /* the others only while some unit walks them (most games have no legs
     * and few units of ours on the ground) */
    for (int f = 0; f < FIELDS; f++)
        if (fields_wanted & (1 << f)) flow_field(w, f);
    fields_new = 0;
    w->flow_dirty = 0;
}

/* tiles costed per tick while the fields are made again (a tile taken from
 * the queue counts two): about 50 ticks for a field of a 256x256 map */
#define FLOW_BUDGET 2500

static void flow_background(World *w) {
    if (!flow_todo && fields_new && !w->flow_dirty) {
        flow_todo = (uint8_t)(fields_new << 1);
        fields_new = 0;
        int bit = 0;
        while (!(flow_todo & (1 << bit))) bit++;
        field_job(w, bit - 1);
    }
    if (!flow_todo) {
        if (!w->flow_dirty) return;
        /* a field never made (all 0, even at the spawn): units would have
         * nowhere to go meanwhile, so made now */
        int spawn = w->spawn_y * WORLD_W + w->spawn_x;
        if (!w->flow[spawn] && !block_is_core(w->tiles[spawn].block)) {
            flow_update(w);
            return;
        }
        w->flow_dirty = 0;   /* changes from now on: made again afterwards */
        flow_todo = (uint8_t)(1 | fields_wanted << 1);
        fields_new = 0;
        field_job(w, -1);
    }
    if (!job_run(w, FLOW_BUDGET)) return;
    flow_todo &= (uint8_t)(flow_todo - 1);   /* this one is done */
    if (!flow_todo) return;
    int bit = 0;
    while (!(flow_todo & (1 << bit))) bit++;
    field_job(w, bit - 1);
}

/* the field a unit walks: made the first time it is asked for */
static uint16_t *unit_field(World *w, const Unit *u) {
    int legs = unit_defs[u->type].legs, naval = unit_defs[u->type].naval, crux = u->team == TEAM_CRUX;
    if (crux && !legs && !naval) return w->flow;
    int f = naval ? (crux ? FIELD_NAVAL : FIELD_ALLY_NAVAL) : crux ? FIELD_LEGS : legs ? FIELD_ALLY_LEGS : FIELD_ALLY;
    if (!(fields_wanted & (1 << f))) {
        /* made in slices like the others (all at once it stalled the DS
         * for a good part of a second when the first such unit came):
         * meanwhile the enemies go by the ground field, ours wait */
        fields_wanted |= (uint8_t)(1 << f);
        fields_new |= (uint8_t)(1 << f);
        world_table((void **)&fields[f], NTILES * sizeof(*fields[f]));
        if (crux) memcpy(fields[f], w->flow, NTILES * sizeof(*fields[f]));
        else for (int i = 0; i < NTILES; i++) fields[f][i] = FLOW_IMPASSABLE;
    }
    return fields[f];
}

static uint16_t field_at(const uint16_t *field, int x, int y) {
    if (x < 0 || y < 0 || x >= WORLD_W || y >= WORLD_H) return FLOW_IMPASSABLE;
    return field[y * WORLD_W + x];
}

static uint16_t flow_at(World *w, int x, int y) {
    if (x < 0 || y < 0 || x >= WORLD_W || y >= WORLD_H) return FLOW_IMPASSABLE;
    return w->flow[y * WORLD_W + x];
}


static int iabs(int v) { return v < 0 ? -v : v; }

static uint32_t isqrt64(uint64_t v) {
    uint64_t r = 0, bit = (uint64_t)1 << 62;
    while (bit > v) bit >>= 2;
    while (bit) {
        if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; }
        else r >>= 1;
        bit >>= 2;
    }
    return (uint32_t)r;
}

/* Predict.intercept(): where to aim from (sx,sy) so a bullet of `speed`
 * meets the unit, assuming it keeps its velocity. Integer quadratic. */
static void lead(int32_t sx, int32_t sy, const Unit *t, int speed, int32_t *px, int32_t *py) {
    *px = t->x;
    *py = t->y;
    int64_t vx = t->vx, vy = t->vy;
    if (vx == 0 && vy == 0) return;
    int64_t tx = t->x - sx, ty = t->y - sy;
    int64_t a = vx * vx + vy * vy - (int64_t)speed * speed;
    int64_t b = 2 * (vx * tx + vy * ty);
    int64_t c = tx * tx + ty * ty;
    int64_t time4;   /* ticks x4 */
    if (a == 0) {
        if (b >= 0) return;
        time4 = -4 * c / b;
    } else {
        int64_t disc = b * b - 4 * a * c;
        if (disc < 0) return;
        int64_t r = isqrt64((uint64_t)disc);
        int64_t t0 = (-b - r) * 2 / a, t1 = (-b + r) * 2 / a;   /* *4 / (2a) */
        time4 = t0 < t1 ? t0 : t1;
        if (time4 < 0) time4 = t0 > t1 ? t0 : t1;
    }
    if (time4 <= 0 || time4 > 4 * 255) return;
    *px = t->x + (int32_t)(vx * time4 / 4);
    *py = t->y + (int32_t)(vy * time4 / 4);
}

/* ------------------------------------------------------------------ */
/* Setup                                                               */
/* ------------------------------------------------------------------ */

static void clear_rock(World *w, int x, int y) {
    Tile *t = world_tile(w, x, y);
    if (t && t->block == BLOCK_ROCK && x > 0 && y > 0 && x < WORLD_W - 1 && y < WORLD_H - 1)
        t->block = BLOCK_AIR;
}

static void spawn_player(World *w) {
    Unit *u = &w->units[PLAYER_UNIT];
    memset(u, 0, sizeof(*u));
    u->alive = 1;
    u->team = TEAM_SHARDED;
    /* CoreBlock.unitType: alpha, beta or gamma */
    u->type = (uint8_t)world_ship_type(w);
    u->health = (int16_t)unit_defs[u->type].health;
    world_core_center(w, &u->x, &u->y);
    u->angle = 64;
    u->target_x = u->target_y = u->target_unit = -1;
    u->task_x = u->task_y = -1;
    w->goal_x = u->x;
    w->goal_y = u->y;
    w->stack_amount = 0;
    w->mine_timer = 0;
}

void combat_init(World *w, uint32_t seed) {
    world_blocks_changed();   /* spawns and corridors change the terrain */
    w->rng = seed | 1;
    fields_wanted = fields_new = 0;
    memset(w->units, 0, sizeof(w->units));
    memset(w->bullets, 0, sizeof(w->bullets));
    w->wave = 0;
    w->wave_timer = w->sector.id ? sector_maps[w->sector.id - 1].first_wave : FIRST_WAVE_TIME;
    w->game_over = 0;
    w->mine_x = w->mine_y = -1;
    w->respawn_timer = 0;
    spawn_player(w);

    if (w->sector.id) {
        /* a sector: the map's spawns (the converter opened their way) */
        world_tile(w, w->spawn_x, w->spawn_y)->block = BLOCK_SPAWN;
        for (int i = 0; i + 1 < w->sector.spawn_count; i++)
            world_tile(w, w->sector.spawn_x[i], w->sector.spawn_y[i])->block = BLOCK_SPAWN;
        w->flow_dirty = 1;
        flow_update(w);
        return;
    }

    /* Spawn: a free tile far from the core. */
    int sx = 4, sy = 4;
    for (int tries = 0; tries < 500; tries++) {
        int x = 4 + rnd(w, WORLD_W - 8), y = 4 + rnd(w, WORLD_H - 8);
        int dx = x - w->core_x, dy = y - w->core_y;
        if (dx * dx + dy * dy < 24 * 24 || floor_defs[world_tile(w, x, y)->floor].deep) continue;
        sx = x; sy = y;
        if (world_tile(w, x, y)->block == BLOCK_AIR) break;
    }
    w->spawn_x = sx;
    w->spawn_y = sy;
    for (int y = sy - 2; y <= sy + 2; y++)
        for (int x = sx - 2; x <= sx + 2; x++) clear_rock(w, x, y);

    /* Make sure the spawn can reach the core: carve a 2-wide corridor. */
    flow_update(w);
    if (flow_at(w, sx, sy) == FLOW_IMPASSABLE) {
        int x = sx, y = sy;
        while (x != w->core_x || y != w->core_y) {
            clear_rock(w, x, y);
            clear_rock(w, x + 1, y);
            clear_rock(w, x, y + 1);
            int dx = w->core_x - x, dy = w->core_y - y;
            if (iabs(dx) > iabs(dy)) x += dx > 0 ? 1 : -1;
            else y += dy > 0 ? 1 : -1;
        }
    }
    Tile *s = world_tile(w, sx, sy);
    s->block = BLOCK_SPAWN;
    w->flow_dirty = 1;
    flow_update(w);
}

/* ------------------------------------------------------------------ */
/* Targets                                                             */
/* ------------------------------------------------------------------ */

static int is_flying(const Unit *u) { return unit_defs[u->type].flying; }
static int hits_unit(int hits, const Unit *u) { return hits & (is_flying(u) ? HITS_AIR : HITS_GROUND); }

static int building_center(World *w, int x, int y, int32_t *cx, int32_t *cy, int *size) {
    Tile *t = world_tile(w, x, y);
    if (!is_building(t)) return 0;
    int ox, oy, sz = block_defs[t->block].size;
    world_origin(w, x, y, &ox, &oy);
    *cx = ox * SUB_PER_TILE + sz * HALF_TILE;
    *cy = oy * SUB_PER_TILE + sz * HALF_TILE;
    if (size) *size = sz * SUB_PER_TILE;
    return 1;
}

static void clear_target(Unit *u) { u->target_x = u->target_y = u->target_unit = -1; }

/* Position and size (sub) of what a unit is aiming at; 0 when it has none
 * or it no longer exists. Our units aim at buildings only to heal them. */
static int target_pos(World *w, Unit *u, int32_t *x, int32_t *y, int *size) {
    if (u->target_unit >= 0) {
        Unit *t = &w->units[u->target_unit];
        if (!t->alive || t->team == u->team) { u->target_unit = -1; return 0; }
        *x = t->x; *y = t->y;
        if (size) *size = unit_defs[t->type].hit_size;
        return 1;
    }
    if (u->target_x >= 0) {
        if (building_center(w, u->target_x, u->target_y, x, y, size)) return 1;
        u->target_x = u->target_y = -1;
    }
    return 0;
}

/* Units.closestTarget(): the closest enemy unit within range that the unit
 * can hurt (`hits`), otherwise the closest building (only the enemy has
 * buildings to shoot at). */
static int find_target(World *w, Unit *u, int32_t range, int under_bullets, int hits) {
    int32_t best = range * range;
    clear_target(u);
    for (int i = 0; i < MAX_UNITS; i++) {
        Unit *o = &w->units[i];
        if (!o->alive || o->team == u->team || !hits_unit(hits, o)) continue;
        int32_t d = dist2(u->x, u->y, o->x, o->y);
        if (d < best) { best = d; u->target_unit = (int8_t)i; }
    }
    if (u->target_unit >= 0 || u->team == TEAM_SHARDED || !(hits & HITS_GROUND)) return u->target_unit >= 0;

    int r = range / SUB_PER_TILE + 1;
    int ux = u->x / SUB_PER_TILE, uy = u->y / SUB_PER_TILE;
    best = range * range;
    for (int y = uy - r; y <= uy + r; y++)
        for (int x = ux - r; x <= ux + r; x++) {
            Tile *t = world_tile(w, x, y);
            if (!is_building(t) || (!under_bullets && block_defs[t->block].under_bullets)) continue;
            int32_t d = dist2(u->x, u->y, x * SUB_PER_TILE + HALF_TILE, y * SUB_PER_TILE + HALF_TILE);
            if (d < best) { best = d; u->target_x = (int16_t)x; u->target_y = (int16_t)y; }
        }
    return u->target_x >= 0;
}

/* AIController.retarget(): a target search every RETARGET_TIME ticks, and
 * at once when the target is gone. A unit that found nothing waits for the
 * timer too (the original's 40 ticks with no target): the search scans
 * every tile in range, and with dozens of enemies walking to the core it
 * took most of the DS's frame when it ran every tick. */
static int retarget_due(World *w, Unit *u, int32_t *tcx, int32_t *tcy) {
    int had = u->target_unit >= 0 || u->target_x >= 0;
    int has = target_pos(w, u, tcx, tcy, 0);
    if (u->retarget > 0 && (has || !had)) {
        u->retarget--;
        return 0;
    }
    u->retarget = RETARGET_TIME;
    return 1;
}

static void target_core(World *w, Unit *u) {
    clear_target(u);
    u->target_x = (int16_t)w->core_x;
    u->target_y = (int16_t)w->core_y;
}

/* BlockFlag targets of flying units (UnitType.targetFlags): the closest of
 * our buildings of a kind, anywhere. Horizon: factories (crafters and unit
 * factories); zenith: storage and batteries. */
static int flagged(int block, int type) {
    if (type == UNIT_HORIZON)
        return crafter_def(block) || factory_def(block) || reconstructor_def(block) || separator_def(block) ||
               block == BLOCK_GRAPHITE_PRESS || block == BLOCK_SILICON_SMELTER;
    if (type == UNIT_ZENITH) return storage_capacity(block) || battery_capacity(block);
    /* antumbra: generators (then the core); quad: batteries, factories */
    if (type == UNIT_ANTUMBRA)
        return block == BLOCK_COMBUSTION_GENERATOR || block == BLOCK_STEAM_GENERATOR ||
               block == BLOCK_DIFFERENTIAL_GENERATOR || block == BLOCK_THORIUM_REACTOR || block == BLOCK_IMPACT_REACTOR ||
               block == BLOCK_RTG_GENERATOR || block == BLOCK_THERMAL_GENERATOR || power_production(block);
    /* eclipse: reactors, batteries (then the core) */
    if (type == UNIT_ECLIPSE)
        return block == BLOCK_THORIUM_REACTOR || block == BLOCK_IMPACT_REACTOR || battery_capacity(block);
    if (type == UNIT_QUAD)
        return battery_capacity(block) || crafter_def(block) || factory_def(block) || reconstructor_def(block) ||
               separator_def(block) || block == BLOCK_GRAPHITE_PRESS || block == BLOCK_SILICON_SMELTER;
    return 0;
}

static int target_flag(World *w, Unit *u) {
    int32_t best = INT32_MAX;
    int bx = -1, by = -1;
    int count;
    const int32_t *list = world_buildings(w, &count);
    for (int k = 0; k < count; k++) {
        int x = list[k] % WORLD_W, y = list[k] / WORLD_W;
        {
            Tile *t = &w->tiles[list[k]];
            if (t->block == BLOCK_AIR || t->part != 0 || !flagged(t->block, u->type)) continue;
            int32_t half = block_defs[t->block].size * HALF_TILE;
            int32_t d = dist2(u->x, u->y, x * SUB_PER_TILE + half, y * SUB_PER_TILE + half);
            if (d < best) { best = d; bx = x; by = y; }
        }
    }
    if (bx < 0) return 0;
    clear_target(u);
    u->target_x = (int16_t)bx;
    u->target_y = (int16_t)by;
    return 1;
}

/* ------------------------------------------------------------------ */
/* Bullets and damage                                                  */
/* ------------------------------------------------------------------ */

/* speed_pct: the speed in percent (velocityRnd) */
static int spawn_bullet_scaled(World *w, int32_t x, int32_t y, int angle, BulletTypeId type,
                               TeamId team, int aim_x, int aim_y, int speed_pct) {
    for (int i = 0; i < MAX_BULLETS; i++) {
        Bullet *b = &w->bullets[i];
        if (b->alive) continue;
        const BulletType *bt = &bullet_types[type];
        memset(b, 0, sizeof(*b));
        b->alive = 1;
        b->type = (uint8_t)type;
        b->team = (uint8_t)team;
        b->life = (uint8_t)bt->lifetime;
        b->x = x;
        b->y = y;
        b->vx = trig_cos(angle) * bt->speed / TRIG_ONE * speed_pct / 100;
        b->vy = -trig_sin(angle) * bt->speed / TRIG_ONE * speed_pct / 100;
        b->aim_x = (int16_t)aim_x;
        b->aim_y = (int16_t)aim_y;
        return i;
    }
    return -1;
}

static int spawn_bullet(World *w, int32_t x, int32_t y, int angle, BulletTypeId type,
                        TeamId team, int aim_x, int aim_y) {
    return spawn_bullet_scaled(w, x, y, angle, type, team, aim_x, aim_y, 100);
}

static void explode(World *w, Unit *u);

static void kill_unit(World *w, Unit *u) {
    u->alive = 0;
    if (u == &w->units[PLAYER_UNIT]) {
        w->respawn_timer = ALPHA_RESPAWN_TIME;
        w->stack_amount = 0;
    }
    /* the crawler's weapon has shootOnDeath: it blows up when killed too */
    if (u->type == UNIT_CRAWLER) explode(w, u);
    else world_emit(EV_UNIT_DIED, u->x, u->y, u->type, 0);
}

/* Damage.applyArmor(): armor comes off every hit, but at least
 * minArmorDamage (a tenth) is left; then the shield takes it first */
static void damage_unit(World *w, Unit *u, int damage) {
    if (!u->alive) return;
    int armor = unit_defs[u->type].armor;
    if (armor && damage > 0) {
        int min = (damage + 5) / 10;
        damage = damage - armor > min ? damage - armor : min;
    }
    if (u->shield > 0) {
        int absorbed = damage < u->shield ? damage : u->shield;
        u->shield = (int16_t)(u->shield - absorbed);
        damage -= absorbed;
    }
    u->health = (int16_t)(u->health - damage);
    world_emit(EV_UNIT_HIT, u->x, u->y, (int)(u - w->units), 0);
    if (u->health <= 0) kill_unit(w, u);
}

static void heal_unit(Unit *u, int amount) {
    int max = unit_defs[u->type].health;
    int h = u->health + amount;
    u->health = (int16_t)(h > max ? max : h);
}

/* healPercent: a building of ours gets back a share of its health */
static int heal_building(World *w, int x, int y, int percent_x10) {
    Tile *t = world_tile(w, x, y);
    if (!is_building(t)) return 0;
    int ox, oy;
    world_origin(w, x, y, &ox, &oy);
    Tile *o = world_tile(w, ox, oy);
    int max = block_defs[o->block].health;
    if (!max || o->health >= max) return 0;
    int h = o->health + max * percent_x10 / 1000;
    if (h == o->health) h++;
    o->health = (uint16_t)(h > max ? max : h);
    return 1;
}

static int building_damaged(World *w, int x, int y) {
    Tile *t = world_tile(w, x, y);
    if (!is_building(t) || block_is_core(t->block) || !block_defs[t->block].health) return 0;
    int ox, oy;
    world_origin(w, x, y, &ox, &oy);
    Tile *o = world_tile(w, ox, oy);
    return o->health < block_defs[o->block].health;
}

/* Damage.tileDamage(): rays from the centre; every building hit takes the
 * damage left at that distance and absorbs its own health from the ray, so
 * walls protect what is behind them. Damage is in hundredths here. */
#define SPLASH_MAX_R 6
static void tile_damage(World *w, int cx, int cy, int32_t radius, int damage100) {
    Tile *in = world_tile(w, cx, cy);
    if (is_building(in) && block_defs[in->block].size > 1) {
        int ox, oy;
        world_origin(w, cx, cy, &ox, &oy);
        int size = block_defs[in->block].size;
        if (world_tile(w, ox, oy)->health * 100 > damage100) {
            /* inside a multiblock: the damage of a whole side, at once */
            int mult10 = radius * 4 / SUB_PER_TILE;    /* baseRadius * 0.4, x10 */
            if (mult10 > size * 10) mult10 = size * 10;
            world_damage_building(w, ox, oy, damage100 * mult10 / 1000);
            return;
        }
    }

    static int32_t damages[2 * SPLASH_MAX_R + 1][2 * SPLASH_MAX_R + 1];
    memset(damages, 0, sizeof(damages));
    int rad_x2 = radius * 2 / SUB_PER_TILE;              /* radius in half tiles */
    if (rad_x2 < 1) rad_x2 = 1;
    int32_t r2_x4 = rad_x2 * rad_x2;                     /* radius^2 in quarter tiles */
    int rays = (int)((radius * 2 * 314 / 100 + SUB_PER_TILE - 1) / SUB_PER_TILE) + 1;
    for (int i = 0; i <= rays; i++) {
        int a = i * 256 / rays;
        int ex = cx + trig_cos(a) * radius / TRIG_ONE / SUB_PER_TILE;
        int ey = cy - trig_sin(a) * radius / TRIG_ONE / SUB_PER_TILE;
        int x = cx, y = cy, dealt = 0;
        int xdist = iabs(ex - x), ydist = -iabs(ey - y);
        int xstep = x < ex ? 1 : -1, ystep = y < ey ? 1 : -1;
        int error = xdist + ydist;
        while (x != ex || y != ey) {
            Tile *t = world_tile(w, x, y);
            if (is_building(t) && iabs(x - cx) <= SPLASH_MAX_R && iabs(y - cy) <= SPLASH_MAX_R) {
                int ox, oy;
                world_origin(w, x, y, &ox, &oy);
                /* (1 - d^2/r^2 + 0.6) / 1.6 at the circle edge scale 0.6 */
                int32_t d2_x4 = 4 * ((x - cx) * (x - cx) + (y - cy) * (y - cy));
                int32_t mult1000 = (1600 - d2_x4 * 1000 / r2_x4) * 1000 / 1600;
                int32_t next = damage100 * mult1000 / 1000 - dealt;
                int32_t *slot = &damages[y - cy + SPLASH_MAX_R][x - cx + SPLASH_MAX_R];
                if (next > *slot) *slot = next;
                dealt += world_tile(w, ox, oy)->health * 100;
                if (next - dealt <= 0) break;
            }
            if (2 * error - ydist > xdist - 2 * error) { error += ydist; x += xstep; }
            else { error += xdist; y += ystep; }
        }
    }
    for (int dy = -SPLASH_MAX_R; dy <= SPLASH_MAX_R; dy++)
        for (int dx = -SPLASH_MAX_R; dx <= SPLASH_MAX_R; dx++) {
            int32_t d = damages[dy + SPLASH_MAX_R][dx + SPLASH_MAX_R];
            if (d >= 100) world_damage_building(w, cx + dx, cy + dy, d / 100);
        }
}

/* The crawler's bullet: splash damage around it (Damage.damage), then the
 * crawler dies (killShooter). Units take damage * (1 - 0.6 * dist / radius). */
static void explode(World *w, Unit *u) {
    u->alive = 0;
    world_emit(EV_EXPLOSION, u->x, u->y, 0, 0);
    int32_t r = CRAWLER_SPLASH_RADIUS;
    for (int i = 0; i < MAX_UNITS; i++) {
        Unit *o = &w->units[i];
        if (!o->alive || o->team == u->team) continue;
        int32_t d = isqrt((uint32_t)dist2(u->x, u->y, o->x, o->y));
        if (d >= r) continue;
        damage_unit(w, o, CRAWLER_SPLASH_DAMAGE * (1000 - 600 * d / r) / 1000);
    }
    if (u->team == TEAM_CRUX)
        tile_damage(w, u->x / SUB_PER_TILE, u->y / SUB_PER_TILE, r,
                    CRAWLER_SPLASH_DAMAGE * CRAWLER_BUILDING_DAMAGE_X100);
}

void world_explosion(World *w, int32_t x, int32_t y, int32_t radius, int damage) {
    for (int i = 0; i < MAX_UNITS; i++) {
        Unit *o = &w->units[i];
        if (!o->alive) continue;
        int32_t d = isqrt((uint32_t)dist2(x, y, o->x, o->y));
        if (d < radius) damage_unit(w, o, (int)(damage * (1000 - 600 * (int64_t)d / radius) / 1000));
    }
    int r = radius / SUB_PER_TILE + MAX_BLOCK_SIZE, tx = x / SUB_PER_TILE, ty = y / SUB_PER_TILE;
    for (int by = ty - r; by <= ty + r; by++)
        for (int bx = tx - r; bx <= tx + r; bx++) {
            Tile *t = world_tile(w, bx, by);
            if (!is_building(t) || t->part != 0) continue;
            int32_t half = block_defs[t->block].size * HALF_TILE;
            int32_t d = isqrt((uint32_t)dist2(x, y, bx * SUB_PER_TILE + half, by * SUB_PER_TILE + half));
            if (d < radius) world_damage_building(w, bx, by, (int)(damage * (1000 - 600 * (int64_t)d / radius) / 1000));
        }
}

static int hit_radius(const Unit *u) { return unit_defs[u->type].hit_size / 2 + WU(2); }

/* Damage.damage(): splash on the units of other teams within the radius,
 * damage * (1 - 0.6 * dist / radius), only those on the ground or in the
 * air as the bullet says */
static void splash_units(World *w, int32_t x, int32_t y, int team, int32_t r, int damage, int hits) {
    for (int i = 0; i < MAX_UNITS; i++) {
        Unit *o = &w->units[i];
        if (!o->alive || o->team == team) continue;
        if (!(hits & (unit_defs[o->type].flying ? HITS_AIR : HITS_GROUND))) continue;
        int32_t d = isqrt((uint32_t)dist2(x, y, o->x, o->y));
        if (d >= r) continue;
        damage_unit(w, o, damage * (1000 - 600 * d / r) / 1000);
    }
}

/* fragBullets: fragments flying off in random directions */
static void bullet_frag(World *w, Bullet *b) {
    const BulletType *bt = &bullet_types[b->type];
    for (int i = 0; i < bt->frag_count; i++)
        spawn_bullet_scaled(w, b->x, b->y, rnd(w, 256), (BulletTypeId)bt->frag, (TeamId)b->team, -1, -1,
                            20 + rnd(w, 81));
}

/* Bullet.hit(): the hit effect, the splash damage (enemy shells also hurt
 * our buildings: Damage.damage with ground = true) and the fragments */
static void bullet_hit(World *w, Bullet *b) {
    const BulletType *bt = &bullet_types[b->type];
    world_emit(EV_HIT, b->x, b->y, bt->splash_damage ? 1 : 0, 0);
    if (bt->splash_damage) {
        splash_units(w, b->x, b->y, b->team, bt->splash_radius, bt->splash_damage, bt->splash_hits);
        if (b->team == TEAM_CRUX && (bt->splash_hits & HITS_GROUND))
            tile_damage(w, b->x / SUB_PER_TILE, b->y / SUB_PER_TILE, bt->splash_radius, bt->splash_damage * 100);
    }
    if (bt->frag) bullet_frag(w, b);
    /* lightning: bolts in random directions (lightningDamage) */
    for (int i = 0; i < bt->lightning; i++)
        lightning(w, b->team, b->x, b->y, rnd(w, 256), bt->lightning_damage, bt->lightning_length,
                  bt->hits | bt->splash_hits | HITS_GROUND, 0, BEAM_LIGHTNING);
    /* createSplashDamage with healPercent: our damaged buildings around mend */
    if (bt->heal && bt->splash_radius && b->team == TEAM_SHARDED) {
        int r = bt->splash_radius / SUB_PER_TILE + 1, cx = b->x / SUB_PER_TILE, cy = b->y / SUB_PER_TILE;
        for (int y = cy - r; y <= cy + r; y++)
            for (int x = cx - r; x <= cx + r; x++) {
                Tile *t = world_tile(w, x, y);
                if (!is_building(t) || t->part) continue;
                int32_t half = block_defs[t->block].size * HALF_TILE;
                if (dist2(b->x, b->y, x * SUB_PER_TILE + half, y * SUB_PER_TILE + half) <=
                    bt->splash_radius * bt->splash_radius)
                    heal_building(w, x, y, bt->heal);
            }
    }
}

static int bullet_hits_unit(const Bullet *b, const Unit *u, int hits) {
    return u->alive && u->team != b->team && (hits & (unit_defs[u->type].flying ? HITS_AIR : HITS_GROUND));
}

/* homingPower: turns towards the closest enemy it can hurt in homingRange */
static void bullet_home(World *w, Bullet *b, const BulletType *bt) {
    int hits = bt->hits | bt->splash_hits;
    Unit *best = 0;
    int32_t best_d = bt->homing_range * bt->homing_range;
    for (int i = 0; i < MAX_UNITS; i++) {
        Unit *u = &w->units[i];
        if (!bullet_hits_unit(b, u, hits)) continue;
        int32_t d = dist2(u->x, u->y, b->x, b->y);
        if (d < best_d) { best_d = d; best = u; }
    }
    if (!best) return;
    int32_t speed = isqrt((uint32_t)(b->vx * b->vx + b->vy * b->vy));
    int cur = angle_to(0, 0, b->vx, b->vy);
    /* homingPower: moveToward the wanted angle by homingPower * 50 degrees a tick */
    int want = angle_to(b->x, b->y, best->x, best->y);
    int max = bt->homing * 50 * 256 / 360 / 100;
    if (max < 1) max = 1;
    int step = (int8_t)(uint8_t)(want - cur);
    if (step > max) step = max;
    if (step < -max) step = -max;
    int a = (cur + step) & 255;
    b->vx = trig_cos(a) * speed / TRIG_ONE;
    b->vy = -trig_sin(a) * speed / TRIG_ONE;
}

/* the units with a force field this tick (see bullet_update) */
#define MAX_FIELD_UNITS 8
static uint8_t field_units[MAX_FIELD_UNITS];
static int field_count;

static int field_absorb(World *w, const Bullet *b, int damage);
static int tile_walkable(World *w, int x, int y);
static int unit_can_stand(World *w, const Unit *u, int32_t x, int32_t y);

/* BulletType.knockback: impulse(knockback * 80) on a unit of mass
 * hitSize^2 * pi, which its drag (about 0.3) stops: a shove of
 * knockback * 80 / mass / 0.3 world units along the bullet's path */
static void knock_back(World *w, Unit *u, const Bullet *b, const BulletType *bt) {
    if (!u->alive) return;
    int32_t speed = bt->speed ? bt->speed : 1;
    int32_t hs = unit_defs[u->type].hit_size / 32;
    if (hs < 4) hs = 4;
    int32_t dist = WU(1) * bt->knockback * 800 / (hs * hs * 314 * 3);
    int32_t nx = u->x + b->vx * dist / speed, ny = u->y + b->vy * dist / speed;
    if (!unit_can_stand(w, u, nx, ny)) return;
    u->x = nx;
    u->y = ny;
}

static void bullet_update(World *w, Bullet *b) {
    const BulletType *bt = &bullet_types[b->type];
    if (bt->homing && bt->homing_range) bullet_home(w, b, bt);
    b->x += b->vx;
    b->y += b->vy;
    if (b->x < 0 || b->y < 0 || b->x >= MAP_W_SUB || b->y >= MAP_H_SUB) {
        b->alive = 0;
        return;
    }
    if (--b->life == 0) {
        /* despawnHit: bullets with splash damage or fragments explode where they end */
        b->alive = 0;
        if (bt->splash_damage || bt->frag || bt->lightning) bullet_hit(w, b);
        return;
    }
    if (bt->flak && b->life > FLAK_DELAY && b->life % FLAK_INTERVAL == 0) {
        int32_t range = bt->explode_range ? bt->explode_range : FLAK_EXPLODE_RANGE;
        for (int i = 0; i < MAX_UNITS; i++) {
            Unit *u = &w->units[i];
            if (!bullet_hits_unit(b, u, bt->splash_hits)) continue;
            int32_t r = range + unit_defs[u->type].hit_size / 2;
            if (dist2(u->x, u->y, b->x, b->y) < r * r) {
                b->life = FLAK_DELAY;   /* primed */
                break;
            }
        }
    }
    if (field_count && field_absorb(w, b, bt->damage)) {
        world_emit(EV_HIT, b->x, b->y, 0, 0);
        b->alive = 0;
        return;
    }
    for (int i = 0; bt->hits && i < MAX_UNITS; i++) {
        Unit *u = &w->units[i];
        if (!bullet_hits_unit(b, u, bt->hits)) continue;
        int r = bt->hit_size ? unit_defs[u->type].hit_size / 2 + bt->hit_size / 2 : hit_radius(u);
        if (dist2(u->x, u->y, b->x, b->y) >= r * r) continue;
        if (bt->pierce) {
            uint32_t *mask = &b->hit[i >> 5];
            uint32_t bit = 1u << (i & 31);
            if (*mask & bit) continue;
            *mask |= bit;
            damage_unit(w, u, bt->damage);
            if (bt->knockback) knock_back(w, u, b, bt);
            /* hit(): the splash goes off at every unit it goes through */
            if (bt->splash_damage || bt->frag) bullet_hit(w, b);
            else world_emit(EV_HIT, b->x, b->y, 0, 0);
            /* pierceCap: it stops after that many */
            if (bt->pierce_cap && ++b->pierced >= bt->pierce_cap) { b->alive = 0; return; }
            continue;
        }
        b->alive = 0;
        damage_unit(w, u, bt->damage);
        if (bt->knockback) knock_back(w, u, b, bt);
        bullet_hit(w, b);
        return;
    }
    if (b->team == TEAM_SHARDED) {
        /* collidesTeam: healing bullets mend our damaged buildings */
        if (!bt->heal || !bt->hits) return;   /* bombs (quad) heal where they go off */
        int tx = b->x / SUB_PER_TILE, ty = b->y / SUB_PER_TILE;
        Tile *t = world_tile(w, tx, ty);
        if (!is_building(t) || (block_defs[t->block].under_bullets && (tx != b->aim_x || ty != b->aim_y)) ||
            !building_damaged(w, tx, ty))
            return;
        heal_building(w, tx, ty, bt->heal);
        world_emit(EV_HIT, b->x, b->y, 0, 0);
        b->alive = 0;
        return;
    }
    /* enemy bullets: the shields of force projectors, then our buildings */
    if (world_shield_absorb(w, b->x, b->y, bt->damage)) {
        world_emit(EV_HIT, b->x, b->y, 0, 0);
        b->alive = 0;
        return;
    }
    if (!bt->hits) return;   /* shells and bombs: only where they stop */
    int tx = b->x / SUB_PER_TILE, ty = b->y / SUB_PER_TILE;
    Tile *t = world_tile(w, tx, ty);
    if (is_building(t) && t->block != BLOCK_SHOCK_MINE &&
        (!block_defs[t->block].under_bullets || (tx == b->aim_x && ty == b->aim_y))) {
        world_emit(EV_HIT, b->x, b->y, 0, 0);
        /* Wall.collision: phase walls send bullets back (chanceDeflect
         * 10 / damage), surge walls shoot lightning (5%) */
        if ((t->block == BLOCK_PHASE_WALL || t->block == BLOCK_PHASE_WALL_LARGE) && bt->damage > 0 &&
            rnd(w, bt->damage * 10) < 100) {
            b->vx = -b->vx;
            b->vy = -b->vy;
            b->team = TEAM_SHARDED;
            b->life = 0;
            return;
        }
        if ((t->block == BLOCK_SURGE_WALL || t->block == BLOCK_SURGE_WALL_LARGE) && rnd(w, 100) < 5)
            lightning(w, TEAM_SHARDED, b->x, b->y, angle_to(b->x, b->y, b->x - b->vx, b->y - b->vy), 20, 17,
                      HITS_GROUND | HITS_AIR, 0, BEAM_LIGHTNING);
        world_damage_building(w, tx, ty, bt->damage);
        b->alive = 0;
        if (bt->splash_damage || bt->frag) bullet_hit(w, b);
    }
}

/* ------------------------------------------------------------------ */
/* Moving: on the ground (mechs), on legs, in the air                  */
/* ------------------------------------------------------------------ */

static int tile_walkable(World *w, int x, int y) {
    Tile *t = world_tile(w, x, y);
    return t && t->block != BLOCK_ROCK && !floor_defs[t->floor].deep && !world_solid(w, x, y);
}

/* legs step over buildings and water, not over rocks */
static int leg_walkable(World *w, int x, int y) {
    Tile *t = world_tile(w, x, y);
    return t && t->block != BLOCK_ROCK;
}

/* naval units float on liquid floors, round the solid blocks */
static int naval_walkable(World *w, int x, int y) {
    return naval_floor(w, x, y) && !world_solid(w, x, y);
}

/* the tiles a ground, leg or naval unit can be on */
static int unit_walkable(World *w, const Unit *u, int x, int y) {
    const UnitDef *def = &unit_defs[u->type];
    return def->naval ? naval_walkable(w, x, y) : def->legs ? leg_walkable(w, x, y) : tile_walkable(w, x, y);
}

static int unit_can_stand(World *w, const Unit *u, int32_t x, int32_t y) {
    if (x < 0 || y < 0 || x >= MAP_W_SUB || y >= MAP_H_SUB) return 0;
    if (unit_defs[u->type].flying) return 1;
    return unit_walkable(w, u, x / SUB_PER_TILE, y / SUB_PER_TILE);
}

static int32_t core_cx(World *w) { int32_t x, y; world_core_center(w, &x, &y); return x; }
static int32_t core_cy(World *w) { int32_t x, y; world_core_center(w, &x, &y); return y; }
static int32_t spawn_cx(World *w) { return w->spawn_x * SUB_PER_TILE + HALF_TILE; }
static int32_t spawn_cy(World *w) { return w->spawn_y * SUB_PER_TILE + HALF_TILE; }

/* move a walking unit towards a point by at most `speed`; returns the
 * angle moved in, -1 if none */
static int step_towards(World *w, Unit *u, int32_t gx, int32_t gy, int speed) {
    int32_t dx = gx - u->x, dy = gy - u->y;
    int32_t len = ilen(dx, dy);
    if (len == 0) return -1;
    /* Floor.speedMultiplier: shallow water, tar... slow mechs (legs hover,
     * ships float) */
    if (!unit_defs[u->type].legs && !unit_defs[u->type].naval)
        speed = speed * world_floor_speed(w, u->x / SUB_PER_TILE, u->y / SUB_PER_TILE) / 100;
    if (speed < 1) speed = 1;
    int32_t step = len < speed ? len : speed;
    int32_t nx = u->x + dx * step / len, ny = u->y + dy * step / len;
    if (!unit_can_stand(w, u, nx, ny)) return -1;
    u->vx = (int16_t)(nx - u->x);
    u->vy = (int16_t)(ny - u->y);
    u->x = nx;
    u->y = ny;
    return angle_to(0, 0, dx, dy);
}

/* Follow the unit's flow field one step. Returns the angle moved in, -1 if
 * the unit did not move; *blocked_x/y get the building in the way, if any. */
static int follow_path(World *w, Unit *u, int *blocked_x, int *blocked_y) {
    const uint16_t *field = unit_field(w, u);
    int legs = unit_defs[u->type].legs, naval = unit_defs[u->type].naval;
    int tx = u->x / SUB_PER_TILE, ty = u->y / SUB_PER_TILE;
    int best = field_at(field, tx, ty), bx = tx, by = ty;
    static const int8_t ndx[8] = { 1, 0, -1, 0, 1, -1, -1, 1 };
    static const int8_t ndy[8] = { 0, -1, 0, 1, -1, -1, 1, 1 };
    *blocked_x = *blocked_y = -1;
    for (int i = 0; i < 8; i++) {
        int nx = tx + ndx[i], ny = ty + ndy[i];
        /* diagonals only when both sides are free, so units do not cut corners */
        if (i >= 4 && (!unit_walkable(w, u, tx + ndx[i], ty) || !unit_walkable(w, u, tx, ty + ndy[i])))
            continue;
        int f = field_at(field, nx, ny);
        if (f < best) { best = f; bx = nx; by = ny; }
    }
    if (bx == tx && by == ty) return -1;
    if (naval && !naval_walkable(w, bx, by)) return -1;
    if (!legs && !naval && !tile_walkable(w, bx, by)) {
        *blocked_x = bx;
        *blocked_y = by;
        return -1;
    }
    return step_towards(w, u, bx * SUB_PER_TILE + HALF_TILE, by * SUB_PER_TILE + HALF_TILE, unit_defs[u->type].speed);
}

/* moveAt(): the velocity approaches the wanted one by at most
 * accel * speed per tick, then drag slows it down */
static void fly(Unit *u, int32_t want_x, int32_t want_y, int accel_x100, int drag_x100) {
    int32_t speed = unit_defs[u->type].speed;
    int32_t dx = want_x - u->vx, dy = want_y - u->vy;
    int32_t len = ilen(dx, dy);
    int32_t max = (speed * accel_x100 + 50) / 100;
    if (max < 1) max = 1;
    /* rounded: with a small accel (quad, antumbra) truncating would leave
     * the smaller component at 0 and the unit could not turn */
    if (len > max && len > 0) {
        dx = (dx * max * 2 + (dx < 0 ? -len : len)) / (2 * len);
        dy = (dy * max * 2 + (dy < 0 ? -len : len)) / (2 * len);
    }
    int32_t vx = u->vx + dx, vy = u->vy + dy;
    vx -= vx * drag_x100 / 100;
    vy -= vy * drag_x100 / 100;
    u->vx = (int16_t)vx;
    u->vy = (int16_t)vy;
    u->x += vx;
    u->y += vy;
    /* stay over the map */
    if (u->x < HALF_TILE) u->x = HALF_TILE;
    if (u->y < HALF_TILE) u->y = HALF_TILE;
    if (u->x > MAP_W_SUB - HALF_TILE) u->x = MAP_W_SUB - HALF_TILE;
    if (u->y > MAP_H_SUB - HALF_TILE) u->y = MAP_H_SUB - HALF_TILE;
}

/* moveTo(target, circleLength): fly at full speed until `stop` away,
 * slowing down on arrival */
static void fly_to(Unit *u, int32_t gx, int32_t gy, int32_t stop) {
    const UnitDef *def = &unit_defs[u->type];
    int32_t dx = gx - u->x, dy = gy - u->y;
    int32_t len = ilen(dx, dy);
    int32_t want = len > stop ? (len - stop) / 4 : 0;
    if (want > def->speed) want = def->speed;
    int32_t wx = len ? dx * want / len : 0, wy = len ? dy * want / len : 0;
    fly(u, wx, wy, def->accel, def->drag);
}

/* turn towards where it flies when it has no target */
static void face_motion(Unit *u) {
    if (u->vx * u->vx + u->vy * u->vy > WU(0.3f) * WU(0.3f))
        u->angle = turn_towards(u->angle, angle_to(0, 0, u->vx, u->vy), unit_defs[u->type].rotate_speed);
}

/* ------------------------------------------------------------------ */
/* Weapons                                                             */
/* ------------------------------------------------------------------ */


/* reach of a weapon: the bullet's speed * lifetime, or its length */
static int32_t weapon_range(const UnitDef *def, const WeaponDef *wd) {
    if (wd->kind == WEAPON_BULLET) {
        const BulletType *bt = &bullet_types[wd->bullet];
        if (wd->length) return wd->length;   /* maxRange */
        int32_t r = bt->speed * bt->lifetime;
        return bt->scale_life && def->range > r ? def->range : r;
    }
    if (wd->kind == WEAPON_LIGHTNING) return def->range;
    return wd->length;
}

/* SapBulletType: hurts the target if it is within reach of the gun and
 * gives the shooter sapStrength of the damage as health */
static void sap(World *w, Unit *u, const WeaponDef *wd, int32_t bx, int32_t by) {
    int32_t tx, ty;
    int size = 0;
    if (!target_pos(w, u, &tx, &ty, &size)) return;
    int32_t reach = wd->length + size / 2;
    if (dist2(bx, by, tx, ty) > reach * reach) return;
    if (u->target_unit >= 0) {
        Unit *t = &w->units[u->target_unit];
        int before = t->health;
        damage_unit(w, t, wd->damage);
        int dealt = before - (t->alive ? t->health : 0);
        if (dealt > 0) heal_unit(u, dealt * wd->sap / 100);
    } else {
        world_damage_building(w, u->target_x, u->target_y, wd->damage);
        heal_unit(u, wd->damage * wd->sap / 100);
    }
    world_emit_beam(BEAM_SAP, bx, by, tx, ty);
}

/* one weapon fires from the gun at `side` (-1, 0, 1) */
static void weapon_shoot(World *w, Unit *u, const WeaponDef *wd, int side, int32_t tx, int32_t ty) {
    const UnitDef *def = &unit_defs[u->type];
    int perp = u->angle - 64;  /* to the right of the facing direction */
    int32_t bx = u->x + trig_cos(u->angle) * wd->y / TRIG_ONE + side * trig_cos(perp) * wd->x / TRIG_ONE;
    int32_t by = u->y - trig_sin(u->angle) * wd->y / TRIG_ONE - side * trig_sin(perp) * wd->x / TRIG_ONE;
    int aim = wd->rotate ? angle_to(bx, by, tx, ty) : u->angle;
    if (!wd->rotate && dist2(bx, by, tx, ty) > WU(4) * WU(4)) aim = angle_to(bx, by, tx, ty);
    int shots = wd->shots ? wd->shots : 1;
    int aim_x = u->target_unit >= 0 ? -1 : u->target_x, aim_y = u->target_unit >= 0 ? -1 : u->target_y;
    world_emit(EV_SHOOT, bx, by, u->type, 0);
    for (int k = 0; k < shots; k++) {
        /* ShootSpread: the shots fan out `spread` apart around the aim */
        int angle = aim + (2 * k - (shots - 1)) * wd->spread / 2;
        if (wd->inaccuracy) angle += rnd(w, 2 * wd->inaccuracy + 1) - wd->inaccuracy;
        angle &= 255;
        switch (wd->kind) {
            case WEAPON_LIGHTNING:
                /* lightningLength + random(lightningLengthRand) */
                lightning(w, u->team, bx, by, angle, wd->damage, wd->length + rnd(w, 8), def->targets, 0,
                          BEAM_HEAL_LIGHTNING);
                break;
            case WEAPON_LASER:
                line_damage(w, u->team, bx, by, angle, wd->length, wd->damage, def->targets, 0, WU(4));
                world_emit_beam(BEAM_HEAL_LASER, bx, by, bx + trig_cos(angle) * (wd->length / 16) / TRIG_ONE * 16,
                                by - trig_sin(angle) * (wd->length / 16) / TRIG_ONE * 16);
                break;
            case WEAPON_SAP:
                sap(w, u, wd, bx, by);
                break;
            case WEAPON_SHRAPNEL:
                line_damage(w, u->team, bx, by, angle, wd->length, wd->damage, def->targets, 0, WU(6));
                world_emit_beam(BEAM_SHRAPNEL, bx, by, bx + trig_cos(angle) * (wd->length / 16) / TRIG_ONE * 16,
                                by - trig_sin(angle) * (wd->length / 16) / TRIG_ONE * 16);
                break;
            default: {
                const BulletType *bt = &bullet_types[wd->bullet];
                int speed_pct = wd->velocity_rnd ? 100 - rnd(w, wd->velocity_rnd + 1) : 100;
                int bi = spawn_bullet_scaled(w, bx, by, angle, (BulletTypeId)wd->bullet, (TeamId)u->team, aim_x, aim_y,
                                             speed_pct);
                if (bi >= 0 && bt->scale_life) {
                    /* scaleLife: the shell comes down where it was aimed */
                    int32_t d = isqrt((uint32_t)dist2(bx, by, tx, ty));
                    int32_t max = weapon_range(def, wd);
                    if (d > max) d = max;
                    int life = d / bt->speed;
                    w->bullets[bi].life = (uint8_t)(life < 1 ? 1 : life > 255 ? 255 : life);
                }
                break;
            }
        }
    }
}

/* ShieldRegenFieldAbility: our units around (itself too) get some shield */
static void shield_field(World *w, Unit *u) {
    for (int i = 0; i < MAX_UNITS; i++) {
        Unit *o = &w->units[i];
        if (!o->alive || o->team != u->team ||
            dist2(o->x, o->y, u->x, u->y) > SHIELD_FIELD_RANGE * SHIELD_FIELD_RANGE || o->shield >= SHIELD_FIELD_MAX)
            continue;
        int s = o->shield + SHIELD_FIELD_AMOUNT;
        o->shield = (int16_t)(s > SHIELD_FIELD_MAX ? SHIELD_FIELD_MAX : s);
    }
}

/* ContinuousLaserBulletType (vela): while u->burst pulses are left, one
 * every CONTINUOUS_INTERVAL ticks along the facing, after the charge */
static void unit_laser_update(World *w, Unit *u, const WeaponDef *wd) {
    if (!u->burst) return;
    if (u->burst_timer > 0) { u->burst_timer--; return; }
    u->burst--;
    u->burst_timer = CONTINUOUS_INTERVAL - 1;
    int32_t len = wd->length;
    line_damage(w, u->team, u->x, u->y, u->angle, len, wd->damage, unit_defs[u->type].targets, 0, WU(8));
    /* healPercent on our damaged buildings along it */
    if (wd->heal && u->team == TEAM_SHARDED)
        for (int32_t d = 0; d < len; d += HALF_TILE) {
            int32_t px = u->x + trig_cos(u->angle) * (d / 16) / TRIG_ONE * 16;
            int32_t py = u->y - trig_sin(u->angle) * (d / 16) / TRIG_ONE * 16;
            heal_building(w, px / SUB_PER_TILE, py / SUB_PER_TILE, wd->heal);
        }
    /* LaserBulletType.lightningSpacing (corvus): a bolt every 35 along
     * the beam, lightningAngleRand 40 (28 binary degrees), length 5 + random(15) */
    if (wd->lightning)
        for (int32_t d = WU(35); d < len; d += WU(35)) {
            int32_t px = u->x + trig_cos(u->angle) * (d / 16) / TRIG_ONE * 16;
            int32_t py = u->y - trig_sin(u->angle) * (d / 16) / TRIG_ONE * 16;
            int a = (u->angle + rnd(w, 2 * 28 + 1) - 28) & 255;
            lightning(w, u->team, px, py, a, wd->lightning, 5 + rnd(w, 16), unit_defs[u->type].targets, 0,
                      BEAM_HEAL_LIGHTNING);
        }
    world_emit_beam(BEAM_HEAL_LASER, u->x, u->y, u->x + trig_cos(u->angle) * (len / 16) / TRIG_ONE * 16,
                    u->y - trig_sin(u->angle) * (len / 16) / TRIG_ONE * 16);
}

/* shootStatus unmoving (corvus): it stands still from the charge on */
static int unit_firing_still(const Unit *u) {
    const UnitDef *def = &unit_defs[u->type];
    return def->weapon_count && def->weapon[0].stop && u->burst;
}

/* the unit's weapons: each reloads on its own; mirrored ones fire from
 * both sides, in turn when they alternate. `aim_ok`: the target is in
 * front (faceTarget) or the weapon turns by itself. */
static void weapons_update(World *w, Unit *u, int has_target, int32_t tx, int32_t ty) {
    const UnitDef *def = &unit_defs[u->type];
    int to_target = angle_to(u->x, u->y, tx, ty);
    int32_t d2 = dist2(u->x, u->y, tx, ty);
    for (int i = 0; i < def->weapon_count; i++) {
        const WeaponDef *wd = &def->weapon[i];
        /* weapons 3 and 4 keep their side in the second bit of gun / gun2 */
        uint8_t *reload = i == 0 ? &u->reload : i == 1 ? &u->reload2 : i == 2 ? &u->reload3 : &u->reload4;
        uint8_t *gun = i & 1 ? &u->gun2 : &u->gun, bit = i < 2 ? 1 : 2;
        if (wd->kind == WEAPON_CONTINUOUS) {
            unit_laser_update(w, u, wd);
            if (u->burst) continue;   /* firing: no reload */
        }
        if (*reload > 0) (*reload)--;
        if (!has_target || *reload) continue;
        if (!wd->rotate && angle_diff(u->angle, to_target) >= 12) continue;
        int32_t reach = weapon_range(def, wd) + WU(4);
        if ((wd->kind != WEAPON_BULLET || wd->length) && d2 > reach * reach) continue;
        if (wd->kind == WEAPON_CONTINUOUS) {
            /* the charge, then the pulses (see unit_laser_update) */
            u->burst = wd->shots;
            u->burst_timer = wd->charge ? wd->charge : CONTINUOUS_CHARGE;
            *reload = wd->reload;
            world_emit(EV_SHOOT, u->x, u->y, u->type, 0);
            continue;
        }
        if (wd->mirror && wd->alternate) {
            weapon_shoot(w, u, wd, (*gun & bit) ? 1 : -1, tx, ty);
            *gun ^= bit;
            *reload = (uint8_t)((wd->reload + 1) / 2);
        } else if (wd->mirror) {
            weapon_shoot(w, u, wd, -1, tx, ty);
            weapon_shoot(w, u, wd, 1, tx, ty);
            *reload = wd->reload;
        } else {
            weapon_shoot(w, u, wd, 0, tx, ty);
            *reload = wd->reload;
        }
    }
}

/* where to aim at the target: ahead of a moving unit (Predict.intercept)
 * for the first weapon's bullets */
static void aim_point(World *w, Unit *u, int32_t *tx, int32_t *ty) {
    const UnitDef *def = &unit_defs[u->type];
    if (u->target_unit < 0 || !def->weapon_count || def->weapon[0].kind != WEAPON_BULLET) return;
    lead(u->x, u->y, &w->units[u->target_unit], bullet_types[def->weapon[0].bullet].speed, tx, ty);
}

/* ------------------------------------------------------------------ */
/* Ground units: GroundAI (dagger, mace, fortress, nova, pulsar,       */
/* quasar; atrax and spiroct on legs) and SuicideAI (crawler)          */
/* ------------------------------------------------------------------ */

/* ours stop short of the enemy's drop zone, like GroundAI does */
static int ally_should_move(World *w, Unit *u) {
    return dist2(u->x, u->y, spawn_cx(w), spawn_cy(w)) > DROP_ZONE_STOP * DROP_ZONE_STOP;
}

static void ground_update(World *w, Unit *u) {
    const UnitDef *def = &unit_defs[u->type];
    int crux = u->team == TEAM_CRUX;
    int32_t range = def->range;
    int32_t core_d2 = dist2(u->x, u->y, core_cx(w), core_cy(w));
    int32_t core_r = range * 10 / 13 + world_core_size(w) * HALF_TILE;
    int32_t tcx, tcy;
    u->vx = u->vy = 0;

    if (retarget_due(w, u, &tcx, &tcy)) {
        if (crux && core_d2 < core_r * core_r) target_core(w, u);
        else find_target(w, u, range, 1, def->targets);
    }

    /* move along the path field unless close enough to the core (ours:
     * towards the enemy spawn) */
    int moving_angle = -1;
    int still = unit_firing_still(u);
    if (!still && (crux ? core_d2 > (range / 2) * (range / 2) : ally_should_move(w, u))) {
        int bx, by;
        moving_angle = follow_path(w, u, &bx, &by);
        if (bx >= 0 && crux) {     /* a building blocks the way: shoot it */
            clear_target(u);
            u->target_x = (int16_t)bx;
            u->target_y = (int16_t)by;
        }
    }

    /* face the target (faceTarget) or the direction of movement */
    int has_target = target_pos(w, u, &tcx, &tcy, 0) &&
                     dist2(u->x, u->y, tcx, tcy) <= (range + SUB_PER_TILE) * (range + SUB_PER_TILE);
    if (has_target) aim_point(w, u, &tcx, &tcy);
    if (still) ;
    else if (has_target) u->angle = turn_towards(u->angle, angle_to(u->x, u->y, tcx, tcy), def->rotate_speed);
    else if (moving_angle >= 0) u->angle = turn_towards(u->angle, moving_angle, def->rotate_speed);
    weapons_update(w, u, has_target, tcx, tcy);
}

/* SuicideAI walks to its target and blows up next to it; it does not walk
 * towards walls or conveyors (only blows up when it passes by them). */
static int avoid_walking_to(const Tile *t) {
    if (block_is_wall(t->block) || block_is_conveyor(t->block) || block_is_sorter(t->block)) return 1;
    switch (t->block) {
        case BLOCK_JUNCTION: case BLOCK_ROUTER: case BLOCK_BRIDGE:
        case BLOCK_OVERFLOW_GATE: case BLOCK_UNDERFLOW_GATE: case BLOCK_SHOCK_MINE:
            return 1;
        default:
            return 0;
    }
}

static void crawler_update(World *w, Unit *u) {
    const UnitDef *def = &unit_defs[u->type];
    int crux = u->team == TEAM_CRUX;
    int32_t tcx, tcy;
    int tsize = 0;
    u->vx = u->vy = 0;
    if (retarget_due(w, u, &tcx, &tcy)) {
        if (!find_target(w, u, def->range, 1, def->targets) && crux) target_core(w, u);
    }
    int moving_angle = -1;
    if (target_pos(w, u, &tcx, &tcy, &tsize)) {
        int32_t trigger = CRAWLER_TRIGGER + tsize / 2;
        if (dist2(u->x, u->y, tcx, tcy) <= trigger * trigger) {
            explode(w, u);
            return;
        }
        int direct = u->target_unit >= 0 ||
                     (dist2(u->x, u->y, tcx, tcy) <= def->range * def->range &&
                      !avoid_walking_to(world_tile(w, u->target_x, u->target_y)));
        if (direct) {
            moving_angle = step_towards(w, u, tcx, tcy, def->speed);
            if (moving_angle < 0 && crux) {
                /* something solid in the way: blow it up if it is a building */
                int32_t dx = tcx - u->x, dy = tcy - u->y;
                int32_t len = ilen(dx, dy);
                if (len > 0 && is_building(world_tile(w, (u->x + dx * HALF_TILE / len) / SUB_PER_TILE,
                                                         (u->y + dy * HALF_TILE / len) / SUB_PER_TILE))) {
                    explode(w, u);
                    return;
                }
            }
        }
    } else if (crux) {
        return;
    }
    if (moving_angle < 0 && (crux || ally_should_move(w, u))) {
        int bx, by;
        moving_angle = follow_path(w, u, &bx, &by);
        if (bx >= 0 && crux) {    /* blockedByBlock: shoot, i.e. explode */
            explode(w, u);
            return;
        }
    }
    if (moving_angle >= 0) u->angle = turn_towards(u->angle, moving_angle, def->rotate_speed);
}

/* ------------------------------------------------------------------ */
/* Flying units: FlyingAI (flare, horizon, zenith) and the alpha       */
/* ------------------------------------------------------------------ */

static void flying_update(World *w, Unit *u) {
    const UnitDef *def = &unit_defs[u->type];
    int crux = u->team == TEAM_CRUX;
    int32_t tcx, tcy;
    int tsize = 0;

    /* FlyingAI.findMainTarget: the core when it is in range, then the
     * flagged buildings (UnitType.targetFlags), then the closest thing in
     * range, else the core anywhere. Ours look for enemy units. */
    if (retarget_due(w, u, &tcx, &tcy)) {
        if (crux) {
            int32_t r = def->range + world_core_size(w) * HALF_TILE;
            if (dist2(u->x, u->y, core_cx(w), core_cy(w)) <= r * r) target_core(w, u);
            else if (!target_flag(w, u) && (u->type == UNIT_HORIZON || !find_target(w, u, def->range, 0, def->targets)))
                target_core(w, u);
        } else {
            find_target(w, u, def->range * 2, 0, def->targets);
        }
    }
    if (!target_pos(w, u, &tcx, &tcy, &tsize)) {
        /* ours wait near the enemy's drop zone */
        if (!crux) fly_to(u, spawn_cx(w), spawn_cy(w), DROP_ZONE_STOP + WU(10));
        else fly(u, 0, 0, def->accel, def->drag);
        face_motion(u);
        u->burst = 0;
        if (u->reload > 0) u->reload--;
        return;
    }

    int to_target = angle_to(u->x, u->y, tcx, tcy);
    int32_t d2 = dist2(u->x, u->y, tcx, tcy);
    if (def->circle) {
        /* circleAttack(): fly at the target, overshoot, turn and come back */
        int want = to_target;
        int32_t circle = u->type == UNIT_FLARE ? FLARE_CIRCLE : WU(40);
        if (angle_diff(to_target, u->angle) > 50 && d2 < circle * circle) want = u->angle;
        /* circleAttack() turns the flight by 6 degrees a tick at least */
        u->angle = turn_towards(u->angle, want, def->rotate_speed > 4 ? def->rotate_speed : 4);   /* omniMovement = false */
        fly(u, trig_cos(u->angle) * def->speed / TRIG_ONE, -trig_sin(u->angle) * def->speed / TRIG_ONE,
            def->accel, def->drag);
    } else {
        fly_to(u, tcx, tcy, def->range * 8 / 10);
        u->angle = turn_towards(u->angle, to_target, def->rotate_speed);
    }

    if (u->type == UNIT_FLARE) {
        /* weapon: fixed forward, 3-shot salvo every 80 ticks while moving fast */
        if (u->reload > 0) u->reload--;
        if (u->burst > 0) {
            if (--u->burst_timer == 0) {
                int angle = u->angle + rnd(w, 7) - 3;   /* inaccuracy 4 */
                world_emit(EV_SHOOT, u->x, u->y, u->type, 0);
                int aim_x = u->target_unit >= 0 ? -1 : u->target_x, aim_y = u->target_unit >= 0 ? -1 : u->target_y;
                spawn_bullet(w, u->x, u->y, angle & 255, BULLET_FLARE, (TeamId)u->team, aim_x, aim_y);
                if (--u->burst > 0) u->burst_timer = FLARE_SHOT_DELAY;
            }
            return;
        }
        int32_t speed2 = u->vx * u->vx + u->vy * u->vy;
        int32_t reach = def->range + tsize / 2;
        if (u->reload == 0 && d2 <= reach * reach && speed2 >= FLARE_MIN_SHOOT_SPEED * FLARE_MIN_SHOOT_SPEED &&
            angle_diff(u->angle, to_target) <= FLARE_SHOOT_CONE) {
            u->reload = def->weapon[0].reload;
            u->burst = FLARE_SHOTS;
            u->burst_timer = 1;
        }
        return;
    }
    /* the other weapons fire when the target is within their reach (the
     * horizon's bombs: right over it) */
    int32_t reach = weapon_range(def, &def->weapon[0]) + tsize / 2;
    int in_reach = d2 <= reach * reach;
    if (in_reach) aim_point(w, u, &tcx, &tcy);
    weapons_update(w, u, in_reach, tcx, tcy);
}

int world_player_can_mine(const World *w, int x, int y) {
    if (x < 0 || y < 0 || x >= WORLD_W || y >= WORLD_H) return 0;
    const Tile *t = &w->tiles[y * WORLD_W + x];
    if (t->block != BLOCK_AIR || t->ore == ORE_NONE) return 0;   /* sand floor: playerUnmineable */
    ItemId item = content_drop((FloorId)t->floor, (OreId)t->ore);
    const Unit *p = &w->units[PLAYER_UNIT];
    int type = p->alive ? p->type : world_ship_type(w);
    return item != ITEM_NONE && item_defs[item].hardness <= unit_defs[type].mine_tier;
}

static void give_core(World *w, ItemId item, int *amount) {
    uint32_t *c = &w->core_items[item];
    uint32_t cap = world_core_capacity(w);
    while (*amount > 0 && *c < cap) { (*c)++; (*amount)--; }
}

/* MinerComp.update() for the player (offloadImmediately) */
static void player_mine(World *w, Unit *u) {
    int near_core = dist2(u->x, u->y, core_cx(w), core_cy(w)) <= MINE_TRANSFER_RANGE * MINE_TRANSFER_RANGE;
    if (near_core && w->stack_amount > 0) {
        int n = w->stack_amount;
        give_core(w, (ItemId)w->stack_item, &n);
        w->stack_amount = (uint8_t)n;
    }

    int mx = w->mine_x, my = w->mine_y;
    if (mx < 0 || !world_player_can_mine(w, mx, my) ||
        dist2(u->x, u->y, mx * SUB_PER_TILE + HALF_TILE, my * SUB_PER_TILE + HALF_TILE) >
            ALPHA_MINE_RANGE * ALPHA_MINE_RANGE) {
        w->mine_timer = 0;
        return;
    }
    const Tile *t = world_tile(w, mx, my);
    ItemId item = content_drop((FloorId)t->floor, (OreId)t->ore);
    w->mine_timer = (uint16_t)(w->mine_timer + unit_defs[u->type].mine_speed);
    if (w->mine_timer < (50 + item_defs[item].hardness * 15) * 10) return;
    w->mine_timer = 0;

    int one = 1;
    if (near_core && w->core_items[item] < world_core_capacity(w)) {
        give_core(w, item, &one);
    } else if (w->stack_amount == 0 || (w->stack_item == item && w->stack_amount < unit_defs[u->type].item_capacity)) {
        w->stack_item = (uint8_t)item;
        w->stack_amount++;
    }
}

static void player_update(World *w) {
    Unit *u = &w->units[PLAYER_UNIT];
    if (!u->alive) {
        /* the core builds a new ship */
        if (w->respawn_timer > 0) w->respawn_timer--;
        else spawn_player(w);
        return;
    }
    const UnitDef *def = &unit_defs[u->type];

    /* fly to the goal, slowing down on arrival (omni movement) */
    int32_t dx = w->goal_x - u->x, dy = w->goal_y - u->y;
    int32_t len = ilen(dx, dy);
    int32_t want = len / 6 < def->speed ? len / 6 : def->speed;
    int32_t wx = len ? dx * want / len : 0, wy = len ? dy * want / len : 0;
    fly(u, wx, wy, def->accel, def->drag);

    /* auto-target the closest enemy, like the mobile controls */
    int32_t tcx, tcy;
    if (retarget_due(w, u, &tcx, &tcy)) {
        find_target(w, u, def->range, 0, def->targets);
    }
    int has_target = target_pos(w, u, &tcx, &tcy, 0) &&
                     dist2(u->x, u->y, tcx, tcy) <= def->range * def->range;
    if (has_target) aim_point(w, u, &tcx, &tcy);
    if (has_target) u->angle = turn_towards(u->angle, angle_to(u->x, u->y, tcx, tcy), def->rotate_speed);
    else face_motion(u);

    if (u->reload > 0) u->reload--;
    if (has_target && u->reload == 0 && angle_diff(u->angle, angle_to(u->x, u->y, tcx, tcy)) < 8) {
        weapon_shoot(w, u, &def->weapon[0], u->gun ? 1 : -1, tcx, tcy);
        u->gun ^= 1;
        u->reload = (uint8_t)((def->weapon[0].reload + 1) / 2);
    }
    player_mine(w, u);
}

void world_player_goal(World *w, int tile_x, int tile_y) {
    if (tile_x < 0 || tile_y < 0 || tile_x >= WORLD_W || tile_y >= WORLD_H) return;
    w->goal_x = tile_x * SUB_PER_TILE + HALF_TILE;
    w->goal_y = tile_y * SUB_PER_TILE + HALF_TILE;
    if (world_player_can_mine(w, tile_x, tile_y)) {
        if (w->mine_x != tile_x || w->mine_y != tile_y) w->mine_timer = 0;
        w->mine_x = (int16_t)tile_x;
        w->mine_y = (int16_t)tile_y;
    } else {
        w->mine_x = w->mine_y = -1;
    }
}

const Unit *world_player(const World *w) {
    return w->units[PLAYER_UNIT].alive ? &w->units[PLAYER_UNIT] : 0;
}

/* ------------------------------------------------------------------ */
/* Support units: MinerAI (mono), BuilderAI (poly), RepairAI (mega)    */
/* ------------------------------------------------------------------ */

/* shoot the closest enemy in range while doing something else */
static void support_shoot(World *w, Unit *u) {
    const UnitDef *def = &unit_defs[u->type];
    if (!def->weapon_count) return;
    int32_t tcx, tcy;
    if (retarget_due(w, u, &tcx, &tcy)) {
        find_target(w, u, def->range, 0, def->targets);
    }
    int has = target_pos(w, u, &tcx, &tcy, 0) && dist2(u->x, u->y, tcx, tcy) <= def->range * def->range;
    if (has) {
        aim_point(w, u, &tcx, &tcy);
        u->angle = turn_towards(u->angle, angle_to(u->x, u->y, tcx, tcy), def->rotate_speed);
    }
    weapons_update(w, u, has, tcx, tcy);
}

static int unit_can_mine(const World *w, int x, int y, int tier, ItemId item) {
    if (x < 0 || y < 0 || x >= WORLD_W || y >= WORLD_H) return 0;
    const Tile *t = &w->tiles[y * WORLD_W + x];
    if (t->block != BLOCK_AIR || t->ore == ORE_NONE) return 0;
    ItemId drop = content_drop((FloorId)t->floor, (OreId)t->ore);
    return drop != ITEM_NONE && drop == item && item_defs[drop].hardness <= tier;
}

/* MinerAI: the ore the core has the least of (mineItems: copper, lead,
 * titanium, thorium, as far as its tier goes), the closest tile of it to
 * the core; mines until full, then takes it to the core */
static void miner_update(World *w, Unit *u) {
    const UnitDef *def = &unit_defs[u->type];
    face_motion(u);
    if (u->state) {
        int32_t stop = def->range * 2 / 3 + world_core_size(w) * HALF_TILE;
        fly_to(u, core_cx(w), core_cy(w), stop - WU(4));
        if (dist2(u->x, u->y, core_cx(w), core_cy(w)) <= stop * stop) {
            int n = u->amount;
            give_core(w, (ItemId)u->item, &n);
            u->amount = (uint8_t)n;
            if (!u->amount) u->state = 0;
        }
        return;
    }
    if (u->task_x < 0 || !unit_can_mine(w, u->task_x, u->task_y, def->mine_tier, (ItemId)u->item)) {
        static const uint8_t mine_items[] = { ITEM_COPPER, ITEM_LEAD, ITEM_TITANIUM, ITEM_THORIUM };
        int best_item = -1, bx = -1, by = -1;
        uint32_t best_count = UINT32_MAX;
        for (unsigned k = 0; k < sizeof(mine_items); k++) {
            ItemId item = (ItemId)mine_items[k];
            if (item_defs[item].hardness > def->mine_tier || w->core_items[item] >= best_count) continue;
            int32_t best = INT32_MAX;
            int fx = -1, fy = -1;
            /* in square rings around the core: the first ore found at ring r
             * may still lose to one up to r * sqrt(2) away */
            int ccx = core_cx(w) / SUB_PER_TILE, ccy = core_cy(w) / SUB_PER_TILE, stop = WORLD_W + WORLD_H;
            for (int r = 0; r <= stop; r++)
                for (int y = ccy - r; y <= ccy + r; y++)
                    for (int x = ccx - r; x <= ccx + r; x += (y == ccy - r || y == ccy + r) ? 1 : 2 * r) {
                        if (!unit_can_mine(w, x, y, def->mine_tier, item)) continue;
                        int32_t d = dist2(core_cx(w), core_cy(w), x * SUB_PER_TILE + HALF_TILE, y * SUB_PER_TILE + HALF_TILE);
                        if (d < best || (d == best && (y < fy || (y == fy && x < fx)))) { best = d; fx = x; fy = y; }
                        if (stop > r * 3 / 2 + 2) stop = r * 3 / 2 + 2;
                    }
            if (fx < 0) continue;
            best_count = w->core_items[item];
            best_item = item;
            bx = fx;
            by = fy;
        }
        if (best_item < 0) { fly_to(u, core_cx(w), core_cy(w), WU(40)); return; }
        if (u->amount && u->item != best_item) { u->state = 1; return; }
        u->item = (uint8_t)best_item;
        u->task_x = (int16_t)bx;
        u->task_y = (int16_t)by;
        u->timer = 0;
    }
    int32_t mx = u->task_x * SUB_PER_TILE + HALF_TILE, my = u->task_y * SUB_PER_TILE + HALF_TILE;
    fly_to(u, mx, my, ALPHA_MINE_RANGE / 2);
    if (dist2(u->x, u->y, mx, my) > ALPHA_MINE_RANGE * ALPHA_MINE_RANGE) return;
    u->timer = (uint16_t)(u->timer + def->mine_speed);
    if (u->timer < (50 + item_defs[u->item].hardness * 15) * 10) return;
    u->timer = 0;
    if (++u->amount >= def->item_capacity) u->state = 1;
}

static void drop_plan(World *w) {
    memmove(&w->rebuild[0], &w->rebuild[1], (size_t)(w->rebuild_count - 1) * sizeof(w->rebuild[0]));
    w->rebuild_count--;
}

/* BuilderAI: helps the ship with the plan it works on (assistFollowing);
 * otherwise puts back what the enemy destroyed, the oldest first
 * (TeamData.plans), as its own plan. Otherwise it stays by the core. It
 * shoots enemies in range meanwhile. */
static void builder_update(World *w, Unit *u) {
    const UnitDef *def = &unit_defs[u->type];
    BuildPlan own, *p = 0;
    int cur = world_build_current(w);
    if (cur >= 0) {
        p = &w->plans[cur];
    } else {
        while (w->rebuild_count > 0) {
            BuildResult r = world_can_plan(w, (BlockId)w->rebuild[0].block, w->rebuild[0].x, w->rebuild[0].y);
            if (r == BUILD_OK || r == BUILD_LIMIT) break;
            drop_plan(w);   /* something else is there now */
        }
        if (w->rebuild_count) {
            own = (BuildPlan){ w->rebuild[0].x, w->rebuild[0].y, w->rebuild[0].block, (uint8_t)(w->rebuild[0].rot & PLAN_ROT), 0, 0 };
            p = &own;
        }
    }
    if (!p) {
        fly_to(u, core_cx(w), core_cy(w), WU(50));
        support_shoot(w, u);
        if (u->target_unit < 0) face_motion(u);
        return;
    }
    const Tile *t = world_tile(w, p->x, p->y);
    int size = (p->flags & PLAN_BREAKING) && t ? block_defs[t->block].size : block_defs[p->block].size;
    int32_t cx = p->x * SUB_PER_TILE + size * HALF_TILE, cy = p->y * SUB_PER_TILE + size * HALF_TILE;
    fly_to(u, cx, cy, WU(40));
    support_shoot(w, u);
    if (u->target_unit < 0) u->angle = turn_towards(u->angle, angle_to(u->x, u->y, cx, cy), def->rotate_speed);
    if (dist2(u->x, u->y, cx, cy) > BUILD_RANGE * BUILD_RANGE) return;
    int r = world_work_plan(w, p, def->build_speed);
    if (p == &own && (r == PLAN_DONE || r == PLAN_INVALID)) drop_plan(w);
    if (r == PLAN_WORKING && (w->tick + (int)(u - w->units)) % 6 == 0) world_emit_beam(BEAM_BUILD, u->x, u->y, cx, cy);
}

/* DefenderAI (oct): follows the unit of its team with the most health
 * (within 400, others of its type left out; closer ones score a little
 * better), else stays by the core. The unit followed is kept in task_x. */
#define DEFENDER_RANGE WU(400)
static void defender_update(World *w, Unit *u) {
    const UnitDef *def = &unit_defs[u->type];
    int self = (int)(u - w->units);
    if (u->task_x >= 0 && (!w->units[u->task_x].alive || w->units[u->task_x].team != u->team)) u->task_x = -1;
    if (u->retarget == 0) {
        u->retarget = RETARGET_TIME;
        int best = -1;
        int32_t best_score = INT32_MAX;
        for (int k = 0; k < MAX_UNITS; k++) {
            Unit *o = &w->units[k];
            if (k == self || !o->alive || o->team != u->team || o->type == u->type) continue;
            int32_t d2 = dist2(u->x, u->y, o->x, o->y);
            if (d2 > DEFENDER_RANGE * DEFENDER_RANGE) continue;
            /* -maxHealth + dst2 / 6400 (world units) */
            int32_t score = -unit_defs[o->type].health + d2 / (WU(1) * WU(1)) / 6400;
            if (score < best_score) { best_score = score; best = k; }
        }
        u->task_x = (int16_t)best;
    } else {
        u->retarget--;
    }
    int32_t gx, gy, stop;
    if (u->task_x >= 0) {
        Unit *o = &w->units[u->task_x];
        gx = o->x;
        gy = o->y;
        stop = unit_defs[o->type].hit_size / 2 * 11 / 10 + def->hit_size / 2 + WU(15);
    } else if (u->team == TEAM_SHARDED) {
        gx = core_cx(w);
        gy = core_cy(w);
        stop = world_core_size(w) * HALF_TILE + def->hit_size / 2 + WU(15);
    } else {
        gx = spawn_cx(w);
        gy = spawn_cy(w);
        stop = WU(15);
    }
    fly_to(u, gx, gy, stop);
    u->angle = turn_towards(u->angle, angle_to(u->x, u->y, gx, gy), def->rotate_speed);
}

/* ForceFieldAbility regen and RepairFieldAbility (oct) */
static void force_field_update(World *w, Unit *u, int index) {
    if (u->shield < FORCE_FIELD_MAX) {
        int s = u->shield + FORCE_FIELD_REGEN;
        u->shield = (int16_t)(s > FORCE_FIELD_MAX ? FORCE_FIELD_MAX : s);
    }
    if ((w->tick + (uint32_t)index) % REPAIR_FIELD_RELOAD) return;
    for (int k = 0; k < MAX_UNITS; k++) {
        Unit *o = &w->units[k];
        if (!o->alive || o->team != u->team || o->health >= unit_defs[o->type].health ||
            dist2(o->x, o->y, u->x, u->y) > REPAIR_FIELD_RANGE * REPAIR_FIELD_RANGE)
            continue;
        heal_unit(o, REPAIR_FIELD_AMOUNT);
    }
}

/* ForceFieldAbility: a bullet of the other team inside the field is
 * absorbed while the shield holds; the hit that breaks it sends the shield
 * down by cooldown * regen */
static int field_absorb(World *w, const Bullet *b, int damage) {
    for (int i = 0; i < field_count; i++) {
        Unit *u = &w->units[field_units[i]];
        if (!u->alive || u->team == b->team || u->shield <= 0 ||
            dist2(u->x, u->y, b->x, b->y) > FORCE_FIELD_RADIUS * FORCE_FIELD_RADIUS)
            continue;
        int s = u->shield - damage;
        if (s <= 0) s -= FORCE_FIELD_COOLDOWN * FORCE_FIELD_REGEN;
        u->shield = (int16_t)s;
        return 1;
    }
    return 0;
}

/* RepairAI: flies to the closest damaged building of ours and heals it
 * with its weapons; else to enemies in range, else stays by the core */
static void repair_update(World *w, Unit *u) {
    const UnitDef *def = &unit_defs[u->type];
    if (u->task_x >= 0 && !building_damaged(w, u->task_x, u->task_y)) u->task_x = u->task_y = -1;
    if (u->task_x < 0 && u->timer++ % RETARGET_TIME == 0) {
        int32_t best = INT32_MAX;
        int count;
        const int32_t *list = world_buildings(w, &count);
        for (int k = 0; k < count; k++) {
            int x = list[k] % WORLD_W, y = list[k] / WORLD_W;
            {
                if (w->tiles[list[k]].part != 0 || !building_damaged(w, x, y)) continue;
                int32_t d = dist2(u->x, u->y, x * SUB_PER_TILE + HALF_TILE, y * SUB_PER_TILE + HALF_TILE);
                if (d < best) { best = d; u->task_x = (int16_t)x; u->task_y = (int16_t)y; }
            }
        }
    }
    if (u->task_x < 0) {
        support_shoot(w, u);
        if (u->target_unit < 0) {
            fly_to(u, core_cx(w), core_cy(w), WU(50));
            face_motion(u);
        } else {
            fly(u, 0, 0, def->accel, def->drag);
        }
        return;
    }
    int32_t cx, cy;
    int size;
    building_center(w, u->task_x, u->task_y, &cx, &cy, &size);
    fly_to(u, cx, cy, def->range * 6 / 10);
    u->angle = turn_towards(u->angle, angle_to(u->x, u->y, cx, cy), def->rotate_speed);
    /* aim the heal bolts at the building (they only stop on damaged ones) */
    clear_target(u);
    u->target_x = u->task_x;
    u->target_y = u->task_y;
    int in = dist2(u->x, u->y, cx, cy) <= def->range * def->range;
    weapons_update(w, u, in, cx, cy);
    clear_target(u);
}

/* keep units of the same layer (ground, legs, air) from stacking up */
static void separate_units(World *w) {
    for (int i = 0; i < MAX_UNITS; i++) {
        Unit *a = &w->units[i];
        if (!a->alive) continue;
        int la = unit_defs[a->type].flying ? 2 : unit_defs[a->type].legs;
        for (int j = i + 1; j < MAX_UNITS; j++) {
            Unit *b = &w->units[j];
            if (!b->alive) continue;
            int lb = unit_defs[b->type].flying ? 2 : unit_defs[b->type].legs;
            if (la != lb) continue;
            int32_t min = (unit_defs[a->type].hit_size + unit_defs[b->type].hit_size) / 2;
            int32_t dx = b->x - a->x, dy = b->y - a->y;
            if (dx >= min || dx <= -min || dy >= min || dy <= -min) continue;
            int32_t d2 = dx * dx + dy * dy;
            if (d2 >= min * min) continue;
            int32_t d = isqrt((uint32_t)d2);
            int32_t push = (min - d) / 4 + 1;
            if (d == 0) { dx = 1; dy = 0; d = 1; }
            int32_t px = dx * push / d, py = dy * push / d;
            if (unit_can_stand(w, a, a->x - px, a->y - py)) { a->x -= px; a->y -= py; }
            if (unit_can_stand(w, b, b->x + px, b->y + py)) { b->x += px; b->y += py; }
        }
    }
}

/* ------------------------------------------------------------------ */
/* Waves and new units                                                 */
/* ------------------------------------------------------------------ */

static Unit *new_unit(World *w) {
    for (int i = PLAYER_UNIT + 1; i < MAX_UNITS; i++)
        if (!w->units[i].alive) return &w->units[i];
    return 0;
}

/* bumped whenever a unit comes to life, so the turrets' list of foes is
 * made again even within the same tick */
static uint32_t units_born;

static void init_unit(World *w, Unit *u, int type, int team, int32_t x, int32_t y, int angle) {
    units_born++;
    memset(u, 0, sizeof(*u));
    u->alive = 1;
    u->team = (uint8_t)team;
    u->type = (uint8_t)type;
    u->health = (int16_t)unit_defs[type].health;
    u->x = x;
    u->y = y;
    u->angle = (uint8_t)angle;
    clear_target(u);
    u->task_x = u->task_y = -1;
    u->retarget = (uint8_t)rnd(w, RETARGET_TIME);
}

int world_unit_type_count(const World *w, TeamId team, int type) {
    int n = 0;
    for (int i = 0; i < MAX_UNITS; i++)
        n += w->units[i].alive && w->units[i].team == team && w->units[i].type == type;
    return n;
}

int combat_can_create(World *w, int type) {
    /* unitCapModifier of the core */
    if (world_unit_type_count(w, TEAM_SHARDED, type) >= core_unit_cap(world_core_block(w))) return 0;
    if (world_unit_count(w, TEAM_SHARDED) - (w->units[PLAYER_UNIT].alive ? 1 : 0) >= UNIT_CAP_TOTAL) return 0;
    for (int i = PLAYER_UNIT + 1; i < MAX_UNITS; i++)
        if (!w->units[i].alive) return 1;
    return 0;
}

int combat_spawn_unit(World *w, int type, int32_t x, int32_t y, int angle) {
    Unit probe;
    memset(&probe, 0, sizeof(probe));
    probe.type = (uint8_t)type;
    if (!combat_can_create(w, type) || !unit_can_stand(w, &probe, x, y)) return 0;
    Unit *u = new_unit(w);
    if (!u) return 0;
    init_unit(w, u, type, TEAM_SHARDED, x, y, angle);
    world_emit(EV_UNIT_CREATED, x, y, type, 0);
    return 1;
}

/* WaveSpawner.eachFlyerSpawn(): flyers come from the map edge, in the
 * direction of the ground spawn as seen from the middle of the map */
static void flyer_spawn(World *w, int32_t *x, int32_t *y) {
    int angle = angle_to(MAP_W_SUB / 2, MAP_H_SUB / 2, w->spawn_x * SUB_PER_TILE, w->spawn_y * SUB_PER_TILE);
    int32_t far = MAP_W_SUB;   /* > half diagonal: then clamp to the edge */
    *x = MAP_W_SUB / 2 + trig_cos(angle) * (far / 16) / TRIG_ONE * 16;
    *y = MAP_H_SUB / 2 - trig_sin(angle) * (far / 16) / TRIG_ONE * 16;
    if (*x < SUB_PER_TILE) *x = SUB_PER_TILE;
    if (*y < SUB_PER_TILE) *y = SUB_PER_TILE;
    if (*x > MAP_W_SUB - SUB_PER_TILE) *x = MAP_W_SUB - SUB_PER_TILE;
    if (*y > MAP_H_SUB - SUB_PER_TILE) *y = MAP_H_SUB - SUB_PER_TILE;
}

/* spawn point i (0 = World.spawn_x, spawn_y; then a sector's others) */
static int spawn_count(const World *w) { return w->sector.id && w->sector.spawn_count ? w->sector.spawn_count : 1; }
static void spawn_point(const World *w, int i, int *x, int *y) {
    *x = i ? w->sector.spawn_x[i - 1] : w->spawn_x;
    *y = i ? w->sector.spawn_y[i - 1] : w->spawn_y;
}

static void spawn_wave(World *w) {
    /* WaveSpawner.spawnEnemies(): the drop zones are cleared of our units */
    for (int p = 0; p < spawn_count(w); p++) {
        int px, py;
        spawn_point(w, p, &px, &py);
        int32_t cx = px * SUB_PER_TILE + HALF_TILE, cy = py * SUB_PER_TILE + HALF_TILE;
        for (int i = 0; i < MAX_UNITS; i++) {
            Unit *u = &w->units[i];
            if (u->alive && u->team == TEAM_SHARDED &&
                dist2(u->x, u->y, cx, cy) < DROP_ZONE_RADIUS * DROP_ZONE_RADIUS)
                kill_unit(w, u);
        }
    }
    int group_count;
    const SpawnGroup *groups = world_spawn_groups(w, &group_count);
    /* every spawn point gets every group (SpawnGroup.spawn = -1) */
    for (int p = 0; p < spawn_count(w); p++)
    for (int g = 0; g < group_count; g++) {
        const SpawnGroup *group = &groups[g];
        int n = spawn_group_units(group, w->wave);
        int shield = spawn_group_shield(group, w->wave);
        const UnitDef *def = &unit_defs[group->type];
        int px, py;
        spawn_point(w, p, &px, &py);
        for (int k = 0; k < n; k++) {
            Unit *u = new_unit(w);
            if (!u) break;
            int32_t x, y;
            if (def->flying) {
                int32_t sx, sy;
                flyer_spawn(w, &sx, &sy);
                x = sx + rnd(w, SUB_PER_TILE * 4) - SUB_PER_TILE * 2;
                y = sy + rnd(w, SUB_PER_TILE * 4) - SUB_PER_TILE * 2;
            } else {
                x = px * SUB_PER_TILE + HALF_TILE + rnd(w, SUB_PER_TILE * 2) - SUB_PER_TILE;
                y = py * SUB_PER_TILE + HALF_TILE + rnd(w, SUB_PER_TILE * 2) - SUB_PER_TILE;
            }
            init_unit(w, u, group->type, TEAM_CRUX, x, y, angle_to(x, y, core_cx(w), core_cy(w)));
            u->shield = (int16_t)(shield > 32767 ? 32767 : shield);
        }
    }
    w->wave++;
    w->wave_timer = world_wave_spacing(w);
    world_emit(EV_WAVE, w->spawn_x * SUB_PER_TILE, w->spawn_y * SUB_PER_TILE, 0, 0);
}

void world_next_wave(World *w) {
    if (!w->game_over && !w->sector.captured) spawn_wave(w);
}

/* Logic.checkGameState(): a sector is captured when state.wave (the
 * waves spawned + 1) reaches its winWave and no enemies are left; then
 * its waves stop */
static void check_capture(World *w) {
    int cap = world_sector_capture_wave(w);
    if (!cap || w->sector.captured || w->wave + 1 < cap || world_unit_count(w, TEAM_CRUX)) return;
    w->sector.captured = 1;
    w->sector.done |= (uint8_t)(1u << (w->sector.id - 1));
    world_emit(EV_CAPTURED, core_cx(w), core_cy(w), w->sector.id - 1, 0);
}

int world_unit_count(const World *w, TeamId team) {
    int n = 0;
    for (int i = 0; i < MAX_UNITS; i++) n += w->units[i].alive && w->units[i].team == team;
    return n;
}

/* ------------------------------------------------------------------ */
/* Turrets: item turrets (ItemTurret), power turrets (PowerTurret:     */
/* lightning, laser), the tractor beam and point defense               */
/* ------------------------------------------------------------------ */

/* Tile state of a turret (origin tile): ammo slots 0..3 in slot_item,
 * slot 4 in `progress`; aux = target (unit + 1, bullet + 1 for point
 * defense); item = ammo entry of the salvo being fired; timer = reload
 * x100; slot_time[0] retarget timer, [1] next barrel, [2] ticks to the
 * next shot of a salvo, [3] shots left in it. */
static int ammo_count(const Tile *t, int slot) { return slot < 4 ? t->slot_item[slot] : t->progress; }

static void ammo_add(Tile *t, int slot, int n) {
    if (slot < 4) t->slot_item[slot] = (uint8_t)(t->slot_item[slot] + n);
    else t->progress = (uint8_t)(t->progress + n);
}

static int total_ammo(const Tile *t) {
    return t->slot_item[0] + t->slot_item[1] + t->slot_item[2] + t->slot_item[3] + t->progress;
}

static int ammo_multiplier(const TurretDef *def, const TurretAmmo *a) {
    return def->kind == TURRET_SHRAPNEL ? shrapnel_types[a->bullet].ammo_multiplier
                                        : bullet_types[a->bullet].ammo_multiplier;
}

static int ammo_reload(const TurretDef *def, const TurretAmmo *a) {
    if (!a) return 100;
    return def->kind == TURRET_SHRAPNEL ? shrapnel_types[a->bullet].reload_percent
                                        : bullet_types[a->bullet].reload_percent;
}

int turret_accept(Tile *t, ItemId item, int commit) {
    const TurretDef *def = turret_def(t->block);
    if (!def || item == ITEM_NONE) return 0;
    for (int i = 0; i < TURRET_AMMO_KINDS; i++) {
        const TurretAmmo *a = &def->ammo[i];
        if (!a->item || a->item != item) continue;
        int mult = ammo_multiplier(def, a);
        if (total_ammo(t) + mult > def->max_ammo) return 0;
        if (commit) ammo_add(t, a->slot, mult);
        return 1;
    }
    return 0;
}

static int per_shot(const TurretDef *def) { return def->ammo_per_shot ? def->ammo_per_shot : 1; }

/* the ammo a turret shoots now: the first kind it has enough of, by
 * preference (index in def->ammo, or -1) */
static int peek_ammo(const TurretDef *def, const Tile *t) {
    int n = per_shot(def);
    for (int i = 0; i < TURRET_AMMO_KINDS; i++)
        if (def->ammo[i].item && ammo_count(t, def->ammo[i].slot) >= n) return i;
    return -1;
}

static void use_ammo(const TurretDef *def, Tile *t, const TurretAmmo *a) {
    int n = per_shot(def);
    if (ammo_count(t, a->slot) < n) n = ammo_count(t, a->slot);
    ammo_add(t, a->slot, -n);
}

static int can_target(const TurretDef *def, const Unit *u) { return hits_unit(def->targets, u); }

/* Damage.collideLine(): units of other teams touching a line, the closest
 * first, at most `cap` (0 = all); enemy lasers also hurt our buildings on
 * the line */
/* the closest unit of another team touching the line that is not in
 * `done` (it is added), -1 if none; *along = its distance along the line */
static int next_on_line(World *w, int team, int32_t x, int32_t y, int32_t cx, int32_t cy, int32_t length,
                        int hits, int32_t width, uint32_t done[3], int32_t *along_out) {
    int best = -1;
    int32_t best_t = length + 1;
    for (int i = 0; i < MAX_UNITS; i++) {
        Unit *u = &w->units[i];
        if (!u->alive || u->team == team || !hits_unit(hits, u) || (done[i >> 5] >> (i & 31) & 1)) continue;
        int32_t dx = u->x - x, dy = u->y - y;
        int32_t along = (dx * cx + dy * cy) / TRIG_ONE;
        int32_t across = (dx * cy - dy * cx) / TRIG_ONE;
        int32_t r = unit_defs[u->type].hit_size / 2 + width / 2;
        if (along < -r || along > length + r || across > r || across < -r) continue;
        if (along < best_t) { best_t = along; best = i; }
    }
    if (best >= 0) done[best >> 5] |= 1u << (best & 31);
    if (along_out) *along_out = best_t;
    return best;
}

static void line_damage(World *w, int team, int32_t x, int32_t y, int angle, int32_t length, int damage,
                        int hits, int cap, int32_t width) {
    int32_t cx = trig_cos(angle), cy = -trig_sin(angle);
    uint32_t done[3] = { 0, 0, 0 };
    for (int n = 0; cap == 0 || n < cap; n++) {
        int best = next_on_line(w, team, x, y, cx, cy, length, hits, width, done, 0);
        if (best < 0) break;
        damage_unit(w, &w->units[best], damage);
    }
    if (team != TEAM_CRUX || !(hits & HITS_GROUND)) return;
    int lx = -1, ly = -1;   /* the last building hurt (its origin) */
    for (int32_t step = 0; step <= length; step += HALF_TILE) {
        int tx = (x + cx * step / TRIG_ONE) / SUB_PER_TILE, ty = (y + cy * step / TRIG_ONE) / SUB_PER_TILE;
        Tile *t = world_tile(w, tx, ty);
        if (!is_building(t) || block_defs[t->block].under_bullets) continue;
        int ox, oy;
        world_origin(w, tx, ty, &ox, &oy);
        if (ox == lx && oy == ly) continue;
        lx = ox;
        ly = oy;
        world_damage_building(w, ox, oy, damage);
    }
}

/* RailBulletType: an instant line that hurts every unit on it with the
 * damage left, which loses the health each unit had (pierceDamageFactor
 * 1); it ends where the damage runs out. Returns where it ended (sub,
 * along the line). */
static int32_t rail(World *w, int team, int32_t x, int32_t y, int angle, int32_t length, int damage, int hits) {
    int32_t cx = trig_cos(angle), cy = -trig_sin(angle);
    uint32_t done[3] = { 0, 0, 0 };
    while (damage > 0) {
        int32_t along;
        int best = next_on_line(w, team, x, y, cx, cy, length, hits, WU(2), done, &along);
        if (best < 0) break;
        Unit *u = &w->units[best];
        int had = u->health + u->shield;
        damage_unit(w, u, damage);
        damage -= had < damage ? had : damage;
        if (damage <= 0) return along < 0 ? 0 : along;
    }
    return length;
}

/* Lightning.create(): a jagged line of length / 2 steps; every step hurts
 * the units it touches (once each) and jumps to the furthest unit within
 * hitRange (30), or goes on turning by up to 20 degrees */
#define LIGHTNING_HIT_RANGE WU(30)
static void lightning(World *w, int team, int32_t x, int32_t y, int angle, int damage, int length, int hits, int pierce_cap,
                      BeamKind beam) {
    uint32_t hurt[3] = { 0, 0, 0 };
    int chained = 0;
    int32_t px = x, py = y;
    for (int i = 0; i < length / 2; i++) {
        int32_t lx = x + rnd(w, WU(6) + 1) - WU(3), ly = y + rnd(w, WU(6) + 1) - WU(3);
        if (i > 0) world_emit_beam(beam, px, py, lx, ly);
        px = lx;
        py = ly;
        for (int k = 0; k < MAX_UNITS; k++) {
            Unit *u = &w->units[k];
            if (!u->alive || u->team == team || !hits_unit(hits, u) || (hurt[k >> 5] >> (k & 31) & 1)) continue;
            int32_t r = unit_defs[u->type].hit_size / 2 + WU(2);
            if (dist2(u->x, u->y, x, y) < r * r) { hurt[k >> 5] |= 1u << (k & 31); damage_unit(w, u, damage); }
        }
        /* enemy lightning also hits our buildings it touches */
        if (team == TEAM_CRUX && (hits & HITS_GROUND) && i % 2 == 0) {
            Tile *t = world_tile(w, x / SUB_PER_TILE, y / SUB_PER_TILE);
            if (is_building(t) && !block_defs[t->block].under_bullets)
                world_damage_building(w, x / SUB_PER_TILE, y / SUB_PER_TILE, damage);
        }
        if (pierce_cap && chained >= pierce_cap) break;
        /* the furthest unit not chained yet in a hitRange box around the point */
        int best = -1;
        int32_t best_d = -1;
        for (int k = 0; k < MAX_UNITS && chained < 8; k++) {
            Unit *u = &w->units[k];
            if (!u->alive || u->team == team || !hits_unit(hits, u) || (hurt[k >> 5] >> (k & 31) & 1)) continue;
            int32_t dx = u->x - x, dy = u->y - y;
            if (dx > LIGHTNING_HIT_RANGE / 2 || dx < -LIGHTNING_HIT_RANGE / 2 ||
                dy > LIGHTNING_HIT_RANGE / 2 || dy < -LIGHTNING_HIT_RANGE / 2) continue;
            int32_t d = dx * dx + dy * dy;
            if (d > best_d) { best_d = d; best = k; }
        }
        if (best >= 0) {
            chained++;
            x = w->units[best].x;
            y = w->units[best].y;
        } else {
            angle += rnd(w, 2 * 14 + 1) - 14;   /* random.range(20 degrees) */
            x += trig_cos(angle) * (LIGHTNING_HIT_RANGE / 2) / TRIG_ONE;
            y -= trig_sin(angle) * (LIGHTNING_HIT_RANGE / 2) / TRIG_ONE;
        }
    }
}

/* ShockMine.unitOn(): an enemy on the mine sets off `tendrils` lightning
 * bolts (and hurts it), then the mine waits `cooldown` ticks */
void shock_mine_update(World *w, Tile *t, int x, int y) {
    if (t->timer > 0) { t->timer--; return; }
    int32_t cx = x * SUB_PER_TILE + HALF_TILE, cy = y * SUB_PER_TILE + HALF_TILE;
    for (int i = PLAYER_UNIT + 1; i < MAX_UNITS; i++) {
        Unit *u = &w->units[i];
        if (!u->alive || u->team == TEAM_SHARDED || unit_defs[u->type].flying) continue;
        if (u->x / SUB_PER_TILE != x || u->y / SUB_PER_TILE != y) continue;
        for (int k = 0; k < SHOCK_MINE_TENDRILS; k++)
            lightning(w, TEAM_SHARDED, cx, cy, rnd(w, 256), SHOCK_MINE_DAMAGE, SHOCK_MINE_LENGTH, HITS_GROUND, 0, BEAM_LIGHTNING);
        world_damage_building(w, x, y, SHOCK_MINE_TILE_DAMAGE);
        t = world_tile(w, x, y);
        if (t->block == BLOCK_SHOCK_MINE) t->timer = SHOCK_MINE_COOLDOWN;
        return;
    }
}

/* one shot from the current barrel at angle rot + offset */
static void turret_fire(World *w, Tile *t, const TurretDef *def, const TurretAmmo *ammo,
                        int32_t cx, int32_t cy, int32_t ax, int32_t ay, int offset) {
    int32_t bx = cx + trig_cos(t->rot) * def->shoot_y / TRIG_ONE;
    int32_t by = cy - trig_sin(t->rot) * def->shoot_y / TRIG_ONE;
    if (def->barrels) {
        /* ShootAlternate / ShootBarrel: the barrels take turns */
        int side = def->barrel_x[t->slot_time[1] % def->barrels];
        int perp = t->rot - 64;
        bx += trig_cos(perp) * side / TRIG_ONE;
        by -= trig_sin(perp) * side / TRIG_ONE;
        t->slot_time[1] = (uint8_t)((t->slot_time[1] + 1) % def->barrels);
    }
    int angle = t->rot + offset;
    if (def->inaccuracy) angle += rnd(w, 2 * def->inaccuracy + 1) - def->inaccuracy;
    angle &= 255;
    switch (def->kind) {
        case TURRET_LIGHTNING:
            lightning(w, TEAM_SHARDED, bx, by, angle, def->damage, def->length, def->targets, 5, BEAM_LIGHTNING);
            break;
        case TURRET_LASER: {
            int32_t ex = bx + trig_cos(angle) * (def->length / 16) / TRIG_ONE * 16;
            int32_t ey = by - trig_sin(angle) * (def->length / 16) / TRIG_ONE * 16;
            line_damage(w, TEAM_SHARDED, bx, by, angle, def->length, def->damage, def->targets, 4, WU(4));
            world_emit_beam(BEAM_LASER, bx, by, ex, ey);
            break;
        }
        case TURRET_RAIL: {
            const BulletType *bt = &bullet_types[ammo->bullet];
            int32_t len = rail(w, TEAM_SHARDED, bx, by, angle, def->length, bt->damage, def->targets);
            int32_t ex = bx + trig_cos(angle) * (len / 16) / TRIG_ONE * 16;
            int32_t ey = by - trig_sin(angle) * (len / 16) / TRIG_ONE * 16;
            world_emit_beam(BEAM_RAIL, bx, by, ex, ey);
            break;
        }
        case TURRET_SHRAPNEL: {
            const ShrapnelType *st = &shrapnel_types[ammo->bullet];
            int32_t ex = bx + trig_cos(angle) * (st->length / 16) / TRIG_ONE * 16;
            int32_t ey = by - trig_sin(angle) * (st->length / 16) / TRIG_ONE * 16;
            line_damage(w, TEAM_SHARDED, bx, by, angle, st->length, st->damage, def->targets, 0, WU(4));
            world_emit_beam(BEAM_SHRAPNEL, bx, by, ex, ey);
            break;
        }
        default: {
            const BulletType *bt = &bullet_types[ammo->bullet];
            /* velocityRnd: the speed is scaled by 1 - rnd .. 1 */
            int speed_pct = def->velocity_rnd ? 100 - rnd(w, def->velocity_rnd + 1) : 100;
            int bi = spawn_bullet_scaled(w, bx, by, angle, (BulletTypeId)ammo->bullet, TEAM_SHARDED, -1, -1, speed_pct);
            if (bi >= 0 && bt->scale_life) {
                /* scaleLife: the shell comes down where the turret aimed,
                 * between minRange and the range */
                int32_t d = isqrt((uint32_t)dist2(bx, by, ax, ay));
                if (d < def->min_range) d = def->min_range;
                if (d > def->range) d = def->range;
                int life = d / bt->speed;
                w->bullets[bi].life = (uint8_t)(life < 1 ? 1 : life > 255 ? 255 : life);
            }
            if (def->ammo_each) use_ammo(def, t, ammo);
            break;
        }
    }
    world_emit(EV_SHOOT, bx, by, UNIT_TYPE_COUNT, t->block);
}

/* TractorBeamTurret: pulls the closest air unit in and hurts it slowly */
static void tractor_update(World *w, Tile *t, const TurretDef *def, int x, int y, int32_t cx, int32_t cy) {
    Unit *target = t->aux ? &w->units[t->aux - 1] : 0;
    if (++t->slot_time[0] >= 5 || (target && !target->alive)) {
        t->slot_time[0] = 0;
        target = 0;
        t->aux = 0;
        int32_t best = def->range * def->range;
        for (int i = 0; i < MAX_UNITS; i++) {
            Unit *u = &w->units[i];
            if (!u->alive || u->team == TEAM_SHARDED || !can_target(def, u)) continue;
            int32_t d = dist2(cx, cy, u->x, u->y);
            if (d <= best) { best = d; target = u; t->aux = (uint8_t)(i + 1); }
        }
    }
    if (!target) return;
    int32_t r = def->range + unit_defs[target->type].hit_size / 2;
    int32_t d2 = dist2(cx, cy, target->x, target->y);
    if (!target->alive || d2 > r * r) { t->aux = 0; return; }
    int eff = world_power_use(w, x, y, def->power);
    if (eff <= 2) return;
    int aim = angle_to(cx, cy, target->x, target->y);
    t->rot = turn_towards(t->rot, aim, def->rotate_speed * eff / 100 + 1);
    if (angle_diff(t->rot, aim) > def->shoot_cone) return;
    /* damageContinuousPierce: x100 in timer */
    t->timer = (uint16_t)(t->timer + def->damage * eff / 100);
    if (t->timer >= 100) {
        damage_unit(w, target, t->timer / 100);
        t->timer %= 100;
    }
    if (!target->alive) { t->aux = 0; return; }
    /* impulseNet((force + (1 - dst / range) * scaledForce) * efficiency)
     * on a unit of mass hitSize^2 * pi */
    int32_t d = isqrt((uint32_t)d2);
    int32_t force = (def->force + (def->range - d) * def->scaled_force / def->range) * eff / 100;   /* x100 wu */
    int32_t hs = unit_defs[target->type].hit_size / 32;   /* wu */
    int32_t mass = hs * hs * 314 / 100;
    if (mass < 1) mass = 1;
    int32_t dv = force * 32 / 100 / mass;   /* sub per tick */
    if (dv < 1) dv = 1;
    if (d > 0) {
        target->vx = (int16_t)(target->vx + (cx - target->x) * dv / d);
        target->vy = (int16_t)(target->vy + (cy - target->y) * dv / d);
    }
    int32_t hx = cx + trig_cos(t->rot) * def->shoot_y / TRIG_ONE, hy = cy - trig_sin(t->rot) * def->shoot_y / TRIG_ONE;
    world_emit_beam(BEAM_TRACTOR, hx, hy, target->x, target->y);
}

/* PointDefenseTurret: shoots down enemy bullets (bulletDamage more than
 * any of them: they are removed) */
static void point_update(World *w, Tile *t, const TurretDef *def, int x, int y, int32_t cx, int32_t cy) {
    Bullet *target = t->aux ? &w->bullets[t->aux - 1] : 0;
    int32_t range2 = def->range * def->range;
    if (target && (!target->alive || target->team == TEAM_SHARDED || dist2(cx, cy, target->x, target->y) > range2)) {
        target = 0;
        t->aux = 0;
    }
    if (++t->slot_time[0] >= 5 || !target) {   /* retargetTime 5 */
        t->slot_time[0] = 0;
        int32_t best = range2;
        for (int i = 0; i < MAX_BULLETS; i++) {
            Bullet *b = &w->bullets[i];
            if (!b->alive || b->team == TEAM_SHARDED) continue;
            int32_t d = dist2(cx, cy, b->x, b->y);
            if (d <= best) { best = d; target = b; t->aux = (uint8_t)(i + 1); }
        }
    }
    int full = def->reload * 100;
    if (!target) {
        if (t->timer < full) t->timer = (uint16_t)(t->timer + world_power_use(w, x, y, def->power));
        return;
    }
    int eff = world_power_use(w, x, y, def->power);
    t->timer = (uint16_t)(t->timer + eff > full ? full : t->timer + eff);
    int aim = angle_to(cx, cy, target->x, target->y);
    t->rot = turn_towards(t->rot, aim, def->rotate_speed);
    if (t->timer < full || angle_diff(t->rot, aim) > def->shoot_cone) return;
    if (bullet_types[target->type].damage <= def->damage) target->alive = 0;
    int32_t hx = cx + trig_cos(t->rot) * def->shoot_y / TRIG_ONE, hy = cy - trig_sin(t->rot) * def->shoot_y / TRIG_ONE;
    world_emit_beam(BEAM_POINT, hx, hy, target->x, target->y);
    world_emit(EV_HIT, target->x, target->y, 0, 0);
    world_emit(EV_SHOOT, hx, hy, UNIT_TYPE_COUNT, t->block);
    t->aux = 0;
    t->timer = 0;
}

/* the turret's target (Tile.aux = unit + 1): kept while it is valid and in
 * range, searched again every 20 ticks: the closest enemy it can shoot at,
 * or with unitSort strongest the one with the most health (UnitSorts:
 * -maxHealth + dst2 / 6400) */
static MDSI_HOT Unit *turret_target(World *w, Tile *t, const TurretDef *def, int32_t cx, int32_t cy, int32_t range) {
    Unit *target = t->aux && t->aux <= MAX_UNITS ? &w->units[t->aux - 1] : 0;
    if (target && (!target->alive || target->team == TEAM_SHARDED || !can_target(def, target) ||
                   dist2(cx, cy, target->x, target->y) > range * range)) {
        target = 0;
        t->aux = 0;
    }
    if (++t->slot_time[0] >= RETARGET_TIME || !target) {
        t->slot_time[0] = 0;
        int32_t best = INT32_MAX;
        /* the enemies, listed once a tick: with hundreds of turrets
         * waiting, each one went through every unit slot every tick */
        static uint8_t foes[MAX_UNITS];
        static int foe_count;
        static uint32_t foes_tick = UINT32_MAX;
        static const World *foes_world;
        static uint32_t foes_born;
        if (foes_tick != w->tick || foes_world != w || foes_born != units_born) {
            foe_count = 0;
            for (int i = 0; i < MAX_UNITS; i++)
                if (w->units[i].alive && w->units[i].team != TEAM_SHARDED) foes[foe_count++] = (uint8_t)i;
            foes_tick = w->tick;
            foes_world = w;
            foes_born = units_born;
        }
        for (int k = 0; k < foe_count; k++) {
            int i = foes[k];
            Unit *u = &w->units[i];
            if (!u->alive || u->team == TEAM_SHARDED || !can_target(def, u)) continue;
            int32_t d = dist2(cx, cy, u->x, u->y);
            if (d > range * range) continue;
            /* dst2 / 6400 in world units: (d / 32^2) / 6400 */
            int32_t score = def->strongest ? d / (1024 * 6400) - unit_defs[u->type].health : d;
            if (score <= best) { best = score; target = u; t->aux = (uint8_t)(i + 1); }
        }
    }
    return target;
}

/* LaserTurret (meltdown): once reloaded it fires a ContinuousLaserBulletType
 * for shootDuration ticks, turning at half speed (firingMoveFract) and
 * hurting what is on the line every 5 ticks. It reloads only while it
 * has coolant: reload - amount * heatCapacity * coolantMultiplier a tick. */
#define CONTINUOUS_DAMAGE_INTERVAL 5
static void continuous_update(World *w, Tile *t, const TurretDef *def, int x, int y, int32_t cx, int32_t cy) {
    int full = def->reload * 100;
    Unit *target = turret_target(w, t, def, cx, cy, def->range);
    if (t->slot_time[3]) {
        /* bulletLife -= delta / efficiency: with less power it ends sooner */
        int eff = world_power_use(w, x, y, def->power);
        if (eff <= 0) { t->slot_time[3] = 0; return; }
        int dec = (100 + eff - 1) / eff;
        t->slot_time[3] = (uint8_t)(t->slot_time[3] > dec ? t->slot_time[3] - dec : 0);
        if (target && (w->tick & 1))
            t->rot = turn_towards(t->rot, angle_to(cx, cy, target->x, target->y), def->rotate_speed);
        if (t->slot_time[3] % CONTINUOUS_DAMAGE_INTERVAL == 0) {
            int32_t bx = cx + trig_cos(t->rot) * def->shoot_y / TRIG_ONE;
            int32_t by = cy - trig_sin(t->rot) * def->shoot_y / TRIG_ONE;
            int32_t ex = bx + trig_cos(t->rot) * (def->length / 16) / TRIG_ONE * 16;
            int32_t ey = by - trig_sin(t->rot) * (def->length / 16) / TRIG_ONE * 16;
            line_damage(w, TEAM_SHARDED, bx, by, t->rot, def->length, def->damage, def->targets, 0, WU(9));
            world_emit_beam(BEAM_MELTDOWN, bx, by, ex, ey);
        }
        return;
    }
    if (t->timer < full && t->liquid && liquid_defs[t->liquid].coolant) {
        int used = liquid_per_tick(def->coolant, w->tick);
        if (used > t->liquid_amount) used = t->liquid_amount;
        int step = used * liquid_defs[t->liquid].heat_capacity * def->coolant_mul / (LIQ_UNIT * 10) *
                   world_boost(w, x, y) / 100;
        t->timer = (uint16_t)(t->timer + step > full ? full : t->timer + step);
        t->liquid_amount = (uint16_t)(t->liquid_amount - used);
        if (!t->liquid_amount) t->liquid = LIQUID_NONE;
    }
    if (!target) return;
    int aim = angle_to(cx, cy, target->x, target->y);
    t->rot = turn_towards(t->rot, aim, def->rotate_speed);
    if (t->timer < full || angle_diff(t->rot, aim) > def->shoot_cone) return;
    if (world_power_use(w, x, y, def->power) <= 0) return;
    t->timer = 0;
    t->slot_time[3] = def->duration;
    world_emit(EV_SHOOT, cx, cy, UNIT_TYPE_COUNT, t->block);
}

/* the part of turret_update() for a turret with something to do; the
 * checks before it run for every turret every tick, so they stay small */
static MDSI_HOT __attribute__((noinline)) void turret_work(World *w, Tile *t, const TurretDef *def, int ai, int x, int y) {
    TurretAmmo liquid_ammo = { 0, 0, 0 };
    const TurretAmmo *ammo = ai >= 0 ? &def->ammo[ai] : 0;
    if (def->kind == TURRET_LIQUID) {
        /* LiquidTurret: the liquid in its tank is the ammo */
        if (!t->liquid || (t->liquid_amount < def->ammo_cost && !t->slot_time[3])) { t->slot_time[3] = 0; return; }
        liquid_ammo.bullet = (uint8_t)(def->liquid_bullet + t->liquid - 1);
        ammo = &liquid_ammo;
    }
    int32_t half = block_defs[t->block].size * HALF_TILE;
    int32_t cx = x * SUB_PER_TILE + half, cy = y * SUB_PER_TILE + half;
    if (def->kind == TURRET_TRACTOR) { tractor_update(w, t, def, x, y, cx, cy); return; }
    if (def->kind == TURRET_POINT) { point_update(w, t, def, x, y, cx, cy); return; }
    if (def->kind == TURRET_CONTINUOUS) { continuous_update(w, t, def, x, y, cx, cy); return; }

    int power = def->power != 0;
    int lead_speed = 0;
    int32_t range = def->range;
    if (ammo && (def->kind == TURRET_ITEM || def->kind == TURRET_LIQUID)) {
        lead_speed = bullet_types[ammo->bullet].speed;
        range += bullet_types[ammo->bullet].range_change;
    }

    Unit *target = turret_target(w, t, def, cx, cy, range);

    /* reload builds up while there is ammo (power turrets: as fast as
     * their power allows, and they only use it while busy) */
    int full = def->reload * 100;
    int eff = 100;
    /* loaded and nothing to shoot: nothing changes (most of a big base's
     * turrets, most of the time) */
    if (!target && t->timer >= full && !t->slot_time[3]) return;
    if (power) eff = world_power_use(w, x, y, def->power);
    int step = ammo_reload(def, ammo) * eff / 100 * world_boost(w, x, y) / 100;
    if (def->coolant && t->timer < full && t->liquid && liquid_defs[t->liquid].coolant) {
        /* Turret.updateCooling(): coolant per tick speeds the reload up by
         * amount * heatCapacity * coolantMultiplier */
        int used = liquid_per_tick(def->coolant, w->tick);
        if (used > t->liquid_amount) used = t->liquid_amount;
        step += used * liquid_defs[t->liquid].heat_capacity * def->coolant_mul / (LIQ_UNIT * 10);
        t->liquid_amount = (uint16_t)(t->liquid_amount - used);
        if (!t->liquid_amount) t->liquid = LIQUID_NONE;
    }
    t->timer = (uint16_t)(t->timer + step > full ? full : t->timer + step);

    int32_t ax = cx, ay = cy;
    if (target) {
        if (lead_speed) lead(cx, cy, target, lead_speed, &ax, &ay);
        else { ax = target->x; ay = target->y; }
    }

    /* the rest of a salvo (shoot.shots, shotDelay apart), or the shot after
     * the lancer's charge (it does not turn meanwhile) */
    if (t->slot_time[3]) {
        if (t->slot_time[2] > 0) t->slot_time[2]--;
        if (t->slot_time[2] == 0) {
            if (power && eff < 100 && rnd(w, 100) >= eff) { t->slot_time[2] = 1; return; }
            turret_fire(w, t, def, ammo, cx, cy, ax, ay, 0);
            if (--t->slot_time[3]) t->slot_time[2] = def->shot_delay;
        }
        return;
    }
    if (!target) return;

    int aim = angle_to(cx, cy, ax, ay);
    t->rot = turn_towards(t->rot, aim, def->rotate_speed);
    if (t->timer < full || angle_diff(t->rot, aim) > def->shoot_cone) return;

    t->timer = 0;
    t->item = (uint8_t)(ai < 0 ? 0 : ai);
    if (def->kind == TURRET_LIQUID) {
        t->liquid_amount = (uint16_t)(t->liquid_amount - def->ammo_cost);
        if (!t->liquid_amount) t->liquid = LIQUID_NONE;
    } else if (ammo && !def->ammo_each) {
        use_ammo(def, t, ammo);
    }
    int shots = def->shots ? def->shots : 1;
    if (def->first_delay) {
        t->slot_time[3] = (uint8_t)shots;
        t->slot_time[2] = def->first_delay;
        world_emit(EV_SHOOT, cx, cy, UNIT_TYPE_COUNT, t->block);   /* the charge begins */
        return;
    }
    if (def->spread || def->shot_delay == 0) {
        /* ShootSpread, or all the shots at once */
        for (int i = 0; i < shots; i++)
            turret_fire(w, t, def, ammo, cx, cy, ax, ay, def->spread * (2 * i - (shots - 1)) / 2);
        return;
    }
    turret_fire(w, t, def, ammo, cx, cy, ax, ay, 0);
    if (shots > 1) {
        t->slot_time[3] = (uint8_t)(shots - 1);
        t->slot_time[2] = def->shot_delay;
    }
}
MDSI_HOT void turret_update(World *w, Tile *t, const TurretDef *def, int x, int y) {
    /* loaded, no target and no salvo under way: it only looks for one every
     * RETARGET_TIME ticks (Turret.targetInterval), and skips the rest
     * meanwhile; most of a big base's turrets, most of the time */
    if (!t->aux && !t->slot_time[3] && def->kind != TURRET_TRACTOR && def->kind != TURRET_POINT &&
        def->kind != TURRET_CONTINUOUS && t->timer >= def->reload * 100 &&
        ++t->slot_time[0] < RETARGET_TIME) return;
    /* the ammo first: an empty turret does nothing (no need for the rest) */
    int ai = -1;
    if (def->kind == TURRET_ITEM || def->kind == TURRET_SHRAPNEL || def->kind == TURRET_RAIL) {
        /* nothing in it at all (a turret nobody feeds): no ammo to look for */
        if (t->slot_time[3]) ai = t->item;
        else if (t->slot_item[0] | t->slot_item[1] | t->slot_item[2] | t->slot_item[3] | t->progress) ai = peek_ammo(def, t);
        if (ai < 0) { t->slot_time[3] = 0; return; }
    }
    turret_work(w, t, def, ai, x, y);
}

/* RepairTurret.updateTile(): every 20 ticks it picks the closest damaged
 * unit of ours in range; it turns to it (slerp 0.5) and heals it while
 * within 30 degrees, at repairSpeed * strength (strength goes to 1 while
 * healing: lerp 0.08) times 1 + heatCapacity * coolantMultiplier with
 * coolant. A beam shows the healing. */
void repair_block_update(World *w, Tile *t, int x, int y) {
    const RepairDef *r = repair_def(t->block);
    int size = block_defs[t->block].size;
    int32_t cx = x * SUB_PER_TILE + size * HALF_TILE, cy = y * SUB_PER_TILE + size * HALF_TILE;
    Unit *target = t->aux && t->aux <= MAX_UNITS ? &w->units[t->aux - 1] : 0;
    if (target && (!target->alive || target->team != TEAM_SHARDED ||
                   target->health >= unit_defs[target->type].health ||
                   isqrt((uint32_t)dist2(cx, cy, target->x, target->y)) - unit_defs[target->type].hit_size / 2 > r->range)) {
        target = 0;
        t->aux = 0;
    }
    if (++t->slot_time[1] >= RETARGET_TIME) {
        t->slot_time[1] = 0;
        int32_t best = INT32_MAX;
        target = 0;
        t->aux = 0;
        for (int i = 0; i < MAX_UNITS; i++) {
            Unit *u = &w->units[i];
            if (!u->alive || u->team != TEAM_SHARDED || u->health >= unit_defs[u->type].health) continue;
            int32_t d = dist2(cx, cy, u->x, u->y);
            int32_t reach = r->range + unit_defs[u->type].hit_size / 2;
            if (d > reach * reach || d >= best) continue;
            best = d;
            target = u;
            t->aux = (uint8_t)(i + 1);
        }
    }
    int healed = 0;
    if (target) {
        int eff = world_power_use(w, x, y, r->power);
        if (eff > 0) {
            int aim = angle_to(cx, cy, target->x, target->y);
            if (angle_diff(t->rot, aim) < 21) {   /* 30 degrees */
                healed = 1;
                int mul = 100;
                if (r->coolant_mul && t->liquid && liquid_defs[t->liquid].coolant) {
                    int lq = t->liquid, used = liquid_per_tick(r->coolant, w->tick);
                    if (used > t->liquid_amount) used = t->liquid_amount;
                    t->liquid_amount = (uint16_t)(t->liquid_amount - used);
                    if (!t->liquid_amount) t->liquid = LIQUID_NONE;
                    mul += liquid_defs[lq].heat_capacity * r->coolant_mul / 10;
                }
                int amount = t->timer + r->speed * t->slot_time[0] / 100 * mul / 100 * eff / 100 * world_boost(w, x, y) / 100;
                heal_unit(target, amount / 100);
                t->timer = (uint16_t)(amount % 100);
                if (w->tick % 6 == 0) world_emit_beam(BEAM_REPAIR, cx, cy, target->x, target->y);
            }
            /* slerpDelta(rotation, angle, 0.5 * efficiency) */
            int diff = (int8_t)(uint8_t)(aim - t->rot);
            int step = diff * eff / 200;
            if (step == 0 && diff) step = diff > 0 ? 1 : -1;
            t->rot = (uint8_t)(t->rot + step);
        }
    }
    int s = t->slot_time[0];
    s += healed ? (100 - s + 11) / 12 : -(s + 11) / 12;
    t->slot_time[0] = (uint8_t)(s < 0 ? 0 : s > 100 ? 100 : s);
}

/* ------------------------------------------------------------------ */

void world_damage_building(World *w, int x, int y, int damage) {
    Tile *t = world_tile(w, x, y);
    if (!is_building(t) || block_defs[t->block].health == 0) return;
    int ox, oy;
    world_origin(w, x, y, &ox, &oy);
    Tile *o = world_tile(w, ox, oy);
    if (o->health <= damage) {
        o->health = 0;
        world_destroy_block(w, ox, oy);
    } else {
        o->health = (uint16_t)(o->health - damage);
    }
}

int world_core_health(World *w) {
    int ox, oy;
    world_core_origin(w, &ox, &oy);
    Tile *t = world_tile(w, ox, oy);
    return t && block_is_core(t->block) ? t->health : 0;
}

void combat_update(World *w) {
    /* another world, or a loaded one: the extra path fields are stale */
    static const World *last_world;
    static uint32_t next_tick;
    if (w != last_world || w->tick != next_tick) {
        fields_wanted = fields_new = 0;
        if (flow_todo) {   /* a field of the other world: start again */
            flow_todo = 0;
            w->flow_dirty = 1;
        }
    }
    last_world = w;
    next_tick = w->tick + 1;
    mdsi_phase = "combate: rutas";
    flow_background(w);

    mdsi_phase = "combate: oleada";
    if (!w->sector.captured && --w->wave_timer <= 0) spawn_wave(w);
    check_capture(w);

    mdsi_phase = "combate: unidades";
    player_update(w);
    for (int i = PLAYER_UNIT + 1; i < MAX_UNITS; i++) {
        Unit *u = &w->units[i];
        if (!u->alive) continue;
        switch (unit_defs[u->type].ai) {
            case AI_SUICIDE: crawler_update(w, u); break;
            case AI_FLYING:  flying_update(w, u); break;
            case AI_MINER:   miner_update(w, u); break;
            case AI_BUILDER: builder_update(w, u); break;
            case AI_REPAIR:  repair_update(w, u); break;
            case AI_DEFENDER: defender_update(w, u); break;
            default:         ground_update(w, u); break;
        }
        if (u->alive && unit_defs[u->type].shield_field && (w->tick + (uint32_t)i) % SHIELD_FIELD_RELOAD == 0)
            shield_field(w, u);
        if (u->alive && unit_defs[u->type].force_field) force_field_update(w, u, i);
        if (w->game_over) return;
    }
    mdsi_phase = "combate: separar";
    separate_units(w);
    mdsi_phase = "combate: balas";
    field_count = 0;
    for (int i = 0; i < MAX_UNITS && field_count < MAX_FIELD_UNITS; i++)
        if (w->units[i].alive && unit_defs[w->units[i].type].force_field) field_units[field_count++] = (uint8_t)i;
    for (int i = 0; i < MAX_BULLETS; i++)
        if (w->bullets[i].alive) bullet_update(w, &w->bullets[i]);
}
