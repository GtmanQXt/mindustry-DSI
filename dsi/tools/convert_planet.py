"""Bakes the planet Serpulo of the original for the sector screen of the port.

The original draws Serpulo as a 3D hex sphere (HexMesh with PlanetGrid size 6:
7292 flat-coloured hexes), coloured by SerpuloPlanetGenerator.getColor() with
Arc's Simplex noise, and the sectors are the tiles of PlanetGrid size 3 (642).
This tool reproduces that (same grid, same noise, same biome table, the same
mapColor: the centre pixel of each floor's icon) and writes it as a texture in
an equal-area cylindrical projection (columns: longitude, rows: height y) that
planetview.c maps onto the sphere at run time:

    planet_tex[row][col] = hex (PlanetGrid 6 tile) | sector << 13 | cloud layers << 22

and per hex its colour, relief normal (MeshBuilder: corner heights from
getHeight, intensity 0.2) and lights (getEmissiveColor: the red lights of the
enemy bases of planets/serpulo.json and SectorPresets / SectorSubmissions, the
megabase's metal floor, and the team-coloured lights a sector shows once
captured), the two cloud layers (Planets.serpulo's HexSkyMesh) and the icons of
the port's sectors (sprites/ui/sectors).

    python3 dsi/tools/convert_planet.py   ->  dsi/source/nds/planet_data.c

This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
"""
import math
import os
import re

import numpy as np
from PIL import Image

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
ENV = os.path.join(ROOT, "core", "assets-raw", "sprites", "blocks", "environment")
OUT = os.path.join(ROOT, "dsi", "source", "nds", "planet_data.c")

TEX_W, TEX_H = 512, 128
MESH_GRID = 6     # Planets.serpulo: new HexMesh(this, 6)
SECTOR_GRID = 3   # new Planet("serpulo", sun, 1f, 3)
# the port's sectors, in SectorId order (their tiles come from planets/serpulo.json)
PRESETS = ["groundZero", "frozenForest", "crateredBattleground", "biomassFacility"]
SRC = os.path.join(ROOT, "core", "src", "mindustry")
CLOUD_GRID = 5    # HexSkyMesh(planet, seed, speed, radius, 5, ...)


# ------------------------------------------------------------ PlanetGrid.java
class Ptile:
    def __init__(self, i, n):
        self.id, self.n = i, n
        self.tiles, self.corners, self.edges = [None] * n, [None] * n, [None] * n
        self.v = None


class Corner:
    def __init__(self, i):
        self.id = i
        self.tiles, self.corners, self.edges = [None] * 3, [None] * 3, [None] * 3
        self.v = None


class Edge:
    def __init__(self, i):
        self.id = i
        self.tiles, self.corners = [None] * 2, [None] * 2


class Grid:
    def __init__(self, size):
        self.size = size
        self.tiles = [Ptile(i, 5 if i < 12 else 6) for i in range(10 * 3 ** size + 2)]
        self.corners = [Corner(i) for i in range(20 * 3 ** size)]
        self.edges = [Edge(i) for i in range(30 * 3 ** size)]


_X, _Z = -0.525731112119133606, -0.850650808352039932
I_TILES = [(-_X, 0, _Z), (_X, 0, _Z), (-_X, 0, -_Z), (_X, 0, -_Z), (0, _Z, _X), (0, _Z, -_X),
           (0, -_Z, _X), (0, -_Z, -_X), (_Z, _X, 0), (-_Z, _X, 0), (_Z, -_X, 0), (-_Z, -_X, 0)]
I_TILES_P = [[9, 4, 1, 6, 11], [4, 8, 10, 6, 0], [11, 7, 3, 5, 9], [2, 7, 10, 8, 5],
             [9, 5, 8, 1, 0], [2, 3, 8, 4, 9], [0, 1, 10, 7, 11], [11, 6, 10, 3, 2],
             [5, 3, 10, 1, 4], [2, 5, 4, 0, 11], [3, 7, 6, 1, 8], [7, 2, 9, 0, 6]]


def pos(t, n):
    for i, x in enumerate(t.tiles if isinstance(n, Ptile) else t.corners):
        if x is n:
            return i
    return -1


def pos_c(c, n):
    for i in range(3):
        if c.corners[i] is n:
            return i
    return -1


def nor(v):
    l = math.sqrt(v[0] ** 2 + v[1] ** 2 + v[2] ** 2)
    return (v[0] / l, v[1] / l, v[2] / l)


def add_corner(i, g, t1, t2, t3):
    c = g.corners[i]
    t = [g.tiles[t1], g.tiles[t2], g.tiles[t3]]
    c.v = nor(tuple(t[0].v[k] + t[1].v[k] + t[2].v[k] for k in range(3)))
    for k in range(3):
        t[k].corners[pos(t[k], t[(k + 2) % 3])] = c
        c.tiles[k] = t[k]


def add_edge(i, g, t1, t2):
    e = g.edges[i]
    t = [g.tiles[t1], g.tiles[t2]]
    p = pos(t[0], t[1])
    c = [g.corners[t[0].corners[p].id], g.corners[t[0].corners[(p + 1) % t[0].n].id]]
    for k in range(2):
        t[k].edges[pos(t[k], t[(k + 1) % 2])] = e
        e.tiles[k] = t[k]
        c[k].edges[pos_c(c[k], c[(k + 1) % 2])] = e
        e.corners[k] = c[k]


def initial_grid():
    g = Grid(0)
    for t in g.tiles:
        t.v = I_TILES[t.id]
        for k in range(5):
            t.tiles[k] = g.tiles[I_TILES_P[t.id][k]]
    for i in range(5):
        add_corner(i, g, 0, I_TILES_P[0][(i + 4) % 5], I_TILES_P[0][i])
    for i in range(5):
        add_corner(i + 5, g, 3, I_TILES_P[3][(i + 4) % 5], I_TILES_P[3][i])
    for i, (a, b, c) in enumerate([(10, 1, 8), (1, 10, 6), (6, 10, 7), (6, 7, 11), (11, 7, 2),
                                   (11, 2, 9), (9, 2, 5), (9, 5, 4), (4, 5, 8), (4, 8, 1)]):
        add_corner(10 + i, g, a, b, c)
    for c in g.corners:
        for k in range(3):
            c.corners[k] = c.tiles[k].corners[(pos(c.tiles[k], c) + 1) % 5]
    nxt = 0
    for t in g.tiles:
        for k in range(5):
            if t.edges[k] is None:
                add_edge(nxt, g, t.id, I_TILES_P[t.id][k])
                nxt += 1
    return g


def subdivided(prev):
    g = Grid(prev.size + 1)
    pt, pc = len(prev.tiles), len(prev.corners)
    for i in range(pt):
        g.tiles[i].v = prev.tiles[i].v
        for k in range(g.tiles[i].n):
            g.tiles[i].tiles[k] = g.tiles[prev.tiles[i].corners[k].id + pt]
    for i in range(pc):
        g.tiles[i + pt].v = prev.corners[i].v
        for k in range(3):
            g.tiles[i + pt].tiles[2 * k] = g.tiles[prev.corners[i].corners[k].id + pt]
            g.tiles[i + pt].tiles[2 * k + 1] = g.tiles[prev.corners[i].tiles[k].id]
    nxt = 0
    for n in prev.tiles:
        t = g.tiles[n.id]
        for k in range(t.n):
            add_corner(nxt, g, t.id, t.tiles[(k + t.n - 1) % t.n].id, t.tiles[k].id)
            nxt += 1
    for c in g.corners:
        for k in range(3):
            c.corners[k] = c.tiles[k].corners[(pos(c.tiles[k], c) + 1) % c.tiles[k].n]
    nxt = 0
    for t in g.tiles:
        for k in range(t.n):
            if t.edges[k] is None:
                add_edge(nxt, g, t.id, t.tiles[k].id)
                nxt += 1
    return g


def grid(size):
    g = initial_grid()
    for _ in range(size):
        g = subdivided(g)
    return g


# ------------------------------------------------------ arc.util.noise.Simplex
GRAD3 = [(1, 1, 0), (-1, 1, 0), (1, -1, 0), (-1, -1, 0), (1, 0, 1), (-1, 0, 1), (1, 0, -1), (-1, 0, -1),
         (0, 1, 1), (0, -1, 1), (0, 1, -1), (0, -1, -1)]
M32 = 0xffffffff


def perm(seed, x):
    # Java int arithmetic: >>> on 32 bits, products wrap
    x = ((x & 255) * 0x45d9f3b) & M32
    x = (((x >> 16) ^ x) * ((0x45d9f3b + seed) & M32)) & M32
    x = (x >> 16) ^ x
    return x & 0xff


def fastfloor(x):
    return int(x) if x > 0 else int(x) - 1


def raw3d(seed, x, y, z):
    F3, G3 = 1.0 / 3.0, 1.0 / 6.0
    s = (x + y + z) * F3
    i, j, k = fastfloor(x + s), fastfloor(y + s), fastfloor(z + s)
    t = (i + j + k) * G3
    x0, y0, z0 = x - (i - t), y - (j - t), z - (k - t)
    if x0 >= y0:
        if y0 >= z0:
            i1, j1, k1, i2, j2, k2 = 1, 0, 0, 1, 1, 0
        elif x0 >= z0:
            i1, j1, k1, i2, j2, k2 = 1, 0, 0, 1, 0, 1
        else:
            i1, j1, k1, i2, j2, k2 = 0, 0, 1, 1, 0, 1
    else:
        if y0 < z0:
            i1, j1, k1, i2, j2, k2 = 0, 0, 1, 0, 1, 1
        elif x0 < z0:
            i1, j1, k1, i2, j2, k2 = 0, 1, 0, 0, 1, 1
        else:
            i1, j1, k1, i2, j2, k2 = 0, 1, 0, 1, 1, 0
    x1, y1, z1 = x0 - i1 + G3, y0 - j1 + G3, z0 - k1 + G3
    x2, y2, z2 = x0 - i2 + 2 * G3, y0 - j2 + 2 * G3, z0 - k2 + 2 * G3
    x3, y3, z3 = x0 - 1 + 3 * G3, y0 - 1 + 3 * G3, z0 - 1 + 3 * G3
    ii, jj, kk = i & 255, j & 255, k & 255
    gi = [perm(seed, ii + perm(seed, jj + perm(seed, kk))) % 12,
          perm(seed, ii + i1 + perm(seed, jj + j1 + perm(seed, kk + k1))) % 12,
          perm(seed, ii + i2 + perm(seed, jj + j2 + perm(seed, kk + k2))) % 12,
          perm(seed, ii + 1 + perm(seed, jj + 1 + perm(seed, kk + 1))) % 12]
    n = 0.0
    for g, (a, b, c) in zip(gi, [(x0, y0, z0), (x1, y1, z1), (x2, y2, z2), (x3, y3, z3)]):
        t = 0.6 - a * a - b * b - c * c
        if t >= 0:
            t *= t
            gr = GRAD3[g]
            n += t * t * (gr[0] * a + gr[1] * b + gr[2] * c)
    return 32.0 * n


def noise3d(seed, octaves, persistence, scale, x, y, z):
    total, freq, amp, maxamp = 0.0, scale, 1.0, 0.0
    i = 0
    while i < octaves:
        total += (raw3d(seed, x * freq, y * freq, z * freq) + 1) / 2 * amp
        freq *= 2
        maxamp += amp
        amp *= persistence
        i += 1
    return total / maxamp


# ---------------------------------------------------- SerpuloPlanetGenerator
ARR = [
    "water darksandWater darksand darksand darksand darksand sand sand sand sand darksandTaintedWater stone stone",
    "water darksandWater darksand darksand sand sand sand sand sand darksandTaintedWater stone stone stone",
    "water darksandWater darksand sand salt sand sand sand sand darksandTaintedWater stone stone stone",
    "water sandWater sand salt salt salt sand stone stone stone snow iceSnow ice",
    "deepwater water sandWater sand salt sand sand basalt snow snow snow snow ice",
    "deepwater water sandWater sand sand sand moss iceSnow snow snow ice snow ice",
    "deepwater sandWater sand sand moss moss snow basalt basalt basalt ice snow ice",
    "deepTaintedWater darksandTaintedWater darksand darksand basalt moss basalt hotrock basalt ice snow ice ice",
    "darksandWater darksand darksand darksand moss sporeMoss snow basalt basalt ice snow ice ice",
    "darksandWater darksand darksand sporeMoss ice ice snow snow snow snow ice ice ice",
    "deepTaintedWater darksandTaintedWater darksand sporeMoss sporeMoss ice ice snow snow ice ice ice ice",
    "taintedWater darksandTaintedWater darksand sporeMoss moss sporeMoss iceSnow snow ice ice ice ice ice",
    "darksandWater darksand snow ice iceSnow snow snow snow ice ice ice ice ice",
]
ARR = [row.split() for row in ARR]
TARS = {"sporeMoss": "shale", "moss": "shale"}
# Blocks.java field -> sprite name, albedo
SPRITE = {"water": "shallow-water", "deepwater": "deep-water", "taintedWater": "tainted-water",
          "deepTaintedWater": "deep-tainted-water", "darksandTaintedWater": "darksand-tainted-water",
          "sandWater": "sand-water", "darksandWater": "darksand-water", "stone": "stone", "basalt": "basalt",
          "hotrock": "hotrock", "sand": "sand-floor", "darksand": "darksand", "salt": "salt", "snow": "snow",
          "ice": "ice", "iceSnow": "ice-snow", "shale": "shale", "moss": "moss", "sporeMoss": "spore-moss",
          "metalFloor": "metal-floor", "darkPanel6": "dark-panel-6"}
ALBEDO = {"water": 0.9, "deepwater": 0.9, "taintedWater": 0.9, "deepTaintedWater": 0.9,
          "darksandTaintedWater": 0.9, "sandWater": 0.9, "darksandWater": 0.9, "snow": 0.7, "ice": 0.65,
          "iceSnow": 0.6}
SEED, SCL, HEIGHT_Y, WATER_OFFSET, HEIGHT_SCL = 0, 5.0, 42.7, 0.04, 1.01
WATER = 2 / 13
BASE_POS = (0.9341721, 0.0, 0.3568221)
CRUX, SHARDED, DERELICT = (0xf2, 0x55, 0x55), (0xff, 0xd3, 0x7f), (0x4d, 0x4e, 0x58)


def dst(a, b):
    return math.sqrt((a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2 + (a[2] - b[2]) ** 2)


def raw_height(v):
    n = noise3d(SEED, 7, 0.5, 1 / 3, v[0] * SCL, v[1] * SCL + HEIGHT_Y, v[2] * SCL)
    return ((n * HEIGHT_SCL) ** 2.3 + WATER_OFFSET) / (1 + WATER_OFFSET)


def get_block(v, enemies):
    """getBlock(position, visualOnly = true)"""
    height = raw_height(v)
    px, py, pz = v[0] * SCL, v[1] * SCL, v[2] * SCL
    temp = min(1.0, max(0.0, abs(py * 2) / SCL))
    tnoise = noise3d(SEED, 7, 0.56, 1 / 3, px, py + 999 - 0.1, pz)
    temp = temp + (tnoise - temp) * 0.5
    height = min(1.0, max(0.0, height * 1.2))
    tar = noise3d(SEED, 4, 0.55, 1 / 2, px, py + 999, pz) * 0.3 + dst(v, (0, 0, 1)) * 0.2
    n = len(ARR[0])
    res = ARR[min(n - 1, max(0, int(temp * len(ARR))))][min(n - 1, max(0, int(height * n)))]
    if tar > 0.5:
        return TARS.get(res, res)
    if dst(v, BASE_POS) < 0.65:
        # the megabase: metal floor around the enemy bases near basePos
        d = min(dst(v, e[0]) for e in enemies)
        bd = dst(BASE_POS, v)
        if d * 0.85 + noise3d(SEED, 3, 0.4, 5.5, v[0], v[1] + 200, v[2]) * 0.015 + \
                (1 if bd % 0.05 < 0.025 else 0) * 0.07 < 0.15:
            return "metalFloor" if (bd + 0.01) % 0.07 < 0.07 * 0.65 else "darkPanel6"
    return res


def lerp(a, b, t):
    return tuple(x + (y - x) * t for x, y in zip(a, b))


def emissive(v, enemies):
    """getEmissiveColor with no sector captured yet: the enemy bases' lights"""
    d = min(dst(v, e[0]) - e[1] for e in enemies)
    if dst(v, BASE_POS) < 0.3:
        lit = d * 0.25 + noise3d(SEED + 1, 3, 0.4, 5.5, v[0], v[1] + 200, v[2]) * 0.08 + \
            (1 if dst(BASE_POS, v) % 0.05 < 0.025 else 0) * 0.07 < 0.08
    else:
        lit = d * 0.25 + noise3d(SEED, 3, 0.4, 9, v[0], v[1] + 370, v[2]) * 0.06 < 0.045
    if not lit:
        return None
    f = 0.8 + noise3d(SEED, 1, 1, 9, v[0], v[1] + 99, v[2]) * 0.4
    c = tuple(min(255, x * f) for x in CRUX)
    return lerp(c, SHARDED, 0.2 * noise3d(SEED, 1, 1, 9, v[0], v[1] + 999, v[2]))


def capture_light(v, centre):
    """the lights of a captured sector (lightScl 1: a lit base)"""
    if dst(v, centre) * 0.25 + noise3d(SEED, 3, 0.4, 9, v[0], v[1] + 600, v[2]) * 0.07 >= 0.05:
        return None
    f = 0.7 + noise3d(SEED, 1, 1, 9, v[0], v[1] + 99, v[2]) * 0.4
    c = tuple(min(255, x * f) for x in SHARDED)
    return lerp(c, CRUX, 0.3 * noise3d(SEED, 1, 1, 9, v[0], v[1] + 999, v[2]))


def map_color(block):
    """Block.createIcons: mapColor = the centre pixel of fullIcon (name, else name1)"""
    name = SPRITE[block]
    path = os.path.join(ENV, name + ".png")
    if not os.path.exists(path):
        path = os.path.join(ENV, name + "1.png")
    im = Image.open(path).convert("RGBA")
    return im.getpixel((im.width // 2, im.height // 2))[:3]


# --------------------------------------------------------------- the sectors
def preset_ids():
    """planets/serpulo.json: the tile of each preset (overrides the constructor's)"""
    with open(os.path.join(ROOT, "core", "assets", "planets", "serpulo.json")) as f:
        js = f.read()
    m = re.search(r"presets:\{([^}]*)\}", js)
    ids = {k: int(v) for k, v in re.findall(r"(\w+):(\d+)", m.group(1))}
    attack = [int(x) for x in re.search(r"attackSectors:\[([^\]]*)\]", js).group(1).split(",") if x.strip()]
    return ids, attack


DIFF = {"low": 0, "medium": 3, "high": 5, "extreme": 8, "eradication": 10, "unreasonable": 13}


def enemy_bases(sectors):
    """Sector.hasEnemyBase() in a new campaign: (generateEnemyBase && no preset)
    or a preset without captureWave; returns (centre, distance offset)"""
    ids, attack = preset_ids()
    presets = {}   # tile -> (captureWave, difficulty)
    for path in ("content/SectorPresets.java", "maps/SectorSubmissions.java"):
        with open(os.path.join(SRC, path)) as f:
            src = f.read()
        for name, sid, body in re.findall(r'new SectorPreset\("(\w+)", serpulo, (-?\d+)\)\{\{(.*?)\}\};', src, re.S):
            sid = ids.get(name, int(sid))
            cw = re.search(r"captureWave = (\d+)", body)
            df = re.search(r"difficulty = (\w+)", body)
            d = df.group(1) if df else "0"
            presets[sid] = (int(cw.group(1)) if cw else 0, float(DIFF.get(d, d)))
        for kind, sid, rest in re.findall(r"\n\s*(register|registerSurvival)\((\d+), ([^;]*)\)", src):
            args = [a.strip() for a in rest.split(",")]
            d = args[-1].rstrip(")")
            presets[int(sid)] = (int(args[-2]) if kind == "registerSurvival" else 0, float(DIFF.get(d, 0)))
    out = []
    for i, t in enumerate(sectors.tiles):
        if i in presets:
            cw, d = presets[i]
            if cw == 0:
                out.append((t.v, d / 10 * 0.03 - 0.03, i))
        elif i in attack:
            out.append((t.v, 0.0, i))
    return out, ids


# ------------------------------------------------------------------- output
def texel_dirs():
    col = (np.arange(TEX_W) + 0.5) / TEX_W * 2 * math.pi
    y = 1 - (np.arange(TEX_H) + 0.5) / TEX_H * 2
    lon, yy = np.meshgrid(col, y)
    s = np.sqrt(1 - yy ** 2)
    return np.stack([np.cos(lon) * s, yy, np.sin(lon) * s], axis=-1).reshape(-1, 3).astype(np.float32)


def nearest(dirs, centres):
    out = np.empty(len(dirs), dtype=np.int32)
    c = centres.astype(np.float32).T
    for i in range(0, len(dirs), 1024):
        out[i:i + 1024] = np.argmax(dirs[i:i + 1024] @ c, axis=1)
    return out


def relief_normals(mesh):
    """MeshBuilder.buildHex: corner heights (1 + getHeight * 0.2), the normal of
    corners 0, 2 and 4 of each hex"""
    h = [1 + max(raw_height(c.v), WATER) * 0.2 for c in mesh.corners]
    out = []
    for t in mesh.tiles:
        a, b, c = (np.array(t.corners[k].v) * h[t.corners[k].id] for k in (0, 2, 4))
        n = np.cross(b - a, c - a)
        n /= np.linalg.norm(n)
        if np.dot(n, t.v) < 0:
            n = -n
        out.append(n)
    return out


def rgb555(c):
    return (int(c[0]) >> 3) | (int(c[1]) >> 3) << 5 | (int(c[2]) >> 3) << 10


def sector_icon(name):
    """sprites/ui/sectors/sector-<name>.png at 16x16, RGB555 with bit 15 = opaque"""
    im = Image.open(os.path.join(ROOT, "core", "assets-raw", "sprites", "ui", "sectors",
                                 f"sector-{name}.png")).convert("RGBA")
    a = np.asarray(im, dtype=np.float32)
    a[..., :3] *= a[..., 3:4] / 255
    a = a.reshape(16, a.shape[0] // 16, 16, a.shape[1] // 16, 4).mean(axis=(1, 3))
    out = []
    for y in range(16):
        for x in range(16):
            r, g, b, al = a[y, x]
            if al < 110:
                out.append(0)
            else:
                k = 255 / al
                out.append(rgb555((min(255, r * k), min(255, g * k), min(255, b * k))) | 0x8000)
    return out


ACCENT, SPORE = (0xff, 0xd3, 0x7f), (0x74, 0x57, 0xce)
ATMOSPHERE = (0x3c, 0x1b, 0x8f)


def q5(c):
    return tuple((min(255, max(0, int(x))) >> 3) << 3 for x in c)


def planet_palette(colors, emit_colors):
    """The planet's own 256 colours (an extended palette of BG0 while it is
    shown): every colour planetview.c can make, as RGB555, quantized"""
    def mul(c, k):
        return tuple(x * k for x in c)

    emits = [None] + [((e & 31) << 3, (e >> 5 & 31) << 3, (e >> 10 & 31) << 3) for e in emit_colors[1:]]
    base = []
    for l in range(16):
        light = l / 12
        e = min(max(0.0, (1 - light) * 1.2) ** 3, 1.1)
        lit = light + (1 - light) * e
        for c in colors:
            c = q5(c)
            base.append(mul(c, light))
            for em in emits[1:]:
                base.append(mul(lerp(c, em, e), lit))
    base = [q5(c) for c in base]
    pool = base * 6
    rim = [lerp(c, mul(ATMOSPHERE, 2), 90 / 256) for c in base]
    shadow = [mul(c, 0.3) for c in base + rim]
    pool += rim + shadow * 3
    for a in (0.25, 0.5, 0.75, 1.0):
        pool += [lerp(c, ACCENT, a) for c in base + shadow]
    for a in (0.6, 0.7, 0.8, 0.9):
        pool += [lerp(c, ACCENT, a) for c in base]
    for l in range(16):
        k = l / 15
        for col in (mul(SPORE, 0.9), (178, 162, 228)):
            pool += [lerp(c, mul(col, k), 0.75) for c in base + [(0, 0, 0)] * 40]
    rings = [mul(SHARDED, 0.8), mul((0x7f, 0x7f, 0x7f), 0.8), mul(CRUX, 0.8)] + \
        [mul(lerp(DERELICT, (255, 255, 255), s / 3), 0.8) for s in range(4)]
    glow = [mul(ATMOSPHERE, (8 - l) ** 2 * 240 / 64 / 256) for l in range(8)]
    stars = [(90, 90, 110), (170, 170, 190), (255, 255, 255)]
    fixed = [q5(c) for c in rings + glow + stars]
    pool = [q5(c) for c in pool]
    im = Image.new("RGB", (len(pool), 1))
    im.putdata(pool)
    n = 255 - len(fixed)
    qi = im.quantize(n, method=Image.Quantize.MEDIANCUT, kmeans=4)
    qp = qi.getpalette()[:n * 3]
    out = [(0, 0, 0)] + fixed + [tuple(qp[i * 3:i * 3 + 3]) for i in range(n)]
    return [rgb555(c) for c in out]


def table(lines, decl, values, per=16, fmt=str):
    lines.append(decl + " = {")
    for i in range(0, len(values), per):
        lines.append("    " + ", ".join(fmt(v) for v in values[i:i + per]) + ",")
    lines.append("};")
    lines.append("")


def main():
    mesh, sectors, clouds = grid(MESH_GRID), grid(SECTOR_GRID), grid(CLOUD_GRID)
    print(f"PlanetGrid {MESH_GRID}: {len(mesh.tiles)} hexagonos, {SECTOR_GRID}: {len(sectors.tiles)} sectores")
    enemies, ids = enemy_bases(sectors)
    print(f"{len(enemies)} bases enemigas")
    blocks = [get_block(t.v, enemies) for t in mesh.tiles]
    blocks = ["sand" if b == "salt" else b for b in blocks]   # getColor: salt shows as sand
    kinds = sorted(set(blocks))
    assert len(kinds) <= 32, kinds
    colors = [map_color(b) for b in kinds]
    index = {b: i for i, b in enumerate(kinds)}
    normals = relief_normals(mesh)

    # lights: the enemy bases', and those of each port sector once captured
    port = [sectors.tiles[ids[n]].v for n in PRESETS]
    lights, glow = [], []
    for t in mesh.tiles:
        e = emissive(t.v, enemies)
        lights.append(e)
        g = None
        if e is None:
            k = min(range(len(port)), key=lambda i: dst(t.v, port[i]))
            c = capture_light(t.v, port[k])
            if c is not None:
                g = (k, c)
        glow.append(g)
    lit = [c for c in lights if c] + [g[1] for g in glow if g]
    q = Image.new("RGB", (len(lit), 1))
    q.putdata([tuple(int(x) for x in c) for c in lit])
    q = q.quantize(15, method=Image.Quantize.MEDIANCUT)
    qpal = q.getpalette()[:45]
    emit_colors = [0] + [rgb555(qpal[i * 3:i * 3 + 3]) for i in range(15)]
    qi = list(q.get_flattened_data() if hasattr(q, 'get_flattened_data') else q.getdata())
    hex_light, k = [], 0
    for e, g in zip(lights, glow):
        v = 0
        if e:
            v = qi[k] + 1
            k += 1
        hex_light.append(v)
    for i, g in enumerate(glow):
        if g:
            hex_light[i] |= (qi[k] + 1) << 4 | (g[0] + 1) << 8
            k += 1
    print(f"{sum(1 for e in lights if e)} hexagonos con luces enemigas, {sum(1 for g in glow if g)} con luces al capturar")

    dirs = texel_dirs()
    hexes = nearest(dirs, np.array([t.v for t in mesh.tiles]))
    secs = nearest(dirs, np.array([t.v for t in sectors.tiles]))
    # HexSkyMesh skip(): a cloud where the noise is under the threshold
    layers = []
    for seed, scl, thresh in ((11, 0.9, 0.38), (1, 1.0, 0.41)):
        cl = [noise3d(7 + seed, 2, 0.45, scl, t.v[0], t.v[1] * 3, t.v[2]) < thresh for t in clouds.tiles]
        layers.append(np.array(cl, dtype=np.int64))
    cl_tile = nearest(dirs, np.array([t.v for t in clouds.tiles]))
    tex = hexes.astype(np.int64) | (secs.astype(np.int64) << 13) | (layers[0][cl_tile] << 22) | \
        (layers[1][cl_tile] << 23)

    lines = ['/*',
             ' * GENERATED by dsi/tools/convert_planet.py: do not edit.',
             ' * Serpulo as the original draws it (SerpuloPlanetGenerator, HexMesh, HexSkyMesh),',
             ' * its sectors and lights, in an equal-area cylindrical projection.',
             ' *',
             ' * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.',
             ' */',
             '#include "planetview.h"', '',
             f'/* the floors seen from space: {", ".join(kinds)} */']
    table(lines, "const uint16_t planet_colors[PLANET_COLORS]",
          [rgb555(c) for c in colors] + [0] * (32 - len(kinds)), fmt=lambda c: f"0x{c:04x}")
    table(lines, "/* Floor.albedo (0..255): the shine of water and ice */\nconst uint8_t planet_albedo[PLANET_COLORS]",
          [int(ALBEDO.get(b, 0) * 255) for b in kinds] + [0] * (32 - len(kinds)))
    table(lines, "/* the lights' colours (getEmissiveColor), 0 = none */\nconst uint16_t planet_light_colors[16]",
          emit_colors, fmt=lambda c: f"0x{c:04x}")
    table(lines, "/* the planet's own palette (index 0 black: the backdrop) */\n"
                 "const uint16_t planet_palette[256]", planet_palette(colors, emit_colors),
          fmt=lambda c: f"0x{c:04x}")
    table(lines, "const uint8_t planet_hex_color[PLANET_HEXES]", [index[b] for b in blocks], per=32)
    table(lines, "/* the relief: normal of each hex (x127) */\nconst int8_t planet_hex_normal[PLANET_HEXES][3]",
          [f"{{{int(round(n[0] * 127))},{int(round(n[1] * 127))},{int(round(n[2] * 127))}}}" for n in normals],
          per=12)
    table(lines, "/* light colour | colour when sector (bits 8..10, SectorId + 1) is captured << 4 */\n"
                 "const uint16_t planet_hex_light[PLANET_HEXES]", hex_light, per=24)
    # per sector: an enemy base (bit 0), next to the port's sector k (bit 1 + k)
    flags = [0] * len(sectors.tiles)
    for e in enemies:
        flags[e[2]] |= 1
    for k, name in enumerate(PRESETS):
        for nb in sectors.tiles[ids[name]].tiles:
            flags[nb.id] |= 2 << k
    table(lines, "/* per sector: enemy base (bit 0), next to the port's sector k (bit 1 + k) */\n"
                 "const uint8_t planet_sector_flags[PLANET_GRID_SECTORS]", flags, per=32)
    lines.append("/* PlanetGrid 3 tile of the port's sectors (planets/serpulo.json) and the")
    lines.append(" * direction of its centre: column of the texture and height (x4096) */")
    lines.append("const PlanetSector planet_sectors[SECTOR_COUNT] = {")
    for name in PRESETS:
        sid = ids[name]
        v = sectors.tiles[sid].v
        col = int(round((math.atan2(v[2], v[0]) % (2 * math.pi)) / (2 * math.pi) * TEX_W)) % TEX_W
        lines.append(f"    {{ {sid}, {col}, {int(round(v[1] * 4096))} }},   /* {name} */")
    lines.append("};")
    lines.append("")
    lines.append("/* sprites/ui/sectors: the port's sectors' icons, 16x16, bit 15 = opaque */")
    lines.append("const uint16_t planet_sector_icons[SECTOR_COUNT][256] = {")
    for name in PRESETS:
        ic = sector_icon(name)
        lines.append("    {" + ",".join(str(v) for v in ic) + "},")
    lines.append("};")
    lines.append("")
    table(lines, "/* atan(i / 256) in 1/8192 of a turn (planetview.c finds longitudes with it) */\n"
                 "const uint16_t planet_atan[257]",
          [int(round(math.atan(i / 256) / (2 * math.pi) * 8192)) for i in range(257)])
    lines.append("const uint32_t planet_tex[PLANET_TEX_H][PLANET_TEX_W] = {")
    t = tex.reshape(TEX_H, TEX_W)
    for r in range(TEX_H):
        lines.append("    {" + ",".join(str(int(x)) for x in t[r]) + "},")
    lines.append("};")
    with open(OUT, "w") as f:
        f.write("\n".join(lines) + "\n")
    print(f"{len(kinds)} suelos: " + ", ".join(kinds))
    print("sectores del port: " + ", ".join(f"{n} {ids[n]}" for n in PRESETS))


if __name__ == "__main__":
    main()
