#!/usr/bin/env python3
"""Converts the original Serpulo sector maps (core/assets/maps/serpulo/*.msav)
to the DSi port's world: source/core/sector_maps.c.

The maps keep their size (200 to 256 tiles a side), tile by tile: each
floor, static wall and ore becomes the port's nearest one. The core and
the enemy spawns stay where they are, and a path from every spawn to the
core is kept open (it already is in the original maps). The tiles are
run-length coded, so the four maps take little room in the ROM. The
sector's rules come from the map too: its wave groups (rules.spawns),
waveSpacing, winWave and loadout.

The buildings of the map come too: the abandoned ones (Team.derelict:
ruined walls, conveyors, drills, turrets...) and the few of ours some maps
start with; the world processors and the core are left out.

The y axis is flipped: the original's y grows upwards, the port's down.

Usage: python3 dsi/tools/convert_maps.py
"""
import heapq
import os
import random
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import msav  # noqa: E402

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
MAPS = os.path.join(ROOT, "core", "assets", "maps", "serpulo")
OUT = os.path.join(ROOT, "dsi", "source", "core", "sector_maps.c")
W = H = 256   # WORLD_W, WORLD_H: the largest map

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
def tiles_of(m):
    """cells[y][x] of the map (port y 0 = the map's top)"""
    w, h = m["w"], m["h"]
    floor, ore, block = m["floor"], m["ore"], m["block"]
    cells = []
    for cy in range(h):
        row = []
        for cx in range(w):
            i = (h - 1 - cy) * w + cx
            b = block[i]
            f = FLOORS.get(floor[i])
            if f is None:
                print(f"  aviso: suelo {floor[i]} sin equivalente: piedra", file=sys.stderr)
                f = FLOORS[floor[i]] = "STONE"
            cell = dict(floor=f)
            if b in ROCKS:
                cell["rock"] = ROCKS[b]
            o = ORES.get(ore[i])
            if o and "WATER" not in f and f != "TAR":
                cell["ore"] = o   # over its own floor, like the original
            row.append(cell)
        cells.append(row)
    return cells


# ScatterFilter boulders (the map's genfilters): the props the port draws,
# by their names and old aliases
BOULDERS = {"boulder", "rock", "snow-boulder", "snowrock", "sand-boulder", "basalt-boulder"}


def scatter_boulders(name, m, cells):
    """Map.genfilters: a scatter filter puts its prop on `chance` of the
    free tiles of its floor when the map loads (at random: the filters keep
    no seed). Here once, with a seed per map; the floor decides which
    boulder the DS draws."""
    flt = parse_hjson(m["meta"].get("genfilters", "[]")) or []
    rng = random.Random(name)
    w, h = m["w"], m["h"]
    floors = {"sand": "sand-floor"}
    for f in flt:
        if f.get("block") not in BOULDERS:
            continue
        onto, chance = floors.get(f.get("flooronto"), f.get("flooronto")), float(f.get("chance", 0.013))
        for cy in range(h):
            for cx in range(w):
                i = (h - 1 - cy) * w + cx
                c = cells[cy][cx]
                if m["floor"][i] == onto and m["block"][i] == "air" and "rock" not in c and rng.random() <= chance:
                    c["boulder"] = True


def to_cell(m, x, y):
    return (x, m["h"] - 1 - y)


def clear(cells, cx, cy, r):
    for y in range(cy - r, cy + r + 1):
        for x in range(cx - r, cx + r + 1):
            if 0 <= y < len(cells) and 0 <= x < len(cells[0]):
                cells[y][x].pop("rock", None)
                if "DEEP" in cells[y][x]["floor"]:
                    cells[y][x]["floor"] = "STONE"


def open_path(cells, start, goal):
    """The cheapest way through (walls cost the most): its walls are
    removed, so enemies can always reach the core."""
    h, w = len(cells), len(cells[0])

    def cost(x, y):
        c = cells[y][x]
        return 1 + (40 if "rock" in c else 0) + (20 if "DEEP" in c["floor"] else 0)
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
            if 0 <= nx < w and 0 <= ny < h:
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
def rle(values):
    """runs of the same byte: (length - 1, byte), up to 256 long"""
    out, i = [], 0
    while i < len(values):
        j = i
        while j < len(values) and j - i < 256 and values[j] == values[i]:
            j += 1
        out += [j - i - 1, values[i]]
        i = j
    return out


def enum_values(name, prefix):
    """the values of a C enum of content.h (in order, no explicit values)"""
    src = open(os.path.join(ROOT, "dsi", "source", "core", "content.h")).read()
    body = re.search(r"typedef enum\s*\{([^}]*)\}\s*" + name + ";", src).group(1)
    body = re.sub(r"/\*.*?\*/", "", body, flags=re.S)
    out, n = {}, 0
    for part in body.split(","):
        part = part.strip()
        if not part:
            continue
        if "=" in part:
            k, v = (t.strip() for t in part.split("=", 1))
            n = int(v, 0)
        else:
            k = part
        if k.startswith(prefix):
            out[k] = n
        n += 1
    return out

def block_ids():
    """the original's block names (content.c's first field) -> (BLOCK_*, size)"""
    src = open(os.path.join(ROOT, "dsi", "source", "core", "content.c")).read()
    out = {}
    # { name, label, buildable, rotatable, size, ...
    for m in re.finditer(r'\[(BLOCK_\w+)\]\s*=\s*\{\s*"([\w-]+)",\s*"[^"]*",\s*\d+,\s*\d+,\s*(\d+)', src):
        out.setdefault(m.group(2), (m.group(1), int(m.group(3))))
    return out


def map_buildings(m, cells, core):
    """the map's buildings but the core and the world processors: their
    origins (top left) in the port's axes, and whether they are derelict"""
    ids, out, skipped = block_ids(), [], {}
    for (x, y, b, team, rot) in m["buildings"]:
        if b.startswith("core") or b == "world-processor" or team not in (0, 1):
            continue
        if b not in ids:
            skipped[b] = skipped.get(b, 0) + 1
            continue
        bid, size = ids[b]
        off = (size - 1) // 2
        # the original covers x - off .. x - off + size - 1, and the same in y (upwards)
        ox, oy = x - off, m["h"] - 1 - (y - off + size - 1)
        tiles = [(ox + dx, oy + dy) for dy in range(size) for dx in range(size)]
        if any(not (0 <= tx < m["w"] and 0 <= ty < m["h"]) or "rock" in cells[ty][tx] or
               abs(tx - core[0]) <= 1 and abs(ty - core[1]) <= 1 for tx, ty in tiles):
            skipped[b] = skipped.get(b, 0) + 1
            continue
        for tx, ty in tiles:
            cells[ty][tx].pop("boulder", None)
        # rotation 1 is up in both (the port's y grows down: dir 1 is dy -1)
        out.append((ox, oy, bid, rot & 3, 1 if team == 0 else 0))
    if skipped:
        print("  edificios sin pasar:", skipped)
    return out


def convert(name, sid, capture, start_mult):
    m = msav.read(os.path.join(MAPS, name + ".msav"))
    rules = parse_hjson(m["meta"]["rules"])
    assert m["w"] <= W and m["h"] <= H, name
    cells = tiles_of(m)
    scatter_boulders(name, m, cells)
    cores = [(x, y) for x, y, b, team, _ in m["buildings"] if b.startswith("core") and team == 1]
    # several cores (the craters): the first one placed in the map
    core = to_cell(m, *cores[0])
    core = (max(2, min(m["w"] - 3, core[0])), max(2, min(m["h"] - 3, core[1])))
    clear(cells, core[0], core[1], 2)
    for y in range(core[1] - 1, core[1] + 2):
        for x in range(core[0] - 1, core[0] + 2):
            cells[y][x].pop("ore", None)
            cells[y][x].pop("boulder", None)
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
    buildings = map_buildings(m, cells, core)
    spacing = int(rules.get("waveSpacing", 2 * 60 * 60))
    loadout = {}
    for st in rules.get("loadout", [{"item": "copper", "amount": 100}]):
        if st["item"] in ITEMS:
            loadout[st["item"]] = int(st["amount"])
    groups = spawn_groups(rules)
    print(f"  {len(buildings)} edificios ({sum(b[4] for b in buildings)} abandonados)")
    print(f"{name}: {m['w']}x{m['h']}, nucleo {core}, apariciones {spawns}, "
          f"{len(groups)} grupos, oleada cada {spacing} ticks, captura en {capture}, "
          f"{opened} casillas abiertas en el camino")

    rock_ids = {"STONE": 0, "SNOW": 1, "ICE": 2, "SPORE": 3, "DUNE": 4}
    floor_ids, ore_ids = enum_values("FloorId", "FLOOR_"), enum_values("OreId", "ORE_")
    tiles, ores = [], []
    for row in cells:
        for c in row:
            v = floor_ids["FLOOR_" + c["floor"]]
            if "rock" in c:
                v |= (rock_ids[c["rock"]] + 1) << 4
            tiles.append(v)
            # the second pass: the ore, and 0x80 for a boulder (TILE_BOULDER)
            ores.append((ore_ids["ORE_" + c["ore"]] if "ore" in c else 0) | (0x80 if c.get("boulder") else 0))
    data = rle(tiles) + rle(ores)
    print(f"  {len(data)} bytes comprimido ({2 * len(tiles)} sin comprimir)")
    lines = [f"/* {name}.msav ({m['w']}x{m['h']}): the tiles, then the ores, run-length coded */",
             f"static const uint8_t {name}_data[{len(data)}] = {{"]
    for i in range(0, len(data), 24):
        lines.append("    " + ", ".join(str(v) for v in data[i:i + 24]) + ",")
    lines.append("};")
    lines.append(f"static const MapBuilding {name}_buildings[] = {{")
    for i in range(0, len(buildings), 4):
        lines.append("    " + " ".join(f"{{ {x}, {y}, {b}, {r}, {d} }}," for x, y, b, r, d in buildings[i:i + 4]))
    lines.append("};")
    lines.append(f"static const SpawnGroup {name}_groups[] = {{")
    for g in groups:
        lines.append(f"    {{ UNIT_{g['type']}, {g['begin']}, {g['end']}, {g['amount']}, {g['spacing']}, {g['max']}, "
                     f"{g['scaling_x10']}, {g['shield_scaling']}, {g['shields']} }},")
    lines.append("};")
    item_id = lambda i: "ITEM_" + ITEM_IDS.get(i, i.upper())
    load = ", ".join(f"[{item_id(i)}] = {a}" for i, a in loadout.items())
    entry = (f"    [SECTOR_{sid}] = {{ {name}_data, {m['w']}, {m['h']}, {core[0]}, {core[1]}, {len(spawns)}, "
             f"{{ {', '.join(str(s[0]) for s in spawns)} }}, {{ {', '.join(str(s[1]) for s in spawns)} }},\n"
             f"        {name}_groups, (int)(sizeof({name}_groups) / sizeof({name}_groups[0])), {spacing}, "
             f"{spacing * start_mult}, {capture}, {{ {load} }},\n"
             f"        {name}_buildings, (int)(sizeof({name}_buildings) / sizeof({name}_buildings[0])) }},")
    return "\n".join(lines), entry


def main():
    parts, entries = [], []
    for s in SECTORS:
        p, e = convert(*s)
        parts.append(p)
        entries.append(e)
    with open(OUT, "w") as f:
        f.write("/*\n * GENERATED by dsi/tools/convert_maps.py from core/assets/maps/serpulo: do not edit.\n"
                " * The original sector maps, tile by tile, and their rules.\n *\n"
                " * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.\n */\n")
        f.write('#include "sector.h"\n\n')
        f.write("\n\n".join(parts))
        f.write("\n\nconst SectorMap sector_maps[SECTOR_COUNT] = {\n")
        f.write("\n".join(entries))
        f.write("\n};\n")


if __name__ == "__main__":
    main()
