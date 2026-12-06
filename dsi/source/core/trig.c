/*
 * Mindustry DSi - integer trigonometry (the DSi has no FPU).
 * Angles are "binary degrees": 256 = a full turn, 0 = right (+x),
 * 64 = up (-y on screen), matching Mindustry's counter-clockwise rotation.
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include "trig.h"

/* sin(i * 2pi / 256) * 4096 */
static const int16_t sin_table[256] = {
        0,   101,   201,   301,   401,   501,   601,   700,   799,   897,   995,  1092,  1189,  1285,  1380,  1474,
     1567,  1660,  1751,  1842,  1931,  2019,  2106,  2191,  2276,  2359,  2440,  2520,  2598,  2675,  2751,  2824,
     2896,  2967,  3035,  3102,  3166,  3229,  3290,  3349,  3406,  3461,  3513,  3564,  3612,  3659,  3703,  3745,
     3784,  3822,  3857,  3889,  3920,  3948,  3973,  3996,  4017,  4036,  4052,  4065,  4076,  4085,  4091,  4095,
     4096,  4095,  4091,  4085,  4076,  4065,  4052,  4036,  4017,  3996,  3973,  3948,  3920,  3889,  3857,  3822,
     3784,  3745,  3703,  3659,  3612,  3564,  3513,  3461,  3406,  3349,  3290,  3229,  3166,  3102,  3035,  2967,
     2896,  2824,  2751,  2675,  2598,  2520,  2440,  2359,  2276,  2191,  2106,  2019,  1931,  1842,  1751,  1660,
     1567,  1474,  1380,  1285,  1189,  1092,   995,   897,   799,   700,   601,   501,   401,   301,   201,   101,
        0,  -101,  -201,  -301,  -401,  -501,  -601,  -700,  -799,  -897,  -995, -1092, -1189, -1285, -1380, -1474,
    -1567, -1660, -1751, -1842, -1931, -2019, -2106, -2191, -2276, -2359, -2440, -2520, -2598, -2675, -2751, -2824,
    -2896, -2967, -3035, -3102, -3166, -3229, -3290, -3349, -3406, -3461, -3513, -3564, -3612, -3659, -3703, -3745,
    -3784, -3822, -3857, -3889, -3920, -3948, -3973, -3996, -4017, -4036, -4052, -4065, -4076, -4085, -4091, -4095,
    -4096, -4095, -4091, -4085, -4076, -4065, -4052, -4036, -4017, -3996, -3973, -3948, -3920, -3889, -3857, -3822,
    -3784, -3745, -3703, -3659, -3612, -3564, -3513, -3461, -3406, -3349, -3290, -3229, -3166, -3102, -3035, -2967,
    -2896, -2824, -2751, -2675, -2598, -2520, -2440, -2359, -2276, -2191, -2106, -2019, -1931, -1842, -1751, -1660,
    -1567, -1474, -1380, -1285, -1189, -1092,  -995,  -897,  -799,  -700,  -601,  -501,  -401,  -301,  -201,  -101
};

int trig_sin(int angle) { return sin_table[angle & 255]; }
int trig_cos(int angle) { return sin_table[(angle + 64) & 255]; }

/* atan(r) ~= pi/4 r + 0.273 r (1 - r) for 0 <= r <= 1, here in binary
 * degrees: 32 r + 11.12 r (1 - r). r is in 1/256 units. */
static int atan_unit(int r) {
    return (32 * r + (2847 * r / 256) * (256 - r) / 256) / 256;
}

int trig_atan2(int dy, int dx) {
    if (dx == 0 && dy == 0) return 0;
    int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    int a;
    if (ax >= ay) a = atan_unit((int)((int64_t)ay * 256 / ax));
    else          a = 64 - atan_unit((int)((int64_t)ax * 256 / ay));
    if (dx < 0) a = 128 - a;
    if (dy < 0) a = 256 - a;
    return a & 255;
}

int32_t isqrt(uint32_t v) {
    uint32_t r = 0, bit = 1u << 30;
    while (bit > v) bit >>= 2;
    while (bit) {
        if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; }
        else r >>= 1;
        bit >>= 2;
    }
    return (int32_t)r;
}

/* the length of (dx, dy), whatever their size (dx * dx overflows 32 bits
 * across a 256-tile map in sub units) */
int32_t ilen(int32_t dx, int32_t dy) {
    uint64_t v = (uint64_t)((int64_t)dx * dx) + (uint64_t)((int64_t)dy * dy), r = 0, bit = 1ull << 62;
    if (v <= UINT32_MAX) return isqrt((uint32_t)v);
    while (bit > v) bit >>= 2;
    while (bit) {
        if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; }
        else r >>= 1;
        bit >>= 2;
    }
    return (int32_t)r;
}
