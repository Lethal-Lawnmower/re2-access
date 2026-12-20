#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Do the ways found by build/walk_map_trial run through walls?      check_ways.py UNPACKED LAYOUT WAYS_FILE"""
import pathlib
import random
import sys
from collections import Counter, defaultdict

import numpy as np

import collision
import re_files

root, types = pathlib.Path(sys.argv[1]) / "natives/stm", re_files.Types(sys.argv[2])
ways = defaultdict(list)
for line in open(sys.argv[3]):
    name, *numbers = line.split()
    ways[name].append([float(n) for n in numbers])
solid = {p.name: collision.load_area(root, types, p.name) for p in (root / "objectroot/scene/location").iterdir() if (p / "environments").exists()}
for name, legs in sorted(ways.items()):
    random.Random(1).shuffle(legs)
    checked, through, fixed, what = 0, 0, 0, Counter()
    for leg in legs[:1500]:
        a, b = np.array(leg[:3]), np.array(leg[3:])
        if abs(a[1] - b[1]) > 0.3 or np.linalg.norm(b - a) < 0.2: continue  # level ones: a ray at chest height must not meet a stair
        checked += 1
        start, along = a + [0, 1.0, 0], b - a
        length = np.linalg.norm(along)
        for area, c in solid.items():
            if area != name and {area, name} != {"rpd", "rpd_b1"}: continue
            low, high = np.minimum(a, b) - 0.1, np.maximum(a, b) + [0.1, 1.1, 0.1]
            near = np.where((c.triangles.max(1) >= low).all(1) & (c.triangles.min(1) <= high).all(1))[0]
            if not len(near): continue
            way, i = collision.cast(start, along / length, c.triangles[near])
            if way is not None and way < length:
                through += 1
                source = c.sources[c.owner[near[i]]]
                fixed += source[0] == "TerrainDefault" and "/environments/st" in source[3] and "level_" not in source[3]
                what[source[0], source[2] if source[2].startswith("Coll") else source[3].rsplit("/", 1)[-1] + ":" + source[2][:40]] += 1
                break
    print(f"{name}: {checked} level stretches, {fixed} meet a fixed wall, {through - fixed} a door, a movable thing or a loading border:", what.most_common(7))
