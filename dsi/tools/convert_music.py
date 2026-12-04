#!/usr/bin/env python3
"""Mindustry DSi - convert the original music (core/assets/music,
https://github.com/Anuken/Mindustry, GPLv3) to mono 16 kHz IMA ADPCM files in
nitrofs/music, which go inside the ROM (about 0.5 MB per minute).
    python3 dsi/tools/convert_music.py        (needs ffmpeg)
This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
"""
import array
import pathlib
import struct
import subprocess
import sys

RATE = 16000
# keep in step with TrackId (source/core/jukebox.h) and source/nds/music.c
TRACKS = ["menu", "game1", "game3", "game6", "game2", "game5"]
STEPS = [
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66,
    73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408,
    449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
    2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630,
    9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794,
    32767,
]
INDEX_STEP = [-1, -1, -1, -1, 2, 4, 6, 8]


def encode(samples):
    """4 bit codes, two per byte, low nibble first (see source/core/adpcm.c)."""
    out = bytearray((len(samples) + 1) // 2)
    predictor = index = 0
    for n, sample in enumerate(samples):
        step = STEPS[index]
        diff = sample - predictor
        code = 0
        if diff < 0:
            code, diff = 8, -diff
        delta = step >> 3
        for bit, part in ((4, step), (2, step >> 1), (1, step >> 2)):
            if diff >= part:
                code |= bit
                diff -= part
                delta += part
        predictor += -delta if code & 8 else delta
        predictor = max(-32768, min(32767, predictor))
        index = max(0, min(88, index + INDEX_STEP[code & 7]))
        out[n // 2] |= code << (4 * (n & 1))
    return out


def main():
    here = pathlib.Path(__file__).resolve().parent
    source = here.parent.parent / "core" / "assets" / "music"
    target = here.parent / "nitrofs" / "music"
    target.mkdir(parents=True, exist_ok=True)
    for name in TRACKS:
        raw = subprocess.run(
            ["ffmpeg", "-nostdin", "-loglevel", "error", "-i", str(source / f"{name}.ogg"),
             "-ac", "1", "-ar", str(RATE), "-f", "s16le", "-"],
            check=True, capture_output=True).stdout
        samples = array.array("h", raw)
        if sys.byteorder == "big":
            samples.byteswap()
        data = b"MDM1" + struct.pack("<I", len(samples)) + encode(samples)
        (target / f"{name}.mdm").write_bytes(data)
        print(f"{name}: {len(samples) / RATE:.0f} s, {len(data) / 1e6:.2f} MB")


if __name__ == "__main__":
    main()
