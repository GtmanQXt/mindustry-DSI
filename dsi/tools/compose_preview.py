# Mindustry DSi - joins tests/preview_top.ppm and preview_bottom.ppm (plus its text)
# into docs/preview_screens.png: python3 tools/compose_preview.py tests docs/preview_screens.png
import sys
from PIL import Image, ImageDraw, ImageFont
d = sys.argv[1]; out = sys.argv[2]
S = 2
top = Image.open(d + '/preview_top.ppm').resize((256*S, 192*S), Image.NEAREST)
bot = Image.open(d + '/preview_bottom.ppm').resize((256*S, 192*S), Image.NEAREST)
font = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf', 13)
dr = ImageDraw.Draw(bot)
for ln in open(d + '/preview_bottom.txt'):
    r, c, t = ln.rstrip('\n').split(' ', 2)
    dr.text((int(c)*8*S, int(r)*8*S + 1), t, font=font, fill=(255, 255, 255))
gap = 24
img = Image.new('RGB', (256*S, 384*S + gap), (20, 20, 20))
img.paste(top, (0, 0)); img.paste(bot, (0, 192*S + gap))
img.save(out)
