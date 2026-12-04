/*
 * Mindustry DSi - plays the music on the DS: streams the tracks of the
 * ROM's filesystem (NitroFS, nitrofs/music) through maxmod. What plays is
 * decided by source/core/jukebox.c.
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#ifndef MDSI_MUSIC_H
#define MDSI_MUSIC_H

#include "jukebox.h"

/* Mount NitroFS. Call after fx_init() (which starts maxmod) and after
 * fatInitDefault(); the working directory is left as it was. Returns 0 when
 * the ROM's files cannot be read: the game then goes without music. */
int music_init(unsigned seed);

/* Volume of the music, 0..100 %. */
void music_set_volume(int percent);

/* A game was started or loaded. */
void music_reset(int wave);

/* Once per frame: choose the track and feed the stream. */
void music_update(int in_menu, int wave, int enemies, int core_health);

#endif
