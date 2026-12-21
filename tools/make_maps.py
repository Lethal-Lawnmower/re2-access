#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Writes the map of each area for the mod (src/nav/walk_map.cpp reads it). Made from the installed game: never publish the output.

    make_maps.py UNPACKED LAYOUT NAVI_FOLDER OUTPUT_FOLDER        NAVI_FOLDER: output of nav_map.py
"""
import json
import math
import pathlib
import struct
import sys

import joins
import nav_map
import re_files
import story
import walk_files

FORMAT = 2
WALK, LADDER, DROP, STEP = range(4)
GATE_LINES = []  # (area, name of the gate, condition), for make_goals.py
KINDS = ("",) + nav_map.KINDS
STEP_HEIGHT = 0.6  # higher edges are taken downwards only: the game has "jump down" places, and one single jump up


def text(s):
    b = s.encode()
    return struct.pack("<H", len(b)) + b


def links_of(aimap):  # joins.py adds what the mesh does not know
    """(from, to, how, shared point, shared point). Points are -1 where the cells do not touch."""
    layer = aimap.layers[0]
    area = nav_map.Area("", aimap)
    places = [{tuple(round(v, 3) for v in layer.points[i]): i for i in n["points"]} for n in layer.nodes]
    for a, b, _, attributes in layer.links:
        shared = [places[a][p] for p in places[a] if p in places[b]]
        names = aimap.names(attributes)
        if len(shared) == 2 and not names:
            yield a, b, WALK, *shared
            continue
        rise = area.middle[b][1] - area.middle[a][1]
        if "Step" in names and abs(rise) <= joins.CLIMB:
            yield a, b, STEP, -1, -1
            if not any(x == b and y == a for x, y, _, _ in layer.links): yield b, a, STEP, -1, -1
        elif "Ladder" in names: yield a, b, LADDER, -1, -1
        elif abs(rise) <= STEP_HEIGHT: yield a, b, STEP, -1, -1
        elif rise < 0: yield a, b, DROP, -1, -1


def joined_by(joins, place, other, links, area):
    """The links of the mesh between two places, both ways"""
    def near(cell, p): return abs(area.middle[cell][1] - p[1]) < 2.2 and joins.nearest_one(area, cell, p) < 1.6
    return [i for i, l in enumerate(links) if l[2] != WALK and (near(l[0], place) and near(l[1], other) or near(l[1], place) and near(l[0], other))]


def way_between(area, links, shut, start, goal):
    """Number of links on the way, or None"""
    out = {}
    for a, b, *_ in links:
        if b not in shut or a in shut: out.setdefault(a, []).append(b)
    todo, seen = [joins.nearest(area, start)[1]], {joins.nearest(area, start)[1]}
    end, steps = joins.nearest(area, goal)[1], 0
    while todo:
        if end in seen: return steps
        steps += 1
        todo = [b for a in todo for b in out.get(a, []) if not (b in seen or seen.add(b))]
    return None


def pack(name, aimap, navi, joined):
    layer = aimap.layers[0]
    rooms = sorted({c[1] or "" for c in navi["cells"]})
    out = [b"RE2M", struct.pack("<I", FORMAT), text(name)]
    out.append(struct.pack("<I", len(layer.points)) + b"".join(struct.pack("<3f", *p) for p in layer.points))
    out.append(struct.pack("<I", len(rooms)) + b"".join(map(text, rooms)))
    out.append(struct.pack("<I", len(layer.nodes)))
    for node, (_, room, kind) in zip(layer.nodes, navi["cells"]): out.append(struct.pack("<3iHH", *node["points"], rooms.index(room or ""), KINDS.index(kind)))
    links = list(links_of(aimap))
    area, count = nav_map.Area(name, aimap), 0
    for where, p, q in story.all_of("UNLINK"):
        if where != name: continue
        gone = joined_by(joins, p, q, links, area)
        if not gone: raise SystemExit(f"UNLINK {name} {p} {q}: no such link")
        links = [l for i, l in enumerate(links) if i not in gone]
    shut_links = []  # (link, condition)
    for kind, a, x, b, y, both, _, open in joined:
        if not a == b == name: continue
        for l in [(x, y, kind, -1, -1)] + [(y, x, kind, -1, -1)] * both:
            if open: shut_links.append((len(links), open))
            links.append(l)
    for where, p, q, open in story.all_of("GATES"):
        if where != name: continue
        found = joined_by(joins, p, q, links, area)
        if not found: raise SystemExit(f"GATES {name} {p} {q}: no such link")
        own = {i for i, _ in shut_links}  # a join with a condition of its own keeps it
        shut_links += [(i, open) for i in found if i not in own]
    doors = {(d["name"], tuple(d["at"])): d for d in navi["doors"]}.values()
    packed, gates, gate_of, taken = [], [], {}, set()
    for d in doors:
        cells = d["cells"]
        if not cells:  # no cells marked as door: the one it stands in
            away, cell = area.cell(d["at"])
            if away > nav_map.BODY: continue
            cells = [cell]
        openers = [(side[-1] if side.startswith("Side") else "*", s["key"], s["items"]) for lock in d["locks"] for side, s in lock["sides"].items()]
        row = text(d["name"]) + struct.pack("<3fI", *d["at"], len(cells)) + struct.pack(f"<{len(cells)}i", *cells) + struct.pack("<I", len(openers))
        for side, key, items in openers: row += struct.pack("<cBH", side.encode(), key, len(items)) + struct.pack(f"<{len(items)}i", *items)
        packed.append(row)
        taken |= set(cells)
        count += 1
    def gate(words, at, cells, open):  # a door without a lock that only its condition opens
        nonlocal count
        gates.append((name, f"gate:{words}:{count}", open))
        packed.append(text(gates[-1][1]) + struct.pack("<3fI", *at, len(cells)) + struct.pack(f"<{len(cells)}i", *cells) + struct.pack("<I", 0))
        count += 1
        return count - 1
    for i, open in shut_links:
        a, b = links[i][:2]
        kind = {LADDER: "Ladder", joins.LIFT: "Lift"}.get(links[i][2], "Way on")
        key = (kind, open, frozenset((a, b)))
        if key not in gate_of: gate_of[key] = gate(kind, area.middle[a], [], open)
    by_link = {i: gate_of[({LADDER: "Ladder", joins.LIFT: "Lift"}.get(links[i][2], "Way on"), open, frozenset(links[i][:2]))] for i, open in shut_links}
    for where, words, at, radius, open, (start, goal) in story.all_of("BARRIERS"):
        if where != name: continue
        cells = [c for c in range(len(area.middle)) if abs(area.middle[c][1] - at[1]) < 1.5 and joins.nearest_one(area, c, at) <= radius]
        both = sorted(set(cells) & taken)
        if both: print(f"  note: {name} {words} {at}: {len(both)} cells belong to a door already and stay with it")
        cells = [c for c in cells if c not in taken]
        before, after = way_between(area, links, set(), start, goal), way_between(area, links, set(cells) | set(both), start, goal)
        if not cells or before is None or after is not None and after <= before: raise SystemExit(f"BARRIERS {name} {words} {at}: {len(cells)} cells, way {before}, shut {after}")
        taken |= set(cells)
        gate(words, at, cells, open)
        print(f"  {name}: {words} {at}, {len(cells)} cells, shut: {'no way' if after is None else 'a longer way'}")
    GATE_LINES.extend(gates)
    out.append(struct.pack("<I", len(links)) + b"".join(struct.pack("<6i", *l, by_link.get(i, -1)) for i, l in enumerate(links)))
    return b"".join(out) + struct.pack("<I", count) + b"".join(packed), links, count


def main():
    if len(sys.argv) != 5: sys.exit(__doc__)
    unpacked, layout, navi, output = map(pathlib.Path, sys.argv[1:])
    types = re_files.Types(layout)
    output.mkdir(parents=True, exist_ok=True)
    root = unpacked / "natives/stm"
    meshes = {f.stem: walk_files.AIMap(nav_map.aimap_file(root, f.stem).read_bytes(), types) for f in sorted(navi.glob("*.json"))}
    joined = joins.all_joins({n: nav_map.Area(n, m) for n, m in meshes.items()}, root, types)
    # Where two meshes overlap, a door is known to one of them only and the way would lead round it through the other: it gets the door as well.
    areas, found = {n: nav_map.Area(n, m) for n, m in meshes.items()}, {f.stem: json.loads(f.read_text()) for f in navi.glob("*.json")}
    twins = []
    for a, b in ((a, b) for a in areas for b in areas if a != b and joins.related(a, b)):
        for d in found[a]["doors"]:
            if any(e["name"] == d["name"] for e in found[b]["doors"]) or any(where == b and math.dist(at, d["at"]) < 1.5 for where, _, at, *_ in story.all_of("BARRIERS")): continue
            mine = d["cells"] or [area_cell for away, area_cell in [areas[a].cell(d["at"])] if away <= nav_map.BODY]
            cells = [c for c in range(len(areas[b].middle)) if any(abs(areas[b].middle[c][1] - areas[a].middle[m][1]) < 0.6 and
                     (nav_map.inside(areas[b].middle[c], areas[a].corners[m]) or joins.nearest_one(areas[b], c, areas[a].middle[m]) < 0.05) for m in mine)]
            if cells: twins.append((b, dict(d, cells=cells))), print(f"  {b}: knows {d['name']} of {a} too, {len(cells)} cells")
    sides = []  # of doors that open differently from each side
    for file in sorted(navi.glob("*.json")):
        aimap = meshes[file.stem]
        made = found[file.stem]
        made["doors"] += [d for where, d in twins if where == file.stem]
        data, links, doors = pack(file.stem, aimap, made, joined)
        area = nav_map.Area(file.stem, aimap)
        for door, a, b in joins.door_sides(root, types, area, file.stem, made["doors"]):
            shut = set(next(d["cells"] for d in made["doors"] if d["name"] == door)) or {area.cell(next(d["at"] for d in made["doors"] if d["name"] == door))[1]}
            print(f"  {file.stem}: {door} sides {a} {b}, steps between them open {way_between(area, links, set(), a, b)}, shut {way_between(area, links, shut, a, b)}")
            sides.append((file.stem, door, a, b))
        (output / f"{file.stem}.map").write_bytes(data)
        how = [sum(l[2] == k for l in links) for k in range(6)]
        print(f"{file.stem}: {len(data)} bytes, links walk {how[WALK]}, ladder {how[LADDER]}, drop {how[DROP]}, step {how[STEP]}, lift {how[joins.LIFT]}, other {how[joins.CROSS]}, doors {doors}")
    # Joins between two areas: for make_goals.py
    areas = {n: nav_map.Area(n, m) for n, m in meshes.items()}
    rides = [(a, areas[a].middle[x], b, areas[b].middle[y], who, open) for _, a, x, b, y, both, who, open in joined if a != b]
    rides += [(b, areas[b].middle[y], a, areas[a].middle[x], who, open) for _, a, x, b, y, both, who, open in joined if a != b and both]
    (navi.parent / "rides.json").write_text(json.dumps({"rides": rides, "gates": GATE_LINES, "sides": sides, "twins": twins}))
    print(len(rides), "joins between areas")


if __name__ == "__main__":
    main()
