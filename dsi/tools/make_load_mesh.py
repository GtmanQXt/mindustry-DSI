#!/usr/bin/env python3
"""The wireframe planet of the original's loading screen (LoadRenderer:
MeshBuilder.buildPlanetGrid(PlanetGrid.create(2)) seen by a Camera3D at
(2, 0, 2) looking at the middle, fov 42), as 2D lines for loadview.c.

PlanetGrid is ported from core/src/mindustry/graphics/g3d/PlanetGrid.java.
Prints the C table of the side facing the camera: each line's ends in 1/100 of the circle's radius
(the viewport's half size), y up.

    python3 dsi/tools/make_load_mesh.py
"""
import math

X, Z = -0.525731112119133606, -0.850650808352039932
I_TILES = [(-X, 0, Z), (X, 0, Z), (-X, 0, -Z), (X, 0, -Z), (0, Z, X), (0, Z, -X), (0, -Z, X), (0, -Z, -X),
           (Z, X, 0), (-Z, X, 0), (Z, -X, 0), (-Z, -X, 0)]
I_TILES_P = [[9, 4, 1, 6, 11], [4, 8, 10, 6, 0], [11, 7, 3, 5, 9], [2, 7, 10, 8, 5],
             [9, 5, 8, 1, 0], [2, 3, 8, 4, 9], [0, 1, 10, 7, 11], [11, 6, 10, 3, 2],
             [5, 3, 10, 1, 4], [2, 5, 4, 0, 11], [3, 7, 6, 1, 8], [7, 2, 9, 0, 6]]


class Tile:
    def __init__(self, i, n):
        self.id, self.n = i, n
        self.v = None
        self.tiles = [None] * n
        self.corners = [None] * n


class Corner:
    def __init__(self, i):
        self.id = i
        self.v = None
        self.tiles = [None] * 3
        self.corners = [None] * 3


class Grid:
    def __init__(self, size):
        self.size = size
        self.tiles = [Tile(i, 5 if i < 12 else 6) for i in range(10 * 3 ** size + 2)]
        self.corners = [Corner(i) for i in range(20 * 3 ** size)]


def pos(t, n):
    for i in range(t.n):
        if t.tiles[i] is n:
            return i
    return -1


def pos_c(t, c):
    for i in range(t.n):
        if t.corners[i] is c:
            return i
    return -1


def norm(v):
    l = math.sqrt(sum(a * a for a in v))
    return tuple(a / l for a in v)


def add_corner(cid, g, t1, t2, t3):
    c = g.corners[cid]
    t = [g.tiles[t1], g.tiles[t2], g.tiles[t3]]
    c.v = norm(tuple(t[0].v[k] + t[1].v[k] + t[2].v[k] for k in range(3)))
    for i in range(3):
        t[i].corners[pos(t[i], t[(i + 2) % 3])] = c
        c.tiles[i] = t[i]


def initial():
    g = Grid(0)
    for t in g.tiles:
        t.v = I_TILES[t.id]
        for k in range(5):
            t.tiles[k] = g.tiles[I_TILES_P[t.id][k]]
    for i in range(5):
        add_corner(i, g, 0, I_TILES_P[0][(i + 4) % 5], I_TILES_P[0][i])
    for i in range(5):
        add_corner(i + 5, g, 3, I_TILES_P[3][(i + 4) % 5], I_TILES_P[3][i])
    for cid, a, b, c in [(10, 10, 1, 8), (11, 1, 10, 6), (12, 6, 10, 7), (13, 6, 7, 11), (14, 11, 7, 2),
                         (15, 11, 2, 9), (16, 9, 2, 5), (17, 9, 5, 4), (18, 4, 5, 8), (19, 4, 8, 1)]:
        add_corner(cid, g, a, b, c)
    for c in g.corners:
        for k in range(3):
            c.corners[k] = c.tiles[k].corners[(pos_c(c.tiles[k], c) + 1) % 5]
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
    nc = 0
    for n in prev.tiles:
        t = g.tiles[n.id]
        for k in range(t.n):
            add_corner(nc, g, t.id, t.tiles[(k + t.n - 1) % t.n].id, t.tiles[k].id)
            nc += 1
    for c in g.corners:
        for k in range(3):
            c.corners[k] = c.tiles[k].corners[(pos_c(c.tiles[k], c) + 1) % c.tiles[k].n]
    return g


def main():
    g = initial()
    for _ in range(2):
        g = subdivided(g)
    lines = set()
    for t in g.tiles:
        for i in range(t.n):
            a, b = t.corners[i].id, t.corners[(i + 1) % t.n].id
            lines.add((min(a, b), max(a, b)))
    # Camera3D: at (2, 0, 2), looking at the middle, up y, fov 42 (vertical)
    cam = (2.0, 0.0, 2.0)
    d = norm((-2.0, 0.0, -2.0))
    up = (0.0, 1.0, 0.0)
    right = norm((d[1] * up[2] - d[2] * up[1], d[2] * up[0] - d[0] * up[2], d[0] * up[1] - d[1] * up[0]))
    up = (right[1] * d[2] - right[2] * d[1], right[2] * d[0] - right[0] * d[2], right[0] * d[1] - right[1] * d[0])
    f = 1 / math.tan(math.radians(42) / 2)

    def project(v):
        p = tuple(v[k] - cam[k] for k in range(3))
        depth = sum(p[k] * d[k] for k in range(3))
        x = sum(p[k] * right[k] for k in range(3)) * f / depth
        y = sum(p[k] * up[k] for k in range(3)) * f / depth
        return round(x * 100), round(y * 100)

    # only the near side: at the DS's size (a circle 30 px wide) both sides
    # of the wireframe run together into a blot
    out = []
    for a, b in sorted(lines):
        va, vb = g.corners[a].v, g.corners[b].v
        if sum((va[k] + vb[k]) * cam[k] for k in range(3)) <= 0:
            continue
        out.append(project(va) + project(vb))
    print("/* GENERATED by dsi/tools/make_load_mesh.py: PlanetGrid.create(2) as the")
    print(" * loading screen's camera sees it, in 1/100 of the circle's radius, y up */")
    print("#define LOAD_MESH_LINES %d" % len(out))
    print("static const int8_t load_mesh[LOAD_MESH_LINES][4] = {")
    for i in range(0, len(out), 6):
        print("    " + " ".join("{ %d, %d, %d, %d }," % e for e in out[i:i + 6]))
    print("};")


if __name__ == "__main__":
    main()
