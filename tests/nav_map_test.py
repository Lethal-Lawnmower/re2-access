#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Tests the walkable map and the collision rays with invented data: python3 tests/nav_map_test.py"""
import pathlib
import sys
from types import SimpleNamespace as Made

sys.path.insert(0, str(pathlib.Path(__file__).parent.parent / "tools"))
import numpy as np

import collision
import nav_map

# Two floors: a strip of three triangles at height 0, the last one a door, and a triangle 3 m above the first.
points = [(0, 0, 0), (4, 0, 0), (0, 0, 4), (4, 0, 4), (8, 0, 4), (0, 3, 0), (4, 3, 0), (0, 3, 4)]
nodes = [{"points": p, "attributes": a} for p, a in (((0, 1, 2), 0), ((1, 3, 2), 0), ((1, 4, 3), 1), ((5, 6, 7), 0))]
made = Made(layers=[Made(points=points, nodes=nodes, links=[(0, 1, 0, 0), (1, 2, 0, 0)])], names=lambda bits: ["Door"] if bits else [])
area = nav_map.Area("test", made)
assert area.kind == ["", "", "Door", ""] and len(set(area.piece.values())) == 2
assert area.cell((1, 0, 1))[1] == 0 and area.cell((1, 3, 1))[1] == 3 and area.cell((1, 1, 1))[1] == 0  # something on a table belongs to the floor below
away, cell = area.cell((-1, 0, 1))
assert cell == 0 and abs(away - 1) < 0.01
assert set(area.far(0)) == {0, 1, 2} and set(area.far(0, closed={2})) == {0, 1}

wall = np.array([[(2, 0, -9), (2, 9, 0), (2, 0, 9)]], float)
way, i = collision.cast(np.array([0.0, 1, 0]), np.array([1.0, 0, 0]), wall)
assert abs(way - 2) < 1e-9 and i == 0 and collision.cast(np.array([0.0, 1, 0]), np.array([-1.0, 0, 0]), wall) == (None, None)
assert nav_map.main_game("x/location/rpd/level_100/a") and not nav_map.main_game("x/location/rpd/level_210/a")
print("nav_map_test: all passed")
