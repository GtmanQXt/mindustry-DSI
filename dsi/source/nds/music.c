/*
 * Mindustry DSi - music streaming (see music.h).
 *
 * A track file (tools/convert_music.py) is "MDM1", the number of samples
 * (32 bit little endian) and IMA ADPCM codes, low nibble first; mono 16 kHz.
 * The stream is filled by hand from the main loop, so the card is never read
 * inside an interrupt.
 *
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
#include <nds.h>
#include <filesystem.h>
#include <maxmod9.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "music.h"
#include "adpcm.h"

#define RATE 16000
#define STREAM_SAMPLES 4096      /* about a quarter of a second */

static const char *const files[TRACK_COUNT] = { "menu", "game1", "game3", "game6", "game2", "game5" };

static Jukebox jukebox;
static int available, volume = 100, gain;   /* gain: 0..256 */
static FILE *file;
static int streaming, finished, looping, started;
static uint32_t samples, position;
static Adpcm decoder;
static unsigned char buffer[1024];
static int buffered, used;
static int high_nibble;

static void rewind_track(void) {
    fseek(file, 8, SEEK_SET);
    decoder = (Adpcm){ 0, 0 };
    position = 0;
    buffered = used = 0;
    high_nibble = 0;
}

static int next_sample(int16_t *out) {
    if (finished) return 0;
    if (position >= samples) {
        if (!looping) return 0;
        rewind_track();
    }
    if (used >= buffered) {
        buffered = (int)fread(buffer, 1, sizeof(buffer), file);
        used = 0;
        if (buffered <= 0) return 0;
    }
    unsigned code = high_nibble ? buffer[used] >> 4 : buffer[used] & 15;
    used += high_nibble;
    high_nibble ^= 1;
    position++;
    *out = adpcm_decode(&decoder, code);
    return 1;
}

static mm_word fill(mm_word length, mm_addr dest, mm_stream_formats format) {
    (void)format;
    int16_t *out = dest;
    for (mm_word i = 0; i < length; i++) {
        int16_t s = 0;
        if (!next_sample(&s)) finished = 1;
        out[i] = (int16_t)(s * gain / 256);
    }
    return length;
}

static void close_track(void) {
    if (streaming) mmStreamClose();
    streaming = 0;
    if (file) fclose(file);
    file = NULL;
}

static void open_track(int track) {
    char path[40];
    unsigned char head[8];
    close_track();
    finished = 0;
    snprintf(path, sizeof(path), "nitro:/music/%s.mdm", files[track]);
    file = fopen(path, "rb");
    if (!file || fread(head, 1, 8, file) != 8 || memcmp(head, "MDM1", 4)) {
        close_track();
        finished = 1;
        return;
    }
    samples = head[4] | head[5] << 8 | head[6] << 16 | (uint32_t)head[7] << 24;
    looping = track == TRACK_MENU;
    rewind_track();

    mm_stream stream = {
        .sampling_rate = RATE,
        .buffer_length = STREAM_SAMPLES,
        .callback = fill,
        .format = MM_STREAM_16BIT_MONO,
        .timer = MM_TIMER0,
        .manual = true,
    };
    mmStreamOpen(&stream);
    streaming = 1;
}

int music_init(unsigned seed) {
    char cwd[256];
    int have_cwd = getcwd(cwd, sizeof(cwd)) != NULL;
    available = nitroFSInit(NULL);
    if (have_cwd) chdir(cwd);   /* saves stay next to the ROM */
    jukebox_init(&jukebox, seed);
    return available;
}

void music_set_volume(int percent) { volume = percent; }

void music_reset(int wave) { jukebox_reset(&jukebox, wave); }

void music_update(int in_menu, int wave, int enemies, int core_health) {
    if (!available) return;
    JukeboxInput in = {
        .in_menu = in_menu, .enabled = volume > 0, .finished = finished,
        .wave = wave, .enemies = enemies, .core_health = core_health,
    };
    finished = 0;
    jukebox_update(&jukebox, &in);
    gain = 256 * volume / 100 * jukebox.fade / JUKEBOX_FADE;

    if (jukebox.track == TRACK_NONE) {
        close_track();
        started = jukebox.started;
    } else if (jukebox.started != started) {
        started = jukebox.started;
        open_track(jukebox.track);
    }
    if (streaming) mmStreamUpdate();
}
