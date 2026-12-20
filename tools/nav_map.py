#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Joins the game's navigation meshes, its tables of rooms and the story rules into one map per area, and checks it.

    nav_map.py UNPACKED LAYOUT RULES OUTPUT_FOLDER [--log PLAYLOG]

Output: one file per area, {points, cells: [[points, links, room, kind]], doors, things}. It is game data and holds spoilers: never publish.
"""
import argparse
import heapq
import json
import math
import pathlib
import re
from collections import Counter, defaultdict

import numpy as np

import collision
import re_files
import walk_files

KINDS = ("Door", "Ladder_Upper", "Ladder_Lower", "Edge_Upper", "Edge_Lower", "SewerSideway")
BODY = 0.6        # a thing this near to a cell counts as standing in it
REACH = 1.6       # as far as the player can take or use something from a cell


def inside(p, corners):
    sides = [(b[0] - a[0]) * (p[2] - a[2]) - (b[2] - a[2]) * (p[0] - a[0]) for a, b in zip(corners, corners[1:] + corners[:1])]
    return all(s >= -1e-6 for s in sides) or all(s <= 1e-6 for s in sides)


def off_line(p, a, b):
    dx, dz = b[0] - a[0], b[2] - a[2]
    t = max(0, min(1, ((p[0] - a[0]) * dx + (p[2] - a[2]) * dz) / (dx * dx + dz * dz or 1)))
    return math.hypot(p[0] - a[0] - t * dx, p[2] - a[2] - t * dz)


class Area:
    """The walkable cells of one area, with rooms. Height: a cell belongs to a point if it is up to `down` below it and `up` above."""

    def __init__(self, name, aimap):
        self.name, layer = name, aimap.layers[0]
        self.corners = [[layer.points[i] for i in n["points"]] for n in layer.nodes]
        self.middle = [tuple(sum(c[i] for c in cs) / len(cs) for i in range(3)) for cs in self.corners]
        self.kind = [next((k for k in KINDS if k in aimap.names(n["attributes"])), "") for n in layer.nodes]
        self.links = defaultdict(dict)  # cell: {cell: metres}
        for a, b, _, _ in layer.links: self.links[a][b] = self.links[b][a] = math.dist(self.middle[a], self.middle[b])
        self.grid = defaultdict(list)
        for i, cs in enumerate(self.corners):
            for x in range(math.floor(min(c[0] for c in cs) - 2), math.floor(max(c[0] for c in cs) + 2) + 1):
                for z in range(math.floor(min(c[2] for c in cs) - 2), math.floor(max(c[2] for c in cs) + 2) + 1): self.grid[x, z].append(i)
        self.piece = self.pieces()

    def find_rooms(self, c):
        """The room of a cell is that of the floor under it. The game's own table (mapstructure) was made for an older mesh: its numbers do not fit.
        Cells without one are asked again with the floors of the other areas: the rooms of one floor can belong to two areas."""
        if not hasattr(self, "room"): self.room, self.floor = [None] * len(self.middle), [None] * len(self.middle)
        rooms = [re.search(r"/environments/([a-z0-9_]+?)(?:\.scn|/)", s[3]) for s in c.sources]
        rooms = [m and m[1] for m in rooms]
        floor = np.array([rooms[o] is not None for o in c.owner], bool)
        triangles, owner = c.triangles[floor], c.owner[floor]
        low, high = triangles.min(1), triangles.max(1)
        for cell, middle in enumerate(self.middle):
            if self.room[cell]: continue
            m = np.array(middle)
            near = (low[:, 0] <= m[0]) & (high[:, 0] >= m[0]) & (low[:, 2] <= m[2]) & (high[:, 2] >= m[2])
            way, i = collision.cast(m + [0, 0.5, 0], np.array([0.0, -1.0, 0.0]), triangles[near]) if near.any() else (None, None)
            if way is not None and way < 2: self.room[cell], self.floor[cell] = rooms[owner[near][i]], way - 0.5  # floor: how far it is below the cell

    def pieces(self):
        piece, number = {}, 0
        for start in range(len(self.corners)):
            if start in piece: continue
            todo, piece[start] = [start], number
            while todo:
                for n in self.links[todo.pop()]:
                    if n not in piece: piece[n] = number; todo.append(n)
            number += 1
        return piece

    def cell(self, p, down=2.2, up=0.6):
        """(distance, cell) of the nearest cell whose floor fits the height of the point"""
        best = 99.0, -1
        for i in self.grid.get((math.floor(p[0]), math.floor(p[2])), ()):
            cs = self.corners[i]
            if not min(c[1] for c in cs) - up <= p[1] <= max(c[1] for c in cs) + down: continue
            away = 0.0 if inside(p, cs) else min(off_line(p, a, b) for a, b in zip(cs, cs[1:] + cs[:1]))
            height = abs(self.middle[i][1] - p[1]) * 1e-3  # two floors in reach: the nearer one
            best = min(best, (away + height, i))
        return best

    def far(self, start, closed=frozenset()):
        """Metres to every cell that can be reached"""
        known, todo = {}, [(0.0, start)]
        while todo:
            way, i = heapq.heappop(todo)
            if i in known: continue
            known[i] = way
            for n, d in self.links[i].items():
                if n not in known and n not in closed: heapq.heappush(todo, (way + d, n))
        return known


def location(scene):
    """rpd for .../location/rpd/... and .../scenariono/rpd/..."""
    m = re.search(r"/(?:location|scenariono)/([a-z0-9_]+)/", scene)
    return m and m[1]


def area_name(path):
    """One mesh is named after its area without "location_" """
    m = re.fullmatch(r"(?:location|aimap)_(\w+)\.aimap\.41", path.name)
    return m and m[1]


def aimap_file(root, name):
    return next(p for p in (root / "sectionroot/leveldesign/aimap").glob(f"*_{name}.aimap.41") if area_name(p) == name)


def main_game(scene): return "/rogue/" not in scene and "/test" not in scene and not re.search(r"level_(?!100)\d", scene)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for name in ("unpacked", "layout", "rules", "output"): parser.add_argument(name, type=pathlib.Path)
    parser.add_argument("--log")
    o = parser.parse_args()
    types, root = re_files.Types(o.layout), o.unpacked / "natives/stm"
    objects = [x for x in json.loads(o.rules.read_text())["objects"] if main_game(x["scene"])]
    solid = {p.name: collision.load_area(root, types, p.name) for p in sorted((root / "objectroot/scene/location").iterdir()) if (p / "environments").exists()}
    o.output.mkdir(parents=True, exist_ok=True)
    for path in sorted((root / "sectionroot/leveldesign/aimap").glob("*.aimap.41")):
        name = area_name(path)
        if not name: continue
        if not (root / "objectroot/scene/location" / name).exists(): continue  # the maps of single enemies
        area = Area(name, walk_files.AIMap(path.read_bytes(), types))
        for other in [name] + [n for n in solid if n != name]: area.find_rooms(solid[other])
        mine = [x for x in objects if location(x["scene"]) == name]
        things, doors, placeless = [], [], 0
        for x in mine:
            for kind in ("item", "triggers"):
                if kind in x:
                    at = x["at"] if any(x["at"]) else next(iter(x.get("bodies", {}).values()), None)  # controls without a place: that of what they move
                    if at is None: placeless += 1; continue
                    away, cell = area.cell(at)
                    things.append({"name": x["name"], "kind": kind, "at": at, "cell": cell, "away": round(away, 2)})
            if x.get("locks"):
                for body, at in x.get("bodies", {}).items():
                    away, cell = area.cell(at)
                    cells = [i for i in area.grid.get((math.floor(at[0]), math.floor(at[2])), ()) if area.kind[i] == "Door" and math.dist(area.middle[i], at) < 1.5]
                    doors.append({"name": body, "control": x["name"], "at": at, "cells": cells, "away": round(away, 2), "locks": x["locks"]})
        (o.output / f"{name}.json").write_text(json.dumps({"points": area.corners, "cells": [[sorted(area.links[i]), area.room[i], area.kind[i]] for i in range(len(area.corners))], "doors": doors, "things": things}))
        sizes = Counter(area.piece.values())
        print(f"\n{name}: {len(area.corners)} cells, {sum(r is not None for r in area.room)} with a room (floor below by {np.median([f for f in area.floor if f is not None]):.2f} m in the middle), {len(set(area.room) - {None})} rooms, pieces {[n for _, n in sizes.most_common(8)]}")
        print(f"  kinds {dict(Counter(k for k in area.kind if k))}")
        for kind in ("item", "triggers"):
            some = [t for t in things if t["kind"] == kind]
            far = [t for t in some if t["away"] > REACH]
            print(f"  {kind}: {len(some)}, in a cell {sum(t['away'] <= BODY for t in some)}, in reach {sum(BODY < t['away'] <= REACH for t in some)}, too far {len(far)}", [(t["name"], t["at"], t["away"]) for t in far[:4]])
        print(f"  without any place {placeless}; locked doors {len(doors)}: with door cells {sum(bool(d['cells']) for d in doors)}, without {[(d['name'], d['at'], d['away']) for d in doors if not d['cells']][:4]}")
        for body, n in sizes.most_common(6)[1:]:
            rooms = {area.room[i] for i in area.piece if area.piece[i] == body}
            print(f"    piece of {n} cells: rooms {sorted(r or "?" for r in rooms)[:6]}, things {sum(area.piece.get(t['cell']) == body for t in things)}")
        if o.log and name == "gasstation2": replay(o.log, area)  # the only area walked so far


def replay(log, area):
    """Was the player always on the map, and how long is the way found between places of the walk?"""
    walk = []
    for line in open(log, encoding="utf-8", errors="replace"):
        x = line.split()
        if len(x) > 4 and x[1] == "S" and math.hypot(float(x[2]), float(x[4])) > 1: walk.append(tuple(float(v) for v in x[2:5]))
    spots = [area.cell(p) for p in walk]
    off = sorted(a for a, _ in spots)
    print(f"  real walk: {len(walk)} places, {sum(a < 0.01 for a in off)} on the map, farthest from it {off[-1]:.2f} m")
    walked, a = 0.0, 0
    step = len(walk) // 6
    for b in range(step, len(walk), step):
        walked = sum(math.dist(p, q) for p, q in zip(walk[b - step:b], walk[b - step + 1:b + 1]))
        way = area.far(spots[b - step][1]).get(spots[b][1])
        print(f"    part {b // step}: straight {math.dist(walk[b - step], walk[b]):.1f} m, way over cell middles {'none' if way is None else f'{way:.1f} m'}, walked {walked:.1f} m")


if __name__ == "__main__":
    main()
