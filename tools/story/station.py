# SPDX-License-Identifier: GPL-3.0-only
"""See story/__init__.py. Spoilers.

Doors with two sides: side A is local +z of the door object, side B is -z (checked with two doors whose sides are known from the way they are used).
"inferred" marks what the files do not say outright. "hasSm.." means that the item was picked up once: the mod remembers it, as the game's flag of that name goes off again (see make_goals.py)."""

LOOK = "look at your items, something can be examined or combined"

# Used by more than one part of an objective
TAPED_BOX = ("*", "rpd", (-6.3, 0, 1.4), "SceGimmickFlag_2_1_201", "taped box beside the shutter")  # cut with the knife; opens the west shutter
LARGE_GEAR = ("*", "rpd", (15.26, 11.62, -13.41), "item:130|hasSm73_152|SceGimmickFlag_2_1_523", "item")
# The only way to the clock is the hall of the 3rd floor (its door from the east side opens from the hall alone), and the hall is reached over
# the broken floor above the library. 124: the handle is in, 032: the shelves stand right, 034: they are fixed there.
SHELVES_DONE = "SceGimmickFlag_2_1_032|SceGimmickFlag_2_1_034|SceGimmickFlag_2_1_523"
def shelves(who): return [
    (who, "rpd", (-30.08, 0.86, -3.93), "item:79|hasSm73_100|SceGimmickFlag_2_1_124|" + SHELVES_DONE, "item"),
    (who, "rpd", (-18.21, 5.2, -14.25), "SceGimmickFlag_2_1_124|" + SHELVES_DONE, "shelves, one lacks a handle [79]"),
    (who, "rpd", (-18.21, 5.2, -14.25), SHELVES_DONE, "puzzle, shelves to push"),
]
# Leon's way: the shutter on the 2nd floor east, stairs to the 3rd floor, the ladder of the terrace (it breaks under him on the way down). From the
# terrace the burning wreck shuts the way back in until the water is let out; the club key for the records room lies out there too.
FIRE_OUT = "SceGimmickFlag_2_1_503"
PIPES = ("rpd", (23.1, 1.0, -23.4), "SceGimmickFlag_2_1_508|" + FIRE_OUT, "switch for water pipes")
DRAIN = ("rpd", (32.85, 6.0, -9.5), FIRE_OUT, "lever")
LEON_EAST = [
    ("L", "rpd_b1", (-47.26, -4.09, 23.08), "item:80|SceGimmickFlag_2_1_251", "item"),                       # the crank; a1 needs it as well
    ("L", "rpd", (27.63, 5.2, -8.85), "SceGimmickFlag_2_1_251", "shutter, hole for a crank [80]"),
    ("L", *LARGE_GEAR[1:3], LARGE_GEAR[3] + "|SceGimmickFlag_2_1_515", "item"),                              # gone down without it: later, see CLOCK
    ("L", *PIPES),
    ("L", "rpd", (17.73, 1.56, -33.85), "item:160|hasSm73_300|DoorFlag_2_1_004", "item"),
    ("L", *DRAIN),
]
CLOCK = [
    *LEON_EAST,
    *shelves("L"),
    LARGE_GEAR,
    ("C", *PIPES), ("C", *DRAIN),  # her keys open the way to the gear from the lift; back into the house she needs this too
    *shelves("C"),
    # The stairs have no flag of their own: the gear is gone from the hand, or the small one from upstairs was taken. Inferred.
    ("*", "rpd", (-11.76, 11.58, 3.99), "item:129|hasSm73_151|hasSm73_152+!item:130|SceGimmickFlag_2_1_523", "gap in a wall panel, beside raised stairs [130]"),
    ("*", "rpd", (-21.0, 14.0, 6.2), "item:129|hasSm73_151|SceGimmickFlag_2_1_523", "machine with gears, up the stairs"),
    ("*", "rpd", (-20.4, 10.4, 5.2), "SceGimmickFlag_2_1_521|SceGimmickFlag_2_1_523", "machine with gears, lower part [129]"),
    ("*", "rpd", (-11.76, 11.58, 3.99), "item:130|SceGimmickFlag_2_1_520|SceGimmickFlag_2_1_523", "wall panel beside the stairs"),  # take the large gear out again
    ("*", "rpd", (-21.0, 14.0, 6.2), "SceGimmickFlag_2_1_523", "machine with gears, upper part [130]"),  # large above, small below: Correct shows exactly those two
    ("*", "rpd", (-17.39, 10.4, 6.0), "hasSm73_157|hasSm73_147", "item, beside the fallen bell"),  # falls from 13.69; where it comes to lie is inferred
    ("*", None, None, "PurposeFlag_100_a0", LOOK),  # 157 holds 147: inferred, no combining table was read
]

TASKS = {
    # 4: the city. The whole way was compared with the walls: nothing is shut before the gate.
    "PurposeFlag_050_p": [
        ("*", "opening3", (-0.03, 0, 25.3), "CF090_Start|CF090_End", "gate"),  # a press, then a scene
    ],

    # 5: the hall
    "PurposeFlag_060_p": [
        ("*", "rpd", (2.92, 0.03, -1.16), "EV100_End|CF092_End", "computer"),
        ("*", None, None, "PurposeFlag_060_p", ""),  # comes by itself
    ],

    # 6: the east half
    "PurposeFlag_070_p": [
        ("*", "rpd", (6.77, 0.8, 6.02), "SceGimmickFlag_2_1_200", "lever"),
        ("*", "rpd", (6.58, 0.8, 8.18), "SceGimmickFlag_2_1_700_GoEast", "shutter, half open"),
        # The shelf at (24.89, 0, -3.98) has no flag; its handle is on the side the player comes from. This area lies behind it.
        ("*", "rpd", (30.24, 0, -0.07), "SceGimmickFlag_2_1_010|SceGimmickFlag_2_1_030", "corridor, push the shelf on the way"),
        ("*", "rpd", (34.6, 0, -2.6), "SceGimmickFlag_2_1_030", "shutter"),
        ("*", None, None, "PurposeFlag_070_p", ""),  # scene
    ],

    # 7: back to the hall
    "PurposeFlag_080_p": [
        ("L", "rpd", (8.04, 0.81, 8.52), "SceGimmickFlag_2_1_701_GoHall", "shutter, half open"),
        ("C", "rpd", (8.18, 0.81, 8.52), "SceGimmickFlag_2_1_701_GoHall", "shutter, half open"),
        ("*", None, None, "PurposeFlag_080_p", ""),  # scenes
    ],

    # 8: three parts in free order, then the fourth
    "PurposeFlag_080_a0": [
        TAPED_BOX,
        ("*", "rpd", (-17.6, 4.8, 4.91), "PurposeFlag_080_a0", "statue"),
    ],
    "PurposeFlag_080_a1": [
        ("*", "rpd", (0.51, 5.2, -18.66), "PurposeFlag_080_a1", "statue"),
    ],
    "PurposeFlag_080_a2": [
        TAPED_BOX,
        ("*", "rpd", (-20.25, 11.26, -25.53), "item:82|hasSm73_103", "item"),                                        # opens door 116
        ("*", "rpd", (36.6, 0, 5.1), "item:244|hasSm73_726", "item"),                                            # opens doors 020, 025 and 005
        ("*", "rpd", (14.62, 0.95, 5.85), "item:86|hasSm73_107|SceGimmickFlag_2_1_111", "item"),
        ("*", "rpd", (-34.6, 0.94, -11.05), "item:34|hasSm70_203|item:31|SceGimmickFlag_2_1_214|SceGimmickFlag_2_1_203", "item"),
        ("*", "rpd", (-23.92, 5.2, -23.61), "SceGimmickFlag_2_1_111", "pipe without a wheel, steam [86]"),
        ("*", "rpd", (-33.66, 6.24, -11.95), "item:35|hasSm70_204|item:31|SceGimmickFlag_2_1_214|SceGimmickFlag_2_1_203", "item"),
        ("*", None, None, "item:31|hasSm70_200|SceGimmickFlag_2_1_214|SceGimmickFlag_2_1_203", LOOK),                # 34 + 35 = 31: inferred from the names
        ("*", "rpd", (-33.2, 10.4, -1.1), "SceGimmickFlag_2_1_203", "barricade with a box on it"),
        ("*", "rpd", (-28.39, 10.4, 1.91), "PurposeFlag_080_a2", "statue"),
    ],
    "PurposeFlag_090_p": [
        ("*", "rpd", (2.23, 0.8, -10.29), "PurposeFlag_090_p+SceGimmickFlag_2_1_238", "large statue"),
    ],

    # 10: down under the station
    "PurposeFlag_100_p": [
        ("L", "rpd_b1", (-13.87, -14.3, -17.92), "SceFlag_3_1_100", "cabinet to push"),                              # it has no flag; the area behind it sets this one
        ("C", "rpd_b1", (-14.69, -13.24, -16.76), "SceFlag_3_1_100", "lever"),
        ("*", None, None, "SceFlag_3_1_101", ""),                                                                    # fight in a closed place
        ("*", "rpd_b1", (-34.99, -11.49, -7.66), "SceFlag_3_1_502", "lever"),
        ("L", "rpd_b1", (-11.14, -4.94, -11.64), "SceFlag_3_1_119|SceFlag_3_1_105", "card reader"),                  # used without a card
        ("C", "rpd_b1", (-11.14, -4.94, -11.64), "SceFlag_3_1_507|SceFlag_3_1_503", "card reader"),
        ("L", None, None, "SceFlag_3_1_105+SceFlag_3_1_120", ""),                                                     # scenes; 120 opens door 028
        ("C", None, None, "SceFlag_3_1_503+SceFlag_3_1_120", ""),
    ],

    # 11: two parts, then the card
    # Leon starts this objective below the station; the way up is door 3_1_007, unlocked by the switch puzzle of the power panel (both
    # Transformer01A controls set SceFlag_3_1_024 on "Correct"; the gimmick stands at (23.5, -3.3, -9.0), seen in play)
    # Then up the stairs: the shutter at (35.6, 0, -2.65) opens with a fuse in sm42_167_FuseBox01A_eliot (items 240 or 241, sets
    # SceGimmickFlag_2_1_524); fuse 241 (sm73_723_fuse2) lies in the same room. Without it no way leads on (walk map, 2026-12-20).
    "PurposeFlag_100_a0": [
        ("L", "rpd_b1", (23.5, -3.3, -9.0), "SceFlag_3_1_024", "power panel with switches"),
        ("L", "rpd", (36.42, 0.57, -7.45), "item:240|item:241|SceGimmickFlag_2_1_524", "item"),
        ("L", "rpd", (37.78, 1.23, -1.25), "SceGimmickFlag_2_1_524", "fuse box [240,241]"),
    ] + CLOCK,
    "PurposeFlag_100_a1": [
        ("L", "rpd_b1", (-47.26, -4.09, 23.08), "item:80|hasSm73_101|SceFlag_3_1_104", "item"),
        ("L", "rpd_b1", (30.56, -5.7, 0.99), "SceFlag_3_1_104", "shutter, hole for a crank [80]"),
        ("L", "rpd_b1", (37.93, -3.91, -6.24), "hasSm73_158|hasSm73_148", "item"),
        ("C", "rpd_b1", (33.67, -5.69, 3.10), "item:119|hasSm73_140", "drawer in the wall, item"),
        ("C", "rpd_b1", (-4.49, -5.69, -20.31), "SceFlag_3_1_506", "lever"),
        ("C", "rpd", (11.65, 6.1, -2.85), "item:128|hasSm73_150|hasSm73_404", "item"),
        ("C", None, None, "item:169|hasSm73_404|!item:128+hasSm73_150", LOOK),                                                             # 150 holds 169: inferred from its model
        ("C", "rpd", (18.1, 11.3, -5.28), "hasSm73_158|hasSm73_148", "item"),
        ("*", None, None, "PurposeFlag_100_a1", LOOK),                                                                     # 158 holds 148: inferred
    ],
    "PurposeFlag_105_p": [
        ("*", None, None, "!item:135+!item:136", LOOK),                                                              # both parts still have to be opened; 100_a0 and _a1 end at the pick-up
        ("L", "rpd_b1", (-45.57, -3.28, 23.3), "SceFlag_3_1_117", "panel with lights beside a cell"),
        ("L", "rpd_b1", (-42.73, -4.92, 20.63), "SceFlag_3_1_106|PurposeFlag_105_p", "item"),
        ("C", "rpd", (15.78, 6.6, -8.68), "DoorFlag_2_1_102", "panel with lights beside a door"),
        ("C", "rpd", (15.45, 5.19, -10.01), "CF340_End", ""),
        ("C", None, None, "PurposeFlag_105_p", ""),                                                                  # scene, the next objective starts elsewhere
    ],

    # 12: Leon, out through the garage
    "PurposeFlag_115_p": [
        ("L", "rpd_b1", (-11.14, -4.94, -11.64), "SceFlag_3_1_504", "card reader [83]"),
    ],
    # 18: Claire, the same
    "PurposeFlag_170_p": [
        ("C", "rpd_b1", (-11.14, -4.94, -11.64), "SceFlag_3_1_504", "card reader [83]"),
    ],
}

# (area, name, place, radius, open, (from, to))
BARRIERS = [
    # Hall. The game shuts the east shutter on ..701; 007 follows it and is used here, because at 701 the player is still on the far side.
    ("rpd", "Shutter", (8.0, 0.8, 8.4), 0.5, "SceGimmickFlag_2_1_700_GoEast+!SceGimmickFlag_2_1_007|SceGimmickFlag_2_1_232", ((3, 0.8, 8), (12, 0.8, 8.5))),
    ("rpd", "Shutter", (-7.45, 0, 3.7), 0.6, "SceGimmickFlag_2_1_201", ((-4, 0, 3), (-11, 0, 4))),
    ("rpd", "Barricade", (0, 0.8, 11.0), 0.75, "!SceGimmickFlag_2_1_701_GoHall", ((0, 0.8, 8), (0, 0, 15))),  # front door; that the mod reads the door as locked then is not tested
    ("rpd", "Barricade", (13.46, 0, 21.41), 0.35, "never", ((11, 0, 21), (17, 0, 21))),
    ("rpd", "Barricade", (-13.42, 0, 21.41), 0.35, "never", ((-11, 0, 21), (-17, 0, 21))),
    ("rpd", "Passage", (0.64, -0.2, -12.8), 1.1, "SceGimmickFlag_2_1_238", ((2.2, 0.8, -10.3), (0, -2, -17))),

    # East
    ("rpd", "Barricade", (13.9, 0, -7.3), 0.4, "SceFlag_2_1_051", ((13.7, 0, -5), (13.7, 0, -10))),
    ("rpd", "Shutter", (35.6, 0, -2.65), 0.05, "SceGimmickFlag_2_1_524", ((35, 0, 0.4), (36, 0, -7))),   # one cell only: beside it the two meshes of the station touch
    ("rpd", "Shutter", (26.1, 5.2, -9.95), 0.85, "SceGimmickFlag_2_1_251", ((26, 5.2, -7), (27, 5.2, -12))),
    ("rpd", "Fire", (35.43, 5.24, -2.36), 1.2, "!EV140_End|SceGimmickFlag_2_1_503", ((35, 5.2, 3), (37, 5.2, -7))),

    # West
    ("rpd", "Steam", (-25.11, 5.2, -24.69), 0.7, "SceGimmickFlag_2_1_111", ((-22.5, 5.2, -24.5), (-30, 5.2, -22))),
    ("rpd", "Barricade", (-33.84, 10.41, 0.33), 0.6, "SceGimmickFlag_2_1_203", ((-33, 10.4, -3), (-31.4, 10.4, 3.1))),

    # The next three are the game's own: objects "AIMapApplyer" shut a part of its mesh while a flag is off (their boxes are in the play logs)
    ("rpd", "Hole", (-16.9, 10.4, -16.35), 0.9, "SceGimmickFlag_2_1_032|SceGimmickFlag_2_1_034", ((-23.2, 10.4, -16.3), (-11.5, 10.4, -16.6))),  # broken floor above the library: the shelves below have to stand under it
    ("rpd", "Wall", (21.35, 0, -19.7), 0.3, "SceGimmickFlag_2_1_512", ((21.4, 0, -21), (21.4, 0, -17.9))),                # broken through by a pursuer
    ("rpd_b1", "Shutter", (-45.74, -4.9, 4.3), 0.3, "SceFlag_3_1_133", ((-45.7, -4.9, 6.5), (-45.7, -4.9, 2.0))),         # cell block; lever beside it, has power late

    # Below
    ("rpd_b1", "Bridge", (-25.4, -11.5, -2.8), 1.5, "SceFlag_3_1_502", ((-34, -11.5, -2.5), (-18, -11.5, -1))),  # the platform turns to here: inferred, it stands at (-25.36, -9.82)
    ("rpd_b1", "Shutter", (29.51, -5.7, -0.11), 0.7, "SceFlag_3_1_104", ((30, -5.7, 3), (30, -5.3, -4))),
    ("rpd", "Gate", (21.65, -4.8, -12.1), 0.1, "SceFlag_3_1_024", ((21.9, -4.8, -10), (21.4, -4.8, -14.8))),         # door 3_1_007, which only the other mesh knows; opened by the power panel (see PurposeFlag_100_a0)
    ("orphanapproach", "Shutter", (-15.51, -4.8, -12.27), 0.8, "SceFlag_3_1_504", ((-15.2, -4.8, -7), (-15, -4.8, -16))),  # the garage is in this mesh too
    ("rpd_b1", "Door", (-44.27, -4.94, 20.55), 0.1, "SceFlag_3_1_117", ((-46.5, -4.9, 20), (-42.5, -4.9, 21))),
    ("rpd_b1", "Shutter", (-15.51, -4.92, -12.27), 0.8, "SceFlag_3_1_504", ((-15.2, -4.9, -7), (-15, -4.9, -16))),
    ("rpd_b1", "Hole", (-14.5, -14.3, -15.2), 1.3, "!SceFlag_3_1_100", ((-14.9, -14.3, -18.3), (-13.5, -14.3, -9.5))),  # the floor gives way after the cabinet; seen in play: stuck at z -17.1, fell at -14.7
    ("rpd_b1", "Lift", (-7.2, -5.7, -23.8), 1.0, "SceFlag_3_1_506", ((-3.6, -5.7, -23.8), (-6.7, -5.7, -23.8))),  # no power before the lever; stands for the ride itself
]

JOINS = [
    ("cross", "opening3", (-0.03, 0, 25.3), "rpd", (0.5, 0, 23.8), False, "*", ""),           # the gate, with a scene
    ("step", "rpd", (-26.95, 1.0, -16.6), "rpd", (-25.1, 0, -16.2), False, "*", ""),          # climb through the window; that it goes back too is not shown
    ("drop", "rpd", (28.4, 10.8, -10.8), "rpd", (29.4, 5.2, -10.8), False, "*", "SceGimmickFlag_2_1_515"),  # down from the terrace once the ladder is broken (sm49_003_JumpDownFromEdge)
    ("step", "rpd", (-15.7, 10.4, 3.4), "rpd", (-13.2, 13.1, 3.6), True, "*", "item:129|hasSm73_151|hasSm73_152+!item:130|SceGimmickFlag_2_1_523"),  # the stairs let down; same inference as in CLOCK
]

GATES = [
    ("rpd_b1", (-22.4, -18.7, -15.6), (-22.4, -14.3, -16.3), "SceFlag_3_1_101"),              # ladder out of the fight
    ("rpd", (28.4, 10.8, -10.8), (29.4, 5.2, -10.8), "!SceGimmickFlag_2_1_515"),              # terrace: breaks under Leon (CF290)
]

KEYS = [
    ("rpd_b1", "*", 119, (33.67, -5.69, 3.10), "hasSm73_140"),                                # floor before the open drawer
    ("rpd", "L", 160, (17.73, 1.56, -33.85), "hasSm73_300"),
]

NO_KEYS = [
    (160, "rpd", (17.73, 1.56, -33.85)),                                                      # Leon's alone: for Claire a barricade stands before it (its collision is off for him)
    (119, "rpd", (33.67, -4.81, 0.75)),                                                       # the same key inside the wall
    (244, "rpd", (35.82, 0.66, 8.63)),                                                        # other scenario
    (131, "rpd", (-1.73, -2.42, 19.88)),                                                      # other scenario
]

UNLINK = [
    ("rpd_b1", (8.8, -11.29, -9.99), (8.9, -14.29, -8.46)),                                   # an edge of 3 m without a place to jump down
]
