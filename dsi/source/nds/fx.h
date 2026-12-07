/*
 * Mindustry DSi - effects (Fx) and sound effects on the DS.
 *
 * The simulation reports events (world_poll_event); this module draws the
 * matching effects of the original (Fx.explosion, Fx.hitBulletSmall, the
 * white flash of damaged units, rubble decals) and plays the original
 * sounds through maxmod. Original project: https://github.com/Anuken/Mindustry
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#ifndef MDSI_FX_H
#define MDSI_FX_H

#include <nds.h>
#include "world.h"

/* VRAM for effect sprites, the decal background and the sound bank. */
void fx_init(u16 *decal_map);

/* Turn one simulation event into effects and sounds. The camera (pixels)
 * decides volume and panning. */
void fx_event(const WorldEvent *e, int cam_x, int cam_y);

/* Interface sounds. */
enum { FX_SOUND_PLACE, FX_SOUND_REMOVE, FX_SOUND_BUTTON };
void fx_ui_sound(int which);

/* Advance effect animations by one tick (not while paused). */
void fx_tick(void);

/* Add the effect sprites to the OAM from index `id`; returns the next free
 * index. Effects go on top of everything else. */
int fx_draw(int id, int max, int cam_x, int cam_y);

/* Whether a unit flashes white after being hit (main.c draws it with the
 * white extended palette). */
int fx_unit_flash(int unit_index);

/* Rewrite the visible part of the decal background (rubble). */
void fx_draw_decals(int cam_x, int cam_y);

/* Forget all effects (new game / loaded game). */
void fx_clear(void);
/* the graphics of explosion frame `frame` (64x64, 256 colours), lent to the
 * title logo while no game is on screen; fx_restore_vram() puts the
 * explosion back */
u16 *fx_explosion_vram(int frame);
void fx_restore_vram(void);

/* once a frame, in every screen: the sounds' clock */
void fx_frame(void);

/* Volume of every sound, 0..100 % (the options' "sound effects" volume). */
void fx_set_volume(int percent);

#endif
