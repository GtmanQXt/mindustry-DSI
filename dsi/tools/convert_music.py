#!/usr/bin/env python3
"""
Mindustry DSi - convert the original music (core/assets/music,
https://github.com/Anuken/Mindustry, GPLv3) for the DS.

Each track is decoded with ffmpeg to mono 16 kHz, its loudness evened out
(loudnorm), and stored as 4-bit IMA ADPCM (a quarter of 16-bit PCM) in

    dsi/nitrofiles/music/<name>.ima

which the ROM carries in its NitroFS and source/nds/music.c streams from
there. File: "MDSM", sample rate, sample count (little-endian u32 each),
4 reserved bytes, then the ADPCM codes, low nibble first, from predictor 0
and step index 0.

Usage (from the repository root, needs ffmpeg):
    python3 dsi/tools/convert_music.py

This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
"""
import array
import os
import struct
import subprocess

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
SRC = os.path.join(ROOT, "core", "assets", "music")
OUT = os.path.join(ROOT, "dsi", "nitrofiles", "music")
RATE = 16000
# the menu's and the game's (SoundControl.ambientMusic); the boss waves',
# the launch's, the editor's and the others are not used here
TRACKS = ["menu", "game1", "game2", "game3", "game4", "game5", "game6", "game7", "game8", "game9"]

STEPS = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66,
         73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408,
         449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
         2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630,
         9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794,
         32767]
INDEX = [-1, -1, -1, -1, 2, 4, 6, 8]


def encode(samples):
    out = bytearray((len(samples) + 1) // 2)
    pred, index = 0, 0
    steps, idx_tab = STEPS, INDEX
    for i, s in enumerate(samples):
        step = steps[index]
        diff = s - pred
        code = 0
        if diff < 0:
            code = 8
            diff = -diff
        delta = step >> 3
        if diff >= step:
            code |= 4
            diff -= step
            delta += step
        step >>= 1
        if diff >= step:
            code |= 2
            diff -= step
            delta += step
        step >>= 1
        if diff >= step:
            code |= 1
            delta += step
        pred = pred - delta if code & 8 else pred + delta
        if pred > 32767:
            pred = 32767
        elif pred < -32768:
            pred = -32768
        index += idx_tab[code & 7]
        if index < 0:
            index = 0
        elif index > 88:
            index = 88
        if i & 1:
            out[i >> 1] |= code << 4
        else:
            out[i >> 1] = code
    return out


def main():
    os.makedirs(OUT, exist_ok=True)
    for name in TRACKS:
        pcm = subprocess.run(["ffmpeg", "-nostdin", "-loglevel", "error", "-i", os.path.join(SRC, name + ".ogg"),
                              "-ac", "1", "-ar", str(RATE), "-af", "loudnorm=I=-14:TP=-1.5:LRA=11",
                              "-f", "s16le", "-acodec", "pcm_s16le", "-"],
                             check=True, stdout=subprocess.PIPE).stdout
        samples = array.array("h")
        samples.frombytes(pcm)
        data = encode(samples)
        with open(os.path.join(OUT, name + ".ima"), "wb") as f:
            f.write(b"MDSM" + struct.pack("<III", RATE, len(samples), 0))
            f.write(data)
        print("%-8s %6.1f s  %7d bytes" % (name, len(samples) / RATE, len(data) + 16))


if __name__ == "__main__":
    main()
