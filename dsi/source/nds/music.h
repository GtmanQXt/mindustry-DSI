/*
 * Mindustry DSi - the original's music (core/assets/music, converted by
 * tools/convert_music.py to IMA ADPCM in the ROM's NitroFS), streamed
 * through maxmod. Like the original's SoundControl: the menu's track on
 * the menus, and in a game now and then one of the game's tracks, with
 * silence between them.
 * Original project: https://github.com/Anuken/Mindustry (GPLv3).
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#ifndef MDSI_MUSIC_H
#define MDSI_MUSIC_H

enum { MUSIC_NONE, MUSIC_MENU, MUSIC_GAME };

/* After maxmod is up (fx_init). 0 if the music cannot be read (no NitroFS:
 * the game goes on without it). */
int music_init(void);
/* 0..100 % (the options' "music" volume) */
void music_set_volume(int percent);
/* Every frame: what is going on (MUSIC_*); fades, chooses the tracks and
 * fills maxmod's stream. */
void music_update(int mode);
/* the music's level under the volume (0..256), for fades of the screen */
void music_duck(int g);
/* silence while the game is busy for more than a frame or two, and back */
void music_suspend(void);
void music_resume(void);

#endif
