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

# name in the soundbank   original file                       max seconds
# each one is brought up to -1 dB at its loudest: the originals are quiet
# (the game turns them up), and the DS's speakers are small
while read name file secs; do
    fade="afade=t=out:st=$(echo "$secs" | awk '{print $1 * 0.8}'):d=$(echo "$secs" | awk '{print $1 * 0.2}')"
    peak=$(ffmpeg -nostdin -i "$src/$file" -t "$secs" -ac 1 -ar 16000 -af "$fade,volumedetect" -f null - 2>&1 |
           sed -n 's/.*max_volume: \(-*[0-9.]*\) dB.*/\1/p')
    gain=$(echo "$peak" | awk '{print -1 - $1}')
    ffmpeg -nostdin -loglevel error -y -i "$src/$file" -t "$secs" -ac 1 -ar 16000 \
        -af "$fade,volume=${gain}dB" -acodec pcm_s16le "$out/$name.wav"
done <<LIST
shoot_duo       shoot/shootDuo.ogg               0.4
shoot           shoot/shoot.ogg                  0.4
shoot_alpha     shoot/shootAlpha.ogg             0.4
unit_explode    explosions/unitExplode1.ogg      1.0
crawler_explode explosions/explosionCrawler.ogg  1.0
block_explode   explosions/blockExplode1.ogg     1.0
wall_explode    explosions/blockExplodeWall.ogg  1.0
core_explode    explosions/explosionCore.ogg     2.5
place           block/blockPlace1.ogg            0.5
remove          block/blockBreak1.ogg            0.5
wave            ui/waveSpawn.ogg                 2.5
button          ui/uiButton.ogg                  0.3
LIST
ls -l "$out"
