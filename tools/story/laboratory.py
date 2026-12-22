# SPDX-License-Identifier: GPL-3.0-only
"""See story/__init__.py. Spoilers.

The laboratory (laboratory) and what lies below it (laboratoryundermost), from the cable car to the end. Read from the game's files; what is only
inferred from them says so. Objective numbers as in tests/objective_trial.cpp."""

LAB, LOW = "laboratory", "laboratoryundermost"

# The wristband: its level is raised by combining it with a chip. L and C have their own items. A higher level opens the lower doors too.
LEVEL_3 = "hasSm73_422"                                        # C only
LEVEL_2 = "hasSm73_432|hasSm73_437|" + LEVEL_3
LEVEL_1 = "hasSm73_431|hasSm73_436|" + LEVEL_2
LEVEL_0 = "EV700_End|CF705_End|hasSm73_430|hasSm73_435|" + LEVEL_1  # scenes hand it over: EV700 to L on arrival, CF705 to C in the guard room
POWER_EAST = "SceFlag_8_1_110"                                 # switchbox in the lower east wing
POWER_WEST = "SceFlag_8_1_218"                                 # switchbox in the west wing

# The item of objective 23 in its stages. Whether hasSm.. stays on after the item was used is not known: the later stages count too.
COOLED = "hasSm73_416|SceFlag_8_1_101"
FILLED = "hasSm73_415|" + COOLED


def with_power(level, power): return "|".join(f"{one}+{power}" for one in level.split("|"))


COMBINE = "look at your items, two of them can be combined"
READER = "wristband reader with a lever"
QUIET = (None, None)                                           # nothing to walk to

# The objective also begins when the player only walks past the west reader; then this bridge is still in.
EAST_BRIDGE = ("*", LAB, (4.25, 0.78, 9.01), "SceFlag_8_1_001_isBridgeTArea", READER)

TASKS = {
    # Objective 22: raise the wristband to level 1 ...
    "PurposeFlag_200_a0": [
        ("L", *QUIET, LEVEL_0, ""),                                                              # long done by now
        ("C", LAB, (3.98, 0.02, -43.64), "CF705_End|hasSm73_435|" + LEVEL_1, ""),                # the guard room: the scene there gives the wristband
        ("*", LAB, (-45.61, 0.87, -46.21), "hasSm73_423|hasSm73_433|" + LEVEL_1, "item"),        # the object carries item 188 (423), the combination asks for 198 (433): either counts
        ("*", *QUIET, LEVEL_1, COMBINE),
    ],
    # ... and cross the middle to the east wing
    "PurposeFlag_210_p": [
        ("*", LAB, (2.28, -0.03, -29.1), "SceFlag_8_1_000_isBridgeNorth", READER),
        ("*", LAB, (4.25, 0.78, 9.01), "SceFlag_8_1_001_isBridgeTArea", READER),
        ("*", LAB, (52.34, 0.01, 22.32), "SceFlag_8_1_005", ""),                                 # this area ends the part, so does the one at the west reader
    ],
    # Objective 23: three parts that are open together; the nearest first step counts
    "PurposeFlag_210_a0": [
        EAST_BRIDGE,
        ("*", LAB, (64.23, -0.02, 9.86), "hasSm73_414|" + FILLED, "machine with an item"),
    ],
    "PurposeFlag_210_a1": [
        EAST_BRIDGE,
        ("*", LAB, (58.46, -0.02, 7.63), "SceFlag_8_1_108|" + FILLED, "control panel"),        # one code of the panel: power
        ("*", LAB, (64.23, -0.02, 9.86), "hasSm73_414|" + FILLED, "machine with an item"),
        ("*", LAB, (71.88, -2.6, 9.21), FILLED, "machine to fill the item"),
    ],
    "PurposeFlag_210_a2": [
        EAST_BRIDGE,
        ("*", LAB, (58.46, -0.02, 7.63), "SceFlag_8_1_107|" + COOLED, "control panel"),        # the other code: the ladder
        ("*", LAB, (40.33, 1.21, 36.55), "hasSm73_424|" + POWER_EAST, "item"),                                 # inferred: "_1st" is its place in the first scenario
        ("*", LAB, (92.67, -7.68, 35.58), POWER_EAST, "circuit breaker [189]"),
        ("*", LAB, (64.23, -0.02, 9.86), "hasSm73_414|" + FILLED, "machine with an item"),
        ("*", LAB, (71.88, -2.6, 9.21), FILLED, "machine to fill the item"),
        ("*", LAB, (79.7, -8.04, 44.09), COOLED, "cooling machine"),
    ],
    "PurposeFlag_216_p": [
        ("*", LAB, (64.23, -0.02, 9.86), "CF707_End", "machine to put the item in"),
    ],
    # Objective 24: level 2
    "PurposeFlag_220_p": [
        ("*", LAB, (60.63, -1.18, 21.11), "hasSm73_434|" + LEVEL_2, "item"),
        ("*", *QUIET, LEVEL_2, COMBINE),
    ],
    # Objectives 25 (L) and 27 (C): the west wing. The switchbox needs the same tool as the one in the east wing.
    "PurposeFlag_240_p": [
        ("L", LAB, (-4.35, 0.78, 9.02), "SceFlag_8_1_199", READER),
        ("L", LAB, (-51.03, 1.22, 17.57), POWER_WEST, "circuit breaker [189]"),
        ("L", LAB, (-118.0, 0.0, 33.6), "CF720_End", "storage machine"),
    ],
    "PurposeFlag_260_p": [
        ("C", LAB, (-4.35, 0.78, 9.02), "SceFlag_8_1_199", READER),
        ("C", LAB, (-51.03, 1.22, 17.57), POWER_WEST, "circuit breaker [189]"),
        ("C", LAB, (-118.0, 0.0, 33.6), "CF720_End", "storage machine"),
    ],
    # Objectives 26 (L) and 28 (C): back. A scene on the bridge throws the player into the arena below; a lift leads out once the fight is over.
    "PurposeFlag_270_p": [
        ("*", LAB, (-81.7, 0.1, 25.3), "EV730_Start", ""),
        ("*", *QUIET, "CF732_End", ""),                                                          # fight
        ("L", LAB, (-25.4, -0.8, 14.7), "EV760_End", ""),
        ("C", LAB, (1.76, 0.02, -43.75), "EV750_End", ""),                                       # the guard room
    ],
    # Objective 29
    "PurposeFlag_510_p": [
        ("C", LAB, (-2.07, 1.19, -44.81), "hasSm73_421|" + LEVEL_3 + "|SceFlag_8_1_205", "item"),
        ("C", *QUIET, LEVEL_3 + "|SceFlag_8_1_205", COMBINE),
        ("C", LAB, (-1.85, -0.04, -2.9), "SceFlag_8_1_205", READER),
        # Below, L
        ("L", LOW, (22.23, -96.72, -5.56), "SceFlag_8_1_312", ""),                               # this area on the way unlocks door 03
        ("L", LOW, (52.59, -96.27, 8.42), "CF780_End", ""),
        ("L", LOW, (47.1, -101.6, 16.1), "hasSm73_418|SceFlag_8_4_075", "item"),                 # stands at 45.9; the floor west of it lies behind a wall
        ("L", LOW, (52.4, -101.6, 28.4), "SceFlag_8_4_075", "lever [183]"),                            # at 53.5; the nearest floor there is outside the hall
        ("L", *QUIET, "CF800_End|CF810_End", ""),                                                # ride and fight
        ("L", *QUIET, "CF810_End", "a weapon lies on the floor"),                                # inferred: it is there from the end of scene CF800; it moves with the lift, so no place
        ("L", LOW, (243.94, -209.49, 51.65), "SceFlag_8_4_520", ""),
        ("L", *QUIET, "SceFlag_8_1_306", ""),                                                    # scene
        # Below, C
        ("C", LOW, (4.34, -78.55, 8.67), "SceFlag_8_4_093", "lift, wait in it"),                 # it starts when both are in
        ("C", LOW, (30.2, -96.2, -5.4), "SceFlag_8_4_010", "door, look at it"),
        ("C", *QUIET, "SceFlag_8_4_013", ""),                                                    # fight until the door is opened from the other side
        ("C", LOW, (56.92, -94.22, 65.11), "hasSm73_418|SceFlag_8_1_407", "item"),
        ("C", LOW, (51.68, -96.36, 77.38), "SceFlag_8_1_407", "lever [183]"),
        ("C", LOW, (52.38, -96.24, 71.61), "SceFlag_8_4_510", ""),
        ("C", *QUIET, "SceFlag_8_1_306", ""),                                                    # fight and scene
    ],
}

# Where the parts end. Their own places are only where the game keeps their flags, some of them metres away.
TARGETS = {
    "PurposeFlag_200_a0": [("*", LAB, (-45.61, 0.87, -46.21))],
    "PurposeFlag_210_p": [("*", LAB, (52.34, 0.01, 22.32))],
    "PurposeFlag_210_a0": [("*", LAB, (64.23, -0.02, 9.86))],
    "PurposeFlag_210_a1": [("*", LAB, (71.88, -2.6, 9.21))],
    "PurposeFlag_210_a2": [("*", LAB, (79.7, -8.04, 44.09))],
    "PurposeFlag_216_p": [("*", LAB, (64.23, -0.02, 9.86))],
    "PurposeFlag_220_p": [("*", LAB, (60.63, -1.18, 21.11))],
    "PurposeFlag_240_p": [("L", LAB, (-118.0, 0.0, 33.6))],
    "PurposeFlag_260_p": [("C", LAB, (-118.0, 0.0, 33.6))],
    "PurposeFlag_270_p": [("L", LAB, (-25.4, -0.8, 14.7)), ("C", LAB, (1.76, 0.02, -43.75))],
}

BARRIERS = [
    # Automatic doors with a wristband level. The doors 02, 03 (east), 04, 06 (west) have none.
    (LAB, "Door", (-24.4, 0, -46.06), 0.3, LEVEL_0, ((-18.0, 0, -44.5), (-22.0, 0, -49.0))),
    (LAB, "Door", (-30.15, 0, -43.97), 0.3, LEVEL_1, ((-18.0, 0, -44.5), (-37.0, 0, -44.5))),
    (LAB, "Door", (-33.58, 0, -46.06), 0.3, LEVEL_0, ((-33.0, 0, -54.0), (-37.0, 0, -44.5))),
    (LAB, "Door", (-40.8, 0, -43.97), 0.3, LEVEL_0, ((-37.0, 0, -44.5), (-45.0, 0, -45.0))),
    (LAB, "Door", (0, 0, -37.33), 0.4, LEVEL_1, ((0, 0, -39.5), (0, 0, -35.7))),
    (LAB, "Door", (32.12, 0, 18.5), 0.5, LEVEL_1, ((30.9, 0, 18.2), (33.5, 0, 19.0))),
    (LAB, "Door", (89.06, -8.95, 21.4), 0.35, with_power(LEVEL_1, POWER_EAST), ((89.3, -8.9, 20.1), (88.7, -8.9, 22.7))),
    (LAB, "Door", (68.87, -8.95, 39.95), 0.35, with_power(LEVEL_1, POWER_EAST), ((67.0, -8.9, 36.4), (67.0, -8.9, 42.0))),
    (LAB, "Door", (-32.31, 0, 18.66), 0.4, LEVEL_2, ((-28.5, 0, 17.0), (-36.0, 0, 20.5))),
    (LAB, "Door", (-54.29, 0, 25.64), 0.3, with_power(LEVEL_2, POWER_WEST), ((-50.0, 0, 25.0), (-58.0, 0, 25.8))),
    (LAB, "Door", (-106.14, 0, 25.77), 0.3, LEVEL_2, ((-102.4, 0, 25.8), (-112.0, 0, 26.0))),
    (LAB, "Plants", (61.0, -1.15, 26.35), 0.45, "CF707_End", ((61.5, -1.1, 28.3), (61.4, -1.1, 24.6))),  # sm48_607, withers in the scene
    # The bridges of the middle: the mesh has them as if they were always out
    (LAB, "Bridge", (0, -0.65, -18.8), 1.0, "SceFlag_8_1_000_isBridgeNorth", ((0, 0, -31.7), (0, 0, -7.9))),
    (LAB, "Bridge", (16.7, -0.7, 9.8), 1.0, "SceFlag_8_1_001_isBridgeTArea", ((0.6, 0, 5.0), (30.9, 0, 18.2))),
    (LAB, "Bridge", (-16.7, -0.7, 9.8), 1.0, "SceFlag_8_1_199", ((-0.6, 0, 5.0), (-31.2, 0, 18.3))),
]

GATES = [
    (LAB, (76.38, -8.95, 27.49), (75.7, -2.5, 27.7), "SceFlag_8_1_107"),                         # ladder: let down from the control panel
    (LAB, (-77.36, -10.0, 20.76), (-77.4, 0, 20.8), "CF732_End"),                                # lift out of the arena
]

JOINS = [
    ("cross", LAB, (-81.7, 0.1, 25.3), LAB, (-102.2, 0.1, 26.2), True, "*", "!EV730_Start"),     # movable bridge: out until a scene takes it away; no mesh on it
    ("drop", LAB, (-81.7, 0.1, 25.3), LAB, (-91.0, -10.2, 25.3), False, "*", "EV730_Start"),     # that scene: the player falls
    ("cross", LOW, (52.1, -96.2, 8.4), LOW, (51.5, -101.6, 9.3), False, "L", ""),                # a scene drops the player; inferred: the spot. The hall lies beyond door 07
    ("lift", LOW, (52.4, -101.6, 28.4), LOW, (241.5, -209.5, 28.4), False, "L", "SceFlag_8_4_075"),  # the slanting lift; arrival reckoned from its start and goal
    ("step", LOW, (47.0, -95.75, 68.4), LOW, (47.0, -95.0, 67.4), True, "*", ""),                # steps up to the carriage on the turntable
    # The last scene puts the player into the train. Inferred: where in the train; only for planning, as the real place is known by then.
    ("cross", LOW, (243.94, -209.49, 51.65), LOW, (262.0, -200.0, -130.0), False, "L", "SceFlag_8_1_306"),
    ("cross", LOW, (52.38, -96.24, 71.61), LOW, (262.0, -200.0, -130.0), False, "C", "SceFlag_8_1_306"),
]

# No SEAMS: every gap of the mesh pieces in laboratoryundermost was held against the walls of the game, and nearly all are walls. The halls are whole.

# Doors whose lock is one thing for L and another for C: {(area, door): condition}
DOORS = {
    (LOW, "sm40_060_SecurityDoor_U03_gimmick"): "SceFlag_8_1_312|SceFlag_8_4_013",
}
# Objectives without an end in the game's list: {start flag: (end flag, tasks)}
PARTS = {
    "PurposeFlag_510_p": ("SceFlag_9_1_002", [                                                   # objective 30, the last fight
        ("*", LOW, (244.03, -200.08, -129.94), "SceFlag_9_1_000", ""),
        ("*", *QUIET, "SceFlag_9_1_002", ""),
    ]),
}
