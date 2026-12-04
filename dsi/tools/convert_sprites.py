#!/usr/bin/env python3
"""
Mindustry DSi - convert the original Mindustry sprites to DS tile data.

Reads the PNGs from core/assets-raw/sprites (art from the original Mindustry
project, https://github.com/Anuken/Mindustry, GPLv3), composes them the way
the game draws them, scales them from 32 px per tile to the DS's 16 px per
tile, builds one shared 256-colour palette and writes:

    dsi/source/nds/sprites.c
    dsi/source/nds/sprites.h

Usage (from the repository root, needs Pillow):
    python3 dsi/tools/convert_sprites.py

This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
"""
import math
import os
import sys

from PIL import Image

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
SPRITES = os.path.join(ROOT, "core", "assets-raw", "sprites")
OUT_DIR = os.path.join(ROOT, "dsi", "source", "nds")

# Must match the enums in dsi/source/core/content.h
FLOORS = ["stone", "sand-floor", "darksand"]          # FloorId
ORES = [None, "ore-copper", "ore-lead", "ore-coal"]   # OreId
ITEMS = ["copper", "lead", "sand", "coal", "graphite", "silicon"]  # ItemId 1..6
MINABLE = 4                                           # the first 4 items can be mined
ITEM_COLORS = {"copper": "d99d73", "lead": "8c7fa9", "sand": "f7cba4",
               "coal": "272727", "graphite": "b2c6d2", "silicon": "53565c"}  # Items.java
# Conveyor pieces (Autotiler): (sprite index, mirrored across the belt)
CONVEYOR_SHAPES = [(0, False), (1, False), (1, True), (2, False), (2, True), (3, False), (4, False)]
TEAM_SHARDED = "ffd37f"                               # Team.java
FLOOR_VARIANTS = 3
CONVEYOR_FRAMES = 4
DRILL_FRAMES = 8                                      # rotator: 8 steps over 90 degrees

# Team colours (Team.java): unit sprites are drawn with the sharded colours
# baked in; enemy (crux) units get them swapped.
CRUX_SWAP = {(0xff, 0xa6, 0x65): (0xf2, 0x55, 0x55), (0xd0, 0x6b, 0x53): (0xa0, 0x45, 0x53)}
# Bullet colours (Pal.java): (front, back)
BULLETS = [("eac1a8", "d39169"),   # copperAmmoFront / Back
           ("dae1ee", "7d89d8"),   # graphiteAmmoFront / Back
           ("fff8e8", "f9c27a"),   # bulletYellow / bulletYellowBack (default): dagger
           ("fff8e8", "f9c27a"),   # flare (same look)
           ("999ba0", "707594")]   # siliconAmmoFront / Back (duo + silicon)
BULLET_SIZES = [(7, 9), (9, 12), (7, 9), (7, 9), (7, 9)]   # width, height in world units (Blocks.duo, UnitTypes)
# after the bolt: scatter's lead flak (default colours), hail's graphite and
# silicon shells (graphiteAmmo / siliconAmmo)
SHELLS = [("fff8e8", "f9c27a"), ("dae1ee", "7d89d8"), ("999ba0", "707594")]
SHELL_SIZES = [(6, 8), (11, 11), (11, 11)]
# the alpha's LaserBoltBulletType is drawn separately (see build_combat)
BOLT_COLOR = "ffd27e"   # Pal.yellowBoltFront
TEAM_CRUX = "f25555"
UNIT_PX = 32       # sprite canvas for units / turret heads (rotated by the DS hardware)
BULLET_PX = 16

# Reserved palette entries used by code-drawn graphics (cursor).
RESERVED = [
    (0, 0, 0),          # 0 transparent
    (124, 242, 124),    # 1 cursor ok
    (255, 85, 85),      # 2 cursor bad
    (255, 255, 255),    # 3 white
]
MAX_COLORS = 256 - len(RESERVED)


def load(path):
    full = os.path.join(SPRITES, path + ".png")
    if not os.path.exists(full):
        sys.exit("falta el sprite: " + full)
    return Image.open(full).convert("RGBA")


def find(name):
    for dirpath, _, files in os.walk(SPRITES):
        if name + ".png" in files:
            return os.path.relpath(os.path.join(dirpath, name), SPRITES)
    sys.exit("no se encontro el sprite " + name)


def hex_rgb(h):
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))


def tint(img, color):
    """Multiply RGB by a colour, like Draw.color() in the original."""
    r, g, b = hex_rgb(color)
    px = img.load()
    out = img.copy()
    po = out.load()
    for y in range(img.size[1]):
        for x in range(img.size[0]):
            pr, pg, pb, pa = px[x, y]
            po[x, y] = (pr * r // 255, pg * g // 255, pb * b // 255, pa)
    return out


def over(base, top):
    out = base.copy()
    out.alpha_composite(top)
    return out


def half(img):
    """32 px per tile -> 16 px per tile."""
    return img.resize((img.size[0] // 2, img.size[1] // 2), Image.BOX)


def split16(img):
    """Split an image into 16x16 pieces, row by row."""
    parts = []
    for ty in range(img.size[1] // 16):
        for tx in range(img.size[0] // 16):
            parts.append(img.crop((tx * 16, ty * 16, tx * 16 + 16, ty * 16 + 16)))
    return parts


# --------------------------------------------------------------------------
# Compose every picture (RGBA, 16x16 or 8x8)
# --------------------------------------------------------------------------

def build_images():
    imgs = {}

    floors = []
    for f in FLOORS:
        per_variant = []
        for v in range(1, FLOOR_VARIANTS + 1):
            base = load(find(f"{f}{v}"))
            per_ore = []
            for o in ORES:
                img = base if o is None else over(base, load(find(f"{o}{v}")))
                per_ore.append(half(img))
            per_variant.append(per_ore)
        floors.append(per_variant)
    imgs["floor"] = floors

    imgs["rock"] = [half(load(find(f"stone-wall{v}"))) for v in (1, 2)]

    conv = []
    for fr in range(CONVEYOR_FRAMES):
        shapes = []
        for idx, mirror in CONVEYOR_SHAPES:
            base = half(load(find(f"conveyor-{idx}-{fr}")))
            if mirror:  # y scale -1 in the original, before rotating
                base = base.transpose(Image.FLIP_TOP_BOTTOM)
            # rotation 0 = right; each step is 90 degrees counter-clockwise
            shapes.append([base.rotate(90 * r) for r in range(4)])
        conv.append(shapes)
    imgs["conveyor"] = conv

    imgs["router"] = half(load(find("router")))
    imgs["junction"] = half(load(find("junction")))
    # Sorter.draw(): the configured item's colour fills the tile under the
    # sorter sprite; with no item the "cross" sprite is shown instead.
    sorter = load(find("sorter"))
    sorters = [half(over(load(find("cross")), sorter))]
    for item in ITEMS:
        fill = Image.new("RGBA", sorter.size, hex_rgb(ITEM_COLORS[item]) + (255,))
        sorters.append(half(over(fill, sorter)))
    imgs["sorter"] = sorters
    imgs["press"] = split16(half(load(find("graphite-press"))))
    imgs["wall_copper"] = half(load(find("copper-wall")))
    imgs["wall_copper_large"] = split16(half(load(find("copper-wall-large"))))

    # ItemBridge.draw(): the base, plus the end piece turned towards the
    # link (rotation 0 = right). Index 0 = unlinked, 1 + dir = end towards dir.
    bridge = load(find("bridge-conveyor"))
    end = load(find("bridge-conveyor-end"))
    imgs["bridge"] = [half(bridge)] + [half(over(bridge, end.rotate(90 * d))) for d in range(4)]
    seg = load(find("bridge-conveyor-bridge"))   # horizontal piece between two bridges
    imgs["bridge_seg"] = [half(seg), half(seg.rotate(90))]
    imgs["overflow"] = half(load(find("overflow-gate")))
    imgs["underflow"] = half(load(find("underflow-gate")))
    imgs["power_node"] = half(load(find("power-node")))
    # GenericCrafter / ConsumeGenerator: the "-top" glow shows while working
    smelter = load(find("silicon-smelter"))
    imgs["smelter"] = [split16(half(smelter)), split16(half(over(smelter, load(find("silicon-smelter-top")))))]
    gen = load(find("combustion-generator"))
    imgs["generator"] = [half(gen), half(over(gen, load(find("combustion-generator-top"))))]

    drill_base = load(find("mechanical-drill"))
    rotator = load(find("mechanical-drill-rotator"))
    top = load(find("mechanical-drill-top"))
    item_region = load(find("drill-item-2"))
    drills = []
    for item in ITEMS[:MINABLE]:
        frames = []
        for fr in range(DRILL_FRAMES):
            angle = fr * 90.0 / DRILL_FRAMES
            img = over(drill_base, rotator.rotate(angle, Image.BICUBIC))
            img = over(img, top)
            img = over(img, tint(item_region, ITEM_COLORS[item]))
            frames.append(split16(half(img)))
        drills.append(frames)
    imgs["drill"] = drills

    core = over(load(find("core-shard")), tint(load(find("core-shard-team")), TEAM_SHARDED))
    imgs["core"] = split16(half(core))

    imgs["items"] = [load(find(f"item-{i}")).resize((8, 8), Image.BOX) for i in ITEMS]
    build_combat(imgs)
    build_effects(imgs)
    return imgs


def recolor(img, mapping):
    out = img.copy()
    px = out.load()
    for y in range(out.size[1]):
        for x in range(out.size[0]):
            r, g, b, a = px[x, y]
            if (r, g, b) in mapping:
                px[x, y] = mapping[(r, g, b)] + (a,)
    return out


def centered(img, size):
    """Paste an image in the middle of a transparent size x size canvas."""
    canvas = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    canvas.alpha_composite(img, ((size - img.size[0]) // 2, (size - img.size[1]) // 2))
    return canvas


def offset(img, dx, dy, size):
    canvas = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    canvas.alpha_composite(img, ((size - img.size[0]) // 2 + dx, (size - img.size[1]) // 2 + dy))
    return canvas


def build_combat(imgs):
    imgs["duo_base"] = half(load(find("block-1")))
    # Duo head: barrels under the head (DrawTurret parts with under = true)
    head = over(over(load(find("duo-barrel-l")), load(find("duo-barrel-r"))), load(find("duo")))
    imgs["duo_head"] = centered(half(head), UNIT_PX)
    # Scatter (2x2): block-2 base, the head with its "-mid" part on top
    # (RegionPart, under = false); Hail: block-1 and its head
    imgs["scatter_base"] = split16(half(load(find("block-2"))))
    imgs["scatter_head"] = centered(half(over(load(find("scatter")), load(find("scatter-mid")))), UNIT_PX)
    imgs["hail_base"] = half(load(find("block-1")))
    imgs["hail_head"] = centered(half(load(find("hail"))), UNIT_PX)
    imgs["spawn"] = half(load(find("spawn")))

    # Dagger (MechUnit) at rest: both legs, base, weapons (top = false, so
    # under the body) mirrored at x = +-4, y = 2 world units, then the body.
    # 4 px per world unit in the original sprites; units face up.
    leg = load(find("dagger-leg"))
    size = leg.size[0]
    img = over(leg, leg.transpose(Image.FLIP_LEFT_RIGHT))
    img = over(img, load(find("dagger-base")))
    weapon = load(find("large-weapon"))
    img = over(img, offset(weapon, 16, -8, size))
    img = over(img, offset(weapon.transpose(Image.FLIP_LEFT_RIGHT), -16, -8, size))
    img = over(img, load(find("dagger")))
    imgs["dagger"] = centered(half(recolor(img, CRUX_SWAP)), UNIT_PX)

    # Crawler (MechUnit, SuicideAI): legs, base, body, then the team-coloured
    # cell (UnitType.drawCell, full health = team colour).
    leg = load(find("crawler-leg"))
    img = over(leg, leg.transpose(Image.FLIP_LEFT_RIGHT))
    img = over(img, load(find("crawler-base")))
    img = over(img, load(find("crawler")))
    img = over(img, tint(load(find("crawler-cell")), TEAM_CRUX))
    imgs["crawler"] = centered(half(recolor(img, CRUX_SWAP)), UNIT_PX)

    # Flare: a single sprite (its weapon has no region).
    imgs["flare"] = centered(half(recolor(load(find("flare")), CRUX_SWAP)), UNIT_PX)

    # Alpha (the player's ship): small-basic-weapon mirrored at x = +-2.75,
    # y = 1 (top = false: under the body), body, then the cell in the
    # sharded team colour.
    size = 48
    weapon = load(find("small-basic-weapon"))
    img = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    img = over(img, offset(weapon, 11, -4, size))
    img = over(img, offset(weapon.transpose(Image.FLIP_LEFT_RIGHT), -11, -4, size))
    img = over(img, centered(load(find("alpha")), size))
    img = over(img, centered(tint(load(find("alpha-cell")), TEAM_SHARDED), size))
    imgs["alpha"] = centered(half(img), UNIT_PX)

    # BasicBulletType.draw(): back region tinted backColor, then front tinted
    # frontColor, both stretched to width x height (here 1.3 px per unit).
    back, front = load(find("bullet-back")), load(find("bullet"))
    bullets = []
    for (fc, bc), (wu, hu) in zip(BULLETS, BULLET_SIZES):
        w, h = round(wu * 1.3), round(hu * 1.3)
        b = over(tint(back, bc), tint(front, fc)).resize((w, h), Image.BOX)
        bullets.append(centered(b, BULLET_PX))
    # LaserBoltBulletType.draw(): a yellow line (width 1.5, length 4.5) with
    # a white core half as long; drawn a bit larger so it reads on the DS.
    bolt = Image.new("RGBA", (BULLET_PX, BULLET_PX), (0, 0, 0, 0))
    bp = bolt.load()
    c = BULLET_PX // 2
    for y in range(c - 5, c + 5):
        for x in range(c - 1, c + 2):
            core = abs(x - c + 0.5) < 1 and c - 3 <= y < c + 3
            bp[x, y] = (255, 255, 255, 255) if core else hex_rgb(BOLT_COLOR) + (255,)
    bullets.append(bolt)
    # flak and artillery shells use the "shell" sprites (BulletType sprite)
    sback, sfront = load(find("shell-back")), load(find("shell"))
    for (fc, bc), (wu, hu) in zip(SHELLS, SHELL_SIZES):
        w, h = round(wu * 1.3), round(hu * 1.3)
        b = over(tint(sback, bc), tint(sfront, fc)).resize((w, h), Image.BOX)
        bullets.append(centered(b, BULLET_PX))
    imgs["bullets"] = bullets


def flatten(obj):
    if isinstance(obj, Image.Image):
        return [obj]
    out = []
    for o in obj:
        out += flatten(o)
    return out


# --------------------------------------------------------------------------
# Palette and conversion
# --------------------------------------------------------------------------

def build_palette(images):
    colors = []
    for im in images:
        raw = im.tobytes()
        for i in range(0, len(raw), 4):
            if raw[i + 3] >= 128:
                colors.append((raw[i], raw[i + 1], raw[i + 2]))
    unique = sorted(set(colors))
    if len(unique) <= MAX_COLORS:
        pal = unique
    else:
        strip = Image.new("RGB", (len(colors), 1))
        strip.putdata(colors)
        q = strip.quantize(colors=MAX_COLORS, method=Image.Quantize.MEDIANCUT)
        raw = q.getpalette()[:MAX_COLORS * 3]
        pal = sorted(set(tuple(raw[i:i + 3]) for i in range(0, len(raw), 3)))
    return RESERVED + pal, len(unique)


def nearest(pal, cache, rgb):
    if rgb in cache:
        return cache[rgb]
    r, g, b = rgb
    best, bi = None, 0
    for i in range(len(RESERVED), len(pal)):
        pr, pg, pb = pal[i]
        d = (pr - r) ** 2 * 3 + (pg - g) ** 2 * 4 + (pb - b) ** 2 * 2
        if best is None or d < best:
            best, bi = d, i
    cache[rgb] = bi
    return bi


def to_indices(im, pal, cache):
    w, h = im.size
    px = im.load()
    out = []
    # 8x8 hardware tiles: TL, TR, BL, BR for 16x16; a single tile for 8x8
    for ty in range(0, h, 8):
        for tx in range(0, w, 8):
            for y in range(8):
                for x in range(8):
                    r, g, b, a = px[tx + x, ty + y]
                    out.append(0 if a < 128 else nearest(pal, cache, (r, g, b)))
    return out


def bgr15(rgb):
    r, g, b = rgb
    return (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10)


# --------------------------------------------------------------------------
# C output
# --------------------------------------------------------------------------

HEADER = """/*
 * GENERATED by dsi/tools/convert_sprites.py - do not edit by hand.
 *
 * Pixel data converted from the original Mindustry sprites
 * (core/assets-raw/sprites, https://github.com/Anuken/Mindustry, GPLv3).
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
"""


def c_init(dims, data, indent=1):
    """Nested brace initializer, so compilers do not warn about flat data."""
    pad = "    " * indent
    if len(dims) == 1:
        rows = [",".join(str(v) for v in data[i:i + 32]) for i in range(0, len(data), 32)]
        return "{\n" + ",\n".join(pad + r for r in rows) + "\n" + "    " * (indent - 1) + "}"
    step = len(data) // dims[0]
    inner = [c_init(dims[1:], data[i:i + step], indent + 1) for i in range(0, len(data), step)]
    return "{\n" + ",\n".join(pad + x for x in inner) + "\n" + "    " * (indent - 1) + "}"


def c_array(name, dims, data):
    d = "".join(f"[{x}]" for x in dims)
    # aligned so the DS can DMA animation frames straight into VRAM
    return f"const uint8_t {name}{d} __attribute__((aligned(4))) = " + c_init(dims, data) + ";\n\n"


# --------------------------------------------------------------------------
# Effects (Fx.java draws them with code; here they are pre-drawn frames)
# --------------------------------------------------------------------------

FX_SCALE = 1.5          # pixels per world unit for effects (sprites are 64 px max)
FX_EXPLOSION_FRAMES = 8
FX_HIT_FRAMES = 4


def lerp_color(stops, t):
    """Color.lerp over several colours, like color(a, b, c, e.fin())."""
    cols = [hex_rgb(c) for c in stops]
    t = max(0.0, min(1.0, t)) * (len(cols) - 1)
    i = min(int(t), len(cols) - 2)
    f = t - i
    return tuple(round(cols[i][k] + (cols[i + 1][k] - cols[i][k]) * f) for k in range(3))


def rand_vectors(seed, n, length):
    """Angles.randLenVectors(): n points at random angles and random
    fractions of `length` (deterministic for a seed)."""
    import random
    r = random.Random(seed)
    out = []
    for _ in range(n):
        ang = r.uniform(0, 2 * math.pi)
        ln = r.uniform(0, 1) * length
        out.append((math.cos(ang) * ln, math.sin(ang) * ln))
    return out


def fx_canvas(size):
    from PIL import ImageDraw
    img = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    return img, ImageDraw.Draw(img)


def fx_explosion():
    """Fx.explosion (30 ticks): a white ring for 7 ticks, grey smoke puffs
    spreading out and shrinking, orange sparks flying outwards."""
    size, frames = 64, []
    c = size / 2
    for f in range(FX_EXPLOSION_FRAMES):
        fin = (f + 0.5) / FX_EXPLOSION_FRAMES
        fout = 1 - fin
        finpow = 1 - (1 - fin) ** 3
        img, d = fx_canvas(size)
        t = fin * 30
        if t < 7:
            i = t / 7
            r = (3 + i * 10) * FX_SCALE
            d.ellipse((c - r, c - r, c + r, c + r), outline=(255, 255, 255, 255),
                      width=max(1, round(3 * (1 - i) * FX_SCALE)))
        for x, y in rand_vectors(1, 6, 2 + 19 * finpow):
            for px, py, rr in ((x, y, fout * 3 + 0.5), (x / 2, y / 2, fout)):
                rr *= FX_SCALE
                if rr < 0.5:
                    continue
                X, Y = c + px * FX_SCALE, c + py * FX_SCALE
                d.ellipse((X - rr, Y - rr, X + rr, Y + rr), fill=(128, 128, 128, 255))
        col = lerp_color(["f6e096", "f68021", "808080"], fin) + (255,)
        for x, y in rand_vectors(2, 8, 1 + 23 * finpow):
            ang = math.atan2(y, x)
            ln = (1 + fout * 3) * FX_SCALE
            X, Y = c + x * FX_SCALE, c + y * FX_SCALE
            d.line((X - math.cos(ang) * ln / 2, Y - math.sin(ang) * ln / 2,
                    X + math.cos(ang) * ln / 2, Y + math.sin(ang) * ln / 2),
                   fill=col, width=max(1, round(1.5 * fout * FX_SCALE)))
        frames.append(img)
    return frames


def fx_hit():
    """Fx.hitBulletSmall (14 ticks): a small ring, then 5 sparks, white to
    orange."""
    size, frames = 16, []
    c = size / 2
    for f in range(FX_HIT_FRAMES):
        fin = (f + 0.5) / FX_HIT_FRAMES
        fout = 1 - fin
        img, d = fx_canvas(size)
        col = lerp_color(["ffffff", "f68021"], fin) + (255,)
        t = fin * 14
        if t < 7:
            r = (t / 7) * 5 * 2 + 1
            d.ellipse((c - r, c - r, c + r, c + r), outline=col, width=1)
        for x, y in rand_vectors(3, 5, fin * 15):
            ang = math.atan2(y, x)
            X, Y = c + x * 0.5, c + y * 0.5
            ln = fout * 3 + 1
            d.line((X, Y, X + math.cos(ang) * ln, Y + math.sin(ang) * ln), fill=col, width=1)
        frames.append(img)
    return frames


def build_effects(imgs):
    imgs["fx_explosion"] = fx_explosion()
    imgs["fx_hit"] = fx_hit()
    # Effect.rubble(): rubble-<size>-0 drawn as a decal tinted Pal.rubble
    rubble = []
    for n in (1, 2, 3):
        img = half(tint(load(find(f"rubble-{n}-0")), "1c1817"))
        rubble.append(split16(img))
    imgs["rubble"] = rubble


# UI icons of the original (core/assets-raw/icons): the block categories in
# Category order (turret, production, distribution, power, defense,
# crafting; this port has no liquid, units, effect or logic blocks), then
# the rotate and tech tree buttons. White shapes: stored as 16x16 masks.
UI_ICONS = ["turret", "production", "distribution", "power", "defense", "crafting", "rotate", "tree",
            # title menu buttons (MenuFragment): continue, new game, load, settings, about, quit
            "play", "terrain", "download", "settings", "info", "exit",
            # Icon.lock: tech tree nodes whose objectives are not complete
            "lock"]

LOGO_W, LOGO_H = 232, 32   # sprites/ui/logo.png (768x107) scaled down


def build_logo():
    """The title logo as four 64x32 sprites (a 256x32 strip, logo centred)."""
    logo = load("ui/logo").resize((LOGO_W, LOGO_H), Image.LANCZOS)
    canvas = Image.new("RGBA", (256, 32), (0, 0, 0, 0))
    canvas.alpha_composite(logo, ((256 - LOGO_W) // 2, 0))
    return [canvas.crop((i * 64, 0, i * 64 + 64, 32)) for i in range(4)]


FRAMES = ["button", "button-over", "button-red", "button-down"]


def nine_patch(name, w, h):
    """sprites/ui/<name>.9.png drawn at w x h (its first row and column mark
    the parts that stretch)."""
    im = Image.open(os.path.join(ROOT, "core", "assets-raw", "sprites", "ui", name + ".9.png")).convert("RGBA")
    iw, ih = im.size
    sx = [x - 1 for x in range(1, iw - 1) if im.getpixel((x, 0))[3] > 0]
    sy = [y - 1 for y in range(1, ih - 1) if im.getpixel((0, y))[3] > 0]
    body = im.crop((1, 1, iw - 1, ih - 1))
    bw, bh = body.size
    x0, x1, y0, y1 = sx[0], sx[-1] + 1, sy[0], sy[-1] + 1
    out = Image.new("RGBA", (w, h))
    right, bottom = bw - x1, bh - y1

    def src_x(x):
        if x < x0:
            return x
        if x >= w - right:
            return x1 + x - (w - right)
        return x0 + (x - x0) * (x1 - x0) // (w - x0 - right)

    def src_y(y):
        if y < y0:
            return y
        if y >= h - bottom:
            return y1 + y - (h - bottom)
        return y0 + (y - y0) * (y1 - y0) // (h - y0 - bottom)

    for y in range(h):
        for x in range(w):
            out.putpixel((x, y), body.getpixel((src_x(x), src_y(y))))
    return out


def build_frames():
    """The original's button textures (Tex.button, buttonOver, buttonRed,
    buttonDown) as 24x24 frames: drawn at 48x48 and halved like every other
    sprite of the port. As 3x3 tiles: corners, edges and middle."""
    return [nine_patch(n, 48, 48).resize((24, 24), Image.NEAREST) for n in FRAMES]


def ui_icon_masks():
    out = []
    for name in UI_ICONS:
        im = Image.open(os.path.join(ROOT, "core", "assets-raw", "icons", name + ".png")).convert("RGBA")
        assert im.width <= 16 and im.height <= 16, name
        ox, oy = (16 - im.width) // 2, (16 - im.height) // 2
        mask = [0] * 256
        for y in range(im.height):
            for x in range(im.width):
                if im.getpixel((x, y))[3] >= 128:
                    mask[(oy + y) * 16 + ox + x] = 1
        out.extend(mask)
    return out


def main():
    imgs = build_images()
    imgs["logo"] = build_logo()
    pal, unique = build_palette(flatten(list(imgs.values())))
    cache = {}

    def conv(obj):
        return [v for im in flatten(obj) for v in to_indices(im, pal, cache)]

    nitems = len(ITEMS)
    arrays = [
        ("spr_floor", [len(FLOORS), FLOOR_VARIANTS, len(ORES), 256], conv(imgs["floor"])),
        ("spr_rock", [2, 256], conv(imgs["rock"])),
        ("spr_conveyor", [CONVEYOR_FRAMES, len(CONVEYOR_SHAPES), 4, 256], conv(imgs["conveyor"])),
        ("spr_router", [256], conv(imgs["router"])),
        ("spr_junction", [256], conv(imgs["junction"])),
        ("spr_sorter", [nitems + 1, 256], conv(imgs["sorter"])),
        ("spr_press", [4, 256], conv(imgs["press"])),
        ("spr_wall_copper", [256], conv(imgs["wall_copper"])),
        ("spr_wall_copper_large", [4, 256], conv(imgs["wall_copper_large"])),
        ("spr_bridge", [5, 256], conv(imgs["bridge"])),
        ("spr_bridge_seg", [2, 256], conv(imgs["bridge_seg"])),
        ("spr_overflow", [256], conv(imgs["overflow"])),
        ("spr_underflow", [256], conv(imgs["underflow"])),
        ("spr_power_node", [256], conv(imgs["power_node"])),
        ("spr_smelter", [2, 4, 256], conv(imgs["smelter"])),
        ("spr_generator", [2, 256], conv(imgs["generator"])),
        ("spr_drill", [MINABLE, DRILL_FRAMES, 4, 256], conv(imgs["drill"])),
        ("spr_core", [9, 256], conv(imgs["core"])),
        ("spr_items", [nitems, 64], conv(imgs["items"])),
        ("spr_duo_base", [256], conv(imgs["duo_base"])),
        ("spr_spawn", [256], conv(imgs["spawn"])),
        ("spr_duo_head", [UNIT_PX * UNIT_PX], conv(imgs["duo_head"])),
        ("spr_scatter_base", [4, 256], conv(imgs["scatter_base"])),
        ("spr_scatter_head", [UNIT_PX * UNIT_PX], conv(imgs["scatter_head"])),
        ("spr_hail_base", [256], conv(imgs["hail_base"])),
        ("spr_hail_head", [UNIT_PX * UNIT_PX], conv(imgs["hail_head"])),
        ("spr_dagger", [UNIT_PX * UNIT_PX], conv(imgs["dagger"])),
        ("spr_crawler", [UNIT_PX * UNIT_PX], conv(imgs["crawler"])),
        ("spr_flare", [UNIT_PX * UNIT_PX], conv(imgs["flare"])),
        ("spr_alpha", [UNIT_PX * UNIT_PX], conv(imgs["alpha"])),
        ("spr_bullets", [len(imgs["bullets"]), BULLET_PX * BULLET_PX], conv(imgs["bullets"])),
        ("spr_fx_explosion", [FX_EXPLOSION_FRAMES, 64 * 64], conv(imgs["fx_explosion"])),
        ("spr_fx_hit", [FX_HIT_FRAMES, 16 * 16], conv(imgs["fx_hit"])),
        ("spr_rubble1", [4, 256], conv(imgs["rubble"][0])),
        ("spr_rubble2", [4, 256], conv(imgs["rubble"][1])),
        ("spr_rubble3", [9, 256], conv(imgs["rubble"][2])),
        ("spr_ui_icons", [len(UI_ICONS), 256], ui_icon_masks()),
        ("spr_logo", [4, 64 * 32], conv(imgs["logo"])),
        ("spr_frames", [len(FRAMES), 9 * 64], conv(build_frames())),
        # item.uiIcon at the port's half scale, for the tech tree's item nodes
        ("spr_item_icons", [nitems, 256],
         conv([load(find(f"item-{i}")).resize((16, 16), Image.BOX) for i in ITEMS])),
    ]

    h = [HEADER, "#ifndef MDSI_SPRITES_H\n#define MDSI_SPRITES_H\n\n#include <stdint.h>\n\n"]
    h.append(f"#define SPR_FLOOR_VARIANTS {FLOOR_VARIANTS}\n")
    h.append(f"#define SPR_CONVEYOR_FRAMES {CONVEYOR_FRAMES}\n")
    h.append(f"#define SPR_DRILL_FRAMES {DRILL_FRAMES}\n")
    h.append(f"#define SPR_ITEMS {nitems}\n")
    h.append(f"#define SPR_MINABLE {MINABLE}\n")
    h.append(f"#define SPR_CONVEYOR_SHAPES {len(CONVEYOR_SHAPES)}\n")
    h.append(f"#define SPR_UNIT_PX {UNIT_PX}\n#define SPR_BULLET_PX {BULLET_PX}\n")
    h.append(f"#define SPR_FX_EXPLOSION_FRAMES {FX_EXPLOSION_FRAMES}\n#define SPR_FX_HIT_FRAMES {FX_HIT_FRAMES}\n")
    h.append("#define SPR_PAL_CURSOR_OK 1\n#define SPR_PAL_CURSOR_BAD 2\n#define SPR_PAL_WHITE 3\n")
    h.append("/* spr_ui_icons: 16x16 masks (1 = icon) */\n")
    for i, name in enumerate(UI_ICONS):
        h.append(f"#define SPR_UI_{name.upper()} {i}\n")
    h.append("\n")
    h.append("extern const uint16_t spr_palette[256];\n")
    for name, dims, _ in arrays:
        d = "".join(f"[{x}]" for x in dims)
        h.append(f"extern const uint8_t {name}{d};\n")
    h.append("\n#endif\n")

    c = [HEADER, '#include "sprites.h"\n\n']
    pal16 = [bgr15(p) for p in pal] + [0] * (256 - len(pal))
    c.append("const uint16_t spr_palette[256] = {\n")
    for i in range(0, 256, 16):
        c.append("    " + ",".join(f"0x{v:04x}" for v in pal16[i:i + 16]) + ",\n")
    c.append("};\n\n")
    for name, dims, data in arrays:
        expected = 1
        for x in dims:
            expected *= x
        assert len(data) == expected, (name, len(data), expected)
        c.append(c_array(name, dims, data))

    with open(os.path.join(OUT_DIR, "sprites.h"), "w") as f:
        f.write("".join(h))
    with open(os.path.join(OUT_DIR, "sprites.c"), "w") as f:
        f.write("".join(c))
    total = sum(len(d) for _, _, d in arrays)
    print(f"{unique} colores distintos -> paleta de {len(pal)}; {total} bytes de pixeles")


if __name__ == "__main__":
    main()
