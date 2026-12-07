/*
 * Mindustry DSi - internal interface between world.c and combat.c.
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#ifndef MDSI_COMBAT_H
#define MDSI_COMBAT_H

#include "world.h"

/* Choose the enemy spawn, carve a path to the core, reset waves/entities. */
void combat_init(World *w, uint32_t seed);

/* Units (enemies and the player's ship), bullets, waves and the path field: once per tick. */
void combat_update(World *w);

/* units made by our factories: whether one more of `type` fits (unit cap,
 * free slots), and making it at (x, y) facing `angle`; 0 if it cannot */
int combat_can_create(World *w, int type);
int combat_spawn_unit(World *w, int type, int32_t x, int32_t y, int angle);

/* Item turrets (duo, scatter, hail): `t` is the origin tile at (x, y) */
void turret_update(World *w, Tile *t, const TurretDef *def, int x, int y);
void repair_block_update(World *w, Tile *t, int x, int y);   /* repair point, repair turret */
int turret_accept(Tile *t, ItemId item, int commit);

/* Ask for power for the building with origin (x, y) this tick: returns the
 * satisfaction (0..100) of its graph. */
int world_power_use(World *w, int x, int y, int amount);

/* ShockMine: origin tile at (x, y) */
void shock_mine_update(World *w, Tile *t, int x, int y);

/* Remove the block covering (x,y) without refund (it was destroyed). */
void world_destroy_block(World *w, int x, int y);

/* Damage.damage(): everything within radius (sub) takes
 * damage * (1 - 0.6 * dist / radius), units and buildings of both teams */
void world_explosion(World *w, int32_t x, int32_t y, int32_t radius, int damage);

#endif
