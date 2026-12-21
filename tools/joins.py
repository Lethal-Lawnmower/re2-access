# SPDX-License-Identifier: GPL-3.0-only
"""Ways the navigation mesh does not know: lifts, ladders, climbing steps, and scenes that put the player elsewhere.
Lifts and ladders are found in the game's scenes. The short list below was made by hand from the story rules; it holds places only."""
import math
import re

import nav_map
import re_files
import story

LADDER, STEP, LIFT, CROSS = 1, 3, 4, 5  # as How in src/nav/walk_map.h
CLIMB = 1.4   # links marked "Step" up to this height go both ways: the game's step object has an action up and one down
EXTRA = re.compile(r"level_[234]\d\d|developextra|rogue|/title")

NUMBER = {"step": STEP, "ladder": LADDER, "drop": 2, "lift": LIFT, "cross": CROSS}


def nearest(area, p, reach=3.0, up=1.3, down=1.3):
    """(metres beside the cell, cell) of the nearest cell at this height, or (99, None)"""
    best = 99.0, None
    for i, m in enumerate(area.middle):
        if not -down <= m[1] - p[1] <= up: continue
        cs = area.corners[i]
        away = 0.0 if nav_map.inside(p, cs) else min(nav_map.off_line(p, a, b) for a, b in zip(cs, cs[1:] + cs[:1]))
        best = min(best, (away, i))
    return best if best[0] < reach else (99.0, None)


def from_scenes(root, types):
    """[(kind, name, lower or first place, other place or None)]"""
    found = []
    for file in sorted(root.rglob("*.scn.20")):
        path = str(file.relative_to(root))
        if EXTRA.search(path): continue
        data = file.read_bytes()
        if "GimmickLadder" not in path and "location" not in path: continue
        try: scene = re_files.Scene(data, types)
        except Exception: continue  # story_rules.py reports unreadable files
        area = re.search(r"location/([^/]+)", path)
        for thing in scene.things:
            at = thing.place()[0]
            for c in thing.components:
                if c.type.endswith("gimmick.action.GimmickElevator"): found.append((LIFT, area and area[1], thing.name, tuple(at), tuple(c["MovePos"][:3])))
                elif c.type.endswith("GimmickLadderAIMapEffectorShape") and thing.name == "PosLow": found.append((LADDER, area and area[1], thing.name, tuple(at), None))
    return found


def door_sides(root, types, area, name, doors):
    """[(door, place on side A, place on side B)] of doors whose sides open differently. A is where the door object's own z points
    (checked with doors whose bolt side is known from play)."""
    wanted = {d["name"]: d for d in doors if any(l["setting"] == 2 for l in d["locks"])}
    found = {}
    for file in sorted(root.glob(f"objectroot/scene/location/{name}/**/*.scn.20")) if wanted else []:
        if EXTRA.search(str(file.relative_to(root))): continue
        data = file.read_bytes()
        if not any(n.encode("utf-16le") in data for n in wanted): continue
        for thing in re_files.Scene(data, types).things:
            d = wanted.get(thing.name)
            at, turn, _ = thing.place()
            if not d or math.dist(at, d["at"]) > 0.3: continue
            z = re_files.rotate(turn, (0, 0, 1))
            cells = set(d["cells"])
            middle = [sum(area.middle[c][k] for c in cells) / len(cells) for k in range(3)] if cells else list(at)
            sides = []
            for sign in (1, -1):  # the nearest floor beyond the doorway on that side
                p = [m + sign * 0.9 * v for m, v in zip(middle, z)]
                free = [(math.dist(area.middle[c], p), c) for c in range(len(area.middle)) if c not in cells and abs(area.middle[c][1] - at[1]) < 1.2
                        and sign * sum((u - v) * w for u, v, w in zip(area.middle[c], middle, z)) > 0.25 and nearest_one(area, c, p) < 0.8]
                if free: sides.append([round(v, 2) for v in area.middle[min(free)[1]]])
            if len(sides) == 2: found[d["name"]] = sides
    for n in set(wanted) - set(found): print(f"  {name}: no sides found for {n}")
    return [(n, *sides) for n, sides in sorted(found.items())]


def all_joins(areas, root, types):
    """areas: name to nav_map.Area. [(kind, area, cell, area, cell, both, who, open)]"""
    out = []
    for kind, home, name, a, b in from_scenes(root, types):
        if kind == LADDER:
            if home not in areas: continue
            foot = nearest(areas[home], a)[1]
            tops = [(areas[home].middle[c][1], c) for c in range(len(areas[home].middle))
                    if a[1] + 1.8 < areas[home].middle[c][1] < a[1] + 9 and nearest_one(areas[home], c, a) < 1.5]
            if foot is None or not tops: print("ladder without", "foot" if foot is None else "top", home, [round(v, 1) for v in a]); continue
            out.append((LADDER, home, foot, home, min(tops)[1], True, "*"))
            continue
        ends = []
        for p in (a, b):
            near = min(((nearest(m, p)[0], n) for n, m in areas.items() if related(n, home)), default=(99, None))
            ends.append((near[1], nearest(areas[near[1]], p)[1]) if near[0] < 3 else None)
        if None in ends or ends[0] == ends[1]: print("lift without a stop on the map", home, name, [round(v, 1) for v in a], [round(v, 1) for v in b]); continue
        out.append((LIFT, *ends[0], *ends[1], True, "*"))
    out = [(*j, "") for j in out]
    for kind, a, p, b, q, both, who, open in story.all_of("JOINS"):
        x, y = nearest(areas[a], p)[1], nearest(areas[b], q)[1]
        if x is None or y is None: raise SystemExit(f"no floor for {a} {p} or {b} {q}")
        out.append((NUMBER[kind], a, x, b, y, both, who, open))
    for a, most in dict(story.all_of("SEAMS")).items():
        out += [(STEP, a, x, a, y, False, "*", "") for x, y in seams(areas[a], most)]
    return out


def seams(area, most):
    """Pairs of cells without a link whose edges run beside each other, at most `most` metres apart and level"""
    edges = []  # only edges that no other cell shares
    count = {}
    for i, cs in enumerate(area.corners):
        for a, b in zip(cs, cs[1:] + cs[:1]):
            key = frozenset((tuple(round(v, 3) for v in a), tuple(round(v, 3) for v in b)))
            count[key] = count.get(key, 0) + 1
            edges.append((i, a, b, key))
    edges = [(i, a, b) for i, a, b, key in edges if count[key] == 1]
    found = set()
    for i, a, b in edges:
        m = [(u + v) / 2 for u, v in zip(a, b)]
        for j, c, d in edges:
            if i == j or (i, j) in found: continue
            for p, u, v, in ((m, c, d), ([(x + y) / 2 for x, y in zip(c, d)], a, b)):
                t = ((p[0] - u[0]) * (v[0] - u[0]) + (p[2] - u[2]) * (v[2] - u[2])) / ((v[0] - u[0]) ** 2 + (v[2] - u[2]) ** 2 or 1)
                t = min(1, max(0, t))
                q = [u[k] + (v[k] - u[k]) * t for k in range(3)]
                if math.hypot(p[0] - q[0], p[2] - q[2]) <= most and abs(p[1] - q[1]) < 0.35: found |= {(i, j), (j, i)}
    return sorted(found)


def nearest_one(area, cell, p):
    cs = area.corners[cell]
    return 0.0 if nav_map.inside(p, cs) else min(nav_map.off_line(p, a, b) for a, b in zip(cs, cs[1:] + cs[:1]))


def related(a, b):
    """Areas that share one set of coordinates"""
    below = {"rpd", "rpd_b1", "orphanapproach", "orphanasylum", "crocodiliaarea", "wastewater"}
    return a == b or {a, b} <= below or {a, b} <= {"laboratory", "laboratoryundermost"}
