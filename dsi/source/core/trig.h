/*
 * Mindustry DSi - integer trigonometry. Angles: 256 = full turn,
 * 0 = right, 64 = up (screen -y). Results of sin/cos are scaled by 4096.
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#ifndef MDSI_TRIG_H
#define MDSI_TRIG_H

#include <stdint.h>

#define TRIG_ONE 4096

int trig_sin(int angle);
int trig_cos(int angle);
/* Angle of the vector (dx, dy) in *math* orientation (dy up is positive). */
int trig_atan2(int dy, int dx);
int32_t isqrt(uint32_t v);

#endif
