#!/usr/bin/env python3
"""Converts the original Serpulo sector maps (core/assets/maps/serpulo/*.msav)
to the DSi port's 64x64 world: source/core/sector_maps.c.

Every 64x64 cell takes the majority of the original tiles it covers (the
maps are 200 to 256 tiles wide): a static wall if half of them are walls,
else the most common floor; an ore if enough ore tiles fall in it. The
core and the enemy spawns are scaled down, and a path from every spawn
to the core is kept open. The sector's rules come from the map too: its
wave groups (rules.spawns), waveSpacing, winWave and loadout.

The y axis is flipped: the original's y grows upwards, the port's down.

Usage: python3 dsi/tools/convert_maps.py
"""
import heapq
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import msav  # noqa: E402

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
MAPS = os.path.join(ROOT, "core", "assets", "maps", "serpulo")
OUT = os.path.join(ROOT, "dsi", "source", "core", "sector_maps.c")
W = H = 64

# (map file, SectorId name, captureWave of SectorPresets.java, startWaveTimeMultiplier)
SECTORS = [
    ("groundZero", "GROUND_ZERO", 10, 3),
    ("frozenForest", "FROZEN_FOREST", 15, 2),
    ("crateredBattleground", "CRATERS", 20, 2),
    ("biomassFacility", "BIOMASS_FACILITY", 20, 2),
]

FLOORS = {
    "stone": "STONE", "crater-stone": "STONE", "dacite": "STONE", "metal-floor": "STONE",
    "metal-floor-damaged": "STONE", "metal-floor-2": "STONE", "metal-floor-5": "STONE",
    "dark-panel-3": "STONE", "dark-panel-4": "STONE",
    "sand-floor": "SAND", "darksand": "DARKSAND", "char": "DARKSAND",
    "basalt": "BASALT", "hotrock": "HOTROCK", "magmarock": "MAGMAROCK",
    "snow": "SNOW", "ice-snow": "SNOW", "ice": "ICE", "moss": "MOSS", "spore-moss": "MOSS",
    "deep-water": "DEEP_WATER", "tainted-water": "DEEP_WATER", "shallow-water": "SHALLOW_WATER",
    "sand-water": "SAND_WATER", "darksand-water": "DARKSAND_WATER", "darksand-tainted-water": "DARKSAND_WATER",
    "tar": "TAR",
}
ORE_FLOORS = {"STONE", "SAND", "DARKSAND"}   # FLOOR_ORE_COUNT: the floors ores are drawn on
ROCKS = {
    "stone-wall": "STONE", "dark-metal": "STONE",
    "snow-wall": "SNOW", "snow-pine": "SNOW",
    "ice-wall": "ICE",
    "spore-wall": "SPORE", "spore-pine": "SPORE", "spore-cluster": "SPORE", "white-tree": "SPORE",
    "white-tree-dead": "SPORE",
    "dune-wall": "DUNE", "sand-wall": "DUNE",
}
ORES = {"ore-copper": "COPPER", "ore-lead": "LEAD", "ore-coal": "COAL", "ore-titanium": "TITANIUM",
        "ore-thorium": "THORIUM", "ore-scrap": "SCRAP"}
UNITS = {"dagger", "mace", "fortress", "scepter", "reign", "nova", "pulsar", "quasar", "vela", "corvus",
         "crawler", "atrax", "spiroct", "arkyid", "toxopid", "flare", "horizon", "zenith", "antumbra",
         "eclipse", "mono", "poly", "mega", "quad", "oct"}
ITEMS = {"copper", "lead", "graphite", "sand", "coal", "titanium", "thorium", "scrap", "silicon",
         "metaglass", "plastanium", "phase-fabric", "surge-alloy", "spore-pod", "blast-compound", "pyratite"}
ITEM_IDS = {"phase-fabric": "PHASE_FABRIC", "surge-alloy": "SURGE_ALLOY", "spore-pod": "SPORE_POD",
            "blast-compound": "BLAST_COMPOUND"}
NEVER = 1000000


# ---------------------------------------------------------------- rules
def parse_hjson(s):
    """Arc's minimal JSON (unquoted keys and strings) to Python values."""
    pos = 0

    def ws():
        nonlocal pos
        while pos < len(s) and s[pos] in " \n\r\t":
            pos += 1

    def value():
        nonlocal pos
        ws()
        c = s[pos]
        if c == "{":
            pos += 1
            out = {}
            while True:
                ws()
                if s[pos] == "}":
                    pos += 1
                    return out
                k = token()
                ws()
                assert s[pos] == ":", s[pos - 20:pos + 20]
                pos += 1
                out[k] = value()
                ws()
                if s[pos] == ",":
                    pos += 1
        if c == "[":
            pos += 1
            out = []
            while True:
                ws()
                if s[pos] == "]":
                    pos += 1
                    return out
                out.append(value())
                ws()
                if s[pos] == ",":
                    pos += 1
        if c == '"':
            end = s.index('"', pos + 1)
            v = s[pos + 1:end]
            pos = end + 1
            return v
        t = token()
        try:
            return float(t) if any(ch in t for ch in ".eE") and not t.startswith("@") else int(t)
        except ValueError:
            return {"true": True, "false": False, "null": None}.get(t, t)

    def token():
        nonlocal pos
        start = pos
        while pos < len(s) and s[pos] not in ",:{}[]\n":
            pos += 1
        return s[start:pos].strip()

    return value()


def spawn_groups(rules):
    out = []
    for g in rules.get("spawns", []):
        t = g.get("type")
        if t not in UNITS:
            print(f"  aviso: unidad {t} no portada, se omite su grupo", file=sys.stderr)
            continue
        scaling = g.get("scaling", None)
        out.append(dict(
            type=t.upper(), begin=int(g.get("begin", 0)), end=int(g.get("end", NEVER)),
            amount=int(g.get("amount", 1)), spacing=max(1, int(g.get("spacing", 1))),
            max=int(g.get("max", 40)),
            scaling_x10=NEVER if scaling is None else max(1, round(float(scaling) * 10)),
            shield_scaling=round(float(g.get("shieldScaling", 0))), shields=round(float(g.get("shields", 0)))))
    return out


# ---------------------------------------------------------------- tiles
def crop(m):
    """The square of the original map that becomes the 64x64 port map: the
    playable part (everything that is not a static wall) with a margin.
    Most sector maps are walls around a smaller area, so this keeps their
    corridors wider than scaling the whole map."""
    w, h = m["w"], m["h"]
    xs = [i % w for i, b in enumerate(m["block"]) if b not in ROCKS]
    ys = [i // w for i, b in enumerate(m["block"]) if b not in ROCKS]
    bx0, bx1, by0, by1 = min(xs), max(xs) + 1, min(ys), max(ys) + 1
    size = min(max(w, h), max(W, bx1 - bx0 + 4, by1 - by0 + 4))
    x0 = max(0, min(w - size, (bx0 + bx1 - size) // 2)) if size <= w else (w - size) // 2
    y0 = max(0, min(h - size, (by0 + by1 - size) // 2)) if size <= h else (h - size) // 2
    m["view"] = (x0, y0, size)


def downscale(m):
    w, h = m["w"], m["h"]
    floor, ore, block = m["floor"], m["ore"], m["block"]
    vx, vy, size = m["view"]
    cells = []
    for cy in range(H):
        row = []
        for cx in range(W):
            # the original tiles of this cell; port y 0 = the map's top
            x0, x1 = vx + cx * size // W, vx + (cx + 1) * size // W
            y1, y0 = vy + size - cy * size // H, vy + size - (cy + 1) * size // H
            floors, rocks, ores, n = {}, {}, {}, 0
            for y in range(y0, y1):
                for x in range(x0, x1):
                    n += 1
                    if not (0 <= x < w and 0 <= y < h):   # outside the map: wall
                        rocks[None] = rocks.get(None, 0) + 1
                        continue
                    i = y * w + x
                    b = block[i]
                    if b in ROCKS:
                        rocks[ROCKS[b]] = rocks.get(ROCKS[b], 0) + 1
                        continue
                    f = FLOORS.get(floor[i])
                    if f is None:
                        print(f"  aviso: suelo {floor[i]} sin equivalente: piedra", file=sys.stderr)
                        f = FLOORS[floor[i]] = "STONE"
                    floors[f] = floors.get(f, 0) + 1
                    if ore[i] in ORES:
                        ores[ORES[ore[i]]] = ores.get(ORES[ore[i]], 0) + 1
            wall = sum(rocks.values())
            cell = dict(wallfrac=wall / n)
            if wall * 2 >= n:
                styles = {k: v for k, v in rocks.items() if k}
                cell["rock"] = max(styles, key=styles.get) if styles else "STONE"
            f = max(floors, key=floors.get) if floors else "STONE"
            cell["floor"] = f
            if ores:
                o = max(ores, key=ores.get)
                # an ore cell when an eighth of the cell is that ore
                if ores[o] * 8 >= n and "WATER" not in f and f != "TAR":
                    cell["ore"] = o
                    if f not in ORE_FLOORS:
                        cell["floor"] = "STONE"
            row.append(cell)
        cells.append(row)
    return cells


def to_cell(m, x, y):
    vx, vy, size = m["view"]
    return (max(0, min(W - 1, (x - vx) * W // size)),
            max(0, min(H - 1, (vy + size - 1 - y) * H // size)))


def clear(cells, cx, cy, r):
    for y in range(cy - r, cy + r + 1):
        for x in range(cx - r, cx + r + 1):
            if 0 <= x < W and 0 <= y < H:
                cells[y][x].pop("rock", None)
                if "DEEP" in cells[y][x]["floor"]:
                    cells[y][x]["floor"] = "STONE"


def open_path(cells, start, goal):
    """The cheapest way through (walls cost by how much of the cell was
    wall): its walls are removed, so enemies can always reach the core."""
    def cost(x, y):
        c = cells[y][x]
        return 1 + (40 * c["wallfrac"] if "rock" in c else 0) + (20 if "DEEP" in c["floor"] else 0)
    dist, prev = {start: 0}, {}
    q = [(0, start)]
    while q:
        d, p = heapq.heappop(q)
        if p == goal:
            break
        if d > dist[p]:
            continue
        x, y = p
        for nx, ny in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
            if 0 <= nx < W and 0 <= ny < H:
                nd = d + cost(nx, ny)
                if nd < dist.get((nx, ny), 1e18):
                    dist[(nx, ny)] = nd
                    prev[(nx, ny)] = p
                    heapq.heappush(q, (nd, (nx, ny)))
    p, opened = goal, 0
    while p != start:
        c = cells[p[1]][p[0]]
        if "rock" in c or "DEEP" in c["floor"]:
            opened += 1
        c.pop("rock", None)
        if "DEEP" in c["floor"]:
            c["floor"] = "SHALLOW_WATER"
        p = prev[p]
    return opened


# ---------------------------------------------------------------- output
def convert(name, sid, capture, start_mult):
    m = msav.read(os.path.join(MAPS, name + ".msav"))
    rules = parse_hjson(m["meta"]["rules"])
    crop(m)
    cells = downscale(m)
    cores = [(x, y) for x, y, b, team, _ in m["buildings"] if b.startswith("core") and team == 1]
    # several cores (the craters): the first one placed in the map
    core = to_cell(m, *cores[0])
    core = (max(2, min(W - 3, core[0])), max(2, min(H - 3, core[1])))
    clear(cells, core[0], core[1], 2)
    for y in range(core[1] - 1, core[1] + 2):
        for x in range(core[0] - 1, core[0] + 2):
            cells[y][x].pop("ore", None)
    spawns = []
    for i, o in enumerate(m["ore"]):
        if o == "spawn":
            s = to_cell(m, i % m["w"], i // m["w"])
            if s not in spawns:
                spawns.append(s)
    spawns = spawns[:4]
    opened = 0
    for s in spawns:
        clear(cells, s[0], s[1], 1)
        opened += open_path(cells, s, core)
    spacing = int(rules.get("waveSpacing", 2 * 60 * 60))
    loadout = {}
    for st in rules.get("loadout", [{"item": "copper", "amount": 100}]):
        if st["item"] in ITEMS:
            loadout[st["item"]] = int(st["amount"])
    groups = spawn_groups(rules)
    print(f"{name}: {m['w']}x{m['h']}, recorte {m['view'][2]}x{m['view'][2]} -> 64x64, nucleo {core}, apariciones {spawns}, "
          f"{len(groups)} grupos, oleada cada {spacing} ticks, captura en {capture}, "
          f"{opened} casillas abiertas en el camino")

    tiles, ores = [], []
    rock_ids = {"STONE": 0, "SNOW": 1, "ICE": 2, "SPORE": 3, "DUNE": 4}
    for row in cells:
        for c in row:
            v = f"FLOOR_{c['floor']}"
            if "rock" in c:
                v += f" | ROCK_CELL({rock_ids[c['rock']]})"
            tiles.append(v)
            ores.append(f"ORE_{c['ore']}" if "ore" in c else "0")
    lines = [f"/* {name}.msav ({m['w']}x{m['h']}) */",
             f"static const uint8_t {name}_tiles[WORLD_W * WORLD_H] = {{"]
    for y in range(H):
        lines.append("    " + ", ".join(tiles[y * W:(y + 1) * W]) + ",")
    lines.append("};")
    lines.append(f"static const uint8_t {name}_ores[WORLD_W * WORLD_H] = {{")
    for y in range(H):
        lines.append("    " + ", ".join(ores[y * W:(y + 1) * W]) + ",")
    lines.append("};")
    lines.append(f"static const SpawnGroup {name}_groups[] = {{")
    for g in groups:
        lines.append(f"    {{ UNIT_{g['type']}, {g['begin']}, {g['end']}, {g['amount']}, {g['spacing']}, {g['max']}, "
                     f"{g['scaling_x10']}, {g['shield_scaling']}, {g['shields']} }},")
    lines.append("};")
    item_id = lambda i: "ITEM_" + ITEM_IDS.get(i, i.upper())
    load = ", ".join(f"[{item_id(i)}] = {a}" for i, a in loadout.items())
    entry = (f"    [SECTOR_{sid}] = {{ {name}_tiles, {name}_ores, {core[0]}, {core[1]}, {len(spawns)}, "
             f"{{ {', '.join(str(s[0]) for s in spawns)} }}, {{ {', '.join(str(s[1]) for s in spawns)} }},\n"
             f"        {name}_groups, (int)(sizeof({name}_groups) / sizeof({name}_groups[0])), {spacing}, "
             f"{spacing * start_mult}, {capture}, {{ {load} }} }},")
    return "\n".join(lines), entry


def main():
    parts, entries = [], []
    for s in SECTORS:
        p, e = convert(*s)
        parts.append(p)
        entries.append(e)
    with open(OUT, "w") as f:
        f.write("/*\n * GENERATED by dsi/tools/convert_maps.py from core/assets/maps/serpulo: do not edit.\n"
                " * The original sector maps reduced to 64x64 and their rules.\n *\n"
                " * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.\n */\n")
        f.write('#include "sector.h"\n\n')
        f.write("#define ROCK_CELL(style) (((style) + 1) << 4)\n\n")
        f.write("\n\n".join(parts))
        f.write("\n\nconst SectorMap sector_maps[SECTOR_COUNT] = {\n")
        f.write("\n".join(entries))
        f.write("\n};\n")


if __name__ == "__main__":
    main()
