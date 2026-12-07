/*
 * Mindustry DSi - the music (see music.h).
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include <nds.h>
#include <filesystem.h>
#include <maxmod9.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "music.h"

#define RATE        16000
#define STREAM_LEN  4800              /* samples in maxmod's buffer: 0.3 s */
#define RING        32768             /* ADPCM read ahead: 4 s at 8 KB/s */
#define READ_BYTES  4096              /* read from the file at a time */
#define FADE_FRAMES 60                /* a track fades out in 1 s */
/* SoundControl: a game track now and then, silence between them */
#define GAP_MIN     (20 * 60)         /* frames */
#define GAP_RANDOM  (40 * 60)

static const char *const menu_track = "menu";
static const char *const game_tracks[] = { "game1", "game2", "game3", "game4", "game5",
                                           "game6", "game7", "game8", "game9" };
#define GAME_TRACKS ((int)(sizeof(game_tracks) / sizeof(game_tracks[0])))

static const int16_t ima_steps[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66,
    73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408,
    449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
    2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630,
    9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794,
    32767
};
static const int8_t ima_index[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };

/* The stream is filled by maxmod from its timer's interrupt (automatic
 * mode), so the music goes on while a frame takes long (the autosave of
 * each wave, a busy moment of the game): before, it was filled once a
 * frame and stuttered whenever a frame ran late. The interrupt only
 * decodes from memory; the file is read here, in the main loop, into a
 * ring 4 s ahead (reading the card from an interrupt could meet a save
 * half written). */
static int ready;                     /* NitroFS and the stream are up */
static volatile int volume = 70;      /* percent */
static FILE *file;                    /* the track playing, NULL: silence */
static const char *playing;           /* its name */
static int loop;                      /* start it again at its end */
static volatile uint32_t left;        /* samples still to play */
static volatile int active;           /* the interrupt decodes a track */
static int pred, step_index, high;    /* ADPCM decoder; high: next code is a high nibble */
static uint8_t code_byte;
static uint8_t ring[RING];
static volatile uint32_t ring_head, ring_tail;   /* bytes written, bytes taken */
static int file_done;                 /* the file is all in the ring */
static volatile int gain = 256;       /* fade, /256 */
static int fading;                    /* frames into a fade out, 0 none */
static const char *next_track;        /* what comes after the fade */
static int next_loop;
static int mode_shown = -1;
static int gap;                       /* frames of silence before the next game track */
static int last_game = -1;
static volatile int duck = 256;       /* music_duck, /256 */
static mm_stream stream;

/* the interrupt kept out while the decoder's state changes */
static u32 irq_off(void) {
    u32 ime = REG_IME;
    REG_IME = 0;
    return ime;
}
static void irq_on(u32 ime) { REG_IME = ime; }

static void stop(void) {
    u32 ime = irq_off();
    active = 0;
    left = 0;
    irq_on(ime);
    if (file) fclose(file);
    file = NULL;
    playing = NULL;
}

/* the ring topped up from the file */
static void fill(void) {
    if (!file || file_done) return;
    while (ring_head - ring_tail <= RING - READ_BYTES) {
        static uint8_t buf[READ_BYTES];
        int n = (int)fread(buf, 1, sizeof(buf), file);
        if (n <= 0) { file_done = 1; return; }
        uint32_t at = ring_head % RING;
        int first = n < (int)(RING - at) ? n : (int)(RING - at);
        memcpy(ring + at, buf, (size_t)first);
        memcpy(ring, buf + first, (size_t)(n - first));
        ring_head += (uint32_t)n;   /* after the bytes: the interrupt may read them now */
        if (n < READ_BYTES) { file_done = 1; return; }
    }
}

static void start(const char *name, int looped) {
    stop();
    char path[48];
    snprintf(path, sizeof(path), "nitro:/music/%s.ima", name);
    FILE *f = fopen(path, "rb");
    if (!f) return;
    uint8_t head[16];
    if (fread(head, 1, sizeof(head), f) != sizeof(head) || memcmp(head, "MDSM", 4)) {
        fclose(f);
        return;
    }
    file = f;
    playing = name;
    loop = looped;
    file_done = 0;
    u32 ime = irq_off();
    ring_head = ring_tail = 0;
    pred = step_index = high = 0;
    gain = 256;
    irq_on(ime);
    fill();
    ime = irq_off();
    left = (uint32_t)head[8] | (uint32_t)head[9] << 8 | (uint32_t)head[10] << 16 | (uint32_t)head[11] << 24;
    active = 1;
    irq_on(ime);
}

/* the next ADPCM code of the track; -1 at its end, -2 when the ring ran
 * dry (silence until the main loop reads more) */
static int next_code(void) {
    if (high) {
        high = 0;
        return code_byte >> 4;
    }
    if (ring_tail == ring_head) return file_done ? -1 : -2;
    code_byte = ring[ring_tail % RING];
    ring_tail++;
    high = 1;
    return code_byte & 15;
}

static mm_word on_stream(mm_word length, mm_addr dest, mm_stream_formats format) {
    (void)format;
    s16 *out = dest;
    int scale = gain * duck / 256 * volume / 100;   /* /256 */
    for (mm_word i = 0; i < length; i++) {
        int s = 0;
        if (active && left) {
            int code = next_code();
            if (code == -1) left = 0;
            else if (code >= 0) {
                int step = ima_steps[step_index], delta = step >> 3;
                if (code & 4) delta += step;
                if (code & 2) delta += step >> 1;
                if (code & 1) delta += step >> 2;
                pred += code & 8 ? -delta : delta;
                if (pred > 32767) pred = 32767;
                if (pred < -32768) pred = -32768;
                step_index += ima_index[code & 7];
                if (step_index < 0) step_index = 0;
                if (step_index > 88) step_index = 88;
                left--;
                s = pred * scale >> 8;
            }
        }
        out[i] = (s16)s;
    }
    return length;
}

void music_fill(void) {
    if (ready) fill();
}

int music_init(void) {
    if (!nitroFSInit(NULL)) return 0;
    FILE *f = fopen("nitro:/music/menu.ima", "rb");
    if (!f) return 0;
    fclose(f);
    memset(&stream, 0, sizeof(stream));
    stream.sampling_rate = RATE;
    stream.buffer_length = STREAM_LEN;
    stream.callback = on_stream;
    stream.format = MM_STREAM_16BIT_MONO;
    stream.timer = MM_TIMER0;
    stream.manual = false;   /* filled from the timer's interrupt */
    mmStreamOpen(&stream);
    ready = 1;
    return 1;
}

void music_set_volume(int percent) { volume = percent; }

void music_cut(void) {
    stop();
    fading = 0;
    next_track = NULL;
    gain = 256;
}

/* fade out what plays, then `name` (NULL: silence) */
static void change_to(const char *name, int looped) {
    if (!file) {
        if (name) start(name, looped);
        return;
    }
    next_track = name;
    next_loop = looped;
    if (!fading) fading = 1;
}

void music_duck(int g) { duck = g < 0 ? 0 : g > 256 ? 256 : g; }

void music_update(int mode) {
    if (!ready) return;
    if (mode != mode_shown) {
        mode_shown = mode;
        if (mode == MUSIC_MENU) {
            if (playing != menu_track) change_to(menu_track, 1);
        } else {
            change_to(NULL, 0);   /* a game starts quiet, a track comes in a while */
            gap = GAP_MIN / 2 + rand() % GAP_MIN;
        }
    }
    if (fading) {
        gain = 256 - 256 * fading / FADE_FRAMES;
        if (++fading > FADE_FRAMES) {
            fading = 0;
            stop();
            if (next_track) start(next_track, next_loop);
            next_track = NULL;
            gain = 256;
        }
    }
    /* the end of a track: the menu's again, or silence in a game */
    if (file && !left && !fading) {
        if (loop) start(playing, 1);
        else {
            stop();
            gap = GAP_MIN + rand() % GAP_RANDOM;
        }
    }
    if (mode == MUSIC_GAME && !file && !fading && gap > 0 && --gap == 0) {
        int t = rand() % GAME_TRACKS;
        if (t == last_game) t = (t + 1) % GAME_TRACKS;
        last_game = t;
        start(game_tracks[t], 0);
    }
    fill();
}
