/*
 * Mindustry DSi - IMA ADPCM decoder for the music (4 bits per sample).
 * The encoder is tools/convert_music.py.
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#ifndef MDSI_ADPCM_H
#define MDSI_ADPCM_H

#include <stdint.h>

typedef struct {
    int predictor;   /* last decoded sample */
    int index;       /* position in the step table, 0..88 */
} Adpcm;             /* a stream starts with both at 0 */

/* Decode one 4 bit code into a signed 16 bit sample. */
int16_t adpcm_decode(Adpcm *a, unsigned code);

#endif
