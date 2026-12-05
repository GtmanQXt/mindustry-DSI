"""Bakes the planet Serpulo of the original for the sector screen of the port.

The original draws Serpulo as a 3D hex sphere (HexMesh with PlanetGrid size 6:
7292 flat-coloured hexes), coloured by SerpuloPlanetGenerator.getColor() with
Arc's Simplex noise, and the sectors are the tiles of PlanetGrid size 3 (642).
This tool reproduces that (same grid, same noise, same biome table, the same
mapColor: the centre pixel of each floor's icon) and writes it as a texture in
an equal-area cylindrical projection (columns: longitude, rows: height y) that
planetview.c maps onto the sphere at run time:

    planet_tex[row][col] = sector (PlanetGrid size 3 tile) << 5 | colour

    python3 dsi/tools/convert_planet.py   ->  dsi/source/nds/planet_data.c

This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
"""
import math
import os
import sys

import numpy as np
from PIL import Image

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
ENV = os.path.join(ROOT, "core", "assets-raw", "sprites", "blocks", "environment")
OUT = os.path.join(ROOT, "dsi", "source", "nds", "planet_data.c")

TEX_W, TEX_H = 512, 128
MESH_GRID = 6     # Planets.serpulo: new HexMesh(this, 6)
SECTOR_GRID = 3   # new Planet("serpulo", sun, 1f, 3)
# SectorPresets.java: the port's sectors, in SectorId order
PRESETS = [("groundZero", 15), ("frozenForest", 86), ("crateredBattleground", 18), ("biomassFacility", 81)]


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
# Blocks.java field -> sprite name
SPRITE = {"water": "shallow-water", "deepwater": "deep-water", "taintedWater": "tainted-water",
          "deepTaintedWater": "deep-tainted-water", "darksandTaintedWater": "darksand-tainted-water",
          "sandWater": "sand-water", "darksandWater": "darksand-water", "stone": "stone", "basalt": "basalt",
          "hotrock": "hotrock", "sand": "sand-floor", "darksand": "darksand", "salt": "salt", "snow": "snow",
          "ice": "ice", "iceSnow": "ice-snow", "shale": "shale", "moss": "moss", "sporeMoss": "spore-moss"}
SEED, SCL, HEIGHT_Y, WATER_OFFSET, HEIGHT_SCL = 0, 5.0, 42.7, 0.04, 1.01


def raw_height(v):
    n = noise3d(SEED, 7, 0.5, 1 / 3, v[0] * SCL, v[1] * SCL + HEIGHT_Y, v[2] * SCL)
    return ((n * HEIGHT_SCL) ** 2.3 + WATER_OFFSET) / (1 + WATER_OFFSET)


def get_block(v):
    height = raw_height(v)
    px, py, pz = v[0] * SCL, v[1] * SCL, v[2] * SCL
    temp = min(1.0, max(0.0, abs(py * 2) / SCL))
    tnoise = noise3d(SEED, 7, 0.56, 1 / 3, px, py + 999 - 0.1, pz)
    temp = temp + (tnoise - temp) * 0.5
    height = min(1.0, max(0.0, height * 1.2))
    tar = noise3d(SEED, 4, 0.55, 1 / 2, px, py + 999, pz) * 0.3 + \
        math.sqrt(v[0] ** 2 + v[1] ** 2 + (v[2] - 1) ** 2) * 0.2
    n = len(ARR[0])
    res = ARR[min(n - 1, max(0, int(temp * len(ARR))))][min(n - 1, max(0, int(height * n)))]
    if tar > 0.5:
        return TARS.get(res, res)
    # (the megabase's metal floor near basePos needs sectors with enemy bases: not here)
    return res


def map_color(block):
    """Block.createIcons: mapColor = the centre pixel of fullIcon (name, else name1)"""
    name = SPRITE[block]
    path = os.path.join(ENV, name + ".png")
    if not os.path.exists(path):
        path = os.path.join(ENV, name + "1.png")
    im = Image.open(path).convert("RGBA")
    return im.getpixel((im.width // 2, im.height // 2))[:3]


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


def main():
    mesh, sectors = grid(MESH_GRID), grid(SECTOR_GRID)
    print(f"PlanetGrid {MESH_GRID}: {len(mesh.tiles)} hexagonos, {SECTOR_GRID}: {len(sectors.tiles)} sectores")
    blocks = [get_block(t.v) for t in mesh.tiles]
    blocks = ["sand" if b == "salt" else b for b in blocks]   # getColor: salt shows as sand
    kinds = sorted(set(blocks))
    assert len(kinds) <= 32, kinds
    colors = [map_color(b) for b in kinds]
    index = {b: i for i, b in enumerate(kinds)}
    tile_color = np.array([index[b] for b in blocks], dtype=np.int32)

    dirs = texel_dirs()
    hexes = nearest(dirs, np.array([t.v for t in mesh.tiles]))
    secs = nearest(dirs, np.array([t.v for t in sectors.tiles]))
    tex = (secs << 5) | tile_color[hexes]

    lines = ['/*',
             ' * GENERATED by dsi/tools/convert_planet.py: do not edit.',
             ' * Serpulo as SerpuloPlanetGenerator.getColor() colours it (PlanetGrid 6 hexes),',
             ' * with its sectors (PlanetGrid 3), in an equal-area cylindrical projection.',
             ' *',
             ' * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.',
             ' */',
             '#include "planetview.h"', '',
             f'/* the floors seen from space: {", ".join(kinds)} */',
             f'const uint16_t planet_colors[PLANET_COLORS] = {{']
    assert len(kinds) <= 32
    pal = [(r >> 3) | (g >> 3) << 5 | (b >> 3) << 10 for r, g, b in colors] + [0] * (32 - len(kinds))
    lines.append("    " + ", ".join(f"0x{c:04x}" for c in pal))
    lines.append("};")
    lines.append("")
    lines.append("/* PlanetGrid 3 tile of the port's sectors (SectorPresets) and the direction")
    lines.append(" * of its centre: column of the texture and height (x4096) */")
    lines.append("const PlanetSector planet_sectors[SECTOR_COUNT] = {")
    for name, sid in PRESETS:
        v = sectors.tiles[sid].v
        col = int(round((math.atan2(v[2], v[0]) % (2 * math.pi)) / (2 * math.pi) * TEX_W)) % TEX_W
        lines.append(f"    {{ {sid}, {col}, {int(round(v[1] * 4096))} }},   /* {name} */")
    lines.append("};")
    lines.append("")
    lines.append("/* atan(i / 256) in 1/8192 of a turn (planetview.c finds longitudes with it) */")
    lines.append("const uint16_t planet_atan[257] = {")
    at = [int(round(math.atan(i / 256) / (2 * math.pi) * 8192)) for i in range(257)]
    for i in range(0, 257, 16):
        lines.append("    " + ", ".join(str(x) for x in at[i:i + 16]) + ",")
    lines.append("};")
    lines.append("")
    lines.append("const uint16_t planet_tex[PLANET_TEX_H][PLANET_TEX_W] = {")
    t = tex.reshape(TEX_H, TEX_W)
    for r in range(TEX_H):
        lines.append("    {" + ",".join(str(int(x)) for x in t[r]) + "},")
    lines.append("};")
    with open(OUT, "w") as f:
        f.write("\n".join(lines) + "\n")

    # a flat picture of the texture to check it by eye
    if len(sys.argv) > 1:
        img = Image.new("RGB", (TEX_W, TEX_H))
        px = img.load()
        for r in range(TEX_H):
            for c in range(TEX_W):
                v = int(t[r, c])
                col = colors[v & 31]
                s = v >> 5
                edge = (c + 1 < TEX_W and int(t[r, c + 1]) >> 5 != s) or (r + 1 < TEX_H and int(t[r + 1, c]) >> 5 != s)
                if s in [p[1] for p in PRESETS]:
                    col = tuple((a + b) // 2 for a, b in zip(col, (255, 211, 127)))
                px[c, r] = tuple(x // 2 for x in col) if edge else col
        img.resize((TEX_W * 2, TEX_H * 4)).save(sys.argv[1])
    print(f"{len(kinds)} suelos: " + ", ".join(kinds))


if __name__ == "__main__":
    main()
