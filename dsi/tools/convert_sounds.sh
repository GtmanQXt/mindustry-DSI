#!/bin/sh
# Mindustry DSi - convert the original sound effects (core/assets/sounds,
# https://github.com/Anuken/Mindustry, GPLv3) to short mono 16 kHz WAV files
# that maxmod's mmutil turns into the soundbank (see AUDIO in the Makefile).
#   sh dsi/tools/convert_sounds.sh        (needs ffmpeg)
# This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
set -e
here=$(dirname "$0")
src="$here/../../core/assets/sounds"
out="$here/../audio"
mkdir -p "$out"

# name in the soundbank   original file                       seconds
# Each one is kept whole up to where it goes silent (-50 dB), with a short
# fade over its last 50 ms, at 22050 Hz (16 kHz dulled them and cutting
# them early clipped their tails). Each is brought up to -1 dB at its
# loudest: the originals are quiet (the game turns them up), and the DS's
# speakers are small; fx.c keeps the sum of several from clipping.
while read name file secs; do
    fade="afade=t=out:st=$(echo "$secs" | awk '{print $1 - 0.05}'):d=0.05"
    peak=$(ffmpeg -nostdin -i "$src/$file" -t "$secs" -ac 1 -ar 22050 -af "$fade,volumedetect" -f null - 2>&1 |
           sed -n 's/.*max_volume: \(-*[0-9.]*\) dB.*/\1/p')
    gain=$(echo "$peak" | awk '{print -1 - $1}')
    ffmpeg -nostdin -loglevel error -y -i "$src/$file" -t "$secs" -ac 1 -ar 22050 \
        -af "$fade,volume=${gain}dB" -acodec pcm_s16le "$out/$name.wav"
done <<LIST
shoot_duo       shoot/shootDuo.ogg               0.37
shoot           shoot/shoot.ogg                  0.25
shoot_alpha     shoot/shootAlpha.ogg             0.25
unit_explode    explosions/unitExplode1.ogg      0.9
crawler_explode explosions/explosionCrawler.ogg  1.3
block_explode   explosions/blockExplode1.ogg     1.0
wall_explode    explosions/blockExplodeWall.ogg  1.0
core_explode    explosions/explosionCore.ogg     3.9
place           block/blockPlace1.ogg            0.45
remove          block/blockBreak1.ogg            0.75
wave            ui/waveSpawn.ogg                 2.0
button          ui/uiButton.ogg                  0.47
LIST
ls -l "$out"
