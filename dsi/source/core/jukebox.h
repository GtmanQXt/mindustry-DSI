/*
 * Mindustry DSi - which music plays and when, after
 * mindustry.audio.SoundControl: the menu track loops on the title; in game
 * there is silence, with a random track now and then (every 3 minutes, or
 * some seconds after a wave), darker ones in times of conflict.
 * This only decides; source/nds/music.c plays. Call once per frame.
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#ifndef MDSI_JUKEBOX_H
#define MDSI_JUKEBOX_H

#include <stdint.h>

/* menu, then the ambient tracks, then the dark ones */
typedef enum {
    TRACK_NONE = -1,
    TRACK_MENU,
    TRACK_GAME1, TRACK_GAME3, TRACK_GAME6,
    TRACK_GAME2, TRACK_GAME5,
    TRACK_COUNT
} TrackId;
#define TRACK_FIRST_AMBIENT TRACK_GAME1
#define TRACK_FIRST_DARK    TRACK_GAME2

#define JUKEBOX_FADE     120             /* ticks (finTime, foutTime) */
#define JUKEBOX_INTERVAL (3 * 60 * 60)   /* ticks (musicInterval) */

typedef struct {
    int track;          /* TrackId that should be sounding */
    int fade;           /* its loudness, 0..JUKEBOX_FADE */
    int started;        /* goes up each time a track starts */
    int last_random;    /* not repeated twice in a row */
    int timer;          /* ticks since the last timed track */
    int wave;           /* waves already seen */
    int wave_delay;     /* ticks until the music of a wave, 0 = none */
    uint32_t rng;
} Jukebox;

typedef struct {
    int in_menu;        /* on the title and its dialogs */
    int enabled;        /* music volume above 0 */
    int finished;       /* the track that plays once reached its end */
    int wave;
    int enemies;
    int core_health;    /* percent */
} JukeboxInput;

void jukebox_init(Jukebox *j, uint32_t seed);
/* A game was started or loaded (the original's ResetEvent). */
void jukebox_reset(Jukebox *j, int wave);
void jukebox_update(Jukebox *j, const JukeboxInput *in);

#endif
