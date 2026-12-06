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
/* sqrt(dx * dx + dy * dy), without overflow */
int32_t ilen(int32_t dx, int32_t dy);
/* dx * dx + dy * dy, INT32_MAX when it does not fit (over ~181 tiles in
 * sub units: farther than any range) */
static inline int32_t dist2_sat(int32_t dx, int32_t dy) {
    int64_t d = (int64_t)dx * dx + (int64_t)dy * dy;
    return d > INT32_MAX ? INT32_MAX : (int32_t)d;
}

#endif
