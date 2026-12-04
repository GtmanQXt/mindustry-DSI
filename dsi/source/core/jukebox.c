/*
 * Mindustry DSi - music choice (see jukebox.h).
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include "jukebox.h"

static int roll(Jukebox *j, int n) {
    j->rng = j->rng * 1664525u + 1013904223u;
    return (int)((j->rng >> 16) % (uint32_t)n);
}

static void start(Jukebox *j, int track, int fade) {
    j->track = track;
    j->fade = fade;
    j->started++;
}

static void stop(Jukebox *j) {
    j->track = TRACK_NONE;
    j->fade = 0;
}

void jukebox_init(Jukebox *j, uint32_t seed) {
    *j = (Jukebox){ .track = TRACK_NONE, .last_random = TRACK_NONE, .rng = seed };
}

void jukebox_reset(Jukebox *j, int wave) {
    j->timer = 0;
    j->wave = wave;
    j->wave_delay = 0;
}

/* playRandom(): does not interrupt a track that is playing */
static void play_random(Jukebox *j, const JukeboxInput *in) {
    if (j->track != TRACK_NONE) return;
    /* isDark(): a damaged core, or more likely with more enemies */
    int dark = in->core_health < 85 || roll(j, 100) < in->enemies * 100 / 70 + 10;
    int first = dark ? TRACK_FIRST_DARK : TRACK_FIRST_AMBIENT;
    int count = (dark ? TRACK_COUNT : TRACK_FIRST_DARK) - first;
    int track = first + roll(j, count);
    if (track == j->last_random) track = first + (track - first + 1) % count;
    j->last_random = track;
    start(j, track, JUKEBOX_FADE);
}

void jukebox_update(Jukebox *j, const JukeboxInput *in) {
    if (in->finished && j->track != TRACK_MENU) stop(j);
    if (!in->enabled) stop(j);

    if (in->in_menu) {
        j->wave_delay = 0;
        if (!in->enabled) return;
        if (j->track == TRACK_NONE) start(j, TRACK_MENU, 0);
        if (j->track == TRACK_MENU) {
            if (j->fade < JUKEBOX_FADE) j->fade++;
        } else if (--j->fade <= 0) {
            start(j, TRACK_MENU, 0);   /* the game's track faded out */
        }
        return;
    }

    /* the menu's track fades out; the in-game ones are left to finish */
    if (j->track == TRACK_MENU && --j->fade <= 0) stop(j);

    if (in->wave != j->wave) {
        /* 8 to 15 seconds after a wave */
        if (in->wave > j->wave) j->wave_delay = 8 * 60 + roll(j, 7 * 60 + 1);
        j->wave = in->wave;
    }
    j->timer++;
    if (!in->enabled) return;
    if (j->wave_delay && --j->wave_delay == 0 && roll(j, 100) < 46) play_random(j, in);   /* musicWaveChance */
    if (j->timer > JUKEBOX_INTERVAL && roll(j, 100) < 80) {                               /* musicChance */
        j->timer = 0;
        play_random(j, in);
    }
}
