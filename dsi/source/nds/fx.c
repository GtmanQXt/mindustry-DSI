/*
 * Mindustry DSi - effects and sound effects (see fx.h).
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include <maxmod9.h>
#include <string.h>

#include "fx.h"
#include "gfx.h"
#include "trig.h"
#include "soundbank.h"
#include "soundbank_bin.h"

#define SCREEN_W 256
#define SCREEN_H 192
#define MAX_FX 32
#define MAX_RUBBLE 48
#define HIT_TIME 9               /* UnitComp hitTime: the flash lasts ~9 ticks */
#define EXPLOSION_TIME 30        /* Fx.explosion lifetime */
#define HIT_FX_TIME 14           /* Fx.hitBulletSmall lifetime */
#define RUBBLE_TIME (60 * 60)    /* decal lifetime in Effect.rubble() */

enum { FX_EXPLOSION, FX_HIT };

typedef struct {
    int16_t x, y;         /* pixels */
    uint8_t type, age, delay;
} Effect;

typedef struct {
    int16_t x, y;         /* centre, pixels */
    uint8_t size;         /* 1..3 */
    uint32_t until;       /* frame counter when it disappears */
} Rubble;

/* beams of power turrets: lightning, lasers, shrapnel, tractor and point
 * defense lines, drawn as rotated 32 px pieces */
#define MAX_BEAMS 48
typedef struct {
    int16_t x, y, x2, y2;  /* pixels */
    uint8_t kind, age;
} Beam;
static Beam beams[MAX_BEAMS];
static u16 *vram_beam[BEAM_KINDS];

static Effect effects[MAX_FX];
static Rubble rubble[MAX_RUBBLE];
static int rubble_next;
static uint32_t frames;
static uint8_t flash[MAX_UNITS];
static u16 *vram_explosion[SPR_FX_EXPLOSION_FRAMES], *vram_hit[SPR_FX_HIT_FRAMES];
static u16 *decals;

static void vram_copy(u16 *dst, const u8 *src, int bytes) {
    for (int i = 0; i < bytes / 2; i++) dst[i] = (u16)(src[2 * i] | (src[2 * i + 1] << 8));
}

void fx_init(u16 *decal_map) {
    decals = decal_map;
    for (int i = 0; i < SPR_FX_EXPLOSION_FRAMES; i++) {
        vram_explosion[i] = oamAllocateGfx(&oamMain, SpriteSize_64x64, SpriteColorFormat_256Color);
        vram_copy(vram_explosion[i], spr_fx_explosion[i], 64 * 64);
    }
    for (int i = 0; i < SPR_FX_HIT_FRAMES; i++) {
        vram_hit[i] = oamAllocateGfx(&oamMain, SpriteSize_16x16, SpriteColorFormat_256Color);
        vram_copy(vram_hit[i], spr_fx_hit[i], 16 * 16);
    }
    for (int i = 0; i < BEAM_KINDS; i++) {
        /* beams that look the same share their graphics */
        for (int j = 0; j < i && !vram_beam[i]; j++)
            if (!memcmp(gfx_beam_sprite(i), gfx_beam_sprite(j), 32 * 32)) vram_beam[i] = vram_beam[j];
        if (vram_beam[i]) continue;
        vram_beam[i] = oamAllocateGfx(&oamMain, SpriteSize_32x32, SpriteColorFormat_256Color);
        vram_copy(vram_beam[i], gfx_beam_sprite(i), 32 * 32);
    }

    mmInitDefaultMem((mm_addr)soundbank_bin);
    for (int i = 0; i < MSL_NSAMPS; i++) mmLoadEffect((mm_word)i);
}

u16 *fx_explosion_vram(int frame) { return vram_explosion[frame]; }

void fx_restore_vram(void) {
    for (int i = 0; i < SPR_FX_EXPLOSION_FRAMES; i++) vram_copy(vram_explosion[i], spr_fx_explosion[i], 64 * 64);
}

void fx_clear(void) {
    memset(effects, 0, sizeof(effects));
    memset(beams, 0, sizeof(beams));
    memset(rubble, 0, sizeof(rubble));
    memset(flash, 0, sizeof(flash));
}

/* Sounds. The DS adds up its channels and clips the sum, and maxmod takes
 * a playing sound's channel when it runs out: many shots at once crackled
 * and cut the explosions short. So the sounds playing are kept in a small
 * table: a sound plays at most twice at once (and starts at most every
 * few frames), when the table is full a new one replaces the least
 * important one or is not played, and the more play at once the quieter
 * each one is. Their lengths (in frames) are those of the converted files
 * (tools/convert_sounds.sh). Sound.at(): quieter far from the screen
 * centre, panned left/right. */
static int master_volume = 100;   /* percent, from the options */
static uint32_t sound_clock;            /* frames, also in menus and paused (fx_frame) */

void fx_set_volume(int percent) { master_volume = percent; }
void fx_frame(void) { sound_clock++; }

static const struct { uint8_t frames, gap, rank; } sound_info[MSL_NSAMPS] = {
    /* rank: what gives way first (0) */
    [SFX_SHOOT_DUO]       = { 23, 4, 0 },
    [SFX_SHOOT]           = { 15, 4, 0 },
    [SFX_SHOOT_ALPHA]     = { 15, 4, 0 },
    [SFX_UNIT_EXPLODE]    = { 54, 4, 2 },
    [SFX_CRAWLER_EXPLODE] = { 78, 4, 2 },
    [SFX_BLOCK_EXPLODE]   = { 60, 4, 2 },
    [SFX_WALL_EXPLODE]    = { 60, 4, 2 },
    [SFX_CORE_EXPLODE]    = { 234, 30, 4 },
    [SFX_PLACE]           = { 27, 3, 1 },
    [SFX_REMOVE]          = { 45, 3, 1 },
    [SFX_WAVE]            = { 120, 30, 3 },
    [SFX_BUTTON]          = { 29, 3, 3 },
};

#define VOICES 8
static struct { mm_sfxhand handle; int sfx; uint32_t end; } voices[VOICES];
static uint32_t last_played[MSL_NSAMPS];

static void start_sound(int sfx, int volume, int pan) {
    if (sound_clock - last_played[sfx] < sound_info[sfx].gap) return;
    int active = 0, same = 0, free_v = -1, weakest = -1;
    for (int i = 0; i < VOICES; i++) {
        if (!voices[i].handle || (int32_t)(sound_clock - voices[i].end) >= 0) {
            voices[i].handle = 0;
            if (free_v < 0) free_v = i;
            continue;
        }
        active++;
        if (voices[i].sfx == sfx) same++;
        if (weakest < 0 || sound_info[voices[i].sfx].rank < sound_info[voices[weakest].sfx].rank ||
            (sound_info[voices[i].sfx].rank == sound_info[voices[weakest].sfx].rank &&
             voices[i].end < voices[weakest].end))
            weakest = i;
    }
    if (same >= 2) return;
    if (free_v < 0) {
        if (sound_info[voices[weakest].sfx].rank >= sound_info[sfx].rank) return;
        mmEffectCancel(voices[weakest].handle);
        free_v = weakest;
        active--;
    }
    last_played[sfx] = sound_clock;
    /* headroom: alone at full volume, three at once at about 60% each */
    volume = volume * master_volume / 100 * 4 / (4 + active);
    mm_sound_effect e = {
        .id = (mm_word)sfx,
        .rate = 1024,
        .handle = 0,
        .volume = (mm_byte)(volume > 255 ? 255 : volume),
        .panning = (mm_byte)(pan < 0 ? 0 : pan > 255 ? 255 : pan),
    };
    voices[free_v].handle = mmEffectEx(&e);
    voices[free_v].sfx = sfx;
    voices[free_v].end = sound_clock + sound_info[sfx].frames;
}

static void play(int sfx, int px, int py, int cam_x, int cam_y, int volume) {
    int dx = px - cam_x - SCREEN_W / 2, dy = py - cam_y - SCREEN_H / 2;
    int dist = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
    int fall = SCREEN_W * 3 / 2;
    if (dist >= fall) return;
    start_sound(sfx, volume * (fall - dist) / fall, 128 + dx / 2);
}

void fx_ui_sound(int which) {
    static const int ids[] = { SFX_PLACE, SFX_REMOVE, SFX_BUTTON };
    start_sound(ids[which], 255, 128);
}

static void spawn(int type, int x, int y, int delay) {
    for (int i = 0; i < MAX_FX; i++)
        if (effects[i].age == 0 && effects[i].delay == 0) {
            effects[i] = (Effect){ (int16_t)x, (int16_t)y, (uint8_t)type, 1, (uint8_t)delay };
            return;
        }
}

static void add_rubble(int x, int y, int size) {
    Rubble *r = &rubble[rubble_next];
    rubble_next = (rubble_next + 1) % MAX_RUBBLE;
    r->x = (int16_t)x;
    r->y = (int16_t)y;
    r->size = (uint8_t)(size > 3 ? 3 : size);
    r->until = frames + RUBBLE_TIME;
}

void fx_event(const WorldEvent *e, int cam_x, int cam_y) {
    int px = e->x / 16, py = e->y / 16;   /* sub -> pixels (16 px per tile) */
    switch (e->type) {
        case EV_SHOOT: {
            int sfx = e->arg == UNIT_TYPE_COUNT ? SFX_SHOOT_DUO : (e->arg == UNIT_ALPHA || e->arg == UNIT_BETA || e->arg == UNIT_GAMMA) ? SFX_SHOOT_ALPHA : SFX_SHOOT;
            play(sfx, px, py, cam_x, cam_y, 150);
            break;
        }
        case EV_HIT:
            spawn(FX_HIT, px, py, 0);
            break;
        case EV_UNIT_HIT:
            if (e->arg < MAX_UNITS) flash[e->arg] = HIT_TIME;
            break;
        case EV_UNIT_DIED:
            spawn(FX_EXPLOSION, px, py, 0);
            play(SFX_UNIT_EXPLODE, px, py, cam_x, cam_y, 255);
            break;
        case EV_EXPLOSION:
            spawn(FX_EXPLOSION, px, py, 0);
            play(SFX_CRAWLER_EXPLODE, px, py, cam_x, cam_y, 255);
            break;
        case EV_BLOCK_DESTROYED:
            spawn(FX_EXPLOSION, px, py, 0);
            add_rubble(px, py, e->arg);
            play(block_is_wall(e->arg2) ? SFX_WALL_EXPLODE : SFX_BLOCK_EXPLODE, px, py, cam_x, cam_y, 255);
            break;
        case EV_CORE_DESTROYED:
            for (int i = 0; i < 5; i++) spawn(FX_EXPLOSION, px + (i % 3 - 1) * 14, py + (i / 2 - 1) * 12, i * 8);
            add_rubble(px, py, 3);
            play(SFX_CORE_EXPLODE, px, py, cam_x, cam_y, 255);
            break;
        case EV_BEAM: {
            /* a new one, or the oldest */
            Beam *b = &beams[0];
            for (int i = 0; i < MAX_BEAMS; i++) {
                if (!beams[i].age) { b = &beams[i]; break; }
                if (beams[i].age > b->age) b = &beams[i];
            }
            *b = (Beam){ (int16_t)px, (int16_t)py, (int16_t)(e->x2 / 16), (int16_t)(e->y2 / 16),
                         (uint8_t)(e->arg < BEAM_KINDS ? e->arg : 0), 1 };
            break;
        }
        case EV_BUILT:   /* ConstructBlock: Sounds.place / breakSound when it is done */
            play(e->arg2 ? SFX_REMOVE : SFX_PLACE, px, py, cam_x, cam_y, 220);
            break;
        case EV_UNIT_CREATED:   /* a unit leaves its factory */
            spawn(FX_HIT, px, py, 0);
            break;
        case EV_HEAL:
            /* MendProjector: a flash on the mender (Fx.healWaveDynamic) */
            spawn(FX_HIT, px, py, 0);
            break;
        case EV_WAVE: {
            start_sound(SFX_WAVE, 255, 128);
            break;
        }
        default:
            break;
    }
}

void fx_tick(void) {
    frames++;
    for (int i = 0; i < MAX_UNITS; i++)
        if (flash[i]) flash[i]--;
    for (int i = 0; i < MAX_BEAMS; i++)
        if (beams[i].age && ++beams[i].age > gfx_beam_life[beams[i].kind]) beams[i].age = 0;
    for (int i = 0; i < MAX_FX; i++) {
        Effect *f = &effects[i];
        if (f->delay) { if (--f->delay == 0) f->age = 1; continue; }
        if (!f->age) continue;
        int life = f->type == FX_EXPLOSION ? EXPLOSION_TIME : HIT_FX_TIME;
        if (++f->age > life) f->age = 0;
    }
}

int fx_draw(int id, int max, int cam_x, int cam_y) {
    for (int i = 0; i < MAX_FX && id < max; i++) {
        Effect *f = &effects[i];
        if (!f->age) continue;
        int big = f->type == FX_EXPLOSION;
        int size = big ? 64 : 16;
        int life = big ? EXPLOSION_TIME : HIT_FX_TIME;
        int nframes = big ? SPR_FX_EXPLOSION_FRAMES : SPR_FX_HIT_FRAMES;
        int frame = (f->age - 1) * nframes / life;
        int sx = f->x - cam_x - size / 2, sy = f->y - cam_y - size / 2;
        if (sx <= -size || sy <= -size || sx >= SCREEN_W || sy >= SCREEN_H) continue;
        oamSet(&oamMain, id++, sx, sy, 1, 0, big ? SpriteSize_64x64 : SpriteSize_16x16,
               SpriteColorFormat_256Color, big ? vram_explosion[frame] : vram_hit[frame],
               -1, false, false, false, false, false);
    }
    for (int i = 0; i < MAX_BEAMS && id < max; i++) {
        Beam *b = &beams[i];
        if (!b->age) continue;
        int dx = b->x2 - b->x, dy = b->y2 - b->y;
        int len = isqrt((uint32_t)(dx * dx + dy * dy));
        if (len == 0) continue;
        int rot = gfx_rotation_index(trig_atan2(-dy, dx));
        int n = (len + 31) / 32;
        for (int k = 0; k < n && id < max; k++) {
            /* pieces spread evenly, overlapping a little */
            int cx = b->x + dx * (2 * k + 1) / (2 * n), cy = b->y + dy * (2 * k + 1) / (2 * n);
            int sx = cx - cam_x - 16, sy = cy - cam_y - 16;
            if (sx <= -32 || sy <= -32 || sx >= SCREEN_W || sy >= SCREEN_H) continue;
            oamSet(&oamMain, id++, sx, sy, 1, 0, SpriteSize_32x32, SpriteColorFormat_256Color,
                   vram_beam[b->kind], rot, false, false, false, false, false);
        }
    }
    return id;
}

int fx_unit_flash(int unit_index) {
    return unit_index < MAX_UNITS && flash[unit_index];
}

/* decal map: 64x32 hardware tiles, like the other backgrounds */
static inline int map_index(int hx, int hy) {
    hx &= 63; hy &= 31;
    return ((hx >> 5) << 10) + (hy << 5) + (hx & 31);
}

void fx_draw_decals(int cam_x, int cam_y) {
    int hx0 = cam_x / 8, hy0 = cam_y / 8;
    for (int hy = hy0; hy < hy0 + SCREEN_H / 8 + 1; hy++)
        for (int hx = hx0; hx < hx0 + SCREEN_W / 8 + 1; hx++) decals[map_index(hx, hy)] = 0;
    for (int i = 0; i < MAX_RUBBLE; i++) {
        Rubble *r = &rubble[i];
        if (!r->size || (int32_t)(r->until - frames) <= 0) { r->size = 0; continue; }
        /* rubble-1 is 32 px (bigger than its block), rubble-2 32, rubble-3 48 */
        int k = r->size == 3 ? 3 : 2;
        int base = r->size == 1 ? GFX_RUBBLE1 : r->size == 2 ? GFX_RUBBLE2 : GFX_RUBBLE3;
        int left = (r->x - 8 * k) / 8, top = (r->y - 8 * k) / 8;
        if (left + 2 * k < hx0 || top + 2 * k < hy0 || left > hx0 + SCREEN_W / 8 || top > hy0 + SCREEN_H / 8)
            continue;
        for (int py = 0; py < k; py++)
            for (int px = 0; px < k; px++) {
                u16 t = gfx_main_entry(base + py * k + px, 0);
                int hx = left + px * 2, hy = top + py * 2;
                decals[map_index(hx, hy)] = t;
                decals[map_index(hx + 1, hy)] = t + 1;
                decals[map_index(hx, hy + 1)] = t + 2;
                decals[map_index(hx + 1, hy + 1)] = t + 3;
            }
    }
}
