# Mindustry DSi - joins tests/preview_top.ppm and preview_bottom.ppm (plus its
# text, drawn with the same 8x8 cells of the game's font as the ROM) into
# docs/preview_screens.png:
#     python3 tools/compose_preview.py tests docs/preview_screens.png [top bottom]
# (top / bottom: other preview names, e.g. preview_title_top preview_title_bottom)
# This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
import os
import sys

from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import convert_font  # noqa: E402

d, out = sys.argv[1], sys.argv[2]
top_name = sys.argv[3] if len(sys.argv) > 3 else "preview_top"
bottom_name = sys.argv[4] if len(sys.argv) > 4 else "preview_bottom"
S = 2
font = convert_font.load_font()
pal = []
for v in convert_font.palette():
    pal.append(((v & 31) << 3, ((v >> 5) & 31) << 3, ((v >> 10) & 31) << 3))

top = Image.open(os.path.join(d, top_name + ".ppm")).convert("RGB")
bot = Image.open(os.path.join(d, bottom_name + ".ppm")).convert("RGB")
cache = {}
with open(os.path.join(d, bottom_name + ".txt")) as f:
    for ln in f:
        r, c, t = ln.rstrip("\n").split(" ", 2)
        for i, ch in enumerate(t):
            if ch not in cache:
                cache[ch] = convert_font.glyph_levels(font, ch)
            g = cache[ch]
            x0, y0 = (int(c) + i) * 8, int(r) * 8
            if x0 >= 256:
                break
            for y in range(8):
                for x in range(8):
                    if g[y][x]:
                        bot.putpixel((x0 + x, y0 + y), pal[g[y][x]])

gap = 12
img = Image.new("RGB", (256, 384 + gap), (20, 20, 20))
img.paste(top, (0, 0))
img.paste(bot, (0, 192 + gap))
img.resize((img.width * S, img.height * S), Image.NEAREST).save(out)
