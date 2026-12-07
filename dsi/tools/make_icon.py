#!/usr/bin/env python3
"""Makes icon.bmp, the game's icon in the DS menu (the ROM banner), from
icon_source.png: 32x32 pixels in 16 colours, the first of them unused
(the banner's colour 0 is transparent).

Usage: python3 dsi/tools/make_icon.py
This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
"""
import os

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "..", "icon_source.png")
OUT = os.path.join(HERE, "..", "icon.bmp")

img = Image.open(SRC).convert("RGB").resize((32, 32), Image.LANCZOS)
# 15 colours for the picture, then shifted up one: index 0 stays free
q = img.quantize(colors=15, method=Image.MEDIANCUT, dither=Image.NONE)
pal = q.getpalette()[:15 * 3]
out = Image.new("P", (32, 32))
out.putpalette([255, 0, 255] + pal + [0, 0, 0] * (256 - 16))
out.putdata([p + 1 for p in q.tobytes()])
out.save(OUT)
print("icon.bmp: 32x32,", len(set(out.tobytes())), "colores")
