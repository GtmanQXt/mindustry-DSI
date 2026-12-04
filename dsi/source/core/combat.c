/*
 * Mindustry DSi - combat: enemy waves, ground units, bullets, Duo turrets.
 *
 * Port (simplified, integer-only) of these parts of the original
 * https://github.com/Anuken/Mindustry (GPLv3):
 *   ai/Pathfinder.java (costGround, flow field)  -> flow_update()
 *   ai/types/GroundAI.java                       -> unit_update()
 *   content/UnitTypes.java (dagger)              -> constants in content.h
 *   entities/bullet/BasicBulletType.java         -> bullet_update()
 *   world/blocks/defense/turrets/ItemTurret.java -> duo_update(), duo_accept()
 *   game/Waves.java, core/Logic.java (runWave)   -> spawn_wave()
 *
 * Simplifications: no player unit, no target leading, no unit legs or
 * knockback, units only avoid each other with a simple push.
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include "combat.h"
#include "trig.h"

#include <string.h>

#define HALF_TILE (SUB_PER_TILE / 2)

static uint32_t combat_rng = 1;
static int rnd(int n) { /* 0..n-1 */
    combat_rng = combat_rng * 1103515245u + 12345u;
    return (int)((combat_rng >> 16) % (uint32_t)n);
}

static int is_building(const Tile *t) {
    return t && t->block != BLOCK_AIR && t->block != BLOCK_ROCK && t->block != BLOCK_SPAWN;
}

static int32_t dist2(int32_t ax, int32_t ay, int32_t bx, int32_t by) {
    int32_t dx = ax - bx, dy = ay - by;
    return dx * dx + dy * dy;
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

static int tile_cost(World *w, int x, int y) {
    Tile *t = world_tile(w, x, y);
    if (!t || t->block == BLOCK_ROCK) return -1;
    int cost = 1;
    if (block_defs[t->block].solid) {
        /* enemy buildings can be walked "through" by destroying them */
        int ox, oy;
        world_origin(w, x, y, &ox, &oy);
        cost += 1 + world_tile(w, ox, oy)->health / 20;
    }
    for (int d = 0; d < 4; d++) {
        Tile *n = world_tile(w, x + dir_dx[d], y + dir_dy[d]);
        if (!n || n->block == BLOCK_ROCK) { cost += 2; break; } /* nearSolid */
    }
    return cost;
}

/* Dijkstra with a bucket queue (Dial's algorithm): edge costs are small
 * integers, so every step is O(1). On the DS this matters: it runs each time
 * something is built or destroyed. */
#define NTILES (WORLD_W * WORLD_H)
#define BUCKETS 128               /* > largest edge cost */
#define POOL (NTILES * 4 + NTILES)

static int16_t cost[NTILES];
static uint32_t dist[NTILES];
static int16_t bucket_head[BUCKETS];
static uint16_t ent_node[POOL];
static int16_t ent_next[POOL];   /* POOL < 32768 */
static int pool_used;

static void push(int node, uint32_t d) {
    int b = (int)(d % BUCKETS);
    ent_node[pool_used] = (uint16_t)node;
    ent_next[pool_used] = bucket_head[b];
    bucket_head[b] = (int16_t)pool_used;
    pool_used++;
}

static void flow_update(World *w) {
    for (int i = 0; i < NTILES; i++) {
        dist[i] = UINT32_MAX;
        int c = tile_cost(w, i % WORLD_W, i / WORLD_W);
        cost[i] = (int16_t)(c >= BUCKETS ? BUCKETS - 1 : c);
    }
    for (int b = 0; b < BUCKETS; b++) bucket_head[b] = -1;
    pool_used = 0;
    int pending = 0;
    for (int i = 0; i < NTILES; i++)
        if (w->tiles[i].block == BLOCK_CORE) { dist[i] = 0; push(i, 0); pending++; }

    for (uint32_t d = 0; pending > 0; d++) {
        int b = (int)(d % BUCKETS);
        int e = bucket_head[b];
        bucket_head[b] = -1;
        while (e >= 0) {
            int n = ent_node[e], next = ent_next[e];
            pending--;
            if (dist[n] == d) {             /* skip stale entries */
                int x = n % WORLD_W, y = n / WORLD_W;
                for (int k = 0; k < 4; k++) {
                    int nx = x + dir_dx[k], ny = y + dir_dy[k];
                    if (nx < 0 || ny < 0 || nx >= WORLD_W || ny >= WORLD_H) continue;
                    int m = ny * WORLD_W + nx;
                    if (cost[m] < 0 || w->tiles[m].block == BLOCK_CORE) continue;
                    uint32_t nd = d + (uint32_t)cost[m];
                    if (nd < dist[m] && pool_used < POOL) {
                        dist[m] = nd;
                        push(m, nd);
                        pending++;
                    }
                }
            }
            e = next;
        }
    }
    for (int i = 0; i < NTILES; i++)
        w->flow[i] = dist[i] >= FLOW_IMPASSABLE ? FLOW_IMPASSABLE : (uint16_t)dist[i];
    w->flow_dirty = 0;
}

static uint16_t flow_at(World *w, int x, int y) {
    if (x < 0 || y < 0 || x >= WORLD_W || y >= WORLD_H) return FLOW_IMPASSABLE;
    return w->flow[y * WORLD_W + x];
}

/* ------------------------------------------------------------------ */
/* Setup                                                               */
/* ------------------------------------------------------------------ */

static void clear_rock(World *w, int x, int y) {
    Tile *t = world_tile(w, x, y);
    if (t && t->block == BLOCK_ROCK && x > 0 && y > 0 && x < WORLD_W - 1 && y < WORLD_H - 1)
        t->block = BLOCK_AIR;
}

void combat_init(World *w, uint32_t seed) {
    combat_rng = seed | 1;
    memset(w->units, 0, sizeof(w->units));
    memset(w->bullets, 0, sizeof(w->bullets));
    w->wave = 0;
    w->wave_timer = FIRST_WAVE_TIME;
    w->game_over = 0;

    /* Spawn: a free tile far from the core. */
    int sx = 4, sy = 4;
    for (int tries = 0; tries < 500; tries++) {
        int x = 4 + rnd(WORLD_W - 8), y = 4 + rnd(WORLD_H - 8);
        int dx = x - w->core_x, dy = y - w->core_y;
        if (dx * dx + dy * dy < 24 * 24) continue;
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
            if ((dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy)) x += dx > 0 ? 1 : -1;
            else y += dy > 0 ? 1 : -1;
        }
    }
    Tile *s = world_tile(w, sx, sy);
    s->block = BLOCK_SPAWN;
    w->flow_dirty = 1;
    flow_update(w);
}

/* ------------------------------------------------------------------ */
/* Bullets                                                             */
/* ------------------------------------------------------------------ */

static void spawn_bullet(World *w, int32_t x, int32_t y, int angle, BulletTypeId type,
                         TeamId team, int aim_x, int aim_y) {
    for (int i = 0; i < MAX_BULLETS; i++) {
        Bullet *b = &w->bullets[i];
        if (b->alive) continue;
        const BulletType *bt = &bullet_types[type];
        b->alive = 1;
        b->type = (uint8_t)type;
        b->team = (uint8_t)team;
        b->life = (uint8_t)bt->lifetime;
        b->x = x;
        b->y = y;
        b->vx = trig_cos(angle) * bt->speed / TRIG_ONE;
        b->vy = -trig_sin(angle) * bt->speed / TRIG_ONE;
        b->aim_x = (int8_t)aim_x;
        b->aim_y = (int8_t)aim_y;
        return;
    }
}

static void damage_unit(Unit *u, int damage) {
    if (u->shield > 0) {
        int absorbed = damage < u->shield ? damage : u->shield;
        u->shield = (int16_t)(u->shield - absorbed);
        damage -= absorbed;
    }
    u->health = (int16_t)(u->health - damage);
    if (u->health <= 0) u->alive = 0;
}

#define BULLET_HIT_RADIUS (DAGGER_HIT_SIZE / 2 + WU(2))

static void bullet_update(World *w, Bullet *b) {
    b->x += b->vx;
    b->y += b->vy;
    if (--b->life == 0 || b->x < 0 || b->y < 0 ||
        b->x >= WORLD_W * SUB_PER_TILE || b->y >= WORLD_H * SUB_PER_TILE) {
        b->alive = 0;
        return;
    }
    int damage = bullet_types[b->type].damage;
    if (b->team == TEAM_CRUX) {
        int tx = b->x / SUB_PER_TILE, ty = b->y / SUB_PER_TILE;
        Tile *t = world_tile(w, tx, ty);
        if (is_building(t) &&
            (!block_defs[t->block].under_bullets || (tx == b->aim_x && ty == b->aim_y))) {
            world_damage_building(w, tx, ty, damage);
            b->alive = 0;
        }
    } else {
        for (int i = 0; i < MAX_UNITS; i++) {
            Unit *u = &w->units[i];
            if (!u->alive || u->team == b->team) continue;
            if (dist2(u->x, u->y, b->x, b->y) < BULLET_HIT_RADIUS * BULLET_HIT_RADIUS) {
                damage_unit(u, damage);
                b->alive = 0;
                return;
            }
        }
    }
}

/* ------------------------------------------------------------------ */
/* Ground units (GroundAI)                                             */
/* ------------------------------------------------------------------ */

#define DAGGER_RANGE (bullet_types[BULLET_STANDARD].speed * bullet_types[BULLET_STANDARD].lifetime)

static int building_center(World *w, int x, int y, int32_t *cx, int32_t *cy) {
    Tile *t = world_tile(w, x, y);
    if (!is_building(t)) return 0;
    int ox, oy, size = block_defs[t->block].size;
    world_origin(w, x, y, &ox, &oy);
    *cx = ox * SUB_PER_TILE + size * HALF_TILE;
    *cy = oy * SUB_PER_TILE + size * HALF_TILE;
    return 1;
}

/* Units.closestTarget() over buildings: nearest building within range. */
static void find_building_target(World *w, Unit *u, int32_t range) {
    int r = range / SUB_PER_TILE + 1;
    int ux = u->x / SUB_PER_TILE, uy = u->y / SUB_PER_TILE;
    int32_t best = range * range;
    u->target_x = u->target_y = -1;
    for (int y = uy - r; y <= uy + r; y++)
        for (int x = ux - r; x <= ux + r; x++) {
            Tile *t = world_tile(w, x, y);
            if (!is_building(t)) continue;
            int32_t d = dist2(u->x, u->y, x * SUB_PER_TILE + HALF_TILE, y * SUB_PER_TILE + HALF_TILE);
            if (d < best) { best = d; u->target_x = (int8_t)x; u->target_y = (int8_t)y; }
        }
}

static int tile_walkable(World *w, int x, int y) {
    Tile *t = world_tile(w, x, y);
    return t && t->block != BLOCK_ROCK && !block_defs[t->block].solid;
}

static void unit_update(World *w, Unit *u) {
    int32_t range = DAGGER_RANGE;
    int32_t core_cx = w->core_x * SUB_PER_TILE + HALF_TILE;
    int32_t core_cy = w->core_y * SUB_PER_TILE + HALF_TILE;
    int32_t core_d2 = dist2(u->x, u->y, core_cx, core_cy);
    int32_t core_r = range * 10 / 13 + CORE_SIZE * HALF_TILE;

    /* drop targets that were destroyed */
    if (u->target_x >= 0 && !is_building(world_tile(w, u->target_x, u->target_y)))
        u->target_x = u->target_y = -1;
    if (u->retarget == 0 || u->target_x < 0) {
        u->retarget = RETARGET_TIME;
        if (core_d2 < core_r * core_r) { u->target_x = (int8_t)w->core_x; u->target_y = (int8_t)w->core_y; }
        else find_building_target(w, u, range);
    } else {
        u->retarget--;
    }

    /* move along the path field unless close enough to the core */
    int moving_angle = -1;
    if (core_d2 > (range / 2) * (range / 2)) {
        int tx = u->x / SUB_PER_TILE, ty = u->y / SUB_PER_TILE;
        int best = flow_at(w, tx, ty), bx = tx, by = ty;
        static const int8_t ndx[8] = { 1, 0, -1, 0, 1, -1, -1, 1 };
        static const int8_t ndy[8] = { 0, -1, 0, 1, -1, -1, 1, 1 };
        for (int i = 0; i < 8; i++) {
            int nx = tx + ndx[i], ny = ty + ndy[i];
            /* diagonals only when both sides are free, so units do not cut corners */
            if (i >= 4 && (!tile_walkable(w, tx + ndx[i], ty) || !tile_walkable(w, tx, ty + ndy[i])))
                continue;
            int f = flow_at(w, nx, ny);
            if (f < best) { best = f; bx = nx; by = ny; }
        }
        if (bx != tx || by != ty) {
            if (!tile_walkable(w, bx, by)) {
                /* a building blocks the way: shoot it */
                u->target_x = (int8_t)bx;
                u->target_y = (int8_t)by;
            } else {
                int32_t gx = bx * SUB_PER_TILE + HALF_TILE, gy = by * SUB_PER_TILE + HALF_TILE;
                int32_t dx = gx - u->x, dy = gy - u->y;
                int32_t len = isqrt((uint32_t)(dx * dx + dy * dy));
                if (len > 0) {
                    int32_t step = len < DAGGER_SPEED ? len : DAGGER_SPEED;
                    u->x += dx * step / len;
                    u->y += dy * step / len;
                    moving_angle = angle_to(0, 0, dx, dy);
                }
            }
        }
    }

    /* face the target (faceTarget) or the direction of movement */
    int32_t tcx = 0, tcy = 0;
    int has_target = u->target_x >= 0 && building_center(w, u->target_x, u->target_y, &tcx, &tcy) &&
                     dist2(u->x, u->y, tcx, tcy) <= (range + SUB_PER_TILE) * (range + SUB_PER_TILE);
    if (has_target) u->angle = turn_towards(u->angle, angle_to(u->x, u->y, tcx, tcy), 4);
    else if (moving_angle >= 0) u->angle = turn_towards(u->angle, moving_angle, 4);

    /* shoot: two guns (x = +-4) alternate, each with reload 13 */
    if (u->reload > 0) u->reload--;
    if (has_target && u->reload == 0 && angle_diff(u->angle, angle_to(u->x, u->y, tcx, tcy)) < 12) {
        int side = u->gun ? 1 : -1;
        int perp = u->angle - 64;  /* to the right of the facing direction */
        int32_t bx = u->x + side * trig_cos(perp) * DAGGER_GUN_X / TRIG_ONE;
        int32_t by = u->y - side * trig_sin(perp) * DAGGER_GUN_X / TRIG_ONE;
        spawn_bullet(w, bx, by, angle_to(bx, by, tcx, tcy), BULLET_STANDARD, TEAM_CRUX,
                     u->target_x, u->target_y);
        u->gun ^= 1;
        u->reload = (DAGGER_RELOAD + 1) / 2;
    }
}

/* keep units from stacking on top of each other */
static void separate_units(World *w) {
    for (int i = 0; i < MAX_UNITS; i++) {
        Unit *a = &w->units[i];
        if (!a->alive) continue;
        for (int j = i + 1; j < MAX_UNITS; j++) {
            Unit *b = &w->units[j];
            if (!b->alive) continue;
            int32_t dx = b->x - a->x, dy = b->y - a->y;
            int32_t d2 = dx * dx + dy * dy;
            if (d2 >= DAGGER_HIT_SIZE * DAGGER_HIT_SIZE) continue;
            int32_t d = isqrt((uint32_t)d2);
            int32_t push = (DAGGER_HIT_SIZE - d) / 4 + 1;
            if (d == 0) { dx = 1; dy = 0; d = 1; }
            int32_t px = dx * push / d, py = dy * push / d;
            if (tile_walkable(w, (a->x - px) / SUB_PER_TILE, (a->y - py) / SUB_PER_TILE)) { a->x -= px; a->y -= py; }
            if (tile_walkable(w, (b->x + px) / SUB_PER_TILE, (b->y + py) / SUB_PER_TILE)) { b->x += px; b->y += py; }
        }
    }
}

/* ------------------------------------------------------------------ */
/* Waves                                                               */
/* ------------------------------------------------------------------ */

static void spawn_wave(World *w) {
    int shield, n = wave_daggers(w->wave, &shield);
    for (int k = 0; k < n; k++)
        for (int i = 0; i < MAX_UNITS; i++) {
            Unit *u = &w->units[i];
            if (u->alive) continue;
            memset(u, 0, sizeof(*u));
            u->alive = 1;
            u->team = TEAM_CRUX;
            u->health = DAGGER_HEALTH;
            u->shield = (int16_t)shield;
            u->x = w->spawn_x * SUB_PER_TILE + HALF_TILE + rnd(SUB_PER_TILE * 2) - SUB_PER_TILE;
            u->y = w->spawn_y * SUB_PER_TILE + HALF_TILE + rnd(SUB_PER_TILE * 2) - SUB_PER_TILE;
            u->angle = (uint8_t)angle_to(u->x, u->y, w->core_x * SUB_PER_TILE, w->core_y * SUB_PER_TILE);
            u->target_x = u->target_y = -1;
            u->retarget = (uint8_t)rnd(RETARGET_TIME);
            break;
        }
    w->wave++;
    w->wave_timer = WAVE_SPACING;
}

void world_next_wave(World *w) {
    if (!w->game_over) spawn_wave(w);
}

int world_unit_count(const World *w, TeamId team) {
    int n = 0;
    for (int i = 0; i < MAX_UNITS; i++) n += w->units[i].alive && w->units[i].team == team;
    return n;
}

/* ------------------------------------------------------------------ */
/* Duo turret (ItemTurret)                                             */
/* ------------------------------------------------------------------ */

int duo_accept(Tile *t, ItemId item, int commit) {
    int total = t->slot_item[0] + t->slot_item[1];
    int slot, mult;
    if (item == ITEM_COPPER) { slot = 0; mult = bullet_types[BULLET_COPPER].ammo_multiplier; }
    else if (item == ITEM_GRAPHITE) { slot = 1; mult = bullet_types[BULLET_GRAPHITE].ammo_multiplier; }
    else return 0;
    if (total + mult > DUO_MAX_AMMO) return 0;
    if (commit) t->slot_item[slot] = (uint8_t)(t->slot_item[slot] + mult);
    return 1;
}

void duo_update(World *w, Tile *t, int x, int y) {
    int copper = t->slot_item[0], graphite = t->slot_item[1];
    if (!copper && !graphite) return;
    BulletTypeId type = graphite ? BULLET_GRAPHITE : BULLET_COPPER;
    const BulletType *bt = &bullet_types[type];
    int32_t range = DUO_RANGE + bt->range_change;
    int32_t cx = x * SUB_PER_TILE + HALF_TILE, cy = y * SUB_PER_TILE + HALF_TILE;

    /* reload builds up while there is ammo */
    int full = DUO_RELOAD * 100;
    t->timer = (uint16_t)(t->timer + bt->reload_percent > full ? full : t->timer + bt->reload_percent);

    /* target: the closest enemy unit in range, searched every 20 ticks */
    Unit *target = t->slot_item[2] ? &w->units[t->slot_item[2] - 1] : 0;
    if (target && (!target->alive || dist2(cx, cy, target->x, target->y) > range * range)) {
        target = 0;
        t->slot_item[2] = 0;
    }
    if (++t->slot_time[0] >= RETARGET_TIME || !target) {
        t->slot_time[0] = 0;
        int32_t best = range * range;
        for (int i = 0; i < MAX_UNITS; i++) {
            Unit *u = &w->units[i];
            if (!u->alive || u->team == TEAM_SHARDED) continue;
            int32_t d = dist2(cx, cy, u->x, u->y);
            if (d <= best) { best = d; target = u; t->slot_item[2] = (uint8_t)(i + 1); }
        }
    }
    if (!target) return;

    int aim = angle_to(cx, cy, target->x, target->y);
    t->rot = turn_towards(t->rot, aim, DUO_ROTATE_SPEED);
    if (t->timer < full || angle_diff(t->rot, aim) > DUO_SHOOT_CONE) return;

    /* ShootAlternate: barrels to the left and right of the head */
    int side = t->slot_time[1] ? 1 : -1;
    int perp = t->rot - 64;
    int32_t bx = cx + trig_cos(t->rot) * DUO_SHOOT_Y / TRIG_ONE + side * trig_cos(perp) * DUO_ALTERNATE / TRIG_ONE;
    int32_t by = cy - trig_sin(t->rot) * DUO_SHOOT_Y / TRIG_ONE - side * trig_sin(perp) * DUO_ALTERNATE / TRIG_ONE;
    spawn_bullet(w, bx, by, t->rot, type, TEAM_SHARDED, -1, -1);
    t->slot_time[1] ^= 1;
    t->timer = 0;
    if (graphite) t->slot_item[1]--;
    else t->slot_item[0]--;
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
    Tile *t = world_tile(w, w->core_x - 1, w->core_y - 1);
    return t->block == BLOCK_CORE ? t->health : 0;
}

void combat_update(World *w) {
    if (w->flow_dirty && (w->tick % 10) == 0) flow_update(w);

    if (--w->wave_timer <= 0) spawn_wave(w);

    for (int i = 0; i < MAX_UNITS; i++)
        if (w->units[i].alive) unit_update(w, &w->units[i]);
    separate_units(w);
    for (int i = 0; i < MAX_BULLETS; i++)
        if (w->bullets[i].alive) bullet_update(w, &w->bullets[i]);
}
