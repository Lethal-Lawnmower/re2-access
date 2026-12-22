# SPDX-License-Identifier: GPL-3.0-only
"""Objectives 13 to 21: from the street to the orphanage, the crocodile's tunnel, the sewers, the cable car.

See story/__init__.py. Spoilers. Read from the state machines and the collision of the areas; "inferred" marks what no file says outright."""

ORPHAN, APPROACH, CROC, SEWER = "orphanasylum", "orphanapproach", "crocodiliaarea", "wastewater"
PUZZLE = "puzzle, shutters and plugs"
SILENT = (None, None)  # area and place of a step with nothing to walk to

# ---- Objectives 15 and 19: what both the Queen and the King need first, and the last of it also Claire's Rook

TO_THE_POOL = [
    ("L", SEWER, (-39.4, -44.1, -50.9), "SceFlag_6_1_133", ""),                              # scene on the ledge, counts for the end as well
    ("C", SEWER, (-41.0, -49.0, -48.2), "SceFlag_6_1_134", ""),                              # the same for Claire, below the ledge
    ("*", SEWER, (-38.0, -49.2, -39.0), "SceFlag_6_1_bridgeFixedInPool", "lever"),
    ("*", SEWER, (-31.2, -48.5, -50.1), "hasSm73_411", "item"),                              # T-handle, item 176
]
# Leon lands beside the Rook and takes it at once. If he slid down without it, he comes back to it like Claire, as soon as he has the handle.
BACK_TO_THE_ROOK = [
    ("*", SEWER, (-14.5, -55.0, -43.2), "SceFlag_6_1_isGateBranch|hasSm73_115", "lever"),
    ("*", SEWER, (5.77, -55.13, -31.74), "SceFlag_6_1_isFenceMegane|hasSm73_115", "gate, hole for a handle [176]"),
    ("*", SEWER, (11.81, -42.9, -31.0), "hasSm73_115", "plug in a socket"),
]
ROOK = [("C", *rest) for _, *rest in TO_THE_POOL[1:]] + [BACK_TO_THE_ROOK[2]]
TO_THE_CYLINDERS = TO_THE_POOL + BACK_TO_THE_ROOK + [("*", SEWER, (-35.56, -56.67, -33.38), "SceFlag_6_1_isGateWaste02", "gate, hole for a handle [176]")]
QUEEN = TO_THE_CYLINDERS + [("*", SEWER, (-95.74, -59.9, -27.5), "hasSm73_156", PUZZLE)]
# In the cylinder room the way is the puzzle: lead only where the shutters let the player walk, never through the solution.
IN_THE_HALL, IN_THE_ROUND_ROOM = (-102.8, -59.8, -30.0), (-99.0, -59.8, -26.5)
KING = QUEEN + [
    ("*", SEWER, (-101.8, -57.0, -24.0), "hasSm73_116|!SceFlag_6_1_127", PUZZLE),            # only while its shutter stands open
    ("*", SEWER, IN_THE_ROUND_ROOM, "hasSm73_116", PUZZLE),
]
# In the hands, or both taken and none of them holds a shutter any more. Not flag 176: any plug put into the chess door sets it, also the Rook.
BOTH_OUT = ("item:134+item:95|SceFlag_6_1_146|hasSm73_156+hasSm73_116"
            "+!SceFlag_6_1_126+!SceFlag_6_1_127+!SceFlag_6_1_128+!SceFlag_6_1_129+!SceFlag_6_1_130")
CHESS_DOOR = [
    ("*", SEWER, IN_THE_ROUND_ROOM, BOTH_OUT, PUZZLE),
    ("*", SEWER, (-56.9, -49.2, -36.2), "SceFlag_6_1_146", "puzzle, plugs and door, a note hangs on the end wall"),
]

TASKS = {
    # 13 Leon: street, tunnel, down into the sewers. The gun shop and the yard door are opened by his companion.
    "PurposeFlag_120_p": [
        ("L", APPROACH, (25.3, 0, -75.4), "EV410_End", ""),
        ("L", APPROACH, (29.7, 0, -80.8), "SceFlag_4_1_056", ""),
        ("L", CROC, (23.1, -17.3, -70.0), "SceFlag_5_3_080", "edge to jump down"),
        ("L", CROC, (23.4, -23.8, 51.0), "SceFlag_5_3_105", "pipe"),                          # chased on the way; the pipe has to be shot at the end
        ("L", CROC, (23.2, -26.7, 61.9), "SceFlag_5_2_062", "ladder"),                        # let down for him from above: wait
        ("L", CROC, (4.5, -42.4, 26.1), "SceFlag_6_1_demoEnd_meetAnnette", "lever"),          # down with the lift
    ],
    # 14 Leon's companion is played
    "PurposeFlag_130_p": [
        ("L", SEWER, (-6.1, -42.3, 18.4), "SceFlag_6_1_135", ""),
        ("L", SEWER, (-6.1, -42.3, 18.4), "SceFlag_6_1_123", "fan, power box on the wall"),
        ("L", SEWER, (-0.9, -38.3, 34.8), "SceFlag_6_1_124", "fan, power box on the wall"),
        ("L", SEWER, (-13.2, -42.3, 36.5), "SceFlag_6_1_111|SceFlag_6_1_109|CF540_End", "lever"),
        ("L", SEWER, (-41.3, -45.2, 26.5), "SceFlag_6_1_109", "power box on the wall"),
        ("L", SEWER, (-29.9, -42.2, 18.0), "CF540_End", ""),                                  # up with the lift: a scene
        # 110 goes off again when the switch box is turned to the fan, so later flags count as well
        ("L", SEWER, (-28.9, -42.2, 5.5), "SceFlag_6_1_113|SceFlag_6_1_110|SceFlag_6_1_187", "power box on the wall"),
        ("L", SEWER, (-28.4, -42.3, 17.0), "SceFlag_6_1_110|SceFlag_6_1_187", "switch box on the wall"),
        ("L", SEWER, (-28.9, -42.3, 17.2), "SceFlag_6_1_187", "lever"),
        ("L", SEWER, (-36.0, -42.3, 16.5), "SceFlag_6_1_184|SceFlag_6_1_142", "switch box on the wall behind you"),
        ("L", SEWER, (-42.8, -42.1, 19.1), "SceFlag_6_1_142", "fan"),  # with a pursuer behind
        ("L", SEWER, (-43.8, -45.1, 18.7), "SceFlag_6_1_145", "jump down"),
        ("L", SEWER, (-49.3, -36.9, -9.5), "SceFlag_6_1_114", "lever"),
        ("L", SEWER, (-50.4, -44.0, 4.0), "hasSm73_430", "item"),
        ("L", SEWER, (-50.4, -43.6, 3.5), "SceFlag_6_1_121", "power boxes on the walls"),     # timed
        ("L", SEWER, (-23.9, -42.3, -30.9), "SceFlag_6_1_endAdaPart", ""),
        ("L", *SILENT, "PurposeFlag_130_p", ""),
    ],
    # 15 Leon, 19 Claire: three plugs in any order, then the chess door. The game's parts a0, a1, a2 are Rook, Queen, King.
    "PurposeFlag_130_a0": ROOK,
    "PurposeFlag_130_a1": QUEEN,
    "PurposeFlag_130_a2": KING,
    "PurposeFlag_140_p": CHESS_DOOR,
    "PurposeFlag_170_a0": ROOK,
    "PurposeFlag_170_a1": QUEEN,
    "PurposeFlag_170_a2": KING,
    "PurposeFlag_180_p": CHESS_DOOR,
    # 16 Leon, 20 Claire
    "PurposeFlag_190_p": [
        ("*", SEWER, (-49.0, -52.3, 1.2), "SceFlag_6_2_000", "puzzle, power switches"),
        ("*", SEWER, (-43.0, -52.3, -4.5), "SceFlag_6_2_001", ""),                            # back to the door: the fight begins
        ("*", *SILENT, "CF670_End", ""),
        ("*", SEWER, (-74.89, -54.89, -15.42), "SceFlag_6_2_016", "crane control"),
        ("*", SEWER, (-43.9, -52.3, -19.3), "SceFlag_6_1_isFenceWaste02", "lever"),
    ],
    # 17 the child is played
    "PurposeFlag_160_p": [
        ("C", ORPHAN, (39.92, 4.7, -214.99), "hasSm73_727", "item"),
        # the block comes out of the doll in the item screen (which of the four numbers: a guess)
        ("C", *SILENT, "item:98|item:106|item:96|item:97|hasSm73_725", "look at your items, something can be combined or examined"),
        ("C", ORPHAN, (45.86, 4.7, -215.6), "hasSm73_725", "puzzle, letter blocks"),
        ("C", ORPHAN, (43.41, 4.66, -211.62), "SceFlag_5_1_235", "chest to open"),
        ("C", ORPHAN, (41.4, 1.0, -205.4), "SceFlag_5_1_001", "desk, on the way push the drawers and climb over"),
        ("C", ORPHAN, (56.7, 4.7, -212.9), "SceFlag_5_1_450", "bedroom, place to hide"),
        ("C", ORPHAN, (52.7, 4.7, -207.5), "SceFlag_5_1_255+SndFlag_5_1_003|hasSm73_222", "table to hide under"),
        ("C", ORPHAN, (51.68, 4.67, -215.73), "hasSm73_222", "item"),
    ],
    # 18 Claire: the gate, then the way down; the sewers' mesh begins where a scene puts her
    "PurposeFlag_170_p": [("C", APPROACH, (48.1, 0, -169.6), "CF475_End", "gate")],
    # 21 both
    "PurposeFlag_200_p": [
        ("*", SEWER, (-30.8, -49.9, -54.4), "CF693_End|CF695_End", "door"),
        ("*", SEWER, (-34.1, -51.6, -61.4), "SceFlag_6_1_033", "lever"),
    ],
}

TARGETS = {
    "PurposeFlag_120_p": [("L", SEWER, (4.58, -42.4, 26.13))],
    "PurposeFlag_130_p": [],                                                                  # a scene brings Leon back
    # The sockets that make_goals.py finds are all sockets, also the empty ones. The tasks name the three that hold a plug. A part without places
    # lets the last one follow, which Leon needs: the game ends his a0 only in a room he does not have to enter.
    "PurposeFlag_130_a0": [], "PurposeFlag_130_a1": [], "PurposeFlag_130_a2": [],
    "PurposeFlag_170_a0": [], "PurposeFlag_170_a1": [], "PurposeFlag_170_a2": [],
    "PurposeFlag_160_p": [("C", ORPHAN, (48.08, 0.95, -206.43))],
}

BARRIERS = [
    # 14
    (SEWER, "Door", (-9.9, -42.3, 15.9), 0.1, "never", ((-11.9, -42.3, 15.9), (-7.9, -42.3, 15.9))),  # sm60_072, a wall in the game
    (CROC, "Door", (-9.9, -42.3, 15.9), 0.1, "never", ((-11.9, -42.3, 15.9), (-7.9, -42.3, 15.9))),   # the same, in the mesh of the tunnel
    (SEWER, "Door", (-21.3, -42.2, 10.9), 0.1, "CF540_End", ((-21.3, -42.2, 8.9), (-21.3, -42.2, 12.9))),  # sm60_117, gone after the scene
    (SEWER, "Door", (-29.0, -42.3, 16.1), 0.2, "SceFlag_6_1_187", ((-29.0, -42.3, 14.6), (-29.0, -42.3, 17.6))),  # opens by itself with the lever
    (SEWER, "Shutter", (-50.4, -41.6, -4.3), 0.1, "SceFlag_6_1_114+!SceFlag_6_1_isAdaCaged|SceFlag_6_1_121", ((-50.4, -41.6, -6.3), (-50.4, -41.6, -2.3))),
    (SEWER, "Door", (-38.9, -42.3, 4.5), 0.2, "SceFlag_6_1_114+hasSm73_430", ((-40.9, -42.3, 4.5), (-36.9, -42.3, 4.5))),  # wants the wristband
    # 15, 19
    (SEWER, "Gate", (-8.9, -46.4, -21.0), 0.1, "SceFlag_6_1_isGateWaste01", ((-10.9, -46.4, -21.0), (-6.9, -46.4, -21.0))),
    (SEWER, "Gate", (-36.4, -56.6, -34.8), 0.1, "SceFlag_6_1_isGateWaste02", ((-38.4, -56.6, -34.8), (-34.4, -56.6, -34.8))),
    (SEWER, "Gate", (4.9, -55.0, -32.9), 0.1, "SceFlag_6_1_isFenceMegane", ((2.9, -55.0, -32.9), (6.9, -55.0, -32.9))),
    (SEWER, "Gate", (-12.3, -56.0, -44.3), 0.1, "SceFlag_6_1_isGateBranch", ((-14.8, -56.0, -44.3), (-9.8, -56.0, -44.3))),
    (SEWER, "Bridge", (13.7, -43.0, -37.5), 1.0, "!SceFlag_6_1_RookPlugOFF_ABridgeUP", ((13.7, -43.0, -43.7), (13.7, -43.0, -31.3))),  # up without the Rook
    (SEWER, "Bridge", (-31.5, -49.0, -30.8), 2.0, "SceFlag_6_1_bridgeFixedInPool", ((-40, -49, -31), (-23, -49, -31))),
    (SEWER, "Door", (-53.0, -49.2, -33.3), 0.1, "SceFlag_6_1_146", ((-53.2, -49.2, -36.3), (-53.2, -49.2, -30.3))),
    # the cylinder room. Queen A and King B stand open as long as their plug was never taken: inferred from the sockets they begin in
    (SEWER, "Shutter", (-97.0, -59.8, -28.0), 0.1, "SceFlag_6_1_126|!hasSm73_156", ((-97.0, -59.8, -29.5), (-97.0, -59.8, -26.5))),
    (SEWER, "Shutter", (-101.2, -59.8, -24.7), 0.1, "SceFlag_6_1_127", ((-102.7, -59.8, -24.7), (-99.7, -59.8, -24.7))),
    (SEWER, "Shutter", (-103.3, -59.8, -31.0), 0.1, "SceFlag_6_1_128", ((-104.8, -59.8, -31.0), (-101.8, -59.8, -31.0))),
    (SEWER, "Shutter", (-101.2, -57.0, -22.8), 0.1, "SceFlag_6_1_129|!hasSm73_116", ((-102.7, -57.0, -22.8), (-99.7, -57.0, -22.8))),
    (SEWER, "Shutter", (-91.6, -59.8, -25.9), 0.1, "SceFlag_6_1_130", ((-91.6, -59.8, -27.4), (-91.6, -59.8, -24.4))),
    # 16, 20
    (SEWER, "Shutter", (-50.4, -52.3, -4.6), 0.1, "CF670_End", ((-52.9, -52.3, -4.6), (-47.9, -52.3, -4.6))),  # broken open in the fight: inferred flag
    (SEWER, "Shutter", (-46.9, -52.3, -20.7), 0.1, "SceFlag_6_1_isFenceWaste02", ((-46.9, -52.3, -22.7), (-46.9, -52.3, -18.7))),
    # 17, 18
    (ORPHAN, "Bed", (54.5, 4.8, -205.6), 0.8, "SceFlag_5_1_131", ((54.5, 4.8, -204), (54.2, 4.8, -208.5))),               # pushed away by the pursuer
    (APPROACH, "Gate", (48.1, 0, -170.6), 0.4, "CF475_End", ((48.1, 0, -167), (48.1, 0, -175))),
    # 21
    (SEWER, "Door", (-32.5, -49.9, -55.4), 0.1, "CF693_End|CF695_End", ((-34.5, -49.9, -55.4), (-30.5, -49.9, -55.4))),
]

JOINS = [
    ("cross", CROC, (23.1, -17.3, -70.0), CROC, (22.7, -21.7, -66.8), False, "*", ""),                     # a key press, then a scene takes the player down
    ("step", APPROACH, (63.8, 0.1, -90.2), APPROACH, (63.6, 0, -90.9), True, "*", ""),                     # the mesh has a seam in the open street
    ("step", ORPHAN, (43.7, 4.8, -212.0), ORPHAN, (43.9, 4.8, -210.9), True, "*", "SceFlag_5_1_235"),       # the hole behind the chest
    ("step", ORPHAN, (53.67, 4.82, -201.73), ORPHAN, (55.6, 4.82, -201.9), False, "C", ""),                # push the drawers and climb over; only this way: inferred
    ("step", ORPHAN, (52.3, 4.8, -207.5), ORPHAN, (54.1, 4.8, -208.2), True, "C", ""),                     # crouched under the table: opening found in the collision
    ("cross", ORPHAN, (59.51, -17.52, -160.98), SEWER, (1.71, -48.8, -46.0), False, "C", ""),              # PlayerWarp of Test_G2_Change
    ("lift", SEWER, (4.5, -42.2, 11.3), SEWER, (3.0, -38.8, 10.4), True, "L", "SceFlag_6_1_endAdaPart"),    # 15: out of the entrance; no power while the companion is played
    ("drop", SEWER, (26.6, -47.3, -38.0), SEWER, (15.0, -56.0, -38.0), False, "*", ""),                    # the slide
    ("step", SEWER, (-43.16, -52.2, -6.1), SEWER, (-43.09, -52.2, -5.4), True, "*", "!SceFlag_6_2_001"),    # doorway of Door_6_1_052, shut for good by the fight
    ("cross", SEWER, (-34.0, -50.5, -60.0), "laboratory", (-28.4, 2.8, -76.0), False, "*", ""),            # cable car
]

GATES = [
    (CROC, (22.98, -26.76, 62.44), (22.98, -22.8, 62.44), "SceFlag_5_2_062"),                              # 13: let down from above
    (SEWER, (-6.0, -42.31, 18.72), (-5.81, -38.27, 19.41), "SceFlag_6_1_123+!SceFlag_6_1_endAdaPart"),     # 14: behind the fan
    (SEWER, (-7.5, -38.3, 35.1), (-8.66, -42.21, 35.27), "SceFlag_6_1_124"),                               # 14: through the second fan
    (SEWER, (-29.89, -45.21, 18.78), (-29.81, -42.21, 18.66), "SceFlag_6_1_109"),                          # 14: lift without power
    (SEWER, (-42.5, -42.0, 18.7), (-43.8, -45.1, 18.7), "SceFlag_6_1_142"),                                # 14: through the third fan
]

DOORS = {
    ("orphanasylum", "Door_5_1_011_gimmick"): "SceFlag_5_1_255",  # its own lock flag comes only after the objective
}
