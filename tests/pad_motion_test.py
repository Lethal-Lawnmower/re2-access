#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Turns an invented pad and checks the angles.   python3 tests/pad_motion_test.py"""
import math
import pathlib
import random
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent / "tools"))
from pad_motion import Angles

REST, STEP = (0.04, -0.1, -0.2), 1 / 250


def turn(speed, seconds, up=(0.0, 1.0, 0.0)):
    """Degrees to the right and up after turning at `speed` (degrees a second around the pad's own axes)."""
    angles, now, g = Angles(), 0.0, list(up)
    random.seed(1)
    def feed(w):
        nonlocal now
        angles.update([r + v + random.gauss(0, 0.05) for r, v in zip(REST, w)], g, now)
        now += STEP
    for _ in range(600): feed((0, 0, 0))
    right, nose = angles.right, angles.nose
    for _ in range(round(seconds / STEP)):
        x, y, z = (math.radians(v) * STEP for v in speed)
        a, b, c = g
        g = [a - (y * c - z * b), b - (z * a - x * c), c - (x * b - y * a)]
        feed(speed)
    return angles.right - right, angles.nose - nose


for what, got, wanted, slack in (
    ("lying still for a minute", turn((0, 0, 0), 60), (0, 0), 0.1),
    ("to the left", turn((0, 10, 0), 1), (-10, 0), 0.3),
    ("front up", turn((10, 0, 0), 1), (0, 10), 0.3),
    ("slowly to the right", turn((0, -1, 0), 3), (3, 0), 0.2),
    ("very slowly to the right", turn((0, -0.5, 0), 4), (2, 0), 0.3),
    ("held upright, to the right", turn((0, 0, -10), 1, (0.0, 0.0, 1.0)), (10, 0), 0.3),
):
    good = all(abs(g - w) <= slack for g, w in zip(got, wanted))
    print("ok  " if good else "FAIL", what, "%.2f right, %.2f up" % got)
    if not good: sys.exitcode = 1
sys.exit(getattr(sys, "exitcode", 0))
