#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Reads the game's navigation meshes (.aimap.41) and collision shapes (.mcol.13020).

The formats were learnt from github.com/kagenocookie/RE-Engine-Lib (MIT, commit b207aebb); the code is new.
    walk_files.py LAYOUT FILE...       print what is in the files (the layout as in re_files.py)
"""
import pathlib
import struct
import sys
import uuid
from collections import Counter

from re_files import Block, FormatError, Types, wide


class Cursor:
    def __init__(self, data, at): self.data, self.at = data, at

    def take(self, format):
        values = struct.unpack_from("<" + format, self.data, self.at)
        self.at += struct.calcsize("<" + format)
        return values

    def number(self): return self.take("i")[0]
    def many(self, count, format="i"): return self.take(f"{count}{format}")
    def rows(self, count, format): return [self.take(format) for _ in range(count)]

    def text(self):
        """Length with the closing zero, then the text, filled up to 4 bytes"""
        length = self.number()
        text = self.data[self.at:self.at + 2 * length].decode("utf-16-le").rstrip("\0")
        self.at = (self.at + 2 * length + 3) // 4 * 4
        return text


class Layer:
    """One of a map's two meshes. nodes: [{kind, points, ...}], links: [(from, to, edge, attributes)] with numbers of nodes"""

    def __init__(self, c, has_gap):
        self.groups = []
        for _ in range(c.number()):
            kind, count = c.text().rsplit("ContentGroup", 1)[1], c.number()
            self.groups.append((kind, [self.read_node(kind, c) for _ in range(count)]))
        if c.number(): raise FormatError("no gap before the points")
        self.points = [p[:3] for p in c.rows(c.number(), "4f")]
        count, self.highest = c.take("2i")
        self.nodes, by_number = [], {}
        for number, group, local, flags, attributes, user, links in c.rows(count, "iiiiQii"):
            kind, shapes = self.groups[group]
            node = {"kind": kind, "flags": flags, "attributes": attributes, "user": user, **shapes[local]}
            by_number[number] = len(self.nodes)
            self.nodes.append(node)
        self.links, self.lost_links = [], 0
        for _, a, b, edge, attributes, extra in c.rows(c.number(), "iiiiQi"):
            if a in by_number and b in by_number: self.links.append((by_number[a], by_number[b], edge, attributes))
            else: self.lost_links += 1
        if has_gap and c.number(): raise FormatError("no gap after the links")
        self.floats = c.take("2f")
        self.bounds = c.take("8f")
        sizes = c.take("4i")
        self.heights = [c.many(n) for n in sizes]
        self.end = c.at

    @staticmethod
    def read_node(kind, c):
        if kind == "Triangle": return {"points": c.many(3), "edges": c.take("3Bx"), "costs": c.take("3f")}
        if kind == "Polygon":
            n = c.number()
            points, edges = c.many(n), c.many(n, "B")
            c.at = (c.at + 3) // 4 * 4
            return {"points": points, "edges": edges, "costs": c.many(n, "f"), "low": c.take("3f"), "high": c.take("3f")}
        if kind == "MapBoundary": return {"points": c.many(8), "low": c.take("3f"), "high": c.take("3f")}
        if kind == "MapAABB": return {"points": c.many(4, "H"), "values": c.take("12f"), "value": c.number()}
        if kind == "MapPoint": return {"points": (), "at": c.take("3f"), "normal": c.take("3f")}
        if kind == "Wall": return {"matrix": c.take("16f"), "scale": c.take("4f"), "turn": c.take("4f"), "at": c.take("4f"), "points": c.many(8)}
        raise FormatError(f"unknown node kind {kind}")

    def read_pairs(self, c):
        """The partner nodes in the other mesh"""
        for kind, shapes in self.groups:
            for shape in shapes:
                count = c.number() if kind in ("Polygon", "MapAABB") else 1
                shape["pairs"] = c.many(count)
        self.pairs_end = c.at


class AIMap:
    def __init__(self, data, types=None):
        if data[:4] != b"AIMP": raise FormatError("not a navigation map")
        c = Cursor(data, 4)
        self.name = c.text()
        self.type, self.section, _ = c.take("BBH")
        self.id = uuid.UUID(bytes_le=data[c.at:c.at + 16])
        c.at += 16
        self.structure, attributes, objects, embedded, first, first_data, second, second_data = c.take("i7q")
        self.offsets = dict(attributes=attributes, objects=objects, embedded=embedded, first=first, first_data=first_data, second=second, second_data=second_data)
        self.layers = [Layer(Cursor(data, at), self.section == 0) for at in (first, second) if at]
        for layer, at in zip(self.layers, (first_data, second_data)): layer.read_pairs(Cursor(data, at))
        c = Cursor(data, attributes)
        self.attributes = []  # names of the bits in a node's attributes
        while len(self.attributes) < 64 and c.at + 4 <= (objects or embedded or len(data)):
            self.attributes.append((c.text(), c.take("4B")))
        self.attributes_end = c.at
        self.objects = Block(data, objects, types).objects if types and objects else []
        self.embedded = data[embedded:] if embedded else b""

    def names(self, bits): return [self.attributes[i][0] for i in range(64) if bits >> i & 1 and i < len(self.attributes)]


class Mesh:
    """Collision of one file. triangles: [(a, b, c, layer, mask)] with numbers of points; layers: their names"""

    def __init__(self, data):
        if data[:4] != b"MCOL" or data[32:36] != b"BVHM": raise FormatError("not a collision mesh")
        c = Cursor(data, 36)
        points, triangles, _, names, spheres, capsules, boxes, _, _, _, points_at, triangles_at, _, names_at, spheres_at, capsules_at, boxes_at = c.take("3i4iiiq2qq4q")
        def rows(at, count, format): return Cursor(data, 32 + at).rows(count, format)
        self.points = [p[:3] for p in rows(points_at, points, "4f")]
        self.triangles = [(t[10], t[11], t[12], t[1], t[2]) for t in rows(triangles_at, triangles, "2iI7i6i")]
        self.spheres = [(s[1], s[2], s[4:]) for s in rows(spheres_at, spheres, "2iIi4f")]          # layer, mask, (middle, radius)
        self.capsules = [(s[1], s[2], s[4:]) for s in rows(capsules_at, capsules, "2iIi12f")]      # layer, mask, (start, end, radius)
        self.boxes = [(s[1], s[2], s[4:]) for s in rows(boxes_at, boxes, "2iIi20f")]               # layer, mask, (matrix, half size)
        self.layers = [tuple(wide(data, 32 + at) if at else "" for at in pair) for pair in rows(names_at, names, "2q")]


def main():
    types = Types(sys.argv[1])
    for path in sys.argv[2:]:
        data = pathlib.Path(path).read_bytes()
        m = AIMap(data, types)
        print(f"{pathlib.Path(path).name}: {m.name}, type {m.type}, section {m.section}, structure {m.structure}, {len(m.objects)} objects, {len(m.embedded)} bytes embedded")
        print("  offsets", m.offsets, "attributes end", m.attributes_end, "size", len(data))
        for l in m.layers:
            used = Counter()
            for n in l.nodes: used.update(m.names(n["attributes"]) or ["-"])
            print("  ", Counter(n["kind"] for n in l.nodes), len(l.points), "points", len(l.links), "links", l.lost_links, "lost", "end", l.end, l.pairs_end, "low", [round(v, 1) for v in l.bounds[:3]], "high", [round(v, 1) for v in l.bounds[4:7]], [round(v, 3) for v in l.floats], used.most_common(12))


if __name__ == "__main__":
    main()
