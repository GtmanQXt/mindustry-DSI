/*
 * Mindustry DSi - saving and loading a game.
 *
 * Plays the role of mindustry.io.SaveIO in the original
 * (https://github.com/Anuken/Mindustry, GPLv3), with a much simpler format:
 * a small header followed by the World structure as it is in memory,
 * packed (run-length coded: most of a big map is the same few tiles). Saves
 * are only meant for the same build of the game; the header (version and
 * size) makes other files be rejected instead of misread.
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#ifndef MDSI_SAVE_H
#define MDSI_SAVE_H

#include <stdint.h>
#include "world.h"

/* Bump when World (or anything inside it) changes layout or meaning. */
#define SAVE_VERSION 13  /* 2: unit types, player ship; 3: bridges, power, silicon; 4: tech tree;
                            5: research paid in parts; 6: item nodes; 7: scatter and hail;
                            8: titanium, thorium and 10 more turrets;
                            9: arrays sized for all of Serpulo, storage, liquid fields;
                            10: unit factories, 96 units with two weapons, rebuild plans;
                            11: the original maps' size (256x256), packed
                            (older saves, of the 64x64 world, do not load);
                            12: logic (version 11 still loads);
                            13: 512 bridges, 256 storages, 1000 plans, checksum
                            by words
                            (versions 11 and 12 are moved over on loading) */

typedef enum {
    SAVE_OK = 0,
    SAVE_NO_FILE,     /* nothing saved yet (or no storage) */
    SAVE_IO_ERROR,    /* could not write / short read */
    SAVE_BAD_FORMAT,  /* not a save, or from another version */
    SAVE_CORRUPT      /* checksum or contents do not make sense */
} SaveResult;

/* Write the world to `path` (written to a temporary file first, so a power
 * cut never leaves a half-written save behind). */
SaveResult save_write(const World *w, const char *path);

/* The same in the background (the autosave): save_begin copies the world,
 * so the game goes on, and save_step packs and writes `bytes` more of it
 * each time; it returns 1 while there is more, then 0 with the result.
 * Without memory for the copy, save_begin saves all at once. save_write
 * and save_begin finish a save under way first. */
SaveResult save_begin(const World *w, const char *path);
int save_step(size_t bytes, SaveResult *result);
int save_busy(void);

/* Read a save into `w`. On any error `w` is left untouched. */
SaveResult save_read(World *w, const char *path);

/* Checks a loaded world for values that would make the game misbehave
 * (unknown blocks, units outside the map...). Returns 1 when it is sane. */
int save_validate(const World *w);

const char *save_result_text(SaveResult r);

/* The campaign (sector.h), in its own file: captured sectors and the
 * research every sector shares */
struct Campaign;
SaveResult campaign_write(const struct Campaign *c, const char *path);
SaveResult campaign_read(struct Campaign *c, const char *path);

#endif
