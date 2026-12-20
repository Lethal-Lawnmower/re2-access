#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Puts the collision shapes of scenes in place: all walls and floors of an area as triangles.

    collision.py UNPACKED LAYOUT AREA --log PLAYLOG     compare with the walls measured in a real play
"""
import argparse
import math
import pathlib
import re
import struct
from collections import Counter

import numpy as np

import re_files
import walk_files

BOX = np.array([(0, 1, 3), (0, 3, 2), (4, 6, 7), (4, 7, 5), (0, 4, 5), (0, 5, 1), (2, 3, 7), (2, 7, 6), (0, 2, 6), (0, 6, 4), (1, 5, 7), (1, 7, 3)])


class Collision:
    """triangles: array (n, 3 corners, 3); sources[owner[i]]: (filter, layer, object, scene) of triangle i. Only what stops bodies, unless `every`."""

    def __init__(self, root, types, every=False):
        self.root, self.types, self.every, self.files = root, types, every, {}
        self.parts, self.owners, self.sources, self.skipped = [], [], [], Counter()

    def mesh(self, path):
        path = path.lower()
        if path not in self.files:
            file = self.root / (path + ".13020")
            m = walk_files.Mesh(file.read_bytes()) if file.exists() else None
            self.files[path] = m and (np.array(m.points, float).reshape(-1, 3), np.array([t[:4] for t in m.triangles], int).reshape(-1, 4), [l[0] for l in m.layers])
        return self.files[path]

    def add_scene(self, file):
        scene = re_files.Scene(file.read_bytes(), self.types)
        table, name = scene.block.all, str(file.relative_to(self.root))

        def at(i): return table[i] if isinstance(i, int) and 0 < i < len(table) else i if isinstance(i, re_files.Object) else None

        for thing in scene.things:
            colliders = thing.component("via.physics.Colliders")
            for collider in map(at, colliders["v5"] or []) if colliders else ():
                shape = collider and at(collider["v2"])
                if not shape: continue
                stops = collider["v5"] or ""  # the filter file names what the shape is for
                if not self.every and "/Terrain/" not in stops: continue
                shapes = [at(at(i)["v0"]) for i in shape["v1"] or []] if shape.type.endswith("StaticCompoundShape") else [shape]
                for s in shapes: self.add(thing, s, (stops.rsplit("/", 1)[-1][:-5], thing.name, name))

    def add(self, thing, shape, source):
        kind = shape.type.rsplit(".", 1)[-1] if shape else "nothing"
        if kind == "MeshShape" and (m := self.mesh(shape["v1"] or "")):
            (points, triangles, layers), matrix = m, struct.unpack("<16f", shape["v2"])
        elif kind == "BoxShape":
            *matrix, x, y, z, _ = struct.unpack("<20f", shape["v1"])
            points = np.array([[a * x, b * y, c * z] for a in (-1, 1) for b in (-1, 1) for c in (-1, 1)])
            triangles, layers = np.hstack([BOX, np.zeros((12, 1), int)]), ["box"]
        else:
            self.skipped[kind] += 1
            return
        matrix = np.array(matrix).reshape(4, 4)
        at, turn, size = thing.place()
        axes = np.array([re_files.rotate(turn, axis) for axis in np.eye(3)]).T * np.array(size)
        points = (points @ matrix[:3, :3] + matrix[3, :3]) @ axes.T + np.array(at)
        self.parts.append(points[triangles[:, :3]])
        first = len(self.sources)
        self.sources += [(source[0], layer, *source[1:]) for layer in layers]
        self.owners.append(first + triangles[:, 3])

    def done(self):
        self.triangles = np.concatenate(self.parts) if self.parts else np.zeros((0, 3, 3))
        self.owner = np.concatenate(self.owners) if self.owners else np.zeros(0, int)
        return self


def load_area(root, types, name, every=False):
    c = Collision(root, types, every)
    for file in sorted((root / "objectroot/scene/location" / name).rglob("*.scn.20")):
        if not re.search(r"level_(?!100)\d", str(file)): c.add_scene(file)
    return c.done()


def cast(start, along, t):
    """(metres, number of the triangle) of the first hit, or (None, None)"""
    a, e1, e2 = t[:, 0], t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]
    h = np.cross(along, e2)
    det = (e1 * h).sum(1)
    good = abs(det) > 1e-12
    inverse = np.where(good, 1 / np.where(good, det, 1), 0)
    s = start - a
    u = (s * h).sum(1) * inverse
    q = np.cross(s, e1)
    v = (q @ along) * inverse
    way = (e2 * q).sum(1) * inverse
    hit = good & (u >= 0) & (v >= 0) & (u + v <= 1) & (way > 0)
    if not hit.any(): return None, None
    i = np.where(hit, way, 1e9).argmin()
    return way[i], i


def compare(log, c, every=4):
    lines = [l.split() for l in open(log, encoding="utf-8", errors="replace") if " WALL " in l and " height 0.95 " in l]
    lines = [x for x in lines if abs(float(x[2])) > 1][::every]
    result, strangers = Counter(), Counter()
    for x in lines:
        start, measured = np.array([float(v) for v in x[2:5]]) + [0, 0.95, 0], x[8].split(",")
        near = np.where((abs(c.triangles - start).min(1) < 13).all(1))[0]
        for k, value in enumerate(measured):
            angle = 2 * math.pi * k / len(measured)
            way, i = cast(start, np.array([math.sin(angle), 0, math.cos(angle)]), c.triangles[near])
            live = None if value == "-" else float(value) / 100
            if way is not None and way > 12: way = None
            if live is None or way is None: result["both nothing" if live is way else "only in the files" if live is None else "only in the game"] += 1; continue
            fit = "same" if abs(way - live) < 0.05 else "files nearer" if way < live else "files farther"
            result[fit] += 1
            if fit == "files nearer": strangers[c.sources[c.owner[near[i]]][0::2]] += 1
    print(f"{len(lines)} places, {sum(result.values())} directions:", dict(result.most_common()))
    print("What the files have and the game had not there:", strangers.most_common(8))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for name in ("unpacked", "layout"): parser.add_argument(name, type=pathlib.Path)
    parser.add_argument("area")
    parser.add_argument("--log")
    o = parser.parse_args()
    c = load_area(o.unpacked / "natives/stm", re_files.Types(o.layout), o.area)
    print(f"{o.area}: {len(c.triangles)} triangles of {len(c.sources)} layers, skipped {dict(c.skipped)}", Counter(s[0] for s in c.sources).most_common(8))
    if o.log: compare(o.log, c)


if __name__ == "__main__":
    main()
